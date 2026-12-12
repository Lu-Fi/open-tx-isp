#!/usr/bin/env python3
"""t21_ae_proc_cases.py [N] [SEED]: deterministic states for the T21 tisp_ae_process_impl oracle (openimp #539,
worker Z2; tools/ko_emu/oracle_t21_ae_proc.py and tests/t21_ae_proc_check.sh).  One case per line, see FIELDS.
Effect delay d = _exp_parameter[10] in 0..8 (the stock caches are in bounds only there).  The trapped helpers use
the models below on both sides and in the host guard (mult2 is the exact vendor fix_point_mult2_32)."""
import random, sys

FIELDS = [("q", 1), ("d", 1), ("first", 1), ("ctrl0", 1), ("reg", 4), ("ev", 10), ("ad", 10), ("ag", 9), ("dg", 9),
          ("tgo", 1), ("ago", 1), ("tgn", 1), ("agn", 1), ("cnt0", 1), ("res0", 4), ("ctrls", 12)]
M = 0xffffffff

def mult2(q, x, y):
    sh = q & 31; mask = M >> (-q & 31); xi, yi, xf, yf = x >> sh, y >> sh, x & mask, y & mask
    lo = (((yi * xi) & M) << sh) + yf * xi + xf * yi
    return (lo + (((yf * xf) & M) >> sh)) & M

def mult3(q, a, b, c): return (a * 31 + b * 7 + c * 3 + q) & M
def log2(x, a, b): return ((x * 2654435761) >> 7 ^ a ^ b << 3) & 0xfffff
def dg2reg(q, dg, u0, u1): return ((dg * 5 + q) & M, (dg ^ u0 ^ u1 << 1) & M)

def mkcase(rnd, k):
    w = lambda: (lambda x: x ^ 0x30000000 if x >> 28 == 1 else x)(rnd.getrandbits(32))
    q = rnd.choice([10, 10, 10, 8, 12, 0, 31])
    d = rnd.choice([0, 1, 1, 2, 2, 3, 8, rnd.randrange(0, 9)])
    reg = [w(), rnd.randrange(256, 1 << 16), rnd.randrange(1, 4000), rnd.randrange(1024, 1 << 18)]
    c = dict(q=q, d=d, first=rnd.choice([0, 0, 0, 1]), ctrl0=rnd.choice([0, 0, 1]), reg=reg,
             ev=[w() for _ in range(10)], ad=[rnd.randrange(0, 1 << 24) for _ in range(10)],
             ag=[rnd.randrange(0, 1 << 24) for _ in range(9)], dg=[w() for _ in range(9)], tgo=w(), ago=w(), tgn=w(), agn=w(),
             cnt0=w(), res0=[w() for _ in range(4)], ctrls=[w() for _ in range(12)])
    if c["first"]:
        new_ad, new_ag = mult2(q, reg[3], reg[1]), reg[3]
    else:
        new_ad, new_ag = c["ad"][d], (c["ag"][d - 1] if d else reg[3])
    if rnd.random() < 0.5: c["tgo"] = (new_ad << 6) & M          # total gain unchanged
    if rnd.random() < 0.5: c["ago"] = (new_ag << 6) & M          # analog gain unchanged
    c["ctrls"][0] = c["ctrl0"]
    return c

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

def line(c):
    v = []
    for f, n in FIELDS:
        v.extend(c[f] if n > 1 else [c[f]])
    return " ".join(str(x & M) for x in v)

if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if not x.startswith("--")]
    n = int(a[0]) if a else 2000; seed = int(a[1]) if len(a) > 1 else 539
    for c in cases(n, seed):
        print(line(c))
