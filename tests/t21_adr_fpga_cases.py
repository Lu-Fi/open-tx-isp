#!/usr/bin/env python3
"""t21_adr_fpga_cases.py [N] [SEED]: deterministic states for the T21 Tiziano_adr_fpga oracle (openimp #539;
tools/ko_emu/oracle_t21_adr_fpga.py and tests/t21_adr_fpga_check.sh).  Plausible tuning ranges, all mode words
cycled (map mode 0..3, target-luma mode 0..4, contrast-weight mode 0..2, slope limit 0..2), some edge words (EV
selectors on / between / outside the knots, tiny pictures, zero block sums, negative selectors, a second knee
below 2, a negative strength ratio).  One case per line,
the words of FIELDS in order (name, words)."""
import random, sys

FIELDS = (("ctc_x", 4), ("ctc_mux", 4), ("min_x", 11), ("min_y", 11), ("map_x", 11), ("map_y", 220), ("w_dist", 32),
          ("hist", 512), ("blk_y", 20), ("blk_hist", 100), ("lut", 9), ("gam_x", 129), ("gam_y", 129), ("map_mode", 11),
          ("light_end", 29), ("blk_light", 15))
OUT = ("min_y", "ctc_x", "ctc_mux", "w_dist", "map_y")
SIZES = ((1920, 1080), (1280, 720), (2304, 1296), (2560, 1440), (640, 360), (120, 90), (64, 64))

def rising(rnd, n, lo, hi):
    return sorted(rnd.sample(range(lo, hi), n))

def mkcase(rnd, n):
    c = {k: [rnd.getrandbits(32) for _ in range(w)] for k, w in FIELDS}
    w, h = SIZES[rnd.randrange(len(SIZES))] if n % 7 else (rnd.randrange(1, 4096), rnd.randrange(1, 4096))
    area = w * h
    c["min_x"] = rising(rnd, 11, 0, 4096); c["map_x"] = rising(rnd, 11, 1 if n % 9 else 0, 4096)
    tot = area // rnd.choice([4, 4, 8, 64])
    c["hist"] = [rnd.randrange(0, 2 * tot // 512 + 2) for _ in range(512)]
    c["blk_y"] = [rnd.randrange(0, (area // 4) * rnd.choice([1, 8, 60, 250]) // 16 + 2) for _ in range(20)]
    if n % 11 == 0: c["blk_y"][rnd.randrange(20)] = 0
    c["blk_hist"] = [rnd.randrange(0, (area >> 10) // rnd.choice([1, 2, 8]) + 2) for _ in range(100)]
    c["lut"] = rising(rnd, 9, 0, 4096) if n % 6 else [rnd.randrange(0, 4096) for _ in range(9)]
    if n % 13 == 5: c["lut"][0], c["lut"][1] = 0, rnd.choice([0, 1])      # second knee < 2
    c["gam_x"] = rising(rnd, 129, 0, 4096); c["gam_y"] = rising(rnd, 129, 0, 4500)
    mm = [rnd.randrange(0, 4000) for _ in range(11)]
    mm[0] = n % 4
    for i in (2, 4, 5, 8): mm[i] = rnd.choice([rnd.randrange(1, 60), rnd.randrange(1, 2500)])
    mm[6] = rnd.randrange(0, 70000); mm[10] = rnd.randrange(0, 70000)
    c["map_mode"] = mm
    le = [rnd.randrange(0, 6 << 16) for _ in range(29)]
    le[25] = (0, 1, 1, 2)[(n // 4) % 4]; le[28] = rnd.choice([rnd.randrange(0, 120), rnd.randrange(0, 12000)])
    if n % 17 == 3: le[28] = -rnd.randrange(1, 60)                      # negative strength (EV below the first knot)
    c["light_end"] = le
    bl = [rnd.randrange(0, 600) for _ in range(15)]
    bl[0] = (n // 16) % 5; bl[2] = rnd.randrange(0, 4500)
    bl[3] = rnd.choice([rnd.randrange(1, 40), rnd.randrange(1, 3000)]); bl[4] = rnd.choice([rnd.randrange(1, 40), rnd.randrange(1, 3000)])
    for i in (6, 7): bl[i] = rnd.choice([0, 30, 40, 50, 60, 70, 80, 100, rnd.randrange(0, 101), rnd.randrange(0, 101), 101, 250, -3])
    bl[8], bl[9] = w, h
    bl[14] = (n // 2) % 3
    c["blk_light"] = bl
    return c

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 400; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        print(" ".join(str(x & 0xffffffff) for k, _ in FIELDS for x in c[k]))
