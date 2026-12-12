#!/usr/bin/env python3
"""t21_ccm_leaf_cases.py [N] [SEED]: deterministic states for the T21 tiziano_ct_ccm_interpolation / cm_control
oracle (openimp #539, worker Z; tools/ko_emu/oracle_t21_ccm_leaf.py and tests/t21_ccm_leaf_check.sh).
Printed format, one case per line: 'ct' ct margin force last zone0 list0[4] d[9] t[9] a[9] par0[9]
or 'cm' sat m[9] out0[9] cm0[18] s0[18]."""
import random, sys

def mkcase(rnd, n):
    w = lambda: rnd.getrandbits(32)
    if n % 2 == 0:
        while True:
            margin = rnd.choice([100, 100, 0, 1, 99, 101, 250, 499, 501, 599, 601, 1000, 2000, rnd.randrange(0, 4000), w()])
            if (1200 - 2 * margin) & 0xffffffff and (1000 - 2 * margin) & 0xffffffff:
                break
        b = [(margin + 2800) & 0xffffffff, (3800 - margin) & 0xffffffff, (margin + 3800) & 0xffffffff, (5000 - margin) & 0xffffffff]
        ct = rnd.choice([rnd.randrange(0, 9000), rnd.choice(b), rnd.choice(b) + 1, rnd.choice(b) - 1, 0, w()]) & 0xffffffff
        val = lambda: rnd.choice([rnd.randrange(-600, 600), rnd.randrange(0, 4096), w()])
        return dict(kind="ct", ct=ct, margin=margin & 0xffffffff, force=rnd.choice([0, 0, 0, 1, 2]),
                    last=rnd.choice([0, 1, 2, 3, 4, 4, 2, 0, 7]), zone0=w(), list0=[w() for _ in range(4)],
                    d=[val() for _ in range(9)], t=[val() for _ in range(9)], a=[val() for _ in range(9)],
                    par0=[w() for _ in range(9)])
    m = [rnd.choice([rnd.randrange(-2048, 2048), rnd.randrange(-70000, 70000), 0, 1 << 31, w()]) for _ in range(9)]
    sat = rnd.choice([256, 0, 128, 512, rnd.randrange(0, 1024), w()])
    return dict(kind="cm", sat=sat & 0xffffffff, m=m, out0=[w() for _ in range(9)], cm0=[w() for _ in range(18)],
                s0=[w() for _ in range(18)])

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 3000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        if c["kind"] == "ct":
            v = [c["ct"], c["margin"], c["force"], c["last"], c["zone0"]] + c["list0"] + c["d"] + c["t"] + c["a"] + c["par0"]
        else:
            v = [c["sat"]] + c["m"] + c["out0"] + c["cm0"] + c["s0"]
        print(c["kind"], " ".join(str(x & 0xffffffff) for x in v))
