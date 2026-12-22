#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
"""gen_t41_wdr_deghost_1427.py --vendor-ko <stock tx-isp-t41.ko> --host-bin <tests/t41_wdr_deghost_1427 host> [--cases 2000]
openimp #1427: runs the unmodified vendor Tiziano_wdr_deghost_fpga (a7149dfe 0x39e74, with its own
tisp_wdr_exptime_update, tisp_wdr_degweight_ev, tisp_wdr_getVar, tisp_wdr_interplate) in Unicorn on the input
records `host --emit N` writes and stores per case the FNV-1a 64 hash of par, ext, hw, work, the kmalloc sizes
(u16 each) and the kfree order (u8 allocation index each) in tests/t41_wdr_deghost_1427/expected.txt
("-" = a div/divu with a zero divisor: vendor-undefined, the host would trap).  kmalloc: requested bytes 0xe7.
No vendor bytes go into the file."""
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
ap.add_argument("--output", type=Path, default=root / "tests/t41_wdr_deghost_1427/expected.txt")
a = ap.parse_args()

PAR, EXT, HW, WORK, TAIL = 0x72c, 0x70, 0x40c, 0x27d8, 16
RSZ = PAR + EXT + HW + WORK + TAIL + 2
OD = os.environ.get("MIPS_OBJDUMP") or (sorted(__import__("glob").glob("/mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump")) or ["mipsel-linux-objdump"])[0]  # no fixed build dir (#1764)
recs = subprocess.run([a.host_bin, "--emit", str(a.cases)], capture_output=True, check=True).stdout
assert len(recs) == RSZ * a.cases

e = KoEmu(a.vendor_ko, max_insns=40_000_000, hooks=False)
e.uc.hook_add(UC_HOOK_CODE, e._on_code, begin=ko_emu.STUB, end=ko_emu.STUB + 0x10 * (len(e.stubs) + 2))
e.uc.hook_add(UC_HOOK_MEM_READ_UNMAPPED | UC_HOOK_MEM_WRITE_UNMAPPED, e._on_unmapped)
log = []; allocs = []
def kmalloc(e):
    n = e.get_reg(MC.UC_MIPS_REG_A0); p = e.alloc(max(n, 16)); e.write(p, b"\xe7" * n)
    allocs.append(p); log.append(("m", n)); return p
def kfree(e):
    p = e.get_reg(MC.UC_MIPS_REG_A0); log.append(("f", allocs.index(p) if p in allocs else 0xff)); return 0
for nm, f in (("private_kmalloc", kmalloc), ("__kmalloc", kmalloc), ("kfree", kfree), ("private_kfree", kfree)):
    if nm in e.symaddr and nm not in e.stubs:     # defined in the module: trap at its entry
        def th(uc, addr, size, ud, f=f):
            v = f(e); e.set_reg(MC.UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(MC.UC_MIPS_REG_PC, e.get_reg(MC.UC_MIPS_REG_RA))
        e.uc.hook_add(UC_HOOK_CODE, th, begin=e.symaddr[nm], end=e.symaddr[nm])
    elif nm in e.stubs:
        e.hle[nm] = f
divs = {}
for name, va, sz in (("Tiziano_wdr_deghost_fpga", 0x39e74, 0xa9c), ("tisp_wdr_getVar", 0x378bc, 0xd4),
                     ("tisp_wdr_degweight_ev", 0x37174, 0x130), ("tisp_wdr_interplate", 0x370bc, 0x2c)):
    fa = e.addr(name)
    dis = subprocess.run([OD, "-d", "--no-show-raw-insn", "--start-address=%#x" % va, "--stop-address=%#x" % (va + sz),
                          a.vendor_ko], capture_output=True, text=True).stdout
    for m in re.finditer(r"^\s+([0-9a-f]+):\s+(div|divu)\s+zero,(\w+),(\w+)", dis, re.M):
        divs[fa + int(m.group(1), 16) - va] = getattr(MC, "UC_MIPS_REG_" + m.group(4).upper())
assert len(divs) >= 8
div0 = [False]
def dh(uc, addr, size, ud):
    if uc.reg_read(divs[addr]) == 0: div0[0] = True
for ad in divs: e.uc.hook_add(UC_HOOK_CODE, dh, begin=ad, end=ad)
rec = e.alloc(0x1c); blk = [e.alloc(n + TAIL) for n in (PAR, EXT, HW, WORK)]
e.write(rec + 12, struct.pack("<4I", *blk)); e.write(e.addr("wdr_info"), struct.pack("<2I", rec, rec))
heap0 = e.heap_ptr


def fnv(h, b):
    for x in b: h = ((h ^ x) * 0x100000001b3) & 0xffffffffffffffff
    return h


out = []
for k in range(a.cases):
    r = recs[k * RSZ:(k + 1) * RSZ]; o = 0; parts = []
    for n in (PAR, EXT, HW, WORK + TAIL): parts.append(r[o:o + n]); o += n
    frm, ch = r[o], r[o + 1]
    e.heap_ptr = heap0; log.clear(); allocs.clear(); div0[0] = False
    for b, d in zip(blk, parts): e.write(b, d)
    e.write(e.addr("wdr_frm_num"), bytes([frm]))
    res = e.call("Tiziano_wdr_deghost_fpga", ch)
    if res.stop or e.unmapped: sys.exit("case %d: vendor stop %s" % (k, res.stop))
    if div0[0]: out.append("-"); continue
    h = 0xcbf29ce484222325
    for b, n in zip(blk, (PAR, EXT, HW, WORK)): h = fnv(h, e.read(b, n))
    for t, v in log:
        if t == "m": h = fnv(h, struct.pack("<H", v & 0xffff))
    for t, v in log:
        if t == "f": h = fnv(h, bytes([v & 0xff]))
    out.append("%016x" % h)
a.output.write_text("\n".join(out) + "\n")
print("gen_t41_wdr_deghost_1427: %d cases, %d vendor-undefined -> %s" % (a.cases, out.count("-"), a.output))
