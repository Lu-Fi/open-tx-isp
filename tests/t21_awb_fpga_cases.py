#!/usr/bin/env python3
"""t21_awb_fpga_cases.py [N] [SEED] [--zero]: deterministic states for the T21 Tiziano_awb_fpga oracle (openimp #539,
worker Z2; tools/ko_emu/oracle_t21_awb_fpga.py and tests/t21_awb_fpga_check.sh).  One case per line, see FIELDS.
Without --zero no divisor the cases control is zero (the host guard would trap on x86); the oracle also runs a
--zero set (zero green sums, empty zone grid, zero CT result, zero step window) in Unicorn only.
fpdiv(q, x, y) is the model of the trapped 64-bit fix_point_div (both sides): floor(((x << q) mod 2^64) / y), 0 for y = 0."""
import random, sys

N_ZONE = 225
FIELDS = [("q", 1), ("pt1", 1), ("rows", 1), ("cols", 1), ("pix_th", 1), ("first", 1), ("moa", 1), ("frz", 1), ("wb", 7),
          ("go", 2), ("mf", 6), ("cof", 2), ("wbs", 2), ("ct", 2), ("ctflag", 1), ("ctd", 15), ("thres0", 1), ("glob0", 2),
          ("pix0", 2), ("r", N_ZONE), ("g", N_ZONE), ("b", N_ZONE), ("p", N_ZONE), ("zone0", 2 * N_ZONE), ("cnt0", N_ZONE),
          ("last", 2 * N_ZONE)]

def fpdiv(q, x, y):
    return ((x << (q & 63)) & (2 ** 64 - 1)) // y if y else 0    # 64-bit shift, as the host model in C

M = 0xffffffff

def mult(q, x, y):
    """vendor fix_point_mult2_32 (tx-isp-t21.ko 0xc2fc); the same model is in t21_awb_fpga_host.c"""
    sh = q & 31; mask = M >> (-q & 31); xi, yi, xf, yf = x >> sh, y >> sh, x & mask, y & mask
    lo = (((yi * xi) & M) << sh) + yf * xi + xf * yi
    return (lo + (((yf * xf) & M) >> sh)) & M

