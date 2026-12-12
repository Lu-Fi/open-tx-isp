#!/usr/bin/env python3
"""t23_ae0_wm2_cases.py [N] [SEED] [--zdiv]: deterministic states for the T23 ae0_weight_mean2 oracle (openimp #539,
worker Z4; tools/ko_emu/oracle_t23_ae0_wm2.py and tests/t23_ae0_wm2_check.sh).  One case per line, see FIELDS.
Zone grid up to 15 x 15 (rows / cols 0..15), band sums and pixel counts in the stock ranges plus wrap edges, ROI and
zone weights, pixel-weight mode on / off.  The trapped helpers use the models below (mult2 is the exact vendor
fix_point_mult2_32).  Without --zdiv every divisor is non-zero (the host guard runs on x86); --zdiv adds zero zone
sizes / weight sums (MIPS divu by zero: both sides run the same instruction in Unicorn)."""
import random, sys

M = 0xffffffff
NZ = 225
FIELDS = [("q", 1), ("lo", NZ), ("mid", NZ), ("hi", NZ), ("clo", NZ), ("chi", NZ), ("geom", 36), ("zw", NZ),
          ("pwa", 10), ("pwm", 2), ("roia", NZ), ("roib", NZ), ("s15", 1), ("s16", 1), ("wlo", 1), ("whi", 1),
          ("msum", 1)]

def mult2(q, x, y):
    sh = q & 31; mask = M >> (-q & 31); xi, yi, xf, yf = x >> sh, y >> sh, x & mask, y & mask
    lo = (((yi * xi) & M) << sh) + yf * xi + xf * yi
    return (lo + (((yf * xf) & M) >> sh)) & M

def div(q, a, b): return ((a << (q & 31)) // b) & M if b else 0
def pweight(q, x, n, w, s16, s20): return (x * 7 + n + w * 3 + s16 + s20 * 5 + q) & 0xffff

def mkcase(rnd, zdiv):
    ch = rnd.choice; r = rnd.randrange
    q = ch([10] * 6 + [0, 8, 16, 31])
    c = dict(q=q)
    big = rnd.random() < 0.15
    c["lo"] = [r(0, 1 << (30 if big else 20)) for _ in range(NZ)]
    c["mid"] = [r(0, 1 << (30 if big else 20)) for _ in range(NZ)]
    c["hi"] = [r(0, 1 << (30 if big else 20)) for _ in range(NZ)]
    c["clo"] = [r(0, 2000) for _ in range(NZ)]
    c["chi"] = [r(0, 2000) for _ in range(NZ)]
    g = [r(0, 1 << 16) for _ in range(36)]
    g[1] = ch([15, 15, 15, r(0, 16)]); g[3] = ch([15, 15, 15, r(0, 16)])
    for k in range(15):
        g[4 + k] = ch([r(1, 300), r(1, 8)]); g[19 + k] = ch([r(1, 300), r(1, 8)])
    g[34] = r(0, 256); g[35] = ch([r(0, 256), g[34] + r(0, 40)])
    c["geom"] = g
    c["zw"] = [ch([0, 1, 1, 8, r(0, 16)]) for _ in range(NZ)]
    if all(x == 0 for x in c["zw"]): c["zw"][0] = 1
    c["pwa"] = [r(0, 9) for _ in range(10)]; c["pwa"][9] = ch([0, 1, 1, 2])
    c["pwm"] = [r(0, 9), ch([0, 1, 2])]
    c["roia"] = [ch([0, 0, 1, r(0, 16)]) for _ in range(NZ)]; c["roia"][r(0, 30)] = 1
    c["roib"] = [ch([0, 0, 1, r(0, 16)]) for _ in range(NZ)]; c["roib"][r(0, 30)] = 1
    c["s15"] = r(0, 1 << 16); c["s16"] = r(0, 1 << 16)
    c["wlo"] = ch([1, 2, 4, r(0, 16)]); c["whi"] = ch([1, 2, 4, r(0, 16)])
    c["msum"] = ch([0, r(0, 1 << 20), M - r(0, 1000)])
    if not zdiv:            # every divisor non-zero (x86 host guard)
        g[1] = g[1] or 1; g[3] = g[3] or 1; c["roia"][0] = c["roia"][0] or 1; c["roib"][0] = c["roib"][0] or 1
        while 0 in divisors(c): c["zw"][0] += 1
    if zdiv and rnd.random() < 0.5:     # zero divisors: zone size, ROI / zone weight sums, total count
        k = r(0, 4)
        if k == 0: g[4 + r(0, 15)] = 0
        elif k == 1: c["roia"] = [0] * NZ
        elif k == 2: c["roib"] = [0] * NZ; c["zw"] = [0] * NZ
        else: g[1] = 0
    return c

def divisors(c):          # zone areas, ROI areas and the weighted count the function divides by
    g = c["geom"]; q = c["q"]; rows, cols = g[1], g[3]; ra = rb = wc = 0; out = []
    for i in range(rows):
        for j in range(cols):
            z = i * cols + j; area = (g[19 + i] * g[4 + j]) & M; out.append(area)
            cnt = (c["chi"][z] * c["whi"] + c["clo"][z] * c["wlo"] + area - c["chi"][z] - c["clo"][z]) & M
            pw = 1
            if c["pwa"][9] != 0 and c["pwm"][1] != 1:
                c_lo = c["clo"][z] * c["wlo"] & M; c_hi = c["chi"][z] * c["whi"] & M; c_mid = (area - c["chi"][z] - c["clo"][z]) & M
                p = (pweight(q, c_lo, cnt, g[34] + 1, c["s15"], c["s16"]) + pweight(q, c_mid, cnt, (g[35] - 1 - g[34]) & M, c["s15"], c["s16"])
                     + pweight(q, c_hi, cnt, (256 - g[35]) & M, c["s15"], c["s16"])) & M
                pw = ((mult2(q, p, p) >> (q & 31)) >> 2) + 1
            ra = (ra + area * c["roia"][z]) & M; rb = (rb + area * c["roib"][z]) & M; wc = (wc + cnt * c["zw"][z] * pw) & M
    return out + [ra, rb, wc]

def cases(n, seed, zdiv=False):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, zdiv)

def line(c):
    v = []
    for f, n in FIELDS:
        v.extend(c[f] if n > 1 else [c[f]])
    return " ".join(str(x & M) for x in v)

if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if not x.startswith("--")]
    n = int(a[0]) if a else 2000; seed = int(a[1]) if len(a) > 1 else 539
    for c in cases(n, seed, "--zdiv" in sys.argv):
        print(line(c))
