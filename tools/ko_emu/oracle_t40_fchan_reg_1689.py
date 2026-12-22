#!/usr/bin/env python3
"""oracle_t40_fchan_reg_1689.py VENDOR_T40_KO OUR_T40_O [--n 400] [--seed 1689]

openimp #1689: vendor tx_isp_frame_chan_misc_register (0x102e4) vs ours in Unicorn.  private_misc_register and
isp_printf are patched to 'jr ra; nop' (undefined ones are HLE stubs) and recorded; the register stub returns a
scripted result (0, negative error or positive).  sprintf is an HLE that formats "framechan%d".  Compared: return
value, the 900-byte node (name pointer relative to the node, fops relative to fs_channel_ops), the misc_register
argument and the printed format/arguments.  The node starts with +0x28 clear (ours keeps a beyond-vendor
"already registered" early return, openimp T40-QUALITY2).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_SP

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=1689)
a = ap.parse_args()
LOG, RET = [], [0]
NODE = [0]

def cstr(e, p):
    try: return e.read(p, 64).split(b"\0")[0]
    except Exception: return ("ptr", p)

def norm(e, v):
    return ("node", v - NODE[0]) if NODE[0] <= v < NODE[0] + 900 else cstr(e, v)

def rec(name, e):
    def f(*_):
        r = [e.get_reg(x) for x in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
        if name == "reg":
            LOG.append(("reg", r[0] - NODE[0])); v = RET[0]
        else:
            s16 = struct.unpack("<I", e.read(e.get_reg(UC_MIPS_REG_SP) + 16, 4))[0]
            ex = (r[3], s16) if r[0] == 2 else ()          # level 1 has one argument only
            LOG.append(("printf", r[0], cstr(e, r[1]), norm(e, r[2])) + ex); v = 0
        e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff); return v
    return f

def sprintf(e):
    d, idx = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A2)
    LOG.append(("sprintf", d - NODE[0], cstr(e, e.get_reg(UC_MIPS_REG_A1)), idx))
    s = b"framechan%d\0" % idx; e.write(d, s); return len(s) - 1

def setup(path):
    e = KoEmu(path, max_insns=200000)
    for sym, n in (("private_misc_register", "reg"), ("isp_printf", "printf")):
        if sym in e.symaddr:
            ad = e.addr(sym)
            e.write(ad, struct.pack("<II", 0x03e00008, 0))
            e.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud, f=rec(n, e): f(), begin=ad, end=ad)
        else:
            e.hle[sym] = rec(n, e)
    e.hle["sprintf"] = sprintf
    return e

V, O = setup(a.vendor), setup(a.ours)
rnd = random.Random(a.seed); bad = 0
for k in range(a.n):
    RET[0] = rnd.choice((0, 0, -12, -16, -1, 1, 5))
    node = bytearray(rnd.getrandbits(8) for _ in range(900))
    node[40:44] = b"\0\0\0\0"; node[716:720] = struct.pack("<I", rnd.choice((0, 1, 2, 3, 6, rnd.getrandbits(8))))
    out = []
    for e in (V, O):
        e.heap_reset(); NODE[0] = e.alloc(900, bytes(node)); LOG.clear()
        r = e.call("tx_isp_frame_chan_misc_register", NODE[0])
        m = bytearray(e.read(NODE[0], 900))
        nm, fo = struct.unpack("<II", m[4:12])
        m[4:12] = struct.pack("<ii", nm - NODE[0], fo - e.addr("fs_channel_ops"))
        out.append((r.stop, r.v0, list(LOG), bytes(m)))
    if out[0] != out[1]:
        bad += 1
        if bad <= 4:
            print("case %d ret %d:\n  vendor %s\n  ours   %s" % (k, RET[0], out[0][:3], out[1][:3]))
print("oracle_t40_fchan_reg_1689: %d cases, %d mismatches" % (a.n, bad))
sys.exit(1 if bad else 0)
