#!/usr/bin/env python3
"""t23_ae0_tune2_cases.py [N] [SEED]: deterministic states for the T23 ae0_tune2 oracle (openimp #539, worker Z4;
tools/ko_emu/oracle_t23_ae0_tune2.py and tests/t23_ae0_tune2_check.sh).  One case per line, see FIELDS.
The trapped helpers use the models below on both sides and in the host guard (mult2 is the exact vendor
fix_point_mult2_32; the others are plain fixed-point models).  q = _AePointPos 0..31, _nodes_num 1..20
(lut has 32 words), manual / auto exposure, 64-bit EV values (a share above 2^32), edge cases."""
import random, sys

M = 0xffffffff
M64 = (1 << 64) - 1
FIELDS = [("q", 1), ("exp", 11), ("evl", 10), ("atl", 10), ("res", 3), ("stat", 5), ("wmq", 15), ("lut", 32),
          ("dfk", 3), ("step", 5), ("th", 4), ("tol", 4), ("nodes", 1), ("sc", 3), ("fac", 10), ("lim", 6),
          ("wmean", 1), ("rblk", 4), ("tail_hi", 1), ("p2", 1), ("tail_lo", 1), ("p4", 1), ("roi1", 1), ("roi0", 1),
          ("flag", 11), ("ftw", 1), ("init_en", 1), ("init_strict", 1), ("ae_ev", 2), ("ctrls", 18), ("tgv", 1)]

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
    c["exp"] = [r(1, 3000), ch([0, 1, 3, 5, 10, 255, 256]), ch([0, 1, 5, 15, 16, 200, r(0, 16)]), r(0, 9), r(0, 9),
                r(0, 9), r(0, 9), ch([0, 1, 2, 3, M]), ch([0, 1, 2, 4, M]), r(0, 9), r(0, 9)]
    c["evl"] = [ch([0, r(1, 1 << 16), r(1, 1 << 24)]) for _ in range(10)]
    c["atl"] = [ch([0, r(10, 250), r(1, 1 << 16)]) for _ in range(10)]
    big = rnd.random() < 0.15
    c["res"] = [r(1, 60000 if big else 3000), fq(1, 1000 if big else 32), fq(1, 64 if big else 8)]
    c["stat"] = [r(0, 256), ch([0, 0, 0, 1, 1, 1, 2, M]), r(0, 99), r(0, 4), ch([0, 0, 1, 100, 254, 255, r(0, 256)])]
    c["wmq"] = [ch([0, r(0, 256), r(0, 256), r(0, 256)]) for _ in range(15)]
    per = r(20, 400)
    c["lut"] = [per * (i + 1) for i in range(32)]
    c["dfk"] = [ch([0, 0, 1, 1, 1, 2, 3]), ch([0, 1, 2, 5]), fq(0, 4)]
    c["step"] = [fq(0, 1), fq(0, 1), ch([0, r(0, 100), fq(0, 0.2)]), fq(0, 2), ch([0, fq(0, 2), fq(0, 2)])]
    c["th"] = [fq(0, 4) for _ in range(4)]
    c["tol"] = [one + r(0, 300), max(0, one - r(0, 300)), r(0, 30), r(0, 30)]
    c["nodes"] = r(1, 21)
    c["sc"] = [ch([0, 1, 1, 2]), ch([128, r(0, 512)]), ch([128, r(0, 512)])]
    c["fac"] = [ch([0, 128, r(0, 1 << 14), r(0, 1 << 24)]) for _ in range(10)]
    # limits: it max / ag max / dg max / it min / ag min / dg min
    c["lim"] = [r(100, 3000), fq(1, 64), fq(1, 16), r(1, 5), fq(0.5, 2) or 1, fq(0.5, 2) or 1]
    if rnd.random() < 0.3:      # low EV: gains near the minima (time-only and gain splits)
        c["res"][1] = int(c["lim"][4] * rnd.uniform(0.8, 3)) & M; c["res"][2] = int(c["lim"][5] * rnd.uniform(0.8, 2)) & M
    if rnd.random() < 0.2:      # analog gain range below / near 1x
        c["lim"][1] = int(c["lim"][4] * rnd.uniform(0.5, 1.5)) & M
    if rnd.random() < 0.3:
        c["dfk"][2] = r(0, 300)
    c["wmean"] = ch([0, r(0, 256), r(0, 256)])
    c["rblk"] = [r(0, 1 << 16) for _ in range(4)]
    for f in ("tail_hi", "p2", "tail_lo", "p4"):
        c[f] = r(0, 5000)
    c["roi1"] = ch([40, 41, r(0, 256)]); c["roi0"] = ch([40, 41, r(0, 256)])
    c["flag"] = [ch([0, 1, 1])] + [r(0, 9) for _ in range(10)]
    c["flag"][5] = ch([0, 1]); c["flag"][6] = ch([0, 0, 1]); c["flag"][7] = ch([0, 1, 1])
    c["ftw"] = ch([0, 1]); c["init_en"] = ch([0, 1]); c["init_strict"] = r(100, 1000)
    c["ae_ev"] = [r(0, 1 << 20), r(0, 3)]
    c["ctrls"] = [r(0, 1 << 16) for _ in range(18)]
    if rnd.random() < 0.45:
        c["ctrls"][15:18] = [0, 0, 0]
    else:
        c["ctrls"][15:18] = [ch([0, 0, 0, 1, 1, 1, 2]) for _ in range(3)]
    c["ctrls"][3] = ch([0, r(1, 4000)]); c["ctrls"][1] = ch([0, fq(0.5, 80)]); c["ctrls"][4] = ch([0, fq(0.5, 20)])
    if rnd.random() < 0.08:     # auto, a few lines: fractional time -> analog / digital gain split
        lm = c["lim"]; c["res"] = [lm[3], int(lm[4] * rnd.uniform(1, 2)) & M, lm[5]]
        lm[1] = int(lm[4] * rnd.uniform(0.5, 1.5)) & M; c["exp"][0] = ch([0, 1]); c["ctrls"][15:18] = [0, 0, 0]
        c["dfk"][0] = ch([0, 1]); c["dfk"][1] = 0
    c["tgv"] = 0
    if rnd.random() < 0.15: c["p2"] = c["tail_hi"]
    if rnd.random() < 0.15: c["p4"] = c["tail_lo"]
    if rnd.random() < 0.15:     # node step exactly at it_max + 20 lines (it min 1)
        c["lim"][3] = 1; c["lut"][c["nodes"]] = c["lim"][0] + ch([20, 21, 22])
    if rnd.random() < 0.1:      # it max at the first flicker line
        c["lim"][0] = c["lut"][0] + ch([-1, 0, 1])
    if rnd.random() < 0.3: edge(rnd, c)
    if rnd.random() < 0.2:      # unchanged EV: stable state inside the tolerance band
        c["stat"][1] = 1; c["ftw"] = 1; c["wmean"] = r(20, 200)
    return c

def wmean_of(c):          # weighted luma mean the function uses (ftune_wmeans clear)
    wq = c["wmq"][1:] + [c["wmean"]]; n = c["exp"][2]; n = 15 if n > 15 else (n or 1)
    num = sum((k + 1) * wq[k] for k in range(15 - n, 15)) & M; den = sum(k + 1 for k in range(15 - n, 15))
    return (num // den) or 1

def edge(rnd, c):           # boundary states: ratio at a tolerance, error 0, factor at the minimum step
    ch = rnd.choice; r = rnd.randrange; q = c["q"] = 10; one = 1 << q
    c["flag"][0] = 0; c["exp"][7] = 0; c["exp"][8] = 0
    if rnd.random() < 0.4:  # stable state, ratio exactly at tol[0] / tol[1]
        c["stat"][1] = 1; m = wmean_of(c)
        ratio = div(q, (c["stat"][0] << q) & M, (m << q) & M)
        c["tol"][ch([0, 1])] = ratio
        return
    c["stat"][1] = 0; c["ftw"] = 1; c["flag"][5] = 1; m = c["wmean"] = r(20, 200)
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
