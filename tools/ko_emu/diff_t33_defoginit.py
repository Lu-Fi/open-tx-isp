#!/usr/bin/env python3
"""diff_t33_defoginit.py OEM.ko DEFOGINIT_EMU.o [--n 400] [--seed 11]

T33 defog init (openimp #539): the vendor tx-isp-t33.ko tisp_defog_init with its register callees
(tisp_defog_write_reg_para1, tisp_defog_update_reg_para2, tisp_defog_write_reg_para2, tisp_defog_write_reg_para3)
and the driver's init builder t33_defog_init of driver/t32/tx_isp_t33_defog.h (t33_defog_para1 / _para2 / _para3;
built into DEFOGINIT_EMU.o by tests/t33_binoracle/build_emu.sh from tests/t33_binoracle/defoginit.c) run in Unicorn
on the same random section 14 and sensor size.
Compared per case: every value slot of list 12 (the vendor's tisp_reg_write_t33 calls in the list mode, last
store per slot, vs our list; slots the vendor never stores must be 0 in ours), our list length and return value.
The section's weights are for the sensor size (bytes 0xbe / 0xc0 / 0x1b1), as the driver passes it to
t33_defog_init: defog_count_weight35abc (block defogcw) must not run in the vendor.  tisp_defog_interp_trans_k
(the per-frame soft state) is a stub.
Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu  # noqa: E402
from unicorn import UC_HOOK_CODE  # noqa: E402
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_V0,  # noqa: E402
                                UC_MIPS_REG_V1, UC_MIPS_REG_PC, UC_MIPS_REG_RA)

ap = argparse.ArgumentParser(); ap.add_argument("oem"); ap.add_argument("our")
ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=11)
a = ap.parse_args(); rnd = random.Random(a.seed); M32 = 0xffffffff
SEC, TP_DEFOG, MOD = 0x294, 23496, 12
# the list layout (t33_defog_tmpl): (first register, values, port)
TMPL = [(0xa010, 1), (0xa040, 4), (0xa204, 10), (0xa25c, 1), (0xa050, 12), (0xa080, 16), (0xa0c0, 8), (0xa0e0, 8),
        (0xa100, 8), (0xa120, 8), (0xa140, 8), (0xa160, 8), (0xa180, 8), (0xa1a0, 9), (0xa1c4, 8), (0xa1e4, 8),
        (0xa228, 1), (0x320a0, 1), (0x320a4, 180), (0x320a0, 1), (0xa228, 1)]
VALUE_SLOTS = []                # list words that hold values (slot s = word s + 1): word 0 the length, then a
_w = 1                          # command word before every run of values
for _reg, _n in TMPL:
    VALUE_SLOTS += list(range(_w + 1, _w + 1 + _n)); _w += _n + 1
LIST_WORDS = _w
REGS = []                       # the vendor's tisp_reg_write_t33 calls of one case: (block, slot, value)
CW = [0]                        # defog_count_weight35abc calls

oem = KoEmu(a.oem, max_insns=80_000_000)
our = KoEmu(a.our, max_insns=80_000_000)


def reg_write(e):
    REGS.append((e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2), e.get_reg(UC_MIPS_REG_A3)))
    return 0


def count_weight(e):
    CW[0] += 1
    return 0


def alloc(e):
    n = e.get_reg(UC_MIPS_REG_A0)
    return oem.alloc(n, bytes(n))


# vendor module functions that need the register list engine, the irq / event tables or the allocator: stubs
for nm, f in (("tisp_reg_write_t33", reg_write), ("tisp_rcfg_module_register", lambda e: 0),
              ("system_irq_func_set", lambda e: 0), ("tisp_event_set_cb", lambda e: 0), ("isp_printf", lambda e: 0),
              ("tisp_defog_interp_trans_k", lambda e: 0), ("defog_count_weight35abc", count_weight),
              ("private_vmalloc", alloc), ("private_kmalloc", alloc)):
    def mk(f):
        def _hook(uc, addr, size, ud):
            oem.set_reg(UC_MIPS_REG_V0, f(oem) & M32); oem.set_reg(UC_MIPS_REG_V1, 0)
            oem.set_reg(UC_MIPS_REG_PC, oem.get_reg(UC_MIPS_REG_RA))
        return _hook
    ad = oem.symaddr[nm]; oem.uc.hook_add(UC_HOOK_CODE, mk(f), None, ad, ad)
OS = {k: oem.symaddr[k] for k in ("tparamsP", "defogCfgMode")}
FAIL = [0]


def w32(e, ad, v): e.write(ad, struct.pack("<I", v & M32))


def run(e, fn, *args, stack_args=()):
    r = e.call(fn, *args, stack_args=stack_args)
    if r.stop:
        raise SystemExit("emulation stopped in %s: %s (%s)" % (fn, r.stop, e.where(e.get_reg(UC_MIPS_REG_PC))))
    return r


SIZES = [(1920, 1080), (1920, 1080), (2560, 1440), (1280, 720), (2304, 1296), (640, 360), (2880, 1620), (1921, 1083),
         (3840, 2160), (4096, 3072), (360, 200), (1920, 1088)]


def case(i):
    r = random.Random(rnd.getrandbits(32)); w, h = r.choice(SIZES)
    s = bytearray(r.randbytes(SEC)); struct.pack_into("<HH", s, 0xbe, w, h); s[0x1b1] = 0x80
    for g in (0x18d, 0x19f):                                            # the two table gains: both sides of 0x40
        s[g] = r.choice([r.randrange(0, 0x41), r.randrange(0x41, 0x81), 0x40, 0x41, r.getrandbits(8)])
    sec = bytes(s)
    oem.heap_reset(); our.heap_reset(); del REGS[:]; CW[0] = 0
    tp = oem.alloc(TP_DEFOG + SEC, bytes(TP_DEFOG) + sec); w32(oem, OS["tparamsP"], tp)
    info = bytearray(r.randbytes(1024)); struct.pack_into("<HH", info, 12, w, h)
    pi = oem.alloc(len(info), info); oem.write(OS["defogCfgMode"], b"\x01")
    rv = run(oem, "tisp_defog_init", 0, pi)
    slot = {}; bad = []
    for b, sl, v in REGS:
        if b != MOD or sl + 1 not in VALUE_SLOTS:
            bad.append("vendor store outside the list 12 slots: block %d slot %#x" % (b, sl))
        slot[sl] = v
    if CW[0]:
        bad.append("the vendor ran defog_count_weight35abc")
    us = our.alloc(SEC, sec); ul = our.alloc(0x1000, bytes(0x1000))
    par = our.alloc(12, struct.pack("<3I", w, h, slot.get(11, 0)))
    ru = run(our, "emu_init", us, par, ul)
    lw = struct.unpack("<%dI" % LIST_WORDS, our.read(ul, 4 * LIST_WORDS))
    if ru.v0 != lw[0] or lw[0] != LIST_WORDS - 1:
        bad.append("our list length %d, return %d (layout %d)" % (lw[0], ru.v0, LIST_WORDS - 1))
    if rv.v0:
        bad.append("vendor return %#x" % rv.v0)
    d = ["slot %#x oem %08x our %08x" % (k - 1, slot.get(k - 1, 0), lw[k]) for k in VALUE_SLOTS if slot.get(k - 1, 0) != lw[k]]
    if d:
        bad.append("list: %d slots differ: %s" % (len(d), ", ".join(d[:6])))
    if our.read(us, SEC) != sec:
        bad.append("ours changed the section")
    if bad:
        FAIL[0] += 1
        if FAIL[0] <= 6:
            print("MISMATCH case %d (%dx%d gains %#x %#x)" % (i, w, h, sec[0x18d], sec[0x19f]))
            [print("  " + x) for x in bad[:8]]
    return len(slot)


n_slots = 0
for i in range(a.n):
    n_slots = max(n_slots, case(i))
print("t33 defoginit: %d inits (%d of %d value slots stored by the vendor), %d mismatches: %s" % (
    a.n, n_slots, len(VALUE_SLOTS), FAIL[0], "PASS" if not FAIL[0] else "FAIL"))
sys.exit(1 if FAIL[0] else 0)
