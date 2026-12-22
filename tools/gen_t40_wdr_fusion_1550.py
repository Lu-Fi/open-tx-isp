#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
"""gen_t40_wdr_fusion_1550.py --vendor-ko <stock tx-isp-t40.ko> --host-bin <tests/t40_wdr_fusion_1550 host> [--cases 1500]
openimp #1550: runs the unmodified vendor Tiziano_wdr_fusion_fpga (b311092b 0x3a92c, with its own get_lum_s,
interplate, log2, paixu, exptime_update) in Unicorn on the input records `host --emit N` writes and stores per
case the FNV-1a 64 hash of the WDR record and the fusion globals in tests/t40_wdr_fusion_1550/expected.txt
("-" = a div/divu with a zero divisor or INT_MIN / -1 in the fusion or its helpers: vendor-undefined).
kmem_cache_alloc: 512 bytes filled 0xe7.  No vendor bytes go into the file."""
import argparse, os, re, struct, subprocess, sys
from pathlib import Path
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "ko_emu"))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
import unicorn.mips_const as MC

root = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument("--vendor-ko", required=True); ap.add_argument("--host-bin", required=True)
ap.add_argument("--cases", type=int, default=1500)
ap.add_argument("--output", type=Path, default=root / "tests/t40_wdr_fusion_1550/expected.txt")
a = ap.parse_args()

REC, RSZ = 13980, 14008
GL = (("fix_y_tmp", 13980, 10), ("thr_maxvalue_tmp", 13990, 2), ("ev_change_switch", 13992, 2), ("ev_last_switch", 13994, 2),
      ("maxvalue_16bit_tmp", 13996, 2), ("frameSum_fix_y", 13998, 1), ("frameSum", 13999, 1), ("wdr_fus_par01_tmp", 14000, 8))
OUTG = (("fix_y_tmp", 10), ("frameSum_fix_y", 1), ("thr_maxvalue_tmp", 2), ("ev_change_switch", 2), ("ev_last_switch", 2),
        ("frameSum", 1), ("wdr_fus_par01_tmp", 8), ("maxvalue_16bit_tmp", 2))
OD = os.environ.get("MIPS_OBJDUMP") or (sorted(__import__("glob").glob("/mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump")) or ["mipsel-linux-objdump"])[0]  # no fixed build dir (#1764)
recs = subprocess.run([a.host_bin, "--emit", str(a.cases)], capture_output=True, check=True).stdout
assert len(recs) == RSZ * a.cases

e = KoEmu(a.vendor_ko, max_insns=3_000_000)
def kmalloc(e):
    p = e.alloc(512); e.write(p, b"\xe7" * 512); return p
for nm, f in (("kmem_cache_alloc", kmalloc), ("kfree", lambda e: 0)):
    e.hle[nm] = f
fn = e.addr("Tiziano_wdr_fusion_fpga")
lo, hi = 0x39c50, 0x3a92c + 0x2d20     # paixu.part.0 .. end of the fusion (helpers + fusion)
dis = subprocess.run([OD, "-d", "--no-show-raw-insn", "--start-address=%#x" % lo, "--stop-address=%#x" % hi, a.vendor_ko],
                     capture_output=True, text=True).stdout
divs = {}
for m in re.finditer(r"^\s+([0-9a-f]+):\s+(div|divu)\s+zero,(\w+),(\w+)", dis, re.M):
    divs[fn + int(m.group(1), 16) - 0x3a92c] = (m.group(2) == "div", getattr(MC, "UC_MIPS_REG_" + m.group(3).upper()),
                                                getattr(MC, "UC_MIPS_REG_" + m.group(4).upper()))
if len(divs) < 50: sys.exit("objdump: only %d div sites" % len(divs))
undef = [False]
def dh(uc, addr, size, ud):
    d = divs.get(addr)
    if d:
        n, q = uc.reg_read(d[1]), uc.reg_read(d[2])
        if q == 0 or (d[0] and n == 0x80000000 and q == 0xffffffff): undef[0] = True
for ad in divs: e.uc.hook_add(UC_HOOK_CODE, dh, begin=ad, end=ad)
rec = e.alloc(REC + 64); heap0 = e.heap_ptr


def fnv(parts):
    h = 0xcbf29ce484222325
    for b in parts:
        for x in b: h = ((h ^ x) * 0x100000001b3) & 0xffffffffffffffff
    return h


out, nund = [], 0
for k in range(a.cases):
    r = recs[k * RSZ:(k + 1) * RSZ]
    e.write(rec, r[:REC])
    for g, o, n in GL: e.write(e.addr(g), r[o:o + n])
    e.heap_ptr = heap0; undef[0] = False
    res = e.call("Tiziano_wdr_fusion_fpga", rec)
    if res.stop or e.unmapped: sys.exit("case %d: vendor stopped %s %s" % (k, res.stop, e.unmapped))
    if undef[0]:
        out.append("-"); nund += 1; continue
    out.append("%016x" % fnv([e.read(rec, REC)] + [e.read(e.addr(g), n) for g, n in OUTG]))
a.output.write_text("".join(x + "\n" for x in out))
print("gen_t40_wdr_fusion_1550: %d cases, %d vendor-undefined -> %s" % (a.cases, nund, a.output))
