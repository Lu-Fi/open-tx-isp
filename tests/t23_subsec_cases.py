#!/usr/bin/env python3
"""t23_subsec_cases.py [N] [SEED]: deterministic states for the T23 subsection oracle (openimp #539, worker Z5;
tools/ko_emu/oracle_t23_subsec.py and tests/t23_subsec_check.sh).  Tables and bins as t23_submap_cases.py (int16
curve with guard halfwords, 512 bins), gain, scale (mostly 8 = 4096 / 512), the section q (mostly 10: the stock rounds
with a fixed +512), the map q and mode.  The stock does not range-check its bin indices: words outside the 512 bins
come from ext(k) (the same formula in the host harness).  Curves monotone like the tuning (see cases()).  One case per line (argv[3] = skip file):
gain scale qs q mode guard_x guard_y knot_x[129] knot_y[129] bins[512]."""
import random, sys
import t23_submap_cases as SM
EXT = 32768     # words on each side of the bins

def ext(k): return ((k * 2654435761) >> 7) & 0xfff

def cases(n, seed, skip=()):
    """yields (index, case); indices in skip (states where the stock's unchecked bin index leaves memory, frozen in
    t23_subsec_skip.txt by the oracle) are generated but not yielded"""
    rnd = random.Random(seed)
    for k in range(n):
        c = SM.mkcase(rnd, k)
        # monotone curves from 0 like the tuning and a gain blend inside 0..100 %: every map result and its inverse
        # stay near 0..4095, so the stock bin indices stay inside the ext() window
        r = rnd.randrange
        for t, top in (("kx", rnd.choice([4095, 4095, 2000, 8000])), ("ky", rnd.choice([4095, 4095, 3000, 6000]))):
            v = [0] + sorted(rnd.sample(range(1, top), 127)); v.append(top + r(1, 200)); c[t] = v
        c["gx"] = c["kx"][0] - r(1, 60); c["gy"] = c["ky"][0] - r(1, 60)
        c["bins"] = [abs(x) % 4096 for x in c["bins"]]     # bin values are luma levels 0..4095
        c["gain"] = rnd.choice([0, 50, 100, r(0, 101)])
        c["scale"] = rnd.choice([8, 8, 8, 4, 16, rnd.randrange(1, 17)])
        c["qs"] = rnd.choice([10, 10, 10, 10, 8, 12, rnd.randrange(0, 17)])
        if k not in skip: yield k, c

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 2000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    skip = set(int(x) for x in open(sys.argv[3]).read().split()) if len(sys.argv) > 3 else set()
    for _, c in cases(n, seed, skip):
        v = [c[k] for k in ("gain", "scale", "qs", "q", "mode", "gx", "gy")] + c["kx"] + c["ky"] + c["bins"]
        print(" ".join(str(x & 0xffffffff) for x in v))
