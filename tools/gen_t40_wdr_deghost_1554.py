#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
"""gen_t40_wdr_deghost_1554.py --vendor-ko <stock tx-isp-t40.ko> --host-bin <tests/t40_wdr_deghost_1554 host> [--cases 600]
openimp #1554: runs the unmodified vendor Tiziano_wdr_deghost_fpga (b311092b 0x3d64c, with its own degweight_ev,
getVar, interplate, exptime_update) in Unicorn on the input records `host --emit N` writes and stores per case the
FNV-1a 64 hash of the WDR record in tests/t40_wdr_deghost_1554/expected.txt ("-" = a div/divu with a zero divisor
or INT_MIN / -1: vendor-undefined).  kmem_cache_alloc: 1024 bytes filled 0xe7.  Prints the stock coverage of the
three functions reached by these records.  No vendor bytes go into the file."""
import argparse, os, subprocess, sys
from pathlib import Path
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "ko_emu"))
import oracle_t40_wdr_deghost_1554 as O

root = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument("--vendor-ko", required=True); ap.add_argument("--host-bin", required=True)
ap.add_argument("--cases", type=int, default=600)
ap.add_argument("--output", type=Path, default=root / "tests/t40_wdr_deghost_1554/expected.txt")
a = ap.parse_args()

recs = subprocess.run([a.host_bin, "--emit", str(a.cases)], capture_output=True, check=True).stdout
assert len(recs) == O.REC * a.cases
st = O.setup(a.vendor_ko, False)
covered, base = O.stock_hooks(st, a.vendor_ko)
out = []
for k in range(a.cases):
    st.div0 = False
    rs = O.run(st, recs[k * O.REC:(k + 1) * O.REC])
    if rs[0] == "STOP": sys.exit("case %d: stock stopped: %s" % (k, rs))
    out.append("-" if st.div0 else "%016x" % O.fnv(rs[0]))
a.output.write_text("".join(x + "\n" for x in out))
allins = set()
for lo, sz in O.RANGES: allins |= set(range(base + lo, base + lo + sz, 4))
covered |= {base + u for u in O.UNREACH}
print("gen_t40_wdr_deghost_1554: %d cases (%d vendor-undefined), stock coverage %d/%d" %
      (a.cases, out.count("-"), len(allins & covered), len(allins)))
