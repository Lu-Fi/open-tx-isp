#!/usr/bin/env python3
"""t23_ae0_fpga_cases.py [N] [SEED] [--zdiv]: deterministic states for the T23 Tiziano_ae0_fpga oracle (openimp #539,
worker Z5; tools/ko_emu/oracle_t23_ae0_fpga.py and tests/t23_ae0_fpga_check.sh).  One case per line, see FIELDS.
Words a0..a3 and arg[4..56] carry markers except the four pointers (arg 6 histogram, arg 9 zone geometry, arg 25 AE
mode attributes, arg 30 parameter block); parameter block p[0] / mode word / p[6] ramp / split point geom[35] cover
every branch; histogram bins in the stock range plus wrap edges.  The trapped ae0_weight_mean2 writes the case
results wm (weighted mean, ratio[2], mean-sum increment, ROI B / A) and returns v0 / v1; ae0_tune2 returns its model.
Without --zdiv the zone area geom[1] * geom[3] * geom[4] * geom[19] is non-zero (the host guard runs on x86); --zdiv
adds zero zone dimensions (MIPS divu by zero: both sides run the same instruction in Unicorn)."""
import random, sys

M = 0xffffffff
FIELDS = [("regs", 4), ("arg", 57), ("hist", 256), ("geom", 36), ("mode", 4), ("p", 11), ("wm", 8)]
PTR = {6: "hist", 9: "geom", 25: "mode", 30: "p"}

def mkcase(rnd, zdiv):
    ch = rnd.choice; r = rnd.randrange
    c = dict(regs=[0x7e9a0000 + k for k in range(4)])
    c["arg"] = [0] * 4 + [0x5eed0000 + k for k in range(4, 57)]
    big = rnd.random() < 0.2
    c["hist"] = [ch([0, r(0, 1 << 12), r(0, 1 << (27 if big else 16))]) for _ in range(256)]
    g = [r(0, 1 << 16) for _ in range(36)]
    for k in (1, 3): g[k] = ch([15, 15, r(0, 16), r(1, 16)])
    for k in (4, 19): g[k] = ch([r(1, 300), r(1, 8), r(1, 1 << 12)])
    if not zdiv:
        for k in (1, 3, 4, 19): g[k] = g[k] or 1
    elif rnd.random() < 0.5: g[ch([1, 3, 4, 19])] = 0
    g[35] = ch([r(0, 255), r(0, 255), 254, 255, 256, r(255, 400), r(0, 1 << 32)])
    c["geom"] = g
    c["mode"] = [r(0, 1 << 32), r(0, 1 << 32), r(0, 1 << 32), ch([0, 1, 2, 3, r(0, 1 << 32)])]
    p = [r(0, 1 << 16) for _ in range(11)]
    p[0] = ch([0, 1, 1, 1, 2, r(0, 1 << 32)])
    p[1] = ch([r(0, 256), 255, 254, 0, M, r(200, 256)])
    p[3] = ch([r(0, 257), 0, 256, 1])
    p[6] = ch([0, 1, 2, r(0, 33), 32, 33, r(33, 1 << 32)])
    c["p"] = p
    wmean = ch([0, 1, r(0, 1 << 10), r(0, 1 << 16), r(0, 1 << 32)])
    c["wm"] = [wmean, r(0, 1 << 32), r(0, 1 << 32), r(0, 1 << 20), r(0, 1 << 32), r(0, 1 << 32), r(0, 1 << 32), r(0, 1 << 32)]
    return c

def cases(n, seed, zdiv=False):
    rnd = random.Random(seed)
    for _ in range(n): yield mkcase(rnd, zdiv)

if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if not x.startswith("--")]
    n = int(a[0]) if a else 2000; seed = int(a[1]) if len(a) > 1 else 539
    for c in cases(n, seed, "--zdiv" in sys.argv):
        print(" ".join(" ".join("%u" % (x & M) for x in c[k]) for k, _ in FIELDS))
