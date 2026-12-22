#!/usr/bin/env python3
"""t23_defog_soft_cases.py [N] [SEED]: deterministic states for the T23 tisp_defog_soft_process oracle (openimp #539;
tools/ko_emu/oracle_t23_defog_soft.py and tests/t23_defog_soft_check.sh).  Plausible statistics and tuning ranges,
the mode words cycled (manual strength, texture option, air-light mode), calm scenes (texture measure in range), fine detail statistics, some edge words (garbage sums, knots out of
order or equal, limits out of order, a zero variance base, hi below lo).  One case per line, the words of FIELDS in
order (name, words): the 24 arguments of the function in the vendor order."""
import random, sys

FIELDS = (("detail", 540), ("sum_r", 180), ("sum_g", 180), ("sum_b", 180), ("y_last", 180), ("knot_x", 5), ("knot_y", 5),
          ("area_div", 4), ("area_index", 2), ("para", 8), ("transmit", 180), ("air_r", 180), ("air_g", 180), ("air_b", 180),
          ("ev_list", 9), ("trsy0", 9), ("trsy1", 9), ("trsy2", 9), ("trsy3", 9), ("trsy4", 9), ("t_par1", 11), ("t_par2", 29),
          ("manual", 7), ("upd", 5))
OUT = ("y_last", "knot_y", "transmit", "air_r", "air_g", "air_b", "manual")

def rising(rnd, n, lo, hi):
    return sorted(rnd.sample(range(lo, hi), n))

def mkcase(rnd, n):
    c = {k: [rnd.getrandbits(32) for _ in range(w)] for k, w in FIELDS}
    area = rnd.randrange(2000, 40000)
    c["area_div"] = [(1 << 36) // (area - rnd.randrange(0, 300)) for _ in range(4)]
    c["area_index"] = [rnd.randrange(0, 11), rnd.randrange(0, 19)]
    top = rnd.choice([40, 255, 255, 300, 1023])
    for k in ("sum_r", "sum_g", "sum_b"):
        c[k] = [rnd.randrange(0, top + 1) * area + rnd.randrange(0, area) for _ in range(180)]
        if n % 9 == 4: c[k][rnd.randrange(180)] = rnd.getrandbits(32)      # garbage sum (negative mean)
    if n % 3 == 1:                                                         # a calm scene: small luma change, texture in range
        m0 = rnd.randrange(8, 240); spread = rnd.choice([1, 3, 8])
        for k in ("sum_r", "sum_g", "sum_b"):
            c[k] = [(m0 + rnd.randrange(-spread, spread + 1)) * area + rnd.randrange(0, area) for _ in range(180)]
    c["detail"] = [rnd.randrange(0, area * rnd.choice([1, 4, 4, 16])) for _ in range(540)]
    if n % 6 == 2:                                                         # fine detail: the Q16 rounding bit decides the class
        area = rnd.randrange(36000, 40000); c["area_div"] = [(1 << 36) // area] * 4
        c["detail"] = [rnd.randrange(0, 19) for _ in range(540)]
    if n % 13 == 6:                                                        # garbage block areas: negative colour means
        c["area_div"] = [rnd.getrandbits(32) for _ in range(4)]
        for k in ("sum_r", "sum_g", "sum_b"): c[k] = [rnd.getrandbits(32) for _ in range(180)]
    c["y_last"] = [rnd.randrange(0, 256) for _ in range(180)] if n % 8 else c["y_last"]
    if n % 3 == 1: c["y_last"] = [m0 + rnd.randrange(-spread - 2, spread + 3) for _ in range(180)]
    c["knot_x"] = rising(rnd, 5, 0, 257) if n % 7 else [rnd.randrange(0, 257) for _ in range(5)]
    for k in ("trsy0", "trsy1", "trsy2", "trsy3", "trsy4"):
        c[k] = [rnd.randrange(0, rnd.choice([60, 121, 400])) for _ in range(9)]
    c["ev_list"] = rising(rnd, 9, 0, rnd.choice([600, 3000, 9000])) if n % 11 else [rnd.randrange(0, 9000) for _ in range(9)]
    c["t_par1"] = (rising(rnd, 5, 0, 300) if n % 6 else [rnd.randrange(0, 300) for _ in range(5)]) + [rnd.randrange(0, 11) for _ in range(6)]
    c["t_par2"] = (rising(rnd, 4, 0, rnd.choice([3000, 200000])) if n % 5 else [rnd.randrange(0, 200000) for _ in range(4)]) + \
                  [rnd.randrange(0, 51) for _ in range(25)]
    c["para"] = [rnd.getrandbits(32), rnd.randrange(0, 300), rnd.randrange(0, 300), rnd.randrange(0, 129), rnd.randrange(0, 129),
                 rnd.randrange(0, 129), rnd.randrange(-10, 300), rnd.randrange(0, 400)]
    if n % 6 == 2:
        c["para"][1] = rnd.randrange(0, 2); c["para"][2] = rnd.randrange(254, 256)
        c["t_par2"][:4] = rising(rnd, 4, 0, 24)
    c["manual"] = [1 if n % 5 == 3 else 0, rnd.randrange(0, 9000)] + [rnd.getrandbits(32) for _ in range(5)]
    c["upd"] = [(1, 1, 0, 2)[n % 4], rnd.randrange(1, 1000) if n % 23 else 0, rnd.randrange(0, 2000), rnd.randrange(0, 4000),
                (0, 1, 2)[(n // 4) % 3]]
    return c

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 400; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        print(" ".join(str(x & 0xffffffff) for k, _ in FIELDS for x in c[k]))