def gate_value(c):
    """the scene-change figure of the stock gate (mean |zone - last| >> q over the zones), None if not computable"""
    q = c["q"]; sh = q & 31; n = c["rows"] * c["cols"]
    if n == 0 or 0 in c["g"][:n]: return None
    rs, bs = mult(q, (256 << sh) & M, c["wbs"][0]), mult(q, (256 << sh) & M, c["wbs"][1])
    d = 0
    for z in range(n):
        if c["p"][z] <= c["pix_th"]: rg = bg = 0
        else:
            rg = mult(q, ((c["r"][z] << sh) & M) // c["g"][z], rs); bg = mult(q, ((c["b"][z] << sh) & M) // c["g"][z], bs)
        d += abs(rg - c["last"][z]) + abs(bg - c["last"][n + z])
    return ((d & M) >> sh) // n

def gain_delta(c):
    """|gain target - mf target| summed over rg / bg for the trapped CT result"""
    q = c["q"]; sh = q & 31; half = 1 << ((q - 1) & 31)
    gr, gb = [(((1 << ((q + 16) & 31)) // x + half) & M) >> sh for x in c["ct"]]
    return abs(gr - c["mf"][2]) + abs(gb - c["mf"][3])

def mkcase(rnd, k, zero):
    # data words never look like emulator object addresses (KoEmu maps module sections at 0x1xxxxxxx)
    w = lambda: (lambda x: x ^ 0x30000000 if x >> 28 == 1 else x)(rnd.getrandbits(32))
    q = rnd.choice([10] * 6 + [8, 9, 11, 12, 0, 1, 31] + [rnd.randrange(0, 32)] + ([rnd.randrange(32, 64)] if k % 7 == 0 else []))
    rows, cols = (15, 15) if rnd.random() < 0.6 else (rnd.randrange(1, 16), rnd.randrange(1, 16))
    mag = rnd.randrange(4, 23)
    rgb = lambda: rnd.randrange(0, 1 << mag)
    r = [rgb() for _ in range(N_ZONE)]; b = [rgb() for _ in range(N_ZONE)]
    g = [max(1, rgb()) for _ in range(N_ZONE)]
    if rnd.random() < 0.3:          # some zero red / blue sums: zero ratios, fewer usable zones
        for _ in range(rnd.randrange(1, 20)):
            (r if rnd.random() < 0.5 else b)[rnd.randrange(N_ZONE)] = 0
    pmag = rnd.randrange(2, 16)
    p = [rnd.randrange(0, 1 << pmag) for _ in range(N_ZONE)]
    pix_th = rnd.choice([0, rnd.choice(p), rnd.choice(p) - 1, rnd.choice(p) + 1, 1 << pmag, rnd.randrange(0, 1 << pmag)]) & 0xffffffff
    pt1 = rnd.choice([0, 1, 0xffffffff, rnd.randrange(0, 64), rnd.randrange(0, 1 << rnd.randrange(1, 32))])
    first = rnd.choice([0, 0, 0, 1])
    wb0 = rnd.choice([0] * 6 + [1, 4, 8, 9, 9, 10, rnd.randrange(0, 20), w()])
    wb = [wb0, rnd.randrange(0, 1024), rnd.randrange(0, 1024), w(), w(), w(), w()]
    ct = [rnd.randrange(1, 4096), rnd.randrange(1, 4096)]
    go = list(ct) if rnd.random() < 0.3 else [rnd.randrange(1, 4096), rnd.randrange(1, 4096)]
    window = rnd.choice([1, 2, 3, 5, 8, 10, 15, 16, rnd.randrange(1, 32)])
    gr = lambda: rnd.randrange(16, 2048)
    mf = [rnd.choice([0, 1, 0, 1, 2]), rnd.randrange(0, window + 2), gr(), gr(), gr(), gr()]
    if rnd.random() < 0.3: mf[4], mf[5] = mf[2], mf[3]
    if mf[1] == window and window != 1 and mf[1] + 1 != window: mf[1] = window - 1     # window - step = 0 only with --zero
    cof = [window, rnd.choice([0, 1, 10, 50, 200, rnd.randrange(0, 4096), w()])]
    wbs = [rnd.randrange(64, 4096), rnd.randrange(64, 4096)]
    if q > 12 and rnd.random() < 0.5: wbs = [rnd.randrange(1 << 12, 1 << 20), rnd.randrange(1 << 12, 1 << 20)]
    c = dict(q=q, pt1=pt1, rows=rows, cols=cols, pix_th=pix_th, first=first, moa=rnd.choice([0, 0, 0, 1]),
             frz=rnd.choice([0, 0, 0, 1]), wb=wb, go=go, mf=mf, cof=cof, wbs=wbs, ct=ct, ctflag=rnd.choice([0, 1, 0, 2]),
             ctd=[w() for _ in range(15)], thres0=w(), glob0=[w(), w()], pix0=[w(), w()], r=r, g=g, b=b, p=p,
             zone0=[w() for _ in range(2 * N_ZONE)], cnt0=[w() for _ in range(N_ZONE)],
             last=rnd.choice([[0] * (2 * N_ZONE), [w() >> rnd.randrange(0, 32) for _ in range(2 * N_ZONE)]]))
    if k % 5 == 1:                  # thresholds on the edge: scene gate figure and the gain distance
        v = gate_value(c)
        if v is not None: c["pt1"] = v + rnd.choice([0, 1])
        c["cof"][1] = max(0, gain_delta(c) - rnd.choice([0, 1]))
    if zero:
        z = rnd.randrange(6)
        if z == 0: c["g"][rnd.randrange(rows * cols)] = 0
        elif z == 1: c["rows"] = 0
        elif z == 2: c["cols"] = 0
        elif z == 3: c["ct"][rnd.randrange(2)] = 0
        elif z == 4: c["mf"][1] = c["cof"][0] = 5; c["mf"][0] = 1; c["first"] = 0
        else: c["wbs"][rnd.randrange(2)] = 0
    return c

def cases(n, seed, zero=False):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k, zero)

def line(c):
    v = []
    for f, n in FIELDS:
        v.extend(c[f] if n > 1 else [c[f]])
    return " ".join(str(x & 0xffffffff) for x in v)

if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if not x.startswith("--")]
    n = int(a[0]) if a else 3000; seed = int(a[1]) if len(a) > 1 else 539
    for c in cases(n, seed, "--zero" in sys.argv):
        print(line(c))
