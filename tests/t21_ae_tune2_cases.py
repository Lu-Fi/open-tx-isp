#!/usr/bin/env python3
"""t21_ae_tune2_cases.py [N] [SEED]: deterministic states for the T21 ae_tune2 oracle (openimp #539, worker Z3;
tools/ko_emu/oracle_t21_ae_tune2.py and tests/t21_ae_tune2_check.sh).  One case per line, see FIELDS.
The trapped helpers use the models below on both sides and in the host guard (mult2 is the exact vendor
fix_point_mult2_32; the others are plain fixed-point models).  q = _AePointPos 0..31, _nodes_num 1..20
(lut has 32 words), effect values in the ranges of the stock bins plus edge cases."""
import random, sys

M = 0xffffffff
M64 = (1 << 64) - 1
FIELDS = [("q", 1), ("exp", 11), ("evl", 10), ("atl", 10), ("res", 4), ("stat", 5), ("wmq", 15), ("lut", 32),
          ("dfk", 3), ("step", 5), ("th", 4), ("tol", 4), ("hist", 256), ("nodes", 1), ("comp", 1), ("wmean", 1),
          ("rblk", 4), ("tail_hi", 1), ("p2", 1), ("tail_lo", 1), ("p4", 1), ("roi1", 1), ("roi0", 1),
          ("min_it", 1), ("min_ag", 1), ("flk5", 1), ("night", 1), ("ftune", 1), ("ftw", 1), ("init_en", 1),
          ("init_strict", 1), ("trig_cal", 1), ("force_trig", 1), ("trig_deflick", 1), ("ctrls", 16), ("gib3", 1),
          ("ap", 20), ("ae_ev", 1), ("min_dg", 1), ("tgv", 1)]

def mult2(q, x, y):
    sh = q & 31; mask = M >> (-q & 31); xi, yi, xf, yf = x >> sh, y >> sh, x & mask, y & mask
    lo = (((yi * xi) & M) << sh) + yf * xi + xf * yi
    return (lo + (((yf * xf) & M) >> sh)) & M

