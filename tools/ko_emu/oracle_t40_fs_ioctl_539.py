#!/usr/bin/env python3
"""oracle_t40_fs_ioctl_539.py VENDOR_T40_KO OUR_T40_O [--n 1500] [--seed 539]

openimp #539: vendor fs_core_ops_ioctl vs ours (readable rewrite) in Unicorn.  tx_isp_frame_chan_misc_register and
private_misc_deregister (ours: misc_deregister) are patched to 'jr ra; nop' (undefined ones are HLE stubs) and recorded by a code hook; the
register stub returns a scripted result per call (0 or an error).  Compared: return value, the call sequence (channel
index relative to the array at sd+276), the 7 x 900-byte channel array, and whether the run stopped (the vendor
mode-3 failure walk below the array runs into unmapped memory on both sides).
openimp #1666 (beyond vendor, user OK 2026-12-22): on a register failure ours is compared with a model instead of
the vendor: only the channels this call registered are deregistered (descending) and their +40 word cleared.
OUR_T40_O = tx_isp_t40_recovered.o of the tree (Kbuild flags).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_V0, UC_MIPS_REG_RA, UC_MIPS_REG_PC

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1500); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
LOG, SCRIPT = [], []

def rec(name, em):
    def f(*_):
        a0 = em.get_reg(UC_MIPS_REG_A0); LOG.append((name, a0))
        v = (SCRIPT.pop(0) if SCRIPT else 0) if name == "reg" else 0
        em.set_reg(UC_MIPS_REG_V0, v & 0xffffffff); return v
    return f

def setup(path):
    e = KoEmu(path, max_insns=200000)
    for sym, n in (("tx_isp_frame_chan_misc_register", "reg"), ("private_misc_deregister", "dereg"), ("misc_deregister", "dereg")):
        if sym in e.symaddr:
            ad = e.addr(sym)
            e.write(ad, struct.pack("<II", 0x03e00008, 0))            # jr ra; nop (v0 set by the hook)
            e.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud, f=rec(n, e): f(), begin=ad, end=ad)
        else:
            e.hle[sym] = rec(n, e)
    return e

V, O = setup(a.vendor), setup(a.ours)
rnd = random.Random(a.seed); bad = 0; CH = 7 * 900
for k in range(a.n):
    cmd = 0x1000002 if k % 8 else rnd.choice((0, 0x1000001, 0x1000003, rnd.getrandbits(32)))
    mode = rnd.choice((1, 2, 3, 1, 2, 3, 0, 4, 0xffffffff))
    script = [rnd.choice((0, 0, 0, -12, -16, 1)) for _ in range(8)]
    chans = bytes(rnd.getrandbits(8) for _ in range(CH))
    out = []
    for e in (V, O):
        e.heap_reset()
        pad = e.alloc(0x2000)                          # room for the vendor mode-3 failure walk below the array
        pc = e.alloc(CH, chans); sd = e.alloc(512); e.write(sd + 276, struct.pack("<I", pc))
        pa = e.alloc(16, struct.pack("<I", mode))
        LOG.clear(); SCRIPT[:] = list(script)
        r = e.call("fs_core_ops_ioctl", sd, cmd, pa, 0)
        log = [(n, x - pc) for n, x in LOG]
        out.append((r.stop is None, r.v0 if r.stop is None else None, log, e.read(pc, CH)))
    want = out[0]
    rng = {1: (0, 3), 2: (3, 6), 3: (6, 7)}.get(mode) if cmd == 0x1000002 else None
    if rng:
        sc = list(script); log = []
        for i in range(*rng):
            v = sc.pop(0) if sc else 0; log.append(("reg", i * 900))
            if v:
                m = bytearray(chans)
                for j in range(i - 1, rng[0] - 1, -1):
                    log.append(("dereg", j * 900)); m[j * 900 + 40:j * 900 + 44] = bytes(4)
                want = (True, v & 0xffffffff, log, bytes(m)); break
    if want != out[1]:
        bad += 1
        if bad <= 6:
            print("case %d cmd %#x mode %#x script %s:\n  vendor %s\n  ours   %s" % (k, cmd, mode, script, want[:3], out[1][:3]))
print("oracle_t40_fs_ioctl_539: %d cases, %d mismatches" % (a.n, bad))
sys.exit(1 if bad else 0)
