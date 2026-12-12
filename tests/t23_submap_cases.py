#!/usr/bin/env python3
"""t23_submap_cases.py [N] [SEED]: deterministic states for the T23 subsection_map oracle (openimp #539, worker Z5;
tools/ko_emu/oracle_t23_submap.py and tests/t23_submap_check.sh).  int16 knots strictly increasing (sometimes with
the scaled index above the last knot: stock then takes knot_y[128]); index below knot_x[0] is generated (stock then
reads halfword -1: a guard halfword in front of each table, never equal to knot_x[0]); mode 1 / 0 / other.  One case
per line: value base gain scale out_q q mode guard_x guard_y knot_x[129] knot_y[129] bins[512]."""
import random, sys

def mkcase(rnd, n):
    ch = rnd.choice; r = rnd.randrange
    q = ch([10, 10, 12, 16, r(0, 17)]); out_q = ch([10, 10, 8, r(0, 17)])
    scale = ch([1, 2, 4, 8, r(1, 9)])
    step = ch([8, 16, 32, r(1, 64)])
    x0 = ch([0, 0, 1, 5, r(0, 100), -r(1, 300)])
    kx = [x0]
    for _ in range(128): kx.append(kx[-1] + r(1, 2 * step))
    if n % 3: kx[128] = max(kx[128], 512 * scale + 10)
    kx = [min(x, 32767) for x in kx]
    for i in range(128, 0, -1):         # keep strictly increasing after the clamp
        if kx[i - 1] >= kx[i]: kx[i - 1] = kx[i] - 1
    ky = [ch([r(0, 4096), r(-2000, 2000), r(-32768, 32768)]) for _ in range(129)]
    if n % 2: ky.sort()
    value = ch([r(0, 4096), r(-5000, 5000)])
    bins = [ch([r(0, 4096), value + r(-20, 21)]) for _ in range(512)]
    if n % 7 == 0: bins = [value] * 512
    if n % 11 == 0:     # every bin >= 10000 away: the stock start value of the minimum search decides
        bins = [value + ch([10000, 10000, 10001, 20000] if n % 22 else [9999, 10000]) for _ in range(512)]
    if n % 13 == 0: bins[0] = value        # only bin 0 at the minimum: index sum 0 -> 1
    gx = r(-32768, 32768)
    while gx == kx[0]: gx = r(-32768, 32768)
    return dict(value=value, base=ch([r(0, 4096), r(-4096, 8192)]), gain=ch([0, 50, 100, r(0, 200)]), scale=scale,
                out_q=out_q, q=q, mode=ch([1, 1, 0, 0, 2, r(0, 1 << 32)]), gx=gx, gy=r(-32768, 32768), kx=kx, ky=ky,
                bins=bins)

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n): yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 2000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        v = [c[k] for k in ("value", "base", "gain", "scale", "out_q", "q", "mode", "gx", "gy")] + c["kx"] + c["ky"] + c["bins"]
        print(" ".join(str(x & 0xffffffff) for x in v))
