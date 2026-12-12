#!/usr/bin/env python3
"""t21_ae_fpga_cases.py [N] [SEED] [--zero]: deterministic states for the T21 ae_weight_mean2 / Tiziano_ae_fpga oracle
(openimp #539, worker Z2; tools/ko_emu/oracle_t21_ae_fpga.py and tests/t21_ae_fpga_check.sh).  One case per line, see
FIELDS.  Without --zero every divisor stays non-zero and Q is 8..10 (the x86 host guard would trap); --zero (Unicorn
only) adds zero ROI weights, zero zone weights, empty bands and Q up to 31.
pw_model() is the trapped AePweightCalculate of both sides and of the host guard."""
import random, sys

NZ = 225
FIELDS = [("q", 1), ("rows", 1), ("cols", 1), ("geom", 36), ("pw9", 1), ("pwm1", 1), ("a12", 1), ("a13", 1), ("w_lo", 1),
          ("w_hi", 1), ("msum0", 1), ("P", 11), ("mode3", 1), ("tune", 17), ("lo", NZ), ("mid", NZ), ("hi", NZ),
          ("clo", NZ), ("chi", NZ), ("zw", NZ), ("r0w", NZ), ("r1w", NZ), ("hist", 256), ("yz0", NZ), ("yzl0", NZ)]
M = 0xffffffff

def pw_model(q, a1, a2, a3, s16, s20):
    return ((a1 * 2654435761) ^ (a2 * 40503) ^ (a3 << 7) ^ (s16 * 97) ^ (s20 * 389) ^ q) & 0x3fff

def mkcase(rnd, k, zero):
    # data words never look like emulator object addresses (KoEmu maps module sections at 0x1xxxxxxx)
    w = lambda: (lambda x: x ^ 0x30000000 if x >> 28 == 1 else x)(rnd.getrandbits(32))
    q = rnd.choice([10, 10, 10, 8, 9]) if not zero else rnd.choice([10, 0, 1, 12, 16, 20, 31])
    rows, cols = (15, 15) if rnd.random() < 0.5 else (rnd.randrange(1, 16), rnd.randrange(1, 16))
    geom = [w() for _ in range(36)]
    geom[1], geom[3] = rows, cols
    cw = rnd.choice([2, 8, 16, 64])
    for j in range(15): geom[4 + j] = rnd.randrange(1, cw + 1)
    for i in range(15): geom[19 + i] = rnd.randrange(1, cw + 1)
    geom[34] = rnd.choice([0, 1, 16, 64, 100, rnd.randrange(0, 256)])
    geom[35] = rnd.choice([128, 200, 254, 255, 256, 300, rnd.randrange(0, 256), geom[34] + 1])
    lo, mid, hi, clo, chi = [], [], [], [], []
    for i in range(15):
        for j in range(15):
            area = geom[4 + j] * geom[19 + i]
            a = rnd.randrange(0, area + 1); b = rnd.randrange(0, area - a + 1)
            clo.append(a); chi.append(b)
            lo.append(rnd.randrange(0, a * 64 + 1)); hi.append(rnd.randrange(0, b * 256 + 1)); mid.append(rnd.randrange(0, (area - a - b) * 200 + 1))
    zw = [rnd.randrange(1, 9) for _ in range(NZ)]
    r0w = [rnd.randrange(0, 9) for _ in range(NZ)]; r1w = [rnd.randrange(0, 9) for _ in range(NZ)]
    r0w[0] = r0w[0] or 1; r1w[0] = r1w[0] or 1
    P = [w() for _ in range(11)]
    P[0] = rnd.choice([0, 1, 1, 2, rnd.randrange(0, 5)])
    P[1] = rnd.choice([0, 1, 128, 255, 256, rnd.randrange(0, 257)])
    P[3] = rnd.choice([0, 1, 16, 255, 256, rnd.randrange(0, 257)])
    for x in (5, 6, 7, 8, 9, 10): P[x] = rnd.choice([0, 1, 2, 16, 32, 33, rnd.randrange(1, 64)])
    if P[0] == 1 and rnd.random() < 0.5: P[5], P[6] = rnd.randrange(1, 9), rnd.choice([0, 1, 31, 32, 33, 40, rnd.randrange(1, 40)])
    c = dict(q=q, rows=rows, cols=cols, geom=geom, pw9=rnd.choice([0, 1, 1]), pwm1=rnd.choice([0, 1, 2]), a12=w(), a13=w(),
             w_lo=rnd.choice([1, 2, 4, 8, 0]), w_hi=rnd.choice([1, 2, 4, 16, 0]), msum0=w(), P=P, mode3=rnd.choice([0, 1, 2, 3, w()]),
             tune=[w() for _ in range(17)], lo=lo, mid=mid, hi=hi, clo=clo, chi=chi, zw=zw, r0w=r0w, r1w=r1w,
             hist=[rnd.randrange(0, 1 << rnd.choice([4, 8, 12, 16])) for _ in range(256)], yz0=[w() for _ in range(NZ)],
             yzl0=[w() for _ in range(NZ)])
    if not zero:        # zone 0 keeps mid-band pixels: the weighted counts never sum to 0
        c["clo"][0] = c["chi"][0] = 0
    if zero:
        z = rnd.randrange(4)
        if z == 0: c["r0w"] = [0] * NZ
        elif z == 1: c["zw"] = [0] * NZ
        elif z == 2: c["r1w"] = [0] * NZ
        else: c["w_lo"] = c["w_hi"] = 0
    return c

def cases(n, seed, zero=False):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k, zero)

def line(c):
    v = []
    for f, n in FIELDS:
        v.extend(c[f] if n > 1 else [c[f]])
    return " ".join(str(x & M) for x in v)

if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if not x.startswith("--")]
    n = int(a[0]) if a else 2000; seed = int(a[1]) if len(a) > 1 else 539
    for c in cases(n, seed, "--zero" in sys.argv):
        print(line(c))
