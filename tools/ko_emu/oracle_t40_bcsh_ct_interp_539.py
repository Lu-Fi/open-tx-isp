#!/usr/bin/env python3
"""oracle_t40_bcsh_ct_interp_539.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 1000] [--seed 539]

openimp #539 / #1780: vendor tisp_bcsh_ct_interpolation vs ours (readable rewrite) in Unicorn.  The BCSH context
is a pointer array: [6] force byte, [7] / [8] / [9] the three 9-word CT CCMs, [22] the 9-word output, [24] the
four CT points, [41] the u16 colour temperature, [44] level, [45] last level.  Inputs: CT points from small sets
(equal neighbours, ref on a point) and full 32-bit values (unsigned compares / products), CCM words small and
full range.  Compared: output words, level, last level, the return value relative to the output and whether
the run stopped.  OUR_T40_NOINL_O = tests/t40_recovered_o.sh --noinline.  Nothing of the vendor module is stored.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=20000); O = KoEmu(a.ours, max_insns=20000)
F = V.addr("tisp_bcsh_ct_interpolation"); FNL = 0x69e74 - 0x69b94; COV = set()   # stock 0x69b94..0x69e70
V.uc.hook_add(UC_HOOK_CODE, lambda uc, addr, size, ud: COV.add(addr), begin=F, end=F + FNL - 1)
rnd = random.Random(a.seed); bad = 0; levels = {}
for k in range(a.n):
    ref = rnd.choice((rnd.getrandbits(16), rnd.randrange(2000, 9000)))
    if k % 3 == 0:
        pt = sorted((rnd.choice((ref, ref + 1, ref - 1, rnd.randrange(1500, 9500))) & 0xffff for _ in range(4)))
    elif k % 3 == 1:
        pt = sorted(rnd.randrange(1500, 9500) for _ in range(4))
    else:
        pt = [rnd.getrandbits(32) for _ in range(4)]
    if rnd.random() < 0.1: pt[rnd.randrange(3)] = pt[rnd.randrange(4)]
    big = k % 4 == 3
    ccm = [[rnd.getrandbits(32) if big else rnd.randrange(-4096, 4096) & 0xffffffff for _ in range(9)] for _ in range(3)]
    force = rnd.choice((0, 0, 1, 0x80, rnd.getrandbits(8)))
    force_hi = rnd.getrandbits(24) << 8                     # bytes after the force byte
    last = rnd.choice((0, 1, 2, 3, 4, 5, rnd.getrandbits(16)))
    out = []
    for e in (V, O):
        e.heap_reset()
        p_force = e.alloc(4, struct.pack("<I", force | force_hi))
        p_ccm = [e.alloc(36, struct.pack("<9I", *c)) for c in ccm]
        p_out = e.alloc(48, bytes(rnd.getrandbits(8) for _ in range(0)) + bytes(48))
        p_pt = e.alloc(16, struct.pack("<4I", *(x & 0xffffffff for x in pt)))
        p_ref = e.alloc(4, struct.pack("<I", ref | 0xabcd0000))
        p_lvl = e.alloc(4, struct.pack("<I", 0x5a5a0007)); p_last = e.alloc(4, struct.pack("<I", 0x5a5a0000 | last))
        words = [0] * 48
        words[6] = p_force; words[7:10] = p_ccm; words[22] = p_out; words[24] = p_pt
        words[41] = p_ref; words[44] = p_lvl; words[45] = p_last
        ctx = e.alloc(48 * 4, struct.pack("<48I", *words))
        r = e.call("tisp_bcsh_ct_interpolation", ctx)
        ok = r.stop is None
        out.append((ok, e.read(p_out, 48), e.read(p_lvl, 4), e.read(p_last, 4), (r.v0 - p_out) if ok else None))
    lv = out[0][2][0]; levels[lv] = levels.get(lv, 0) + 1
    if out[0] != out[1]:
        bad += 1
        if bad <= 4:
            print("MISMATCH case %d ref %d pt %s force %#x last %d:\n  vendor %s\n  ours   %s" % (
                k, ref, pt, force, last, out[0][:1] + (struct.unpack("<12i", out[0][1]),) + out[0][2:],
                out[1][:1] + (struct.unpack("<12i", out[1][1]),) + out[1][2:]))
print("oracle_t40_bcsh_ct_interp_539: %d cases, %d mismatches, levels %s" % (a.n, bad, sorted(levels.items())))
print("vendor instructions executed: %d / %d (%d unreachable)" % (len(COV), FNL // 4, 11))
# never reached by any input: hi < lo spans (0x69d0c, 0x69d50, 0x69dd4, 0x69e18; the level choice gives
# lo < ref <= hi) and the level >= 5 copy (0x69e50..0x69e68; the level is 0..4)
DEAD = {0x69d0c, 0x69d50, 0x69dd4, 0x69e18} | set(range(0x69e50, 0x69e6c, 4))
miss = set(x - F + 0x69b94 for x in set(range(F, F + FNL, 4)) - COV)
if miss != DEAD: print("coverage differs from the expected dead set:", sorted(hex(x) for x in miss ^ DEAD)); bad += 1
print("RESULT: %s" % ("FAIL" if bad else "PASS"))
sys.exit(1 if bad else 0)
