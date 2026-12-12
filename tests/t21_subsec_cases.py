#!/usr/bin/env python3
"""t21_subsec_cases.py [N] [SEED]: deterministic states for the T21 subsection oracle (openimp #539, worker Z;
tools/ko_emu/oracle_t21_subsec.py and tests/t21_subsec_check.sh).  q = 10 mostly (the stock rounds with a fixed 512,
i.e. it is written for Q10), knot_x increasing, knot_y increasing or random (1 in 5), some bins near the probe value
5000.  Split points can leave 0..4095, the stock then reads outside the 512 bins: the oracle and the host guard lay out
their memory identically, so both read the same words.  Guard words in front of both knot tables
(stock reads index -1 below the first knot).  One case per line:
gain scale q map_q gx gy knot_x[129] knot_y[129] bins[512] out0[9]."""
import random, sys

def mkcase(rnd, n):
    q = rnd.choice([10, 10, 10, 9, 11]); map_q = rnd.choice([10, 10, 8, 12])
    scale = rnd.choice([8, 8, 16, rnd.randrange(8, 17)])
    kx = sorted(rnd.sample(range(0, 4096), 129)); kx[0] = rnd.choice([0, 0, kx[0]])
    if kx[0] == kx[1]: kx[1] += 1
    ky = sorted(rnd.sample(range(-200, 6000), 129))
    if n % 5 == 0: ky = [rnd.randrange(0, 4096) for _ in range(129)]
    bins = [rnd.randrange(0, 4096) for _ in range(512)]
    if n % 3 == 0:      # some bins around the stock probe value 5000
        for _ in range(rnd.randrange(1, 6)): bins[rnd.randrange(512)] = rnd.randrange(4990, 5011)
    return dict(gain=rnd.choice([0, 50, 100, 128, rnd.randrange(0, 200)]), scale=scale, q=q, map_q=map_q,
                gx=rnd.randrange(0, 4096), gy=rnd.randrange(0, 4096), kx=kx, ky=ky, bins=bins,
                out0=[rnd.getrandbits(32) for _ in range(9)])

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 1000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        v = [c[k] for k in ("gain", "scale", "q", "map_q", "gx", "gy")] + c["kx"] + c["ky"] + c["bins"] + c["out0"]
        print(" ".join(str(x & 0xffffffff) for x in v))