def mult3(q, a, b, c): return mult2(q, mult2(q, a, b), c)
def div(q, a, b): return ((a << (q & 31)) // b) & M if b else 0
def mult2_64(q, x, y): return ((x * y) >> (q & 63)) & M64
def mult3_64(q, x, y, z): return mult2_64(q, mult2_64(q, x, y), z)
def div_64(q, x, y): return ((x << (q & 63)) // y) & M64 if y else 0
def target(ev, evl, atl, q, tgv): return tgv if tgv else (atl[(ev >> 3) % 10] * 3 + evl[ev % 10] + (ev >> 12) + q) & M
def tune(fall, rise, boost): return (fall * 3 + boost) & 0xffff, (rise + boost * 5) & 0xffff

def mkcase(rnd, k):
    ch = rnd.choice; r = rnd.randrange
    q = ch([10] * 8 + [8, 12, 0, 16, 31])
    one = 1 << q
    fq = lambda lo, hi: max(0, int(one * rnd.uniform(lo, hi))) & M   # fixed-point value in q
    c = dict(q=q)
    c["exp"] = [r(1, 50), ch([0, 1, 3, 5, 10, 255, 256]), r(100, 3000), fq(1, 64), fq(1, 16), r(0, 9), r(0, 9),
                ch([0, 1, 1, 1]), ch([0, 1, 2, 3, 4, M]), r(0, 9), r(0, 9)]
    c["evl"] = [ch([0, r(1, 1 << 16), r(1, 1 << 24)]) for _ in range(10)]
    c["atl"] = [ch([0, r(10, 250), r(1, 1 << 16)]) for _ in range(10)]
    c["res"] = [r(0, 99), fq(1, 4), r(1, 3000), fq(1, 32)]
    c["stat"] = [r(0, 256), ch([0, 0, 0, 1, 1, 1, 2, M]), r(0, 99), r(0, 4), ch([0, 0, 1, 100, 254, 255, r(0, 256)])]
    c["wmq"] = [ch([0, r(0, 256), r(0, 256), r(0, 256)]) for _ in range(15)]
    per = r(20, 400)
    c["lut"] = [per * (i + 1) for i in range(32)]
    c["dfk"] = [ch([0, 0, 1, 1, 1, 2, 3]), ch([0, 1, 2, 5]), fq(0, 4)]
    c["step"] = [fq(0, 1), fq(0, 1), ch([0, r(0, 100), fq(0, 0.2)]), fq(0, 2), ch([0, fq(0, 2), fq(0, 2)])]
    c["th"] = [fq(0, 4) for _ in range(4)]
    c["tol"] = [one + r(0, 300), max(0, one - r(0, 300)), r(0, 30), r(0, 30)]
    c["hist"] = [ch([0, r(0, 1000)]) for _ in range(256)]
    c["nodes"] = r(1, 21)
    c["comp"] = ch([128, 128, 128, 0, 64, 200, 255, r(0, 1024)])
    c["wmean"] = ch([0, r(0, 256), r(0, 256)])
    c["rblk"] = [r(0, 1 << 16) for _ in range(4)]
    for f in ("tail_hi", "p2", "tail_lo", "p4"):
        c[f] = r(0, 5000)
    c["roi1"] = ch([40, 41, r(0, 256)]); c["roi0"] = ch([40, 41, r(0, 256)])
    c["min_it"] = r(1, 5); c["min_ag"] = fq(0.5, 2) or 1; c["flk5"] = ch([0, 1023, 1024, 2048, fq(0.5, 3)])
    c["night"] = ch([0, 1, 5, 15, 16, 200, r(0, 16)])
    c["ftune"] = ch([0, 1, 1]); c["ftw"] = ch([0, 1]); c["init_en"] = ch([0, 1]); c["init_strict"] = r(100, 1000)
    c["trig_cal"] = ch([0, 1, 1]); c["force_trig"] = ch([0, 1]); c["trig_deflick"] = ch([0, 0, 1])
    c["ctrls"] = [r(0, 1 << 16) for _ in range(16)]
    c["ctrls"][13] = ch([0, 0, 0, 0, 1, 1, 2]); c["ctrls"][3] = ch([0, r(1, 4000)])
    c["gib3"] = ch([0, 1, 1, 2])
    c["ap"] = [r(1, 33) for _ in range(20)]
    c["ae_ev"] = r(0, 1 << 20); c["min_dg"] = r(0, 4096); c["tgv"] = 0
    if rnd.random() < 0.15: c["p2"] = c["tail_hi"]
    if rnd.random() < 0.15: c["p4"] = c["tail_lo"]
    if rnd.random() < 0.15:     # node step exactly at it_max + 20 lines (min_it 1)
        c["min_it"] = 1; c["lut"][c["nodes"]] = c["exp"][2] + ch([20, 21, 22])
    if rnd.random() < 0.3: edge(rnd, c)
    if rnd.random() < 0.2:      # unchanged EV: stable state inside the tolerance band
        c["stat"][1] = 1; c["ftw"] = 1; c["wmean"] = r(20, 200)
    return c

def wmean_of(c):          # weighted luma mean the function uses (ftune_wmeans clear)
    wq = c["wmq"][1:] + [c["wmean"]]; n = c["night"]; n = 15 if n > 15 else (n or 1)
    num = sum((k + 1) * wq[k] for k in range(15 - n, 15)) & M; den = sum(k + 1 for k in range(15 - n, 15))
    return (num // den) or 1

def edge(rnd, c):           # boundary states: ratio at a tolerance, error 0, factor at the minimum step
    ch = rnd.choice; r = rnd.randrange; q = c["q"] = 10; one = 1 << q
    c["ftune"] = 0; c["exp"][7] = 0
    if rnd.random() < 0.4:  # stable state, ratio exactly at tol[0] / tol[1]
        c["stat"][1] = 1; m = wmean_of(c)
        ratio = div(q, (c["stat"][0] << q) & M, (m << q) & M)
        c["tol"][ch([0, 1])] = ratio
        return
    c["stat"][1] = 0; c["ftw"] = 1; c["force_trig"] = 1; m = c["wmean"] = r(20, 200)
    t = ch([m, m + r(1, 50), max(1, m - r(1, 19))]); c["stat"][0] = t; c["tgv"] = t; c["tol"][2] = c["tol"][3] = 0
    err = div(q, (abs(t - m) << q) & M, (m << q) & M); j = r(1, 4)
    if t > m:               # rise, mult2 path: factor - 1.0 = rise * err
        c["step"][3] = 0; c["step"][1] = j * one; c["step"][2] = j * err + ch([0, 0, 1, M])
    else:                   # fall: err == step[4] takes the mult2 path
        c["step"][4] = ch([err, 0]); c["step"][0] = j * one; c["step"][2] = j * err + ch([0, 0, 1])
    c["step"][2] &= M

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
