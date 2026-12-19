#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
"""gen_t40_wdr_main_1542.py --vendor-ko <stock tx-isp-t40.ko> --host-bin <tests/t40_wdr_main_1542 host> [--cases 2000]
openimp #1542 / #1551: runs the unmodified vendor tisp_wdr_main_process (b311092b 0x40f7c) and the short-frame stores
tisp_wdr_main_short_ev_update / _tgain_update (0x39d14 / 0x39d68) in Unicorn on the records `host --emit N` writes,
callees trapped like tests/t40_wdr_main_1542/host.c (deghost writes the record's 24 result bytes at used + 0x3a),
and stores per case the FNV-1a 64 hash of the outputs in tests/t40_wdr_main_1542/expected.txt.  No vendor bytes go
into the file."""
import argparse, os, struct, subprocess, sys
from pathlib import Path
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "ko_emu"))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
import unicorn.mips_const as MC

root = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument("--vendor-ko", required=True); ap.add_argument("--host-bin", required=True)
ap.add_argument("--cases", type=int, default=2000)
ap.add_argument("--output", type=Path, default=root / "tests/t40_wdr_main_1542/expected.txt")
a = ap.parse_args()
TOOL, USED, RSZ = 2668, 13980, 16740
recs = subprocess.run([a.host_bin, "--emit", str(a.cases)], capture_output=True, check=True).stdout
assert len(recs) == RSZ * a.cases
e = KoEmu(a.vendor_ko, max_insns=200000)
tool, used = e.alloc(TOOL), e.alloc(USED)
e.write(e.addr("main_wdr_tool_para"), struct.pack("<I", tool)); e.write(e.addr("main_wdr_used_para"), struct.pack("<I", used))
st = {"dg": b"", "calls": []}
def deghost(e): st["calls"].append(0x10 | (e.get_reg(MC.UC_MIPS_REG_A0) == used)); e.write(used + 0x3a, st["dg"]); return 0
def fusion(e): st["calls"].append(0x20 | (e.get_reg(MC.UC_MIPS_REG_A0) == used)); return 0
def softout(e): st["calls"].append(0x30 | e.get_reg(MC.UC_MIPS_REG_A0)); return 0
at = {e.symaddr[n]: f for n, f in (("Tiziano_wdr_deghost_fpga", deghost), ("Tiziano_wdr_fusion_fpga", fusion),
                                    ("tisp_wdr_softout_reg_refresh", softout))}
def hook(uc, addr, size, ud):
    f = at.get(addr)
    if f: v = f(e); e.set_reg(MC.UC_MIPS_REG_V0, v); e.set_reg(MC.UC_MIPS_REG_PC, e.get_reg(MC.UC_MIPS_REG_RA))
for ad in at: e.uc.hook_add(UC_HOOK_CODE, hook, begin=ad, end=ad)


def fnv(parts):
    h = 0xcbf29ce484222325
    for b in parts:
        for x in b: h = ((h ^ x) * 0x100000001b3) & 0xffffffffffffffff
    return h


out = []
for k in range(a.cases):
    r = recs[k * RSZ:(k + 1) * RSZ]
    o = TOOL + USED
    e.write(tool, r[:TOOL]); e.write(used, r[TOOL:o]); st["dg"] = r[o:o + 24]; st["calls"] = []
    frm, = struct.unpack_from("<I", r, o + 24)
    evs, evl, tg = r[o + 28:o + 44], r[o + 44:o + 60], r[o + 60:o + 76]
    cnt, lo, hi = struct.unpack_from("<3I", r, o + 76)
    evch, deg = r[o + 88], r[o + 89]
    e.write(e.addr("wdr_frm_num"), struct.pack("<I", frm)); e.write(e.addr("wdr_ev_changed"), bytes([evch]))
    e.write(e.addr("ev_wdr_s"), evs); e.write(e.addr("ev_wdr_l"), evl); e.write(e.addr("tgain_wdr_s"), tg)
    e.write(e.addr("wdr_cnt"), struct.pack("<I", cnt)); e.write(e.addr("deghost_en"), bytes([deg]))
    res = e.call("tisp_wdr_main_process")
    if res.stop or e.unmapped: sys.exit("case %d: vendor stopped %s %s" % (k, res.stop, e.unmapped))
    parts = [struct.pack("<I", res.v0), e.read(tool, TOOL), e.read(used, USED), e.read(e.addr("wdr_frm_num"), 4),
             e.read(e.addr("wdr_ev_changed"), 1), e.read(e.addr("ev_wdr_s"), 16), e.read(e.addr("ev_wdr_l"), 16),
             e.read(e.addr("tgain_wdr_s"), 16), e.read(e.addr("wdr_cnt"), 4), e.read(e.addr("deghost_en"), 1),
             bytes(st["calls"] + [0] * (16 - len(st["calls"])))]
    e.call("tisp_wdr_main_short_ev_update", lo, hi); e.call("tisp_wdr_main_short_tgain_update", hi, lo)
    parts += [e.read(e.addr("ev_wdr_s"), 16), e.read(e.addr("tgain_wdr_s"), 16)]
    out.append("%016x" % fnv(parts))
a.output.write_text("".join(x + "\n" for x in out))
print("gen_t40_wdr_main_1542: %d cases -> %s" % (a.cases, a.output))
