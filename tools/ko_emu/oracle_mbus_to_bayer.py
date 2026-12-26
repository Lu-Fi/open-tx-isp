#!/usr/bin/env python3
"""oracle_mbus_to_bayer.py REF NEW [--ref-sym S] [--new-sym S] [--skip LO-HI]

openimp #539: isp_mbus_to_bayer (media-bus code -> depth << 16 | colour order) of two MIPS objects in Unicorn,
exhaustively.  REF = the vendor ko or the object built from the lifted code, NEW = the object of this tree.
Every code 0x4f00..0x54ff plus 500 random 32-bit codes: the return value (v0) and every isp_printf call
(level, source line a3, stack line, the printed code) must be equal.  --skip LO-HI leaves out a code range where
NEW differs from REF on purpose (none since openimp #1668: T41 rejects 0x520c..0x5213 like the vendor ko).
Exit 0 = all equal.  Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A3, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_SP, UC_MIPS_REG_V0

ap = argparse.ArgumentParser(); ap.add_argument("ref"); ap.add_argument("new")
ap.add_argument("--ref-sym"); ap.add_argument("--new-sym"); ap.add_argument("--skip"); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()


def load(path, want):
    e = KoEmu(path)
    names = [want] if want else [n for n in e.symaddr if n.startswith("isp_mbus_to_bayer") and "@" not in n]
    if len(names) != 1 or names[0] not in e.symaddr: sys.exit("%s: isp_mbus_to_bayer symbol not unique: %s" % (path, names))
    e.log = []
    def trap(uc, addr, size, ud):
        sp = uc.reg_read(UC_MIPS_REG_SP)
        e.log.append((uc.reg_read(UC_MIPS_REG_A0), uc.reg_read(UC_MIPS_REG_A3)) + struct.unpack("<2I", bytes(uc.mem_read(sp + 20, 8))))
        uc.reg_write(UC_MIPS_REG_V0, 0); uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))
    ad = e.addr("isp_printf"); e.uc.hook_add(UC_HOOK_CODE, trap, begin=ad, end=ad)
    e.buf = e.alloc(16); e.fn = names[0]
    return e


def run(e, code):
    e.write(e.buf, struct.pack("<I", code)); del e.log[:]
    r = e.call(e.fn, e.buf, 0, 0)
    if r.stop: sys.exit("%s(%#x) stopped: %s" % (e.fn, code, r.stop))
    return (r.v0 & 0xffffffff, tuple(e.log))


R = load(a.ref, a.ref_sym); N = load(a.new, a.new_sym)
skip = tuple(int(x, 0) for x in a.skip.split("-")) if a.skip else None
rnd = random.Random(a.seed)
codes = list(range(0x4f00, 0x5500)) + [rnd.getrandbits(32) for _ in range(500)]
bad = n = ok_codes = 0
for c in codes:
    if skip and skip[0] <= c <= skip[1]: continue
    x, y = run(R, c), run(N, c); n += 1
    ok_codes += not y[1]
    if x != y:
        bad += 1
        if bad <= 6: print("code %#x: ref %#x %s new %#x %s" % (c, x[0], x[1], y[0], y[1]))
print("oracle_mbus_to_bayer: %s vs %s: %d codes (%d handled without a message), %d mismatches" % (R.fn, N.fn, n, ok_codes, bad))
sys.exit(1 if bad or ok_codes < 48 else 0)
