#!/usr/bin/env python3
"""diff_t33_lscinit.py OEM.ko LSCINIT_EMU.o [--n 300] [--seed 11]

T33 LSC init (openimp #539): the vendor tx-isp-t33.ko tisp_lsc_init with all its callees (tisp_lsc_lut_valid_check,
tisp_lsc_malloc_info, tisp_lsc_interp_by_tgain, tisp_lsc_interp_by_ct with tisp_look_up_ct_list /
tisp_lsc_lut_update_by_strength / tisp_lsc_lut_update_by_distance, func_lsc_para_update, tisp_lsc_write_reg) and the
driver's init builder t33_lsc_init of driver/t32/tx_isp_t33_lsc.h (built into LSCINIT_EMU.o by
tests/t33_binoracle/build_emu.sh from tests/t33_binoracle/lscinit.c) run in Unicorn on the same random section 7,
CT tables, sensor size, gain and colour temperature.
Compared per case: the packed mesh table (0x6000 bytes), the register words (lsc_para words 7..48), the mesh
info (cells, stride, remainders, rows, cols, strengths, shift, valid), the table CTs, the six planes (cells used)
and the list 6 slots (the vendor's tisp_reg_write_t33 calls in the list mode, last store per slot, vs our list).
States: 1..8 CT tables, all four strength modes, distance on / off and with unordered knots, cell sizes that
are valid, that need the vendor's 80 x 80 fallback or that hit the 0x900-cell cap, plane values around the
strength floor, CTs on and around every zone edge.  Not in the states (no vendor result): a zone of width 0
(the vendor divides by 0, ours blends with factor 0) and a cell size 0.
Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0,  # noqa: E402
                                UC_MIPS_REG_V1, UC_MIPS_REG_PC, UC_MIPS_REG_RA)

ap = argparse.ArgumentParser(); ap.add_argument("oem"); ap.add_argument("our")
ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=11)
a = ap.parse_args(); rnd = random.Random(a.seed); M32 = 0xffffffff
SEC, TABLE, PLANE, LUT, TP_LSC, WORDS = 0x98, 0x3602, 0x1200, 0x6000, 17488, 0x31
REGS = []                       # the vendor's tisp_reg_write_t33 calls of one case: (block, slot, value)

ro, ru = [None], [None]


def mk_hle(ref):
    return {"isp_printf": lambda e: 0, "printk": lambda e: 0, "private_spin_lock_init": lambda e: 0,
            "private_vmalloc": lambda e: ref[0].alloc(e.get_reg(UC_MIPS_REG_A0), bytes(e.get_reg(UC_MIPS_REG_A0))),
            "private_kmalloc": lambda e: ref[0].alloc(e.get_reg(UC_MIPS_REG_A0), bytes(e.get_reg(UC_MIPS_REG_A0)))}


oem = KoEmu(a.oem, hle=mk_hle(ro), max_insns=80_000_000); ro[0] = oem
our = KoEmu(a.our, hle=mk_hle(ru), max_insns=80_000_000); ru[0] = our


def reg_write(e):
    REGS.append((e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2), e.get_reg(UC_MIPS_REG_A3)))
    return 0


# vendor module functions that need the register list engine / the irq table: stubs (the slot stores recorded)
HO = mk_hle(ro)
for nm, f in (("tisp_reg_write_t33", reg_write), ("tisp_rcfg_module_register", lambda e: 0),
              ("tisp_rcfg_get_dma_state", lambda e: 0), ("system_irq_func_set", lambda e: 0),
              ("private_vmalloc", HO["private_vmalloc"]), ("private_kmalloc", HO["private_kmalloc"]),
              ("private_spin_lock_init", lambda e: 0), ("isp_printf", lambda e: 0)):
    def mk(f):
        def _hook(uc, addr, size, ud):
            oem.set_reg(UC_MIPS_REG_V0, f(oem) & M32); oem.set_reg(UC_MIPS_REG_V1, 0)
            oem.set_reg(UC_MIPS_REG_PC, oem.get_reg(UC_MIPS_REG_RA))
        return _hook
    ad = oem.symaddr[nm]; oem.uc.hook_add(UC_HOOK_CODE, mk(f), None, ad, ad)
OS = {k: oem.symaddr[k] for k in ("lsc_para", "stLutInfo", "tparamsP", "lscCfgMode")}
US = {k: our.symaddr[k] for k in ("emu_m", "emu_v")}
FAIL = [0]


def w32(e, ad, v): e.write(ad, struct.pack("<I", v & M32))
def g32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]


def run(e, fn, *args, stack_args=()):
    r = e.call(fn, *args, stack_args=stack_args)
    if r.stop:
        raise SystemExit("emulation stopped in %s: %s (%s)" % (fn, r.stop, e.where(e.get_reg(UC_MIPS_REG_PC))))
    return r


SIZES = [(1920, 1080), (2560, 1440), (1280, 720), (2304, 1296), (640, 360), (2880, 1620), (1921, 1083), (3840, 2160)]
CELLS = [8, 16, 20, 24, 32, 32, 40, 48, 64, 64, 80, 100, 127, 255]


def mk_case():
    r = random.Random(rnd.getrandbits(32)); n = r.randint(1, 8)
    s = bytearray(r.randbytes(SEC)); s[0x94] = n
    s[4:8] = struct.pack("<I", r.choice([0, 1, 2, 3, 3, r.getrandbits(32)]))
    s[0x57] = r.choice([0, 0, 0, 1, r.getrandbits(8)])
    s[0x58] = r.choice(CELLS); s[0x59] = r.choice(CELLS)
    shift = r.choice([0, 0, 1, 2, 3, r.randrange(0, 12)]); s[0x5b] = shift
    for lo in (0x92, 0x55):                                             # the two ranges: widths around the slope's limit
        if r.random() < 0.6:
            s[lo] = r.randrange(0, 250); s[lo + 1] = s[lo] + r.choice([0, 1, 2, 3])
    k = sorted(r.sample(range(1, 5000), 8))                             # distance knots (rising, or not: no distance)
    if r.random() < 0.1:
        i = r.randrange(7); k[i + 1] = r.choice([k[i], k[i] - 1])
    struct.pack_into("<8H", s, 0x18, *k)
    while True:                                                         # table CTs and their hysteresis
        cts = sorted(r.sample(range(1500, 12000), n))
        hy = [r.randrange(0, 300) if r.random() < 0.85 else r.randrange(0, 4000) for _ in range(8)]
        if all(cts[i] + hy[i] != cts[i + 1] - hy[i + 1] for i in range(n - 1)):
            break
    struct.pack_into("<8H", s, 0x28, *hy)
    floor = 0x800 >> shift; style = r.choice(["real", "real", "floor", "low", "u16"])
    tab = bytearray()
    for t in range(n):
        if style == "real":
            v = [r.randrange(floor, 0x1000) for _ in range(3 * 0x900)]
        elif style == "floor":
            v = [r.randrange(max(floor - 1, 1), floor + 3) for _ in range(3 * 0x900)]
        elif style == "low":
            v = [r.randrange(floor, 0x1000) if r.random() < 0.999 else r.randrange(0, floor + 1) for _ in range(3 * 0x900)]
        else:
            v = [max(r.getrandbits(16), floor) for _ in range(3 * 0x900)]
        tab += struct.pack("<H", cts[t]) + struct.pack("<%dH" % len(v), *v)
    e = []                                                              # CTs on and around the zone edges
    for i in range(n):
        e += [cts[i] - hy[i], cts[i] + hy[i], cts[i]]
    ct = r.choice([r.choice(e) + r.choice([-1, 0, 1]), r.randrange(1000, 13000), r.getrandbits(16)]) & 0xffff
    gain = r.choice([0x10000, r.randrange(0x10000, 0x400000), r.getrandbits(32)])
    w, h = r.choice(SIZES)
    return bytes(s), bytes(tab), n, w, h, gain, ct, r.randbytes(1024), r.randbytes(LUT)


def case(i):
    sec, tab, n, w, h, gain, ct, noise, lutnoise = mk_case()
    oem.heap_reset(); our.heap_reset(); del REGS[:]
    # vendor: tparamsP[0] + 17488 the section, stLutInfo[0] word 5 the tables, the init parameters
    tp = oem.alloc(TP_LSC + SEC, bytes(TP_LSC) + sec); w32(oem, OS["tparamsP"], tp)
    li = oem.alloc(24, bytes(24)); vt = oem.alloc(len(tab), tab); w32(oem, li + 20, vt); w32(oem, OS["stLutInfo"], li)
    info = bytearray(noise); struct.pack_into("<HH", info, 12, w, h)
    struct.pack_into("<I", info, 976, ct); struct.pack_into("<I", info, 928, gain)
    pi = oem.alloc(len(info), info); oem.write(OS["lscCfgMode"], b"\x01"); w32(oem, OS["lsc_para"], 0)
    run(oem, "tisp_lsc_init", 0, pi)
    blk = g32(oem, OS["lsc_para"]); mi = g32(oem, blk + 8); vlut = g32(oem, blk + 16); phys = g32(oem, blk + 20)
    cells = g32(oem, mi)
    # ours
    us = our.alloc(SEC, sec); ut = our.alloc(len(tab), tab); ul = our.alloc(LUT, lutnoise); ulist = our.alloc(0x1000, bytes(0x1000))
    par = our.alloc(24, struct.pack("<6I", len(tab), h, w, gain, ct, phys))
    r = run(our, "emu_init", us, ut, par, ul, stack_args=(ulist,))
    um = US["emu_m"]; bad = []

    def diff(nm, vo, vu):
        if vo != vu:
            j = next(k for k in range(min(len(vo), len(vu))) if vo[k] != vu[k])
            bad.append("%s: %d bytes differ, first +%#x oem %02x our %02x" % (
                nm, sum(1 for k in range(len(vo)) if vo[k] != vu[k]), j, vo[j], vu[j]))
    diff("mesh table", oem.read(vlut, LUT), our.read(ul, LUT))
    diff("register words", oem.read(blk + 28, 4 * (WORDS - 7)), our.read(US["emu_v"] + 28, 4 * (WORDS - 7)))
    m_o = oem.read(mi, 12) + oem.read(mi + 0x10, 1) + oem.read(mi + 0x12, 4)    # cells .. cols, strengths, shift, valid
    diff("mesh info", m_o, our.read(um, 17))
    diff("table CTs", oem.read(g32(oem, mi + 0x18), 2 * n), our.read(um + 18, 2 * n))
    for k in range(6):
        diff("plane %d" % k, oem.read(g32(oem, mi + 0x1c + 4 * k), 2 * cells), our.read(um + 34 + k * PLANE, 2 * cells))
    slot = {}
    for b, sl, v in REGS:
        if b != 6 or sl > 17:
            bad.append("vendor store outside list 6: block %d slot %#x" % (b, sl))
        slot[sl] = v
    lw = struct.unpack("<19I", our.read(ulist, 76))
    if r.v0 != lw[0] or not lw[0] or lw[0] > 0x400:
        bad.append("our list length %d, return %d" % (lw[0], r.v0))
    d = ["slot %d oem %08x our %08x" % (k, slot.get(k, 0), lw[k + 1]) for k in range(18) if k not in (0, 2, 13) and slot.get(k, 0) != lw[k + 1]]
    if d:
        bad.append("list: " + ", ".join(d[:6]))
    if bad:
        FAIL[0] += 1
        if FAIL[0] <= 6:
            print("MISMATCH case %d (n %d %dx%d cell %dx%d mode %#x shift %d dist-off %d ct %d gain %#x cells %d)" % (
                i, n, w, h, sec[0x58], sec[0x59], struct.unpack_from("<I", sec, 4)[0], sec[0x5b], sec[0x57], ct, gain, cells))
            [print("  " + x) for x in bad[:8]]
    return sec, cells


st = {"cap": 0, "dist": 0}
for i in range(a.n):
    sec, cells = case(i)
    st["cap"] += cells == 0x900; st["dist"] += sec[0x57] == 0
print("t33 lscinit: %d inits (%d at the cell cap, %d with distance), %d mismatches: %s" % (
    a.n, st["cap"], st["dist"], FAIL[0], "PASS" if not FAIL[0] else "FAIL"))
sys.exit(1 if FAIL[0] else 0)
