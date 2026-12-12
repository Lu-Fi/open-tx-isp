#!/usr/bin/env python3
"""t23_awb_fpga_cases.py [N] [SEED]: deterministic states for the T23 Tiziano_awb_fpga oracle (openimp #1377, worker
Z; tools/ko_emu/oracle_t23_awb_fpga.py and tests/t23_awb_fpga_check.sh).  ret() = what both sides' trapped callees
return.  Undefined stock inputs are not generated: no zone count 0, no step count equal to the window (step divisor 0), CT
results non-zero (they divide)."""
import random, sys

def ret(tag, args):
    h = {"mul": 0x9e3779b1, "ct": 0x85ebca6b, "gain": 0xc2b2ae35}[tag]
    for x in args:
        x = x if isinstance(x, int) else sum(map(ord, x))
        h = ((h ^ (x & 0xffffffff)) * 0x01000193) & 0xffffffff
    return h

def mkcase(rnd, n):
    w = lambda: rnd.getrandbits(32)
    rows = rnd.choice([15, 15, 15, rnd.randrange(1, 16)]); cols = rnd.choice([15, 15, 15, rnd.randrange(1, 16)])
    q = rnd.choice([10, 10, 10, 8, 12])
    big = lambda: rnd.choice([rnd.randrange(0, 1 << 16), rnd.randrange(0, 1 << 20), 0])
    r = [big() for _ in range(225)]; g = [rnd.choice([0, rnd.randrange(1, 1 << 16), rnd.randrange(1, 1 << 20)]) for _ in range(225)]
    b = [big() for _ in range(225)]; p = [rnd.choice([0, rnd.randrange(0, 64), rnd.randrange(0, 1 << 16)]) for _ in range(225)]
    first = rnd.choice([0, 0, 0, 1])
    window = rnd.choice([0, 1, 2, 5, 15, 16, 20])
    eff = 1 if first else (15 if window >= 16 else (window or 1))
    hist = lambda base: [rnd.choice([base, rnd.randrange(1, 4096)]) for _ in range(15)]
    ct = [rnd.randrange(1, 4096), rnd.randrange(1, 4096)]
    kind = n % 9
    rg_h, bg_h, ct_h = hist(1024), hist(1024), hist(5000)
    gain_orig = [rnd.randrange(1, 4096), rnd.randrange(1, 4096)]
    step = rnd.choice([rnd.randrange(0, eff), eff + rnd.randrange(1, 6)])     # never == eff (the step divisor)
    mf = [rnd.choice([0, 1]), step, rnd.randrange(64, 1024), rnd.randrange(64, 1024), 0, 0]
    mf[4] = rnd.choice([mf[2], rnd.randrange(64, 1024)]); mf[5] = rnd.choice([mf[3], rnd.randrange(64, 1024)])
    if kind == 0 and not first:        # nothing changed: stock returns before the gain update
        rg_h = [ct[0]] * 15; bg_h = [ct[1]] * 15; gain_orig = [ct[0], ct[1]]; mf[4], mf[5] = mf[2], mf[3]; window = rnd.choice([1, 5, 15])
    last = [rnd.choice([0, rnd.randrange(0, 1 << 12)]) for _ in range(450)]
    point = [w(), rnd.choice([0, 4, 64, 100000])]
    if kind == 1:                      # all zones empty and unchanged: the gate compares 0 with the threshold
        g = [0] * 225; last = [0] * 450; point[1] = rnd.choice([0, 1]); first = 0
    return dict(rows=rows, cols=cols, q=q, r=r, g=g, b=b, p=p, pix_th=rnd.choice([0, 16, 100, 1000]),
                cof=[window, rnd.choice([0, 4, 32, 300])], cluster=[w() for _ in range(8)] + [rnd.choice([0, 0, 1]), rnd.choice([0, 8, 64])],
                wbs=[rnd.choice([256, rnd.randrange(1, 1024)]), rnd.choice([256, rnd.randrange(1, 1024)])],
                point=point, first=first, wb0=rnd.choice([0, 0, 0, 1]), moa=rnd.choice([0, 0, 0, 1]),
                last=last, ct=ct, ctflag=rnd.choice([0, 0, 0, 1, 2]),
                rg_h=rg_h, bg_h=bg_h, ct_h=ct_h, awb_ct=rnd.randrange(1, 9000), gain_orig=gain_orig, mf=mf,
                c=[w() for _ in range(16)], zone0=[w() for _ in range(450)], cnt0=[w() for _ in range(225)], attr0=[rnd.getrandbits(8) for _ in range(675)])

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

FLAT = ["rows", "cols", "q", "pix_th", "first", "wb0", "moa", "ctflag", "awb_ct", "cof", "cluster", "wbs", "point", "ct",
        "gain_orig", "mf", "rg_h", "bg_h", "ct_h", "c", "r", "g", "b", "p", "last", "zone0", "cnt0", "attr0"]

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 2000; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):     # one case per line, the fields of FLAT in order (lists flattened)
        out = []
        for k in FLAT:
            out.extend(c[k] if isinstance(c[k], list) else [c[k]])
        print(" ".join(str(x & 0xffffffff) for x in out))
