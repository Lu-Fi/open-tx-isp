#!/usr/bin/env python3
"""oracle_t40_rev1224.py VENDOR_T40_KO OUR_T40_NOINL_O [--n 400] [--seed 1224] [--only KEY[,KEY]] [--mutants K] [--list]

Proofs for the T40 fixes of the 2026-12-24 driver review (openimp #2115 ...), on the hand-oracle harness of
oracle_t40_ho1224.py with the mutant time limit of oracle_t40_fix1224.py (same comparison: stop reason, return value,
ordered callee log with rendered log lines, all objects; --mutants K single-instruction mutants of OUR function must die).
  settle   settle_time_cal (#2115: windows 300..399 -> 8, 400..499 -> 11, stock 0x87dc / 0x87ec)
Nothing of the vendor module is stored here.
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oracle_t40_fix1224  # noqa: F401  (installs the mutant time limit into the harness)
import oracle_t40_ho1224 as H

# first every window edge of the stock table on both sides (the mutant check replays the first 150 cases, so an
# immediate + 1 of any bound meets its edge value), then random rates (also negative / huge as unsigned)
WIN = ((80, 30), (110, 40), (150, 150), (300, 100), (400, 100), (500, 100), (600, 100), (700, 100), (800, 200),
       (1000, 200), (1200, 200), (1400, 200), (1600, 200), (1800, 200), (2000, 200), (2200, 200))
EDGE = sorted({v for lo, sp in WIN for v in (lo - 1, lo, lo + sp - 1, lo + sp)} | {0, 0x7fffffff, 0x80000000, H.M})
_k = [0]
def g_settle(r):
    k = _k[0]; _k[0] += 1
    v = EDGE[k] if k < len(EDGE) else (r.randrange(0, 2600) if r.random() < 0.9 else r.randrange(1 << 32))
    return {"clk": v & H.M}

H.FNS.update({
    "settle": dict(names=("settle_time_cal",), gen=g_settle, build=lambda s, c: (c["clk"],)),
})
MINE = "settle"

if __name__ == "__main__":
    if "--only" not in sys.argv and "--list" not in sys.argv: sys.argv += ["--only", MINE]
    sys.modules["__main__"].__doc__ = __doc__
    H.main()
