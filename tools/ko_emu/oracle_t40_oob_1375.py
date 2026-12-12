#!/usr/bin/env python3
"""oracle_t40_oob_1375.py VENDOR_T40_KO OUR_T40_O [--n 300] [--seed 1375]

openimp #1375 part 2: the T40 functions whose lift stored outside their objects, run in Unicorn.
  - tiziano_adr_stat_calc and tiziano_adr_ev_func: vendor vs ours on the same random ADR buffers (same heap layout
    in both emulators): every byte of the buffers, adr_ev / adr_ev_changed and v0 must be equal.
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


# ---- tiziano_adr_stat_calc: vendor vs ours ----
for k in range(a.n):
    ch = (k & 1) if SEC else 0; w = rnd.choice((0, 1, 64, 1920, 2560, 3840)); h = rnd.choice((0, 1, 64, 1080, 1440, 2160))
    big = k % 3 == 0
    words = [rnd.getrandbits(32) if big else rnd.randrange(0, 1 << 16) for _ in range(10056 // 4)]
    res = []
    for e in (V, O):
        e.heap_reset(); buf = e.alloc(10056, P(words))
        e.write(sym(e, "width_adr_storage", "width_adr") + 4 * ch, P([w]))
        e.write(sym(e, "height_adr_storage", "height_adr") + 4 * ch, P([h]))
        e.write(sym(e, "adr_sec_stat_info" if ch else "adr_main_stat_info"), P([buf]))
        watch_module(e, e is O and k < 8)
        r = e.call("tiziano_adr_stat_calc", ch)
        res.append((r, e.read(buf, 10056)))
        if e is O and k < 8:
            s = stray(r); note("tiziano_adr_stat_calc[contain]", not s, "stray writes %s" % s[:4])
    (rv, bv), (ro, bo) = res
    note("tiziano_adr_stat_calc", rv.stop is None and ro.stop is None and rv.v0 == ro.v0 and bv == bo,
         "case %d ch %d w %d h %d: stop %s/%s v0 %#x/%#x buf %s" % (k, ch, w, h, rv.stop, ro.stop, rv.v0, ro.v0,
                                                                   "same" if bv == bo else "DIFF"))

# ---- tiziano_adr_ev_func: vendor vs ours (same heap layout: top/soft blocks, every word a pointer to 256 B) ----
LIGHT = ["adr_local_b_light%d_%s" % (i, "%s") for i in range(3, 11)]
# the random bytes reach the "soft[21][0] == 2" light-copy branch only ~0.5 % of the time (openimp #1392: the lift
# stepped that loop by 8 bytes); a fixed set forces each mode (2 / 0 / other) and adr_ev_changed = 1 on every channel
NRND = max(a.n // 3, 20); FORCE = [(m, c) for m in (2, 0, 1) for c in ((0, 1) if SEC else (0,)) for _ in range(4)]
for k in range(NRND + len(FORCE)):
    force = FORCE[k - NRND] if k >= NRND else None
    ch = force[1] if force else ((k & 1) if SEC else 0); side = "sec" if ch else "main"
    seed = rnd.getrandbits(32) if not force else 0x1392 * 1000 + k; res = []
    for e in (V, O):
        rr = random.Random(seed); e.heap_reset()
        top = e.alloc(200); soft = e.alloc(148)
        for blk, n in ((top, 50), (soft, 37)):
            ptrs = []
            for _ in range(n):
                p = e.alloc(256, bytes(rr.randrange(0, 4) if rr.random() < 0.3 else rr.randrange(256) for _ in range(256)))
                ptrs.append(p)
            e.write(blk, P(ptrs))
        e.write(sym(e, "adr_%s_top_para" % side), P([top])); e.write(sym(e, "adr_%s_soft_para" % side), P([soft]))
        for nm in LIGHT:
            e.write(sym(e, nm % side), P([e.alloc(64, bytes(rr.randrange(256) for _ in range(64)))]))
        e.write(sym(e, "adr_ev_top") + 4 * ch, P([rr.getrandbits(20)]))
        e.write(sym(e, "adr_ev_changed"), struct.pack("<HH", *(rr.choice((0, 1, 1, 2)) for _ in range(2))))
        if force:
            e.write(sym(e, "adr_ev_changed") + 2 * ch, struct.pack("<H", 1))
            e.write(struct.unpack("<I", e.read(soft + 4 * 21, 4))[0], struct.pack("<H", force[0]))
        watch_module(e, e is O and k < 8)
        r = e.call("tiziano_adr_ev_func", ch)
        res.append((r, e.read(HEAP, e.heap_ptr - HEAP), e.read(sym(e, "adr_ev"), 8), e.read(sym(e, "adr_ev_changed"), 4)))
        if e is O and k < 8:
            s = stray(r); note("tiziano_adr_ev_func[contain]", not s, "stray writes %s" % s[:4])
    (rv, hv, ev_v, cv), (ro, ho, ev_o, co) = res
    note("tiziano_adr_ev_func", rv.stop is None and ro.stop is None and hv == ho and ev_v == ev_o and cv == co,
         "case %d%s ch %d: stop %s/%s heap %s adr_ev %s changed %s" % (k, " (forced mode %d)" % force[0] if force else "", ch, rv.stop, ro.stop, "same" if hv == ho else "DIFF",
                                                                  "same" if ev_v == ev_o else "DIFF", "same" if cv == co else "DIFF"))

# ---- ispint_adr_32 / ispint_adr_16 direct: vendor vs ours (openimp #1392: the lift read the knot three entries early) ----
for k in range(max(a.n, 200)):
    n = rnd.choice((1, 2, 3, 4, 11)); xs = sorted(rnd.randrange(-2000, 1 << 20) for _ in range(n))
    if k % 4 == 0 and n > 1: xs[1] = xs[0]                      # flat segment
    ys = [rnd.randrange(-32768, 32768) for _ in range(n)]
    x = rnd.choice((rnd.randrange(-4000, (1 << 20) + 4000), xs[rnd.randrange(n)]))
    out = []
    for e in (V, O):
        e.heap_reset(); bx = e.alloc(4 * n, struct.pack("<%di" % n, *xs)); by = e.alloc(2 * n, struct.pack("<%dh" % n, *ys))
        r = e.call("ispint_adr_32", x & 0xffffffff, bx, by, n); out.append((r.stop, r.v0))
    note("ispint_adr_32", out[0] == out[1] and out[0][0] is None, "case %d n %d x %d: %s/%s" % (k, n, x, out[0], out[1]))
    xs16 = sorted(rnd.randrange(-32768, 32768) for _ in range(n)); x16 = rnd.choice((rnd.randrange(-32768, 32768), xs16[-1]))
    out = []
    for e in (V, O):                                       # same shape with s16 knots (OEM ispint_adr_16)
        e.heap_reset(); bx = e.alloc(2 * n, struct.pack("<%dh" % n, *xs16)); by = e.alloc(2 * n, struct.pack("<%dh" % n, *ys))
        r = e.call("ispint_adr_16", x16 & 0xffffffff, bx, by, n); out.append((r.stop, r.v0 & 0xffff))
    note("ispint_adr_16", out[0] == out[1] and out[0][0] is None, "case %d n %d x %d: %s/%s" % (k, n, x16, out[0], out[1]))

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
