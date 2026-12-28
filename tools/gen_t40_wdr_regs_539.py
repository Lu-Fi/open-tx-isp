#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
"""gen_t40_wdr_regs_539.py --vendor-ko <stock tx-isp-t40.ko> --host-bin <tests/t40_wdr_regs_539 host> [--cases 600]
openimp #539 / #1693: runs the unmodified vendor tisp_wdr_default_reg_refresh / tisp_wdr_direct_reg_refresh /
tisp_wdr_softout_reg_refresh / tisp_wdr_param_array_get / _set (b311092b 0x3e228 / 0x3e618 / 0x3e98c / 0x42340 / 0x42e98) in Unicorn on the records `host --emit N` writes,
for channel 0 and 1 on one state, system_reg_write trapped and logged like tests/t40_wdr_regs_539/host.c, and stores
per case the FNV-1a 64 hash of the outputs in tests/t40_wdr_regs_539/expected.txt.  No vendor bytes go into the file."""
import argparse, os, struct, subprocess, sys
from pathlib import Path
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "ko_emu"))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
import unicorn.mips_const as MC

root = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument("--vendor-ko", required=True); ap.add_argument("--host-bin", required=True)
ap.add_argument("--cases", type=int, default=600)
ap.add_argument("--output", type=Path, default=root / "tests/t40_wdr_regs_539/expected.txt")
a = ap.parse_args()
TOOL, USED, RSZ = 2668, 13980, 33312
BLK = TOOL + USED
recs = subprocess.run([a.host_bin, "--emit", str(a.cases)], capture_output=True, check=True).stdout
assert len(recs) == RSZ * a.cases
e = KoEmu(a.vendor_ko, max_insns=400000)
blk = [e.alloc(BLK), e.alloc(BLK)]
for n, p in (("main_wdr_tool_para", blk[0]), ("main_wdr_used_para", blk[0] + TOOL),
             ("seco_wdr_tool_para", blk[1]), ("seco_wdr_used_para", blk[1] + TOOL)):
    e.write(e.addr(n), struct.pack("<I", p))
log = []
def hook(uc, addr, size, ud):
    log.append((e.get_reg(MC.UC_MIPS_REG_A0), e.get_reg(MC.UC_MIPS_REG_A1)))
    e.set_reg(MC.UC_MIPS_REG_V0, 0); e.set_reg(MC.UC_MIPS_REG_PC, e.get_reg(MC.UC_MIPS_REG_RA))
w = e.symaddr["system_reg_write"]
e.uc.hook_add(UC_HOOK_CODE, hook, begin=w, end=w)
FNS = ("tisp_wdr_default_reg_refresh", "tisp_wdr_direct_reg_refresh", "tisp_wdr_softout_reg_refresh",
       "tisp_wdr_param_array_get", "tisp_wdr_param_array_set")
dst, lenp = e.alloc(TOOL + 16), e.alloc(16)

out = []
for k in range(a.cases):
    r = recs[k * RSZ:(k + 1) * RSZ]
    e.write(blk[0], r[:BLK]); e.write(blk[1], r[BLK:2 * BLK])
    e.write(e.addr("deghost_en"), r[2 * BLK:2 * BLK + 4]); e.write(e.addr("wdr_lce_para"), r[2 * BLK + 4:2 * BLK + 16])
    h = 0xcbf29ce484222325
    for fi, fn in enumerate(FNS):
        for chan in (0, 1):
            del log[:]
            e.write(dst, b"\xa5" * (TOOL + 16)); e.write(lenp, b"\x5a" * 4)
            if fi == 4:     # setter: the other channel's bytes, deghost on or off, as in host.c
                s = bytearray(e.read(blk[chan ^ 1] + TOOL, TOOL)); s[1313] = r[2 * BLK + chan] & 1
                e.write(dst, bytes(s))
            res = e.call(fn, chan, dst, lenp)
            if res.stop or e.unmapped: sys.exit("case %d %s(%d): vendor stopped %s %s" % (k, fn, chan, res.stop, e.unmapped))
            parts = [struct.pack("<II", res.v0 if fi >= 2 else 0, len(log)), b"".join(struct.pack("<II", *x) for x in log),
                     e.read(blk[0], BLK), e.read(blk[1], BLK), e.read(e.addr("deghost_en"), 4), e.read(e.addr("wdr_lce_para"), 12)]
            if fi == 3: parts += [e.read(dst, TOOL + 16), e.read(lenp, 4)]
            for b in parts:
                for x in b: h = ((h ^ x) * 0x100000001b3) & 0xffffffffffffffff
    out.append("%016x" % h)
a.output.write_text("".join(x + "\n" for x in out))
print("gen_t40_wdr_regs_539: %d cases -> %s" % (a.cases, a.output))
