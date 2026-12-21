#!/usr/bin/env python3
"""Cross-SoC BCSH hue oracles (openimp #1623/#1624 class: the hue input was never varied in the old oracles).

  oracle_xsoc_hue.py mchs <vendor.ko> <open.o>   T10/T20/T30 matrix_compute_hue_saturation, angles -400..799 + random
  oracle_xsoc_hue.py t32  <vendor.ko> <wrap.o>   T32/T33 tisp_bcsh_adjust_hue vs t32_bcsh_hue (hue 0..255 + random)
  oracle_xsoc_hue.py t40  <vendor.ko> <wrap.o>   T40 tisp_bcsh_Tccm_RGBYUV vs the wrapper (hue 0..180, the reachable range)
  oracle_xsoc_hue.py t41  <vendor.ko> <wrap.o>   T41 tisp_bcsh_H_adjust vs the wrapper (hue 0..255)

Both objects run in Unicorn (ko_emu.KoEmu) on the same random inputs; prints "<fn>: N mismatches in M cases", exit 1 if N > 0.
"""
import os, random, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu  # noqa: E402


def mchs(V, O, n):
    fn = "matrix_compute_hue_saturation"
    rnd = random.Random(1623)
    angles = list(range(-400, 800)) + [rnd.randint(0, 0xffffffff) for _ in range(800)]
    bad = 0
    for ang in angles:
        outs = []
        for e in (V, O):
            e.heap_reset(); po = e.alloc(64, b"\x55" * 64)
            r = e.call(fn, ang & 0xffffffff, po)
            outs.append((e.read(po, 64), r.v0 == po, r.stop))
        if outs[0] != outs[1]:
            bad += 1
            if bad <= 3: print(ang, outs[0][0][:24].hex(), outs[1][0][:24].hex(), outs[0][1:], outs[1][1:])
    return fn, bad, len(angles)


def t32(V, O, n):
    rnd = random.Random(1623); bad = 0
    def mat(big): return [rnd.randint(-(1 << 17), 1 << 17) if big else rnd.randint(-4096, 4096) for _ in range(9)]
    for c in range(n):
        h = c if c < 256 else rnd.randint(0, 0xffffffff)
        ccm, m1, m2 = mat(c % 5 == 0), mat(c % 3 == 0), mat(c % 3 == 0)
        if c % 4 == 1: m1 = [65536 if i % 4 == 0 else 0 for i in range(9)]
        outs = []
        for e, side in ((V, 0), (O, 1)):
            e.heap_reset()
            pc = e.alloc(36, struct.pack("<9i", *ccm)); po = e.alloc(64, b"\x55" * 64)
            if side == 0:
                st = m1 + [0, 0] + m2 + [0, 0]
                r = e.call("tisp_bcsh_adjust_hue", h, pc, po, 0, stack_args=[x & 0xffffffff for x in st])
            else:
                p1 = e.alloc(36, struct.pack("<9i", *m1)); p2 = e.alloc(36, struct.pack("<9i", *m2))
                r = e.call("hue_wrap", h, pc, p1, p2, stack_args=[po])
            outs.append((e.read(po, 64), r.stop))
        if outs[0] != outs[1]:
            bad += 1
            if bad <= 3: print(c, h & 0xff, struct.unpack("<9i", outs[0][0][:36]), outs[0][1], struct.unpack("<9i", outs[1][0][:36]), outs[1][1])
    return "tisp_bcsh_adjust_hue", bad, n


def t41(V, O, n):
    bss = [V.secbase[i] for i, nm in V.secname.items() if nm == ".bss"][0]
    rnd = random.Random(1623); bad = 0
    def mat(lim): return [rnd.randint(-lim, lim) for _ in range(9)]
    for c in range(n):
        h = c if c < 256 else rnd.randint(0, 255)
        fwd, inv = mat(65536 if c % 2 else 262144), mat(65536 if c % 2 else 262144)
        m = mat(2048)
        outs = []
        # vendor state block s2 = *(bss + 17536); p = *s2; p[358] = 1; matrix s2+4, fwd +216, inv +260, hue +332
        V.heap_reset(); p = V.alloc(400, b"\0" * 400); V.write(p + 358, b"\1")
        st = V.alloc(400, b"\0" * 400); V.write(st, struct.pack("<I", p)); V.write(st + 4, struct.pack("<9h", *m))
        V.write(st + 216, struct.pack("<9i", *fwd)); V.write(st + 260, struct.pack("<9i", *inv)); V.write(st + 332, bytes([h]))
        V.write(bss + 17536, struct.pack("<I", st))
        r = V.call("tisp_bcsh_H_adjust", 0); outs.append((struct.unpack("<9i", V.read(st + 44, 36)), r.stop))
        O.heap_reset(); pf = O.alloc(36, struct.pack("<9i", *fwd)); pm = O.alloc(36, struct.pack("<9i", *m))
        pi = O.alloc(36, struct.pack("<9i", *inv)); po = O.alloc(36, b"\x55" * 36)
        r = O.call("h_wrap", pf, pm, pi, h, stack_args=[po]); outs.append((struct.unpack("<9i", O.read(po, 36)), r.stop))
        if outs[0] != outs[1]:
            bad += 1
            if bad <= 3: print(c, h, outs[0], outs[1])
    return "tisp_bcsh_H_adjust", bad, n


def t40(Vko, Oo, n):
    from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3
    V = KoEmu(Vko)
    def via(e):
        r = V.call("fix_point_mult2_32", *[e.get_reg(x) for x in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)])
        return (r.v0, r.v1)
    O = KoEmu(Oo, hle={"fix_point_mult2_32": via})   # the open wrapper calls the vendor multiply through the emulator
    rnd = random.Random(1623); bad = 0
    def mat(lim): return [rnd.randint(-lim, lim) & 0xffffffff for _ in range(9)]
    for c in range(n):
        h = c % 181 if c < 362 else rnd.randint(0, 180)   # >180 is unreachable (the setter clamps to 120)
        m, cc, mi = mat(70000), mat(8192 if c % 3 else 1 << 27), mat(70000)
        outs = []
        for e, fn in ((V, "tisp_bcsh_Tccm_RGBYUV"), (O, "r_wrap")):
            e.heap_reset(); po = e.alloc(36, b"\x55" * 36); a = [e.alloc(36, struct.pack("<9I", *x)) for x in (m, cc, mi)]
            r = e.call(fn, po, *a, stack_args=[h]); outs.append((e.read(po, 36), r.stop))
        if outs[0] != outs[1]:
            bad += 1
            if bad <= 3: print(c, h, struct.unpack("<9i", outs[0][0]), outs[0][1], struct.unpack("<9i", outs[1][0]), outs[1][1])
    return "tisp_bcsh_Tccm_RGBYUV", bad, n


def main():
    if len(sys.argv) < 4 or sys.argv[1] not in ("mchs", "t32", "t40", "t41"):
        sys.exit(__doc__)
    kind, vko, oo = sys.argv[1:4]
    n = int(sys.argv[4]) if len(sys.argv) > 4 else 1000
    if kind == "t40":
        fn, bad, tot = t40(vko, oo, n)
    else:
        fn, bad, tot = {"mchs": mchs, "t32": t32, "t41": t41}[kind](KoEmu(vko), KoEmu(oo), n)
    print("%s: %d mismatches in %d cases" % (fn, bad, tot))
    sys.exit(1 if bad else 0)


main()
