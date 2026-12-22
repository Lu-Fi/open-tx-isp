#!/usr/bin/env python3
"""t23_adr_fpga_cases.py [N] [SEED]: deterministic states for the T23 Tiziano_adr_fpga oracle (openimp #539;
tools/ko_emu/oracle_t23_adr_fpga.py and tests/t23_adr_fpga_check.sh).  Plausible tuning ranges, all mode words
cycled (target-luma mode 0..3, both width modes 0..3, clamp mode, the subsection_up path, slope limit, edge-block
sums, the final blend towards map_kneepoint_x), some edge words (EV selectors on / between / outside the knots, tiny
pictures, zero block sums, negative selectors and x values, falling ctc_map2cut_y pieces, a negative strength ratio).  One case per line: the words of FIELDS in
order (name, words); gam_x / gam_y are 130 halfwords (guard + 129 knots, the function gets the address of knot 0)."""
import random, sys

FIELDS = (("ctc_x", 9), ("ctc_y", 9), ("min_x", 11), ("min_y", 11), ("map_x", 11), ("map_y", 264), ("hist", 512),
          ("blk_y", 48), ("blk_hist", 240), ("lut", 9), ("gam_x", 130), ("gam_y", 130), ("cut_y", 9), ("map_mode", 11),
          ("light_end", 29), ("blk_light", 15))
HALF = ("gam_x", "gam_y")
SIZES = ((1920, 1080), (1280, 720), (2304, 1296), (2560, 1440), (640, 360), (320, 180))

def rising(rnd, n, lo, hi):
    return sorted(rnd.sample(range(lo, hi), n))

def mkcase(rnd, n):
    r = rnd.randrange
    c = {k: [rnd.getrandbits(12) for _ in range(w)] for k, w in FIELDS}
    w, h = SIZES[r(len(SIZES))] if n % 7 else (r(1, 160), r(1, 160)) if n % 49 == 0 else (r(200, 4096), r(200, 4096))
    area = max(w * h // 4, 0x1400)
    c["ctc_x"] = rising(rnd, 9, 0, 4096) if r(5) else [r(0, 4200) for _ in range(9)]
    if r(8) == 0: c["ctc_x"][0] = -r(1, 50)
    c["cut_y"] = rising(rnd, 9, 0, 4096) if r(3) else [r(0, 4096) for _ in range(9)]      # also falling pieces
    if r(16) == 0: c["cut_y"][0] = -r(1, 50)
    c["min_x"] = rising(rnd, 11, 0, 4096); c["map_x"] = rising(rnd, 11, 1 if n % 9 else 0, 4096)
    if r(6) == 0: c["min_x"][10] = 4095 + r(0, 50)
    if r(12) == 0: c["min_x"][0] = -r(1, 50)
    tot = area * rnd.choice([1, 1, 1, 2]) // rnd.choice([1, 1, 2])
    shape = n % 4
    if shape == 0: c["hist"] = [r(0, 2 * tot // 512 + 2) for _ in range(512)]
    else:           # peaks: most pixels in a few bins
        c["hist"] = [r(0, tot // 4096 + 2) for _ in range(512)]
        for _ in range(shape * 3): c["hist"][min(511, int(abs(rnd.gauss(r(0, 512), 20))))] += tot // (shape * 3)
    c["blk_y"] = [r(0, 4096 * (area // 24) // rnd.choice([1, 2, 8, 60]) + 2) for _ in range(48)]
    if n % 11 == 0: c["blk_y"][r(48)] = 0
    c["blk_hist"] = [r(0, area // 24 // rnd.choice([1, 2, 8]) + 2) for _ in range(240)]
    c["lut"] = rising(rnd, 9, 0, 4096) if n % 6 else [r(0, 4096) for _ in range(9)]
    if n % 13 == 5: c["lut"][0], c["lut"][1] = 0, rnd.choice([0, 1])      # second knee < 2
    for t, top in (("gam_x", rnd.choice([4095, 4095, 2000, 8000])), ("gam_y", rnd.choice([4095, 4095, 3000, 6000]))):
        v = [0] + sorted(rnd.sample(range(1, top), 127)); v.append(top + r(1, 200)); c[t] = [-r(1, 60)] + v
    mm = [r(0, 4000) for _ in range(11)]
    mm[1] = r(0, 257); mm[3] = r(0, 257); mm[6] = r(0, 257)
    mm[4] = rnd.choice([0, 1, 2, 3, 3, r(0, 6)]); mm[5] = rnd.choice([r(1, 60), r(1, 700)])
    mm[7] = 1 if n % 4 == 1 else 0
    mm[8] = rnd.choice([0, r(0, 3000), r(0, 10001)]); mm[9] = mm[8] + rnd.choice([1, r(1, 500), r(1, 9000), 0 if n % 31 == 0 else 7])
    mm[10] = r(0, 512)
    c["map_mode"] = mm
    le = [r(0, 6 << 16) for _ in range(29)]
    le[14] = rnd.choice([1, 0, 0, 2])            # subsection_up path
    le[18] = 1 if n % 5 == 2 else 0                                  # clamp mode
    le[19] = r(0, 2000); le[20] = le[19] + r(0, 3000)
    le[21] = r(0, 300); le[22] = le[21] + r(0, 700); le[23] = r(0, 300); le[24] = le[23] + r(0, 700)
    le[25] = (0, 1, 1, 2)[(n // 4) % 4]                              # slope limit
    le[26] = rnd.choice([0, 0, 1, 2, r(0, 4)])                       # subsection mode
    le[28] = rnd.choice([r(0, 120), r(0, 12000)])
    if n % 17 == 3: le[28] = -r(1, 60)                               # negative strength (EV below the first knot)
    c["light_end"] = le
    bl = [r(0, 600) for _ in range(15)]
    bl[0] = (n // 16) % 4 if r(20) else 5; bl[1] = rnd.choice([0, 1, 2, 3, 3, r(0, 6)]); bl[2] = r(0, 4500)
    bl[3] = rnd.choice([r(1, 40), r(1, 3000)]); bl[4] = rnd.choice([r(1, 40), r(1, 3000)])
    for i in (6, 7): bl[i] = rnd.choice([0, 30, 40, 50, 60, 70, 80, 100, r(0, 101), r(0, 101), 101, 250, -3])
    if n % 13 == 5: bl[7] = rnd.choice([101, 250])                  # ctc row = the base lut
    bl[8], bl[9] = w, h
    bl[14] = 1 if n % 3 == 0 else rnd.choice([0, 2])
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
