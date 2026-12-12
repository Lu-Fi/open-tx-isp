#!/usr/bin/env python3
"""t21_lsc_ct_cases.py [N] [SEED]: deterministic states for the T21 jz_isp_lsc_ct oracle (openimp #539, worker Z;
tools/ko_emu/oracle_t21_lsc_ct.py and tests/t21_lsc_ct_check.sh).  callee_ret() is the value both sides' trapped
callees return.  Printed format, one case per line:
lut pts[4] gain_old ct ct_last flag0 flag_last no_change mesh_scale d[33] t[33] a[33]."""
import random, sys

def callee_ret(tag, args):
    h = {"li": 0x9e3779b1, "ls": 0x85ebca6b, "intp": 0xc2b2ae35}[tag]
    for x in args:
        x = x if isinstance(x, int) else sum(map(ord, x))
        h = ((h ^ (x & 0xffffffff)) * 0x01000193) & 0xffffffff
    return h if tag != "intp" else h & 0x1fff

def mkcase(rnd, n):
    w = lambda: rnd.getrandbits(32)
    if n % 3:
        pts = [2900, 3500, 4700, 5500]
    else:
        pts = sorted(rnd.randrange(0, 9000) for _ in range(4))
    ct = rnd.choice([rnd.randrange(0, 9000), rnd.choice(pts), rnd.choice(pts) + 1, rnd.choice(pts) - 1, w()]) & 0xffffffff
    ct_last = rnd.choice([rnd.randrange(0, 9000), ct + 300, ct - 300, ct + 299, ct - 299, ct, w()]) & 0xffffffff
    return dict(lut=rnd.choice([0, 1, 2, 3, 6, 9, 13, 30, 31, rnd.randrange(0, 32)]), pts=pts,
                gain_old=rnd.choice([0xffffffff, 0xffffffff, w(), 0]), ct=ct, ct_last=ct_last,
                flag0=rnd.choice([0, 1, 2, 3, 4, w()]), flag_last=rnd.choice([0, 1, 2, 3, 4, 4, 2, 0, 9]),
                no_change=rnd.choice([0, 1, 1, 7]), mesh_scale=rnd.choice([0, 1, 2, 3, 0, 1, 2, 3, 4, w()]),
                d=[w() for _ in range(33)], t=[w() for _ in range(33)], a=[w() for _ in range(33)])

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 3000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        v = [c["lut"]] + c["pts"] + [c[k] for k in ("gain_old", "ct", "ct_last", "flag0", "flag_last", "no_change", "mesh_scale")] + c["d"] + c["t"] + c["a"]
        print(" ".join(str(x & 0xffffffff) for x in v))
