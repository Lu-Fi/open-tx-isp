#!/usr/bin/env python3
"""oracle_t40_shd_osd_539.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 600] [--seed 539]

openimp #539 / #1782: vendor Tzn_Msca_Shd_osd vs ours (readable rewrite) in Unicorn.  system_reg_write,
isp_printf, Tzn_Msca_Shd_Sta (busy flag per case), __private_spin_lock_irqsave and private_spin_unlock_irqrestore are
patched to 'jr ra; li v0,X' and recorded (printf: format text and as many arguments as it has conversions, string
arguments as text; locks: address relative to the MSCA state).  Ours also takes the #160 t40_osd_slot_lock (kernel
spinlock calls are not recorded).  The MSCA state is 0x800 random bytes with chosen picture addresses (8-aligned or
not, below / above 1M) and region enable bytes 0 / 1 / other.  Expected: ours = vendor, except that on a busy shadow
DMA ours releases the msca+0x740 lock before returning (#1782, beyond vendor; the OEM returns with it held).
OUR_T40_NOINL_O = tests/t40_recovered_o.sh --noinline.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_V0, UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=600); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
LOG = []; CUR = {}

def ret(v): return struct.pack("<II", 0x03e00008, 0x24020000 | (v & 0xffff))   # jr ra; li v0,v

def setup(path):
    e = KoEmu(path)
    def cstr(ad):
        b = e.read(ad, 200); return b.split(b"\0")[0].decode("latin1")
    def hook(name, fn, v=0):
        ad = e.addr(name); e.write(ad, ret(v))
        e.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: fn(), begin=ad, end=ad)
        return ad
    hook("system_reg_write", lambda: LOG.append(("reg", e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1))))
    def pf():
        fmt = cstr(e.get_reg(UC_MIPS_REG_A1)); sp = e.get_reg(UC_MIPS_REG_SP)
        args = [e.get_reg(UC_MIPS_REG_A2), e.get_reg(UC_MIPS_REG_A3)] + list(struct.unpack("<4I", e.read(sp + 16, 16)))
        conv = re.findall(r"%[#0-9]*([sdxu])", fmt)
        LOG.append(("printf", e.get_reg(UC_MIPS_REG_A0), fmt) + tuple(cstr(v) if c == "s" else v for c, v in zip(conv, args)))
    hook("isp_printf", pf, 0x33)
    hook("__private_spin_lock_irqsave", lambda: (LOG.append(("lock", e.get_reg(UC_MIPS_REG_A0) - CUR["st"])),
                                                 e.write(e.get_reg(UC_MIPS_REG_A1), struct.pack("<I", 0x1234abcd))))
    hook("private_spin_unlock_irqrestore", lambda: LOG.append(("unlock", e.get_reg(UC_MIPS_REG_A0) - CUR["st"],
                                                                e.get_reg(UC_MIPS_REG_A1))), 0x44)
    e.hle["_raw_spin_lock_irqsave"] = lambda em: 0x5a
    e.hle["_raw_spin_unlock_irqrestore"] = lambda em: 0
    sta = e.addr("Tzn_Msca_Shd_Sta"); e.write(sta, struct.pack("<II", 0x03e00008, 0))   # jr ra; nop + v0 hook
    e.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: e.set_reg(UC_MIPS_REG_V0, CUR["busy"]), begin=sta, end=sta)
    return e, sta

V = setup(a.vendor); O = setup(a.ours)
F = V[0].addr("Tzn_Msca_Shd_osd"); FNL = 0x6d02c - 0x6cc68; COV = set()   # stock 0x6cc68..0x6d028
V[0].uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: COV.add(addr), begin=F, end=F + FNL - 1)
rnd = random.Random(a.seed); bad = 0; nbusy = 0
for k in range(a.n):
    busy = rnd.choice((1, 0x80000000, 0xffffffff)) if rnd.random() < 0.15 else 0; nbusy += busy != 0
    chn = rnd.choice((0, 1, 2, rnd.getrandbits(8)))
    st = bytearray(rnd.getrandbits(8) for _ in range(0x800))
    for g in range(2):
        for i in range(8):
            o = 0x268 * g + 0x10 * i
            addr = rnd.choice((rnd.getrandbits(20) & ~7, rnd.getrandbits(20), rnd.getrandbits(32) & ~7, rnd.getrandbits(32), 0))
            struct.pack_into("<I", st, o + 0x1ec, addr)
            st[o + 0x1f2] = rnd.choice((0, 1, 1, rnd.getrandbits(8)))
    out = []
    for e, sta in (V, O):
        e.heap_reset(); CUR["busy"] = busy
        p = e.alloc(0x800, bytes(st)); CUR["st"] = p; LOG.clear()
        r = e.call("Tzn_Msca_Shd_osd", chn, p)
        out.append((r.stop, list(LOG), r.v0 if r.stop is None else None))
    exp = out[0]
    if busy:   # #1782: ours drops the lock before the busy return
        exp = (exp[0], exp[1] + [("unlock", 0x740, 0x1234abcd)], exp[2])
    if exp != out[1]:
        bad += 1
        if bad <= 3:
            print("MISMATCH case %d busy %d chn %d:\n  vendor %s\n  ours   %s" % (k, busy, chn, exp[:1] + (exp[1][:12],) + exp[2:], out[1][:1] + (out[1][1][:12],) + out[1][2:]))
print("oracle_t40_shd_osd_539: %d cases (%d busy), %d mismatches" % (a.n, nbusy, bad))
print("vendor instructions executed: %d / %d" % (len(COV), FNL // 4))
bad += len(COV) != FNL // 4
print("RESULT: %s" % ("FAIL" if bad else "PASS"))
sys.exit(1 if bad else 0)
