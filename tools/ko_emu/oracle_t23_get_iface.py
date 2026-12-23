#!/usr/bin/env python3
"""oracle_t23_get_iface.py VENDOR_T23_KO OUR_T23_O [--n 1000] [--seed 539]

openimp #539: private_get_driver_interface (stock tx-isp-t23.ko 0x1b0) of the vendor module against ours
(OUR_T23_O = tx_isp_t23_core.o, Kbuild flags) in Unicorn.  The function stores the kernel's common interface
table in *slot and accepts it when word 0 and word +480 both hold the ADDRESS of printk.  printk is an import
with a different stub address in the two objects, so a spec for the generic oracle cannot describe the
table: here each side gets its own &printk (+ delta) in the guard words and the values it reports are mapped
back to a ("printk", delta) token before the compare.

Trapped and logged on both sides: get_driver_common_interfaces (returns the table or NULL) and isp_printf
(level, format string, the three value arguments).  Compared: v0, the call log, the slot word and that the
table bytes are untouched.
"""
import argparse, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP,
                                UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA)

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=539)
a = ap.parse_args()
TBL_SZ, FLAGS1 = 0x200, 480


def cstr(e, p):
    s = b""
    while True:
        c = e.read(p + len(s), 1)
        if c == b"\0" or len(s) > 80: return s
        s += c


def u32(e, p): return int.from_bytes(e.read(p, 4), "little")


def mk(path):
    e = KoEmu(path, max_insns=100_000); e.log = []; e.table = 0
    if "printk" not in e.stubs:
        print("oracle_t23_get_iface: %s does not import printk" % path); sys.exit(2)
    e.pk = e.stubs["printk"]

    def tok(v):                         # this side's &printk (+ small delta) -> the same token on both sides
        d = (v - e.pk) & 0xffffffff
        return ("printk", d) if d < 0x10 or d > 0xfffffff0 else v
    e.tok = tok

    def get_table(e=e):
        e.log.append(("get_driver_common_interfaces",)); return e.table

    def isp_printf(e=e):
        e.log.append(("isp_printf", e.get_reg(UC_MIPS_REG_A0), cstr(e, e.get_reg(UC_MIPS_REG_A1)),
                      tok(e.get_reg(UC_MIPS_REG_A2)), tok(e.get_reg(UC_MIPS_REG_A3)),
                      tok(u32(e, e.get_reg(UC_MIPS_REG_SP) + 16))))
        return 0
    for name, f in (("get_driver_common_interfaces", get_table), ("isp_printf", isp_printf)):
        if name in e.stubs:
            e.hle[name] = lambda emu, f=f: f()
        elif name in e.symaddr:         # defined in the module (isp_printf): trap its entry
            def h(uc, ad, sz, ud, f=f, e=e):
                e.set_reg(UC_MIPS_REG_V0, f()); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
            e.uc.hook_add(UC_HOOK_CODE, h, None, e.symaddr[name], e.symaddr[name])
        else:
            print("oracle_t23_get_iface: %s has no %s" % (path, name)); sys.exit(2)
    return e


V, O = mk(a.vendor), mk(a.ours)
rng = random.Random(a.seed); bad = 0; paths = {}
WORDS = ("pk", "pk", "pk", "pk+4", "pk-4", "zero", "rnd", "rnd2")
for case in range(a.n):
    slot_null = rng.random() < 0.08; table_null = rng.random() < 0.15
    k0 = rng.choice(WORDS); k1 = rng.choice(WORDS + ("same",))
    rnd = rng.getrandbits(32); rnd2 = rng.getrandbits(32); fill = rng.randbytes(TBL_SZ); slot_old = rng.getrandbits(32)
    res = []
    for e in (V, O):
        def word(k, e=e):
            return {"pk": e.pk, "pk+4": e.pk + 4, "pk-4": e.pk - 4, "zero": 0, "rnd": rnd, "rnd2": rnd2}[k] & 0xffffffff
        e.heap_reset(); del e.log[:]
        tbl = e.alloc(TBL_SZ, fill); slot = e.alloc(16, slot_old.to_bytes(4, "little") * 4)
        w0 = word(k0); w1 = w0 if k1 == "same" else word(k1)
        e.write(tbl, w0.to_bytes(4, "little")); e.write(tbl + FLAGS1, w1.to_bytes(4, "little"))
        before = e.read(tbl, TBL_SZ); e.table = 0 if table_null else tbl
        r = e.call("private_get_driver_interface", 0 if slot_null else slot)
        res.append((r.v0, list(e.log), e.read(slot, 16), e.read(tbl, TBL_SZ) == before, r.stop))
    (v0a, la, sa, ta, pa), (v0b, lb, sb, tb, pb) = res
    key = "%#x/%s" % (v0a, la[-1][0] if la else "-"); paths[key] = paths.get(key, 0) + 1
    if pa or pb or not ta or not tb or (v0a, la, sa) != (v0b, lb, sb):
        bad += 1
        if bad <= 5:
            print("case %d slot_null=%s table_null=%s w0=%s w1=%s: vendor v0=%#x %s stop=%s / ours v0=%#x %s stop=%s slot %s table %s/%s"
                  % (case, slot_null, table_null, k0, k1, v0a, la, pa, v0b, lb, pb, "same" if sa == sb else "DIFF", ta, tb))
print("oracle_t23_get_iface: %d cases, %d mismatches; vendor paths %s" % (a.n, bad, dict(sorted(paths.items()))))
sys.exit(1 if bad else 0)
