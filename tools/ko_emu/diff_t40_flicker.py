#!/usr/bin/env python3
"""diff_t40_flicker.py OEM_KO HOST_BIN [--n N] [--seed S]: stock T40 tisp_ae_fliker_detect (tx-isp-t40.ko, linked but never
called, openimp #1161) under Unicorn against driver/common/tx_isp_flicker.h (HOST_BIN = tests/t40_flicker/harness.c).
The same samples run by run; the whole 10864-byte fliker_info block and the published flag (ae_cache[ch] + 0x50c) are
compared after every run.  Exit 1 on any difference."""
import argparse, math, os, random, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

ap = argparse.ArgumentParser(); ap.add_argument("ko"); ap.add_argument("host")
ap.add_argument("--n", type=int, default=24); ap.add_argument("--seed", type=int, default=1161)
a = ap.parse_args(); rnd = random.Random(a.seed); W = 2716
e = KoEmu(a.ko)
u32 = lambda p: struct.unpack("<I", e.read(p, 4))[0]
INFO, PARA, CACHE = e.addr("fliker_info"), e.addr("fliker_para"), e.addr("ae_cache")

def scene(kind, runs):
    """zone samples x 16: noise, a mains beat between rows, steps, any 12-bit value"""
    base = [rnd.randrange(8, 240) for _ in range(225)]; amp, f = rnd.choice([1, 4, 15, 60]), rnd.random(); out = []
    for k in range(runs):
        s = []
        for z in range(225):
            v = base[z]
            if kind == 1: v += amp * math.sin(6.2832 * (f * k + (z // 15) / 3.1))
            elif kind == 2: v = v * (1 + (k // 7) % 3)
            elif kind == 3: v = rnd.randrange(256)
            s.append(max(0, min(4095, int((v + rnd.gauss(0, 0.6 if kind else 0.05)) * 16))))
        out.append(s)
    return out

raised = bad = runs = 0
for case in range(a.n):
    q = (20, 30, 14, 5) if case % 3 == 0 else (rnd.choice([0, 5, 20, 100]), rnd.choice([0, 3, 30, 500]), rnd.randint(1, 15), rnd.randint(2, 10))
    seq = scene(case % 4, 80); ch = case & 1
    r = subprocess.run([a.host], input=struct.pack("<4I", *q) + b"".join(struct.pack("<225I", *s) for s in seq), capture_output=True, check=True).stdout
    e.heap_reset()
    info, cache = e.alloc(W * 4, b"\0" * (W * 4)), e.alloc(0x800, b"\0" * 0x800)
    e.write(INFO, struct.pack("<I", info)); e.write(PARA, struct.pack("<I", e.alloc(16, struct.pack("<4I", *q)))); e.write(CACHE + 4 * ch, struct.pack("<I", cache))
    smp = e.alloc(900, b"\0" * 900)
    for k, s in enumerate(seq):
        e.write(smp, struct.pack("<225I", *s)); e.call("tisp_ae_fliker_detect", ch, smp)
        want = e.read(cache + 0x50c, 4) + e.read(info, W * 4); got = r[k * (W + 1) * 4:(k + 1) * (W + 1) * 4]; runs += 1
        raised += struct.unpack("<I", want[:4])[0]
        if want != got:
            w = next(i for i in range(W + 1) if want[4 * i:4 * i + 4] != got[4 * i:4 * i + 4])
            print("DIFF case %d run %d word %d: stock %s ours %s" % (case, k, w - 1, want[4 * w:4 * w + 4].hex(), got[4 * w:4 * w + 4].hex())); bad += 1; break
print("diff_t40_flicker: %d cases, %d runs, %d with the flag up, %d differences" % (a.n, runs, raised, bad))
sys.exit(1 if bad or not raised else 0)
