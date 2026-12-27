#!/usr/bin/env python3
"""oracle_t23_ccm_interp.py VENDOR_T23_KO [--n 300] [--freeze FILE]

openimp #2109 (B2-03): results of the vendor tiziano_ct_ccm_interpolation (tx-isp-t23.ko 0x22cf4) in Unicorn, for the
host test tests/check_t23_ccm_2109.sh.  One line per case: ct, 4 CT points, 36 matrix words (a t d d2, signed), then
the 9 result words.  Inputs are made up here; nothing of the vendor module is stored.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("--n", type=int, default=300)
ap.add_argument("--freeze"); a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=200_000); S = V.symaddr
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
rnd = random.Random(2109); out = []; regions = {}
for n in range(a.n):
    pt = [2000 + rnd.randrange(900), 3400 + rnd.randrange(900), 4900 + rnd.randrange(900), 6400 + rnd.randrange(900)]
    edge = [p + d for p in pt for d in (-201, -200, -199, 199, 200, 201)] + [0, 1000, 1499, 10001, 15000]
    ct = rnd.choice(edge) if n % 3 == 0 else rnd.randrange(1000, 11000)
    m = [rnd.randrange(-2048, 4096) for _ in range(36)]
    V.write(S["ccm_ct_list"], P(pt))
    for k, s in enumerate(("_ccm_a_parameter", "_ccm_t_parameter", "_ccm_d_parameter", "_ccm_d2_parameter")):
        V.write(S[s], P(m[9 * k:9 * k + 9]))
    V.write(S["ccm_ct_part_old"], P([9]))       # a region change: the constant regions are copied too
    r = V.call("tiziano_ct_ccm_interpolation", ct)
    if r.stop is not None: sys.exit("vendor stopped in case %d: %s" % (n, r.stop))
    reg = struct.unpack("<I", V.read(S["ccm_ct_part_now"], 4))[0]; regions[reg] = regions.get(reg, 0) + 1
    out.append(" ".join(map(str, [ct] + pt + m + list(struct.unpack("<9i", V.read(S["ccm_parameter_itp"], 36))))))
if a.freeze: open(a.freeze, "w").write("\n".join(out) + "\n")
print("%d cases, regions %s" % (len(out), sorted(regions.items())))
