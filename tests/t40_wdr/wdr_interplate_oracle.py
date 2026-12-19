#!/usr/bin/env python3
"""T40 tisp_wdr_interplate (openimp #1043): vendor tx-isp-t40.ko function vs the open one, both emulated (Unicorn MIPS32 LE).
usage: wdr_interplate_oracle.py VENDOR_KO MIPSEL_GCC DRIVER_SRC [--n N] [--mutants]
Every input with x1 != x0 must give the identical result; x1 == x0 must give y0 (the vendor divides by zero there).
--mutants: one-token mutations of the open function must each be detected."""
import sys, os, re, random, subprocess, tempfile, struct
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_MIPS, UC_MODE_MIPS32, UC_MODE_LITTLE_ENDIAN, UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0, UC_MIPS_REG_SP, UC_MIPS_REG_RA, UC_MIPS_REG_PC

def vendor_code(ko):
    f = ELFFile(open(ko, "rb"))
    sym = next(s for s in f.get_section_by_name(".symtab").iter_symbols() if s.name == "tisp_wdr_interplate")
    sec = f.get_section(sym["st_shndx"])
    off = sym["st_value"]
    return sec.data()[off:off + sym["st_size"]]

def ours_code(cc, src, mutate=None):
    t = open(src).read()
    # the parameter names changed (494af7124); normalise them to arg1..arg5 so the mutants below still apply
    # (openimp #1555: this oracle was out of check-oracles and failed unseen)
    m = re.search(r"^int32_t tisp_wdr_interplate\(" + ", ".join([r"int32_t (\w+)"] * 5) + r"\)\n\{", t, re.M)
    i = m.start()
    j = t.index("\n}\n", i) + 3
    fn = t[i:j]
    for k, nm in enumerate(m.groups()):
        fn = re.sub(r"\b%s\b" % nm, "arg%d" % (k + 1), fn)
    if mutate:
        a, b = mutate
        assert a in fn, a
        fn = fn.replace(a, b, 1)
    with tempfile.TemporaryDirectory() as d:
        open(d + "/f.c", "w").write("#include <stdint.h>\n" + fn)
        subprocess.check_call([cc, "-O2", "-march=mips32r2", "-mno-abicalls", "-fno-pic", "-ffreestanding", "-mno-check-zero-division",
                               "-ffunction-sections", "-c", "-o", d + "/f.o", d + "/f.c"])
        f = ELFFile(open(d + "/f.o", "rb"))
        return f.get_section_by_name(".text.tisp_wdr_interplate").data()

def run(code, x0, x1, y0, y1, x):
    mu = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 + UC_MODE_LITTLE_ENDIAN)
    mu.mem_map(0x10000, 0x1000); mu.mem_map(0x20000, 0x2000)
    mu.mem_write(0x10000, code)
    sp = 0x21f00
    mu.mem_write(sp + 16, struct.pack("<I", x & 0xffffffff))
    for r, v in ((UC_MIPS_REG_A0, x0), (UC_MIPS_REG_A1, x1), (UC_MIPS_REG_A2, y0), (UC_MIPS_REG_A3, y1)):
        mu.reg_write(r, v & 0xffffffff)
    mu.reg_write(UC_MIPS_REG_SP, sp); mu.reg_write(UC_MIPS_REG_RA, 0x10800)
    mu.mem_write(0x10800, b"\x00" * 8)
    mu.emu_start(0x10000, 0x10800, count=200)
    v = mu.reg_read(UC_MIPS_REG_V0)
    return v - (1 << 32) if v >= 1 << 31 else v

def s32(v): return ((v + (1 << 31)) & 0xffffffff) - (1 << 31)

def inputs(n, rnd):
    edge = [0, 1, -1, 2, 3, 255, 256, 1023, 4095, 65535, 65536, 0x7fffffff, -0x80000000, 0x7ffffffe, -0x7fffffff, 1000, -1000]
    for a in edge:
        for b in edge:
            yield (a, b, 7, -9, 3)
    for _ in range(n):
        m = rnd.choice((16, 16, 32, 12))
        g = lambda: s32(rnd.getrandbits(m) - (1 << (m - 1)) if rnd.random() < 0.5 else rnd.getrandbits(m))
        x0 = g(); x1 = g() if rnd.random() < 0.9 else x0   # force x1 == x0 sometimes
        yield (x0, x1, g(), g(), g())
    for x0 in range(-3, 4):                                # dx 0, 1, negative, small, y negative
        for x1 in range(-3, 4):
            for y0, y1 in ((0, 100), (50, -50), (-7, -300)):
                for x in range(-4, 5): yield (x0, x1, y0, y1, x)

def compare(vend, ours, n, seed=1):
    rnd = random.Random(seed); cnt = same = zero = 0; bad = []
    for (x0, x1, y0, y1, x) in inputs(n, rnd):
        cnt += 1
        o = run(ours, x0, x1, y0, y1, x)
        if s32(x1 - x0) == 0:
            zero += 1
            if o != s32(y0): bad.append(("x1==x0", (x0, x1, y0, y1, x), o))
            continue
        v = run(vend, x0, x1, y0, y1, x)
        if v == o: same += 1
        else: bad.append(("diff", (x0, x1, y0, y1, x), v, o))
    return cnt, same, zero, bad

def main():
    ko, cc, src = sys.argv[1:4]
    n = int(sys.argv[sys.argv.index("--n") + 1]) if "--n" in sys.argv else 20000
    vend = vendor_code(ko)
    cnt, same, zero, bad = compare(vend, ours_code(cc, src), n)
    print("t40_wdr_interplate_oracle: %d inputs, %d equal to the vendor, %d with x1==x0 (-> y0), %d mismatches" % (cnt, same, zero, len(bad)))
    for b in bad[:5]: print("  ", b)
    if bad or same + zero != cnt: return 1
    if "--mutants" in sys.argv:
        muts = [("(uint32_t)(dx >> 1))", "(uint32_t)(dx >> 2))"), ("(uint32_t)(dx >> 1))", "(uint32_t)dx)"), ("(uint32_t)(num / dx) + (uint32_t)arg3", "(uint32_t)(num / dx) - (uint32_t)arg3"), ("(uint32_t)arg5 - (uint32_t)arg1", "(uint32_t)arg5"),
                ("(uint32_t)arg4 - (uint32_t)arg3)", "(uint32_t)arg4)"), ("num / dx", "num / (dx >> 1 ? dx >> 1 : 1)"), ("return arg3;", "return 0;"),
                ("if (dx == 0)", "if (dx == 1)"), ("if (dx == 0)\n        return arg3;", ""), ("int32_t dx = (int32_t)((uint32_t)arg2 - (uint32_t)arg1);", "int32_t dx = (int32_t)((uint32_t)arg1 - (uint32_t)arg2);")]
        for a, b in muts:
            try:
                m = ours_code(cc, src, (a, b))
                r = compare(vend, m, 2000)
            except Exception as e:      # a crashing mutant counts as detected
                continue
            if not r[3]: print("t40_wdr_interplate_oracle: mutant SURVIVED: %s => %s" % (a, b)); return 1
        print("t40_wdr_interplate_oracle: %d mutants detected" % len(muts))
    return 0
sys.exit(main())
