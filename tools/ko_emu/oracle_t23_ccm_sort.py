#!/usr/bin/env python3
"""oracle_t23_ccm_sort.py VENDOR_T23_KO OUR_T23_O [--n 2000] [--seed 1531] [--freeze DIR]

openimp #1531: the vendor tisp_ccm_sort_ct_list (tx-isp-t23.ko, 220 bytes) against ours (OUR_T23_O =
tx_isp_t23_core.o built by check-soc.sh) in Unicorn on the states of tests/t23_ccm_sort_cases.py.  The four CT words
sit between guard words: compared are v0, the four words and both guards (the old lift wrote ct_list[4 * j] and ran
its floor loop up to an address).  Coverage: share of the vendor instructions executed.  --freeze DIR writes
DIR/t23_ccm_sort_vendor.crc.  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
import t23_ccm_sort_cases as C

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1531)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
FN = "tisp_ccm_sort_ct_list"; SIZE = 220; GUARD = 64       # guard words on each side
V = KoEmu(a.vendor, max_insns=200_000); O = KoEmu(a.ours, max_insns=200_000)
for e in (V, O):
    if FN not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, FN))
VA = V.symaddr[FN]; SEEN = set()
def cv_(uc, addr, size, ud): SEEN.add(addr)
V.uc.hook_add(UC_HOOK_CODE, cv_, None, VA, VA + SIZE - 1)
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
G = [0xa5000000 + k for k in range(GUARD)]
buf = {id(e): e.alloc(4 * (2 * GUARD + 4)) for e in (V, O)}
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t23_ccm_sort_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(C.cases(a.n, a.seed)):
    res = []
    for e in (V, O):
        b = buf[id(e)]; e.write(b, P(G + c + G))
        r = e.call(FN, b + 4 * GUARD)
        w = struct.unpack("<%dI" % (2 * GUARD + 4), e.read(b, 4 * (2 * GUARD + 4)))
        res.append((r.stop, r.v0, w[GUARD:GUARD + 4], w[:GUARD] == tuple(G) and w[GUARD + 4:] == tuple(G)))
    v = res[0]
    if v[0] is not None or not v[3]: sys.exit("oracle: the vendor function stopped or wrote a guard word in case %d: %s" % (n, v[:2]))
    for k in ("sorted" if list(c) == sorted(c) else "unsorted", "floor" if any(v[2][i] == 1024 * (i + 1) for i in range(4)) else "nofloor",
              "moved" if sorted(x & 0xffff for x in c) != sorted(v[2]) else "kept"): cov[k] = cov.get(k, 0) + 1
    if res[0] != res[1]:
        bad += 1
        if bad <= 5: print("case %d in %s: vendor %s ours %s" % (n, " ".join("%x" % x for x in c), res[0], res[1]))
    if fv: fv.write("%08x\n" % zlib.crc32(("%x|" % v[1] + ",".join("%x" % x for x in v[2])).encode()))
miss = sorted(set(range(VA, VA + SIZE, 4)) - SEEN)
print("oracle_t23_ccm_sort: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (a.n, bad,
      len(SEEN), SIZE // 4, " ".join("+%x" % (x - VA) for x in miss[:10]) or "-", " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
