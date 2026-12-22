#!/usr/bin/env python3
"""t21_awb_ctdet_cases.py [N] [SEED]: deterministic states for the T21 Tiziano_Awb_Ct_Detect oracle (openimp #539;
tools/ko_emu/oracle_t21_awb_ctdet.py and tests/t21_awb_ctdet_check.sh).  Zone ratios inside / on / outside the
knot range, CT prior and distance refinement on and off, 0..10 light-source points, small and empty grids, empty
pixel counts, zero weights, unsorted knot tables, an empty CT mesh.  rg_pos / bg_pos carry 16 words and the meshes 240 (the stock reads one word / one row
behind them, see the function comment).  One case per line, the words of FIELDS in order (name, words); `glob` =
start values of the four module arrays (zone_pix_wgh, rgbg_wght, rgbg_dis, rgbg_d_wght)."""
import random, sys

FIELDS = (("zone", 450), ("pix", 225), ("light", 20), ("ct_thr", 4), ("ct_wgt", 2), ("wmesh", 240), ("rg_pos", 16),
          ("bg_pos", 16), ("ctmesh", 240), ("zone_w", 225), ("dis", 3), ("ct_out", 1), ("lut", 514), ("point", 2),
          ("out", 2), ("status", 1), ("scal", 3), ("glob", 900))
OUT = ("zone", "ct_out", "out", "status")      # + the four module arrays
GRIDS = ((15, 15), (15, 15), (15, 15), (9, 15), (15, 7), (1, 1), (3, 4))

def mkcase(rnd, n):
    c = {k: [rnd.getrandbits(32) for _ in range(w)] for k, w in FIELDS}
    q = rnd.choice([10, 10, 10, 8, 12])
    rows, cols = GRIDS[rnd.randrange(len(GRIDS))]
    if n % 29 == 7: rows = 0
    if n % 31 == 9: cols = 0
    for nm in ("rg_pos", "bg_pos"):
        p = sorted(rnd.sample(range(40, 900), 15))
        if n % 23 == 3: p[rnd.randrange(1, 15)] = p[0]          # not monotonic
        if n % 19 == (4 if nm == "rg_pos" else 9): rnd.shuffle(p)   # unsorted: values in no interval / outside min..max
        c[nm] = p + [rnd.choice([p[14] + rnd.randrange(1, 50), p[14], 0])]
    def ratio(pos):
        k = rnd.randrange(10); lo, hi = min(pos[:15]), max(pos[:15])
        if k == 0: v = pos[rnd.randrange(15)] << q               # on a knot
        elif k == 1: v = rnd.randrange(0, (lo << q) + 1)
        elif k == 2: v = (hi << q) + rnd.randrange(0, 5000)
        else: v = rnd.randrange(lo << q, (hi << q) + 1)
        return v
    if n % 37 == 11:      # every zone on one point: mean on the last knots
        c["zone"] = [c["rg_pos"][14] << q] * 225 + [c["bg_pos"][14] << q] * 225
    else:
        c["zone"] = [ratio(c["rg_pos"]) for _ in range(225)] + [ratio(c["bg_pos"]) for _ in range(225)]
    rev = "rg_pos" if n % 59 == 25 else "bg_pos" if n % 61 == 27 else None
    if rev:               # falling knots, that plane above them: the mean is in no knot interval
        c[rev] = sorted(c[rev][:15], reverse=True) + [c[rev][15]]
        o = 0 if rev == "rg_pos" else 225
        c["zone"][o:o + 225] = [(c[rev][0] << q) + rnd.randrange(1, 3000) for _ in range(225)]
    nz = rows * cols
    if nz and nz != 225:  # the B/G plane follows the R/G plane of the real grid
        c["zone"] = c["zone"][:nz] + c["zone"][225:225 + nz] + [0] * (450 - 2 * nz)
    c["pix"] = [rnd.choice([0, rnd.randrange(0, 20000)]) if n % 5 == 0 else rnd.randrange(1, 20000) for _ in range(225)]
    if n % 41 == 13: c["pix"] = [0] * 225
    nl = rnd.choice([0, 0, 1, 2, 4, 10])
    if rev: nl = 4
    c["light"] = [rnd.randrange(40, 900) for _ in range(20)]
    for k in range(nl):   # near a zone
        if nz and (rev or rnd.randrange(2)):
            z = rnd.randrange(nz); c["light"][2 * k] = (c["zone"][z] >> q) + rnd.randrange(-12, 14) & 0xffffffff
            c["light"][2 * k + 1] = (c["zone"][nz + z] >> q) + rnd.randrange(-12, 14) & 0xffffffff
    if rev:               # the clamped plane sits on the last knot: light points there keep some weight
        for k in range(nl): c["light"][2 * k + (rev == "bg_pos")] = c[rev][14] + 1 + rnd.randrange(-3, 4)
    t = sorted(rnd.sample(range(1500, 12000), 4))
    c["ct_thr"] = [t[1], t[0], t[2] if n % 6 else t[1], t[3]]
    c["ct_wgt"] = [(1, 1, 0, 2)[n % 4], rnd.randrange(0, 257)]
    c["wmesh"] = [rnd.choice([0, rnd.randrange(0, 64)]) if n % 3 == 0 else rnd.randrange(0, 64) for _ in range(225)] + [0] * 15
    if n % 43 == 17: c["wmesh"] = [0] * 240
    c["ctmesh"] = [rnd.randrange(90, 700) for _ in range(225)] + [rnd.randrange(90, 700) for _ in range(15)]
    c["zone_w"] = [rnd.randrange(0, 9) for _ in range(225)]
    if n % 47 == 19: c["zone_w"] = [0] * 225                    # weights but no weighted sum
    if n % 53 == 21: c["ctmesh"] = [0] * 240; c["ct_wgt"][0] = 0   # CT mesh 0 -> 5000 K
    lo = rnd.randrange(0, 3 << q)
    c["dis"] = [(1, 0, 1, 2)[(n // 4) % 4], lo + rnd.randrange(1, 4 << q), lo]
    c["lut"] = [rnd.randrange(0, 40) for _ in range(514)]
    c["point"] = [q, rnd.getrandbits(32)]
    c["scal"] = [nl, cols, rows]
    return c

def cases(n, seed):
    rnd = random.Random(seed)
    for k in range(n):
        yield mkcase(rnd, k)

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 400; seed = int(sys.argv[2]) if len(sys.argv) > 2 else 539
    for c in cases(n, seed):
        print(" ".join(str(x & 0xffffffff) for k, _ in FIELDS for x in c[k]))
