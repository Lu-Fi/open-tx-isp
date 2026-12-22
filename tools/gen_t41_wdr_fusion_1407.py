#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
"""gen_t41_wdr_fusion_1407.py --vendor-ko <stock tx-isp-t41.ko> --host-bin <tests/t41_wdr_fusion_1407 host> [--cases 2000]
openimp #1407: runs the unmodified vendor Tiziano_wdr_fusion_fpga (a7149dfe 0x37c20, with its own get_lum_s,
interplate, log2, paixu) in Unicorn on the input records `host --emit N` writes and stores per case the FNV-1a 64
hash of par, ext, hw, fix_y_tmp, thr_maxvalue_tmp, ev_last_switch, frameSum and the 8 TMO hook arguments in
tests/t41_wdr_fusion_1407/expected.txt ("-" = a div/divu with a zero divisor or INT_MIN / -1: vendor-undefined,
the host would trap).  kmalloc: 512 bytes, requested bytes 0xe7, rest 0.  No vendor bytes go into the file."""
import argparse, os, re, struct, subprocess, sys
from pathlib import Path
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "ko_emu"))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
import unicorn.mips_const as MC

root = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument("--vendor-ko", required=True); ap.add_argument("--host-bin", required=True)
ap.add_argument("--cases", type=int, default=2000)
ap.add_argument("--output", type=Path, default=root / "tests/t41_wdr_fusion_1407/expected.txt")
a = ap.parse_args()

PAR, EXT, HW, WORK, RSZ = 0x72c, 0x70, 0x40c, 0x27d8, 13214
OD = os.environ.get("MIPS_OBJDUMP") or (sorted(__import__("glob").glob("/mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump")) or ["mipsel-linux-objdump"])[0]  # no fixed build dir (#1764)
recs = subprocess.run([a.host_bin, "--emit", str(a.cases)], capture_output=True, check=True).stdout
assert len(recs) == RSZ * a.cases

e = KoEmu(a.vendor_ko, max_insns=3_000_000)
tmo = []
def kmalloc(e):
    n = e.get_reg(MC.UC_MIPS_REG_A0); p = e.alloc(512); e.write(p, b"\xe7" * min(n, 512) + bytes(512 - min(n, 512))); return p
def tmo_hook(e):
    sp = e.get_reg(MC.UC_MIPS_REG_SP)
    r = [e.get_reg(x) for x in (MC.UC_MIPS_REG_A0, MC.UC_MIPS_REG_A1, MC.UC_MIPS_REG_A2, MC.UC_MIPS_REG_A3)]
    r += list(struct.unpack("<4I", e.read(sp + 16, 16)))
    tmo[:] = [v & m for v, m in zip(r, (0xffffffff, 0xffff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xffff))]; return 0
for nm, f in (("private_kmalloc", kmalloc), ("__kmalloc", kmalloc), ("kfree", lambda e: 0), ("private_kfree", lambda e: 0),
              ("tisp_tmo_timeratio_curve_adjust", tmo_hook)):
    if nm in e.symaddr:     # defined in the module: trap at its entry
        def th(uc, addr, size, ud, f=f):
            v = f(e); e.set_reg(MC.UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(MC.UC_MIPS_REG_PC, e.get_reg(MC.UC_MIPS_REG_RA))
        e.uc.hook_add(UC_HOOK_CODE, th, begin=e.symaddr[nm], end=e.symaddr[nm])
    else:
        e.hle[nm] = f
fn = e.addr("Tiziano_wdr_fusion_fpga")
dis = subprocess.run([OD, "-d", "--no-show-raw-insn", "--start-address=0x37000", "--stop-address=0x39e74", a.vendor_ko],
                     capture_output=True, text=True).stdout
divs = {}
for m in re.finditer(r"^\s+([0-9a-f]+):\s+(div|divu)\s+zero,(\w+),(\w+)", dis, re.M):
    divs[fn + int(m.group(1), 16) - 0x37c20] = (m.group(2) == "div", getattr(MC, "UC_MIPS_REG_" + m.group(3).upper()),
                                                getattr(MC, "UC_MIPS_REG_" + m.group(4).upper()))
undef = [False]
def dh(uc, addr, size, ud):
    d = divs.get(addr)
    if d:
        n, q = uc.reg_read(d[1]), uc.reg_read(d[2])
        if q == 0 or (d[0] and n == 0x80000000 and q == 0xffffffff): undef[0] = True
for ad in divs: e.uc.hook_add(UC_HOOK_CODE, dh, begin=ad, end=ad)
rec = e.alloc(0x1c); blk = [e.alloc(n) for n in (PAR, EXT, HW, WORK)]
e.write(rec + 12, struct.pack("<4I", *blk)); e.write(e.addr("wdr_info"), struct.pack("<2I", rec, rec)); heap0 = e.heap_ptr


def fnv(parts):
    h = 0xcbf29ce484222325
    for b in parts:
        for x in b: h = ((h ^ x) * 0x100000001b3) & 0xffffffffffffffff
    return h


out, nund = [], 0
for k in range(a.cases):
    r = recs[k * RSZ:(k + 1) * RSZ]; o = 0
    for b, n in zip(blk, (PAR, EXT, HW, WORK)): e.write(b, r[o:o + n]); o += n
    e.write(e.addr("fix_y_tmp"), r[o:o + 10]); e.write(e.addr("thr_maxvalue_tmp"), r[o + 10:o + 12])
    e.write(e.addr("ev_last_switch"), r[o + 12:o + 14]); e.write(e.addr("frameSum"), r[o + 14:o + 15])
    e.write(e.addr("wdr_frm_num"), r[o + 15:o + 16]); e.write(e.addr("WDRMODE"), r[o + 16:o + 17])
    e.write(e.addr("FrameSize"), r[13202:13212]); ch = r[13212]
    e.heap_ptr = heap0; undef[0] = False; tmo[:] = [0] * 8
    res = e.call("Tiziano_wdr_fusion_fpga", ch)
    if res.stop or e.unmapped: sys.exit("case %d: vendor stopped %s %s" % (k, res.stop, e.unmapped))
    if undef[0]:
        out.append("-"); nund += 1; continue
    out.append("%016x" % fnv([e.read(b, n) for b, n in zip(blk[:3], (PAR, EXT, HW))] +
                             [e.read(e.addr(g), n) for g, n in (("fix_y_tmp", 10), ("thr_maxvalue_tmp", 2), ("ev_last_switch", 2), ("frameSum", 1))] +
                             [struct.pack("<8I", *tmo)]))
a.output.write_text("".join(x + "\n" for x in out))
print("gen_t41_wdr_fusion_1407: %d cases, %d vendor-undefined -> %s" % (a.cases, nund, a.output))
