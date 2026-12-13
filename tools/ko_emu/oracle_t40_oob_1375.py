#!/usr/bin/env python3
"""oracle_t40_oob_1375.py VENDOR_T40_KO OUR_T40_O [--n 300] [--seed 1375]

openimp #1375 part 2: the T40 functions whose lift stored outside their objects, run in Unicorn.
  - (the vendor-vs-lifted compares of tiziano_adr_stat_calc / tiziano_adr_ev_func / ispint_adr_* were removed with the old lifted ADR path, openimp #539)
  - every case of every function (also lsc_remove, tisp_slake_all, tisp_gamma_deinit, tisp_lce_top_change_state,
    tisp_set_csc_version): each write of OUR function must land inside a data object (symbol + st_size), on the
    stack or on the heap.  A store past its object (the #1375 class) fails.
OUR_T40_O = tx_isp_t40_recovered.o of the tree (Kbuild flags; -ffunction-sections/-fdata-sections are fine).
Nothing of the vendor module is stored here.
"""
import argparse, bisect, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, HEAP, HEAP_SZ, STACK_TOP, STACK_SZ
from unicorn.mips_const import UC_MIPS_REG_A0

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=1375)
a = ap.parse_args()
FREED = []
HLE = {n: (lambda e: 0) for n in ("mutex_lock", "mutex_unlock", "private_mutex_lock", "private_mutex_unlock",
                                   "system_reg_write", "system_reg_read", "isp_printf", "printk", "vprintk", "dump_stack", "_raw_spin_lock_irqsave",
                                   "_raw_spin_unlock_irqrestore", "private_spin_lock_irqsave",
                                   "private_spin_unlock_irqrestore")}
HLE["kfree"] = HLE["private_kfree"] = lambda e: FREED.append(e.get_reg(UC_MIPS_REG_A0)) or 0
V = KoEmu(a.vendor, hle=HLE, max_insns=3_000_000); O = KoEmu(a.ours, hle=HLE, max_insns=3_000_000)


def objects(e):
    """sorted (start, end, name) of every sized data object of the module"""
    out = []
    st = e.elf.get_section_by_name(".symtab")
    for s in st.iter_symbols():
        if s["st_info"]["type"] == "STT_OBJECT" and isinstance(s["st_shndx"], int) and s["st_shndx"] in e.secbase:
            b = e.secbase[s["st_shndx"]] + s["st_value"]; out.append((b, b + max(s["st_size"], 1), s.name))
    return sorted(out)


OBJ = objects(O); OBJS = [x[0] for x in OBJ]


def sym(e, *names):
    for n in names:
        if n in e.symaddr: return e.symaddr[n]
    sys.exit("%s: none of %s" % (e.f.name, names))


def stray(r):
    """OUR writes outside objects / stack / heap"""
    bad = []
    for ad, n, _ in r.writes:
        if STACK_TOP - STACK_SZ <= ad < STACK_TOP or HEAP <= ad < HEAP + HEAP_SZ: continue
        i = bisect.bisect_right(OBJS, ad) - 1
        if i < 0 or not (OBJ[i][0] <= ad and ad + n <= OBJ[i][1]): bad.append("%s(%d B)" % (O.where(ad), n))
    return bad


P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
rnd = random.Random(a.seed); bad = 0; runs = {}; fails = {}
# the second-sensor ADR blocks are never allocated in our driver: gcc folds the never-written statics away, so the
# sec channel runs only where the object still has them
SEC = all(n in O.symaddr for n in ("adr_sec_stat_info", "adr_sec_top_para", "adr_sec_soft_para"))


def note(fn, ok, msg):
    global bad
    runs[fn] = runs.get(fn, 0) + 1
    if not ok:
        bad += 1; fails[fn] = fails.get(fn, 0) + 1
        if bad <= 8: print("%s: %s" % (fn, msg))


def watch_module(e, on):
    e.watch_module_data = on


# tiziano_adr_stat_calc / tiziano_adr_ev_func / ispint_adr_* compares removed with the old lifted ADR path (openimp #539).

# ---- containment of the small fixed functions (ours) ----
watch_module(O, True)
for ch in (0, 1):
    O.heap_reset()
    ctx = O.alloc(24, P([O.alloc(16), 0, O.alloc(16), O.alloc(16), O.alloc(16), 0]))
    O.write(sym(O, "t40_gamma_ctx_tab") + 4 * ch, P([ctx])); del FREED[:]
    r = O.call("tisp_gamma_deinit", ch); s = stray(r)
    left = struct.unpack("<I", O.read(sym(O, "t40_gamma_ctx_tab") + 4 * ch, 4))[0]
    note("tisp_gamma_deinit", r.stop is None and not s and left == 0 and len(FREED) == 5 and FREED[-1] == ctx,
         "ch %d stop %s stray %s slot %#x freed %d" % (ch, r.stop, s[:4], left, len(FREED)))
    for state in (0, 1, 2):
        O.heap_reset(); tool = O.alloc(16, P([0, 0, state, 0]))
        O.write(sym(O, "lce_seco_tool_para" if ch else "lce_main_tool_para"), P([tool]))
        r = O.call("tisp_lce_top_change_state", ch); s = stray(r)
        flag = struct.unpack("<I", O.read(sym(O, "lce_data_refresh_flag_storage") + 4 * ch, 4))[0]
        note("tisp_lce_top_change_state", r.stop is None and not s and flag == (3 if state == 1 else 4),
             "ch %d state %d stop %s stray %s flag %d" % (ch, state, r.stop, s[:4], flag))
    O.write(sym(O, "lce_seco_tool_para" if ch else "lce_main_tool_para"), P([0]))
    for std in (0, 1, 2, 3, 4):
        r = O.call("tisp_set_csc_version", ch, std); s = stray(r)
        note("tisp_set_csc_version", r.stop is None and not s, "ch %d std %d stop %s stray %s" % (ch, std, r.stop, s[:4]))
LSC = (("lsc_frm_num_saved", 16), ("lsc_lut_write_times", 2), ("t40_writer_lsc_saved", 16), ("t40_writer_lsc_times", 2))
LSC = [(n, sz) for n, sz in LSC if n in O.symaddr]     # objects nothing reads are folded away by gcc
for n, sz in LSC: O.write(sym(O, n), b"\xa5" * sz)
r = O.call("lsc_remove", 0); s = stray(r); left = [n for n, sz in LSC if O.read(sym(O, n), sz) != bytes(sz)]
note("lsc_remove", r.stop is None and not s and not left, "stop %s stray %s not cleared %s" % (r.stop, s[:4], left))
INIT = [n for n in ("wdr_init_storage", "adr_init_storage") if n in O.symaddr]
for n in INIT: O.write(sym(O, n), b"\xa5" * 8)
r = O.call("tisp_slake_all"); s = stray(r); left = [n for n in INIT if O.read(sym(O, n), 8) != bytes(8)]
# wdr_init is never set to 1 in this driver: gcc may fold it away; adr_init (set by the ADR init) must be there
note("tisp_slake_all", not s and "adr_init_storage" in INIT and not left,
     "stop %s stray %s 8-byte init objects %s not cleared %s" % (r.stop, s[:4], INIT, left))
print("oracle_t40_oob_1375: %d mismatches/stray; runs %s" % (bad, " ".join("%s:%d" % kv for kv in sorted(runs.items()))))
if fails: print("oracle_t40_oob_1375: failing %s" % " ".join("%s:%d" % kv for kv in sorted(fails.items())))
sys.exit(1 if bad else 0)
