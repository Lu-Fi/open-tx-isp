#!/usr/bin/env python3
"""oracle_t40_csc_set_1656.py VENDOR_T40_KO OUR_T40_O [--n 2000] [--seed 1656]

openimp #1656: vendor tisp_csc_set_attr vs ours in Unicorn.  system_reg_write and tisp_set_csc_version are patched to
'jr ra; li v0,K' and recorded by a code hook (arguments in order); memcpy is the ko_emu HLE.  Compared per case: the
register writes, the tail call (vinum, gamut) and its result, the return value, the copied 92 bytes and the slot of the
copy (destination minus the vinum-0 destination, vendor csc_attr in .bss, ours t40_csc_state).
OUR_T40_O = tx_isp_t40_recovered.o of the tree (Kbuild flags).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1656)
a = ap.parse_args()
LOG = []

def memcpy_rec(e):
    d, s, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
    LOG.append(("memcpy", d, e.read(s, n)))
    e.write(d, e.read(s, n))
    return d

def setup(path):
    e = KoEmu(path, hle={"memcpy": memcpy_rec})
    for name, k in (("system_reg_write", 0x5a), ("tisp_set_csc_version", 0x77)):
        ad = e.addr(name)
        e.write(ad, struct.pack("<II", 0x03e00008, 0x24020000 | k))        # jr ra; li v0,k
        e.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud, n=name, em=e:
                      LOG.append((n, em.get_reg(UC_MIPS_REG_A0), em.get_reg(UC_MIPS_REG_A1))), begin=ad, end=ad)
    return e

V, O = setup(a.vendor), setup(a.ours)
rnd = random.Random(a.seed)
EDGE = [0, 1, -1, 0x7ff, -0x7ff, 0x800, -0x800, 0x3ff, 0x400, 0xfff, 0x1000, 0x7fffffff, -0x80000000, 0x12345678]

def run(e, vinum, blk):
    e.heap_reset(); p = e.alloc(96, blk); LOG.clear()
    r = e.call("tisp_csc_set_attr", vinum, p)
    log = [(x[0], x[1] - p if x[0] == "memcpy" else x[1], x[2]) for x in LOG]
    return r.stop, r.v0, log

base = {}
for e in (V, O):     # slot of vinum 0 (gamut 4)
    blk = struct.pack("<I", 4) + bytes(92)
    e.heap_reset(); p = e.alloc(96, blk); LOG.clear(); e.call("tisp_csc_set_attr", 0, p)
    base[id(e)] = [x[1] for x in LOG if x[0] == "memcpy"][0]
bad = 0
for k in range(a.n):
    gamut = 4 if k % 4 else rnd.choice((0, 1, 2, 3, 5, 0xffffffff, rnd.getrandbits(32)))
    vinum = k & 1
    words = [rnd.choice(EDGE) if k % 3 == 0 else rnd.randrange(-0x2000, 0x2000) for _ in range(9)]
    blk = struct.pack("<I9i", gamut, *words) + bytes(rnd.getrandbits(8) for _ in range(56)) + bytes(4)
    out = []
    for e in (V, O):
        stop, v0, log = run(e, vinum, blk)
        log = [(n, (x - base[id(e)]) if n == "memcpy" else x, y) for n, x, y in log]
        out.append((stop, v0, log))
    if out[0] != out[1] or out[0][0] is not None:
        bad += 1
        if bad <= 6:
            print("case %d gamut %#x vinum %d:\n  vendor %s\n  ours   %s" % (k, gamut, vinum, out[0], out[1]))
print("oracle_t40_csc_set_1656: %d cases, %d mismatches" % (a.n, bad))
sys.exit(1 if bad else 0)
