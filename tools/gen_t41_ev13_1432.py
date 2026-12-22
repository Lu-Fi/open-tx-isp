#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
"""gen_t41_ev13_1432.py --vendor-ko <stock tx-isp-t41.ko> --host-bin <tests/t41_ev13_1432 host> [--cases 2000]
openimp #1432: runs the unmodified vendor tisp_tmo_timeratio_curve_adjust / tisp_tmo_ev_interp /
tisp_tmo_detailen_ev_interp (a7149dfe 0x68640 / 0x682a0 / 0x67fd0, natively calling each other) in Unicorn on the
input records `host --emit N` writes and stores per case the FNV-1a 64 hash of the TMO block, the curve, the
runtime image and the timeratio_curve_adjust_flag byte in tests/t41_ev13_1432/expected.txt ("-" = a div/divu
with a zero divisor: vendor-undefined).  No vendor bytes go into the file."""
import argparse, os, re, struct, subprocess, sys
from pathlib import Path
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "ko_emu"))
import ko_emu
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_READ_UNMAPPED, UC_HOOK_MEM_WRITE_UNMAPPED
import unicorn.mips_const as MC

root = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument("--vendor-ko", required=True); ap.add_argument("--host-bin", required=True)
ap.add_argument("--cases", type=int, default=2000)
ap.add_argument("--output", type=Path, default=root / "tests/t41_ev13_1432/expected.txt")
a = ap.parse_args()

TPAR, TOUT, TRT = 6044, 402, 790
RSZ = TPAR + TOUT + TRT + 28
FNS = ("tisp_tmo_timeratio_curve_adjust", "tisp_tmo_ev_interp", "tisp_tmo_detailen_ev_interp")
OD = os.environ.get("MIPS_OBJDUMP") or (sorted(__import__("glob").glob("/mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump")) or ["mipsel-linux-objdump"])[0]  # no fixed build dir (#1764)
recs = subprocess.run([a.host_bin, "--emit", str(a.cases)], capture_output=True, check=True).stdout
assert len(recs) == RSZ * a.cases

e = KoEmu(a.vendor_ko, max_insns=5_000_000, hooks=False)
e.uc.hook_add(UC_HOOK_CODE, e._on_code, begin=ko_emu.STUB, end=ko_emu.STUB + 0x10 * (len(e.stubs) + 2))
e.uc.hook_add(UC_HOOK_MEM_READ_UNMAPPED | UC_HOOK_MEM_WRITE_UNMAPPED, e._on_unmapped)
divs = {}
for name, va, sz in ((FNS[0], 0x68640, 0x308), (FNS[1], 0x682a0, 0x34c), (FNS[2], 0x67fd0, 0x2d0)):
    fa = e.addr(name)
    dis = subprocess.run([OD, "-d", "--no-show-raw-insn", "--start-address=%#x" % va, "--stop-address=%#x" % (va + sz),
                          a.vendor_ko], capture_output=True, text=True).stdout
    for m in re.finditer(r"^\s+([0-9a-f]+):\s+(div|divu)\s+zero,(\w+),(\w+)", dis, re.M):
        divs[fa + int(m.group(1), 16) - va] = getattr(MC, "UC_MIPS_REG_" + m.group(4).upper())
assert len(divs) >= 20
div0 = [False]
def dh(uc, addr, size, ud):
    if uc.reg_read(divs[addr]) == 0: div0[0] = True
for ad in divs: e.uc.hook_add(UC_HOOK_CODE, dh, begin=ad, end=ad)
trec = e.alloc(48); tpar = e.alloc(TPAR + 16); tout = e.alloc(TOUT + 16); trt = e.alloc(TRT + 16)
e.write(e.addr("tmo_info"), struct.pack("<2I", trec, trec))
flag = e.addr("timeratio_curve_adjust_flag")


def fnv(h, b):
    for x in b: h = ((h ^ x) * 0x100000001b3) & 0xffffffffffffffff
    return h


out = []
for k in range(a.cases):
    r = recs[k * RSZ:(k + 1) * RSZ]
    p, o, rt = r[:TPAR], r[TPAR:TPAR + TOUT], r[TPAR + TOUT:TPAR + TOUT + TRT]
    ev, force, ratio, mode, en = struct.unpack_from("<5I", r, TPAR + TOUT + TRT)
    lim, nsm, manual, fl, fn, ch = r[TPAR + TOUT + TRT + 20:TPAR + TOUT + TRT + 26]
    mg = struct.unpack_from("<H", r, TPAR + TOUT + TRT + 26)[0]
    e.write(tpar, p); e.write(tout, o); e.write(trt, rt)
    e.write(trec, struct.pack("<12I", tpar, tout, trt, 0, 0, 0, 0, 0, ev, force, 0, 0)); e.write(flag, bytes([fl]))
    div0[0] = False
    if fn == 0: res = e.call(FNS[0], ch, ratio, mode, en, stack_args=(lim, nsm, manual, mg))
    else: res = e.call(FNS[fn], ch)
    if res.stop or e.unmapped: sys.exit("case %d: vendor stop %s" % (k, res.stop))
    if div0[0]: out.append("-"); continue
    h = 0xcbf29ce484222325
    for ad, n in ((tpar, TPAR), (tout, TOUT), (trt, TRT), (flag, 1)): h = fnv(h, e.read(ad, n))
    out.append("%016x" % h)
a.output.write_text("\n".join(out) + "\n")
print("gen_t41_ev13_1432: %d cases, %d vendor-undefined -> %s" % (a.cases, out.count("-"), a.output))
