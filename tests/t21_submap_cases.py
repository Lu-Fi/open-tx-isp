#!/usr/bin/env python3
"""t21_submap_cases.py [N] [SEED]: deterministic states for the T21 subsection_map oracle (openimp #539, worker Z;
tools/ko_emu/oracle_t21_submap.py and tests/t21_submap_check.sh).  Knots strictly increasing and the last knot above
every reachable index (stock reads an uninitialised register otherwise); index below knot_x[0] is generated (stock
then reads word -1, a guard word in front of each table).  One case per line:
value base gain scale out_q q guard_x guard_y knot_x[129] knot_y[129] bins[512]."""
import random, sys

def mkcase(rnd, n):
    q = rnd.choice([10, 10, 12, 16, rnd.randrange(0, 17)]); out_q = rnd.choice([10, 10, 8, rnd.randrange(0, 17)])
    scale = rnd.choice([1, 2, 4, 8, rnd.randrange(1, 9)])
    step = rnd.choice([8, 16, 32, rnd.randrange(1, 64)])
    x0 = rnd.choice([0, 0, 1, 5, rnd.randrange(0, 100)])
    kx = [x0]
    for _ in range(128): kx.append(kx[-1] + rnd.randrange(1, 2 * step))
    kx[128] = max(kx[128], 512 * scale + 10)
    ky = [rnd.choice([rnd.randrange(0, 4096), rnd.randrange(-2000, 2000)]) for _ in range(129)]
    if n % 2: ky.sort()
    value = rnd.randrange(0, 4096)
    bins = [rnd.choice([rnd.randrange(0, 4096), value + rnd.randrange(-20, 21)]) for _ in range(512)]
    if n % 7 == 0: bins = [value] * 512
    if n % 11 == 0:     # every bin >= 10000 away: the stock start value of the minimum search decides
        bins = [value + rnd.choice([10000, 10000, 10001, 20000] if n % 22 else [9999, 10000]) for _ in range(512)]
    return dict(value=value, base=rnd.randrange(0, 4096), gain=rnd.choice([0, 50, 100, rnd.randrange(0, 200)]), scale=scale,
                out_q=out_q, q=q, gx=rnd.randrange(0, 4096), gy=rnd.randrange(0, 4096), kx=kx, ky=ky, bins=bins)

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 2000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        v = [c[k] for k in ("value", "base", "gain", "scale", "out_q", "q", "gx", "gy")] + c["kx"] + c["ky"] + c["bins"]
        print(" ".join(str(x & 0xffffffff) for x in v))
