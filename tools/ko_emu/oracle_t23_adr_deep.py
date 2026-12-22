#!/usr/bin/env python3
"""oracle_t23_adr_deep.py VENDOR_T23_KO OUR_T23_O FUNC [--n 1000] [--seed 539] [--show N]

openimp #539 (de-lift, worker Z6): step 1 of the de-lift order for the larger T23 ADR / defog OEM-layer functions:
the vendor FUNC (tx-isp-t23.ko) against our LD_<FUNC> (driver/t23/tx_isp_t23_adr_oem.inc) in Unicorn, with the
module callees running for real on both sides (vendor code vs our lifted / rewritten code).  State: both OEM blobs
(vendor .data 0x2c120.., .bss 0x10a30..) and the ADR / defog slice of tparams filled with the same random words,
the FUNC's arguments (frame sizes from a list of sensor modes or random), its pointer words aimed at real tables.
Trapped on both sides (logged with normalised arguments: code addresses by function name, blob pointers by offset):
system_reg_write, system_reg_read (returns a per-call pseudo-random word), tisp_event_set_cb, tisp_event_push,
system_irq_func_set, private_dma_cache_sync, isp_printf (format string).  memcpy / memset run as HLE.  Compared:
both blobs, the tparams slice, the call log, v0.  Coverage: share of the vendor instructions executed.
--bin FILE: the tparams slice from the day bank of a real T23 tuning bin (--perturb: share of random words), --redraw:
re-draw probability of the prep image words.  States where a stock subsection bin index leaves the 512 bins are counted
as "clamp" (our #1391 guard, beyond vendor) and not compared; states whose prep init stopped count as "prep-stop".
PREP_FAST=1 (env): the prep init only with the first six frame sizes (fixed tables, no 5x5 computation).
Debug (env): ORACLE_TRACE=1 (stop pc per side), TRACE_FN=f,g (log callee entries + returns; return hooks can break our side),
DUMPW=data:0x2d54:9 (print blob words per state and side), PRINT_FN=f,g (callee entry arguments + blob words that
differ at its entry).  WATCH is refused: memory-write hooks make Unicorn 2.1 re-execute delay-slot stores (#1429).
Domains (counted, not compared): div0 (a vendor div / divu by zero ran, undefined result, #1429), clamp (#1391), knot-1 (#1435: vendor read knot[-1], ours clamps to knot 0),
both-stop, max_insns, prep-stop (incl. a prep that reached the instruction cap: emu_start(count=) ends silently).
Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_0, UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_PC,
                                UC_MIPS_REG_RA, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP, UC_MIPS_REG_FP)

RANGES = (("data", 0x2c120, 28064, "oemd_blob_data_2c120"), ("bss", 0x10a30, 19216, "oemd_blob_bss_10a30"))
MODES = [(1920, 1080), (1280, 720), (2048, 1536), (2304, 1296), (2560, 1440), (2592, 1944), (2880, 1620), (1440, 1080),
         (1008, 1008), (1072, 1440), (1080, 1440), (1264, 1264), (1296, 1296), (1536, 1536), (1728, 972), (1760, 990),
         (640, 360), (3840, 2160), (2560, 1920), (480, 320), (320, 240)]     # 21 sizes: coprime with the every-4th random size
# FUNC: (args, tparams slice (offset, bytes), pointer words (range, vendor addr, [targets (range, vendor addr)]),
#        control words ("tp", tparams offset) / (range, vendor addr): state n -> 0 / 1 / random by (n // 4 + k) % 3)
# args: "mode" = a1 width, a2 height of MODES (every 4th state a random size 64..4095); "rnd" = random word; "small" = 0..3
ADR_NOW = [("data", now, [(("data" if lin >= 0x2c120 else "bss"), lin), ("bss", wdr)]) for now, lin, wdr in (
    (0x2eec0, 0x2efa0, 0x13d28), (0x2eebc, 0x2ef2c, 0x13cb4), (0x2eeb8, 0x2eef0, 0x13c78), (0x2eeb4, 0x2eec4, 0x13c4c),
    (0x2eeb0, 0x13e24, 0x13c28), (0x2eeac, 0x13e00, 0x13c04), (0x2eea8, 0x13ddc, 0x13be0), (0x2eea4, 0x13db8, 0x13bbc),
    (0x2eea0, 0x13d94, 0x13b98), (0x2ee9c, 0x13d70, 0x13b74), (0x2ee98, 0x13d4c, 0x13b50))]    # ADR *_now: linear / WDR table
FUNCS = {
    "tiziano_adr_init": (["rnd", "mode"], (0x26800, 0x1600), ADR_NOW, [("tp", 0x278fc), ("bss", 0x13e90, 2)]),   # tool ctl[0], adr_wdr_en (flag)
    # tool ctl[0], ctl[3] (ctc kneepoints), ctl[12] (kneepoint smoothing), ctl[13] (its step), ctl[11], ev_changed (flag)
    "tiziano_adr_algorithm": ([], (0x26800, 0x1600), [], [("tp", 0x278fc), ("tp", 0x27908), ("tp", 0x2792c, 2),
                                                          ("tp", 0x27930, 5, (0, 1, 0x40, 0x200, None)), ("tp", 0x27928, 3, (9, None, 5)),
                                                          ("bss", 0x13e88, 2)]),
    "tiziano_adr_5x5_param": ([], (0x26800, 0x1600), [], []),
    # #1491: tisp_defog_soft_process reads its 5th+ arguments from the caller frame (stock 0x35a80 lw v0,292(sp)), so it
    # is driven through its real caller (prep tiziano_defog_init, then the per-frame algorithm with the stock arguments)
    "tiziano_defog_algorithm": ([], (0x26800, 0x1600), [], []),
    "tiziano_defog_init": (["rnd", "mode"], (0x26800, 0x1600), [("data", 0x2f8b0, [("data", 0x32cbc), ("bss", 0x154d0)]),
                                                                ("data", 0x2f8b4, [("data", 0x32d60), ("bss", 0x13f00)])],
                           [("tp", 0x26c7c), ("bss", 0x15538, 2)]),   # defog_rgbra_list[0] (tool owns the weights), defog_wdr_en (flag)
}
# FUNC -> frame-size words set after the prep (region, vendor addr, bound, bound of every 8th state), the same on both
# sides: tiziano_adr_5x5_param walks the height_def x width_def centre block, a real sensor mode runs far past VMAX /
# OMAX (#1681: 31 of 40 states hit the cap, 1 compared); small sizes as in oracle_t23_ld_fn.py (#539)
SIZEW = {"tiziano_adr_5x5_param": (("data", 0x2f8a4, 65, 200), ("data", 0x2f8a8, 97, 300))}    # height_def, width_def
# the prep init of these FUNCs runs on the sensor mode / PREPDIV: tiziano_adr_init itself walks the frame and a full
# mode ends in the prep cap on random tparams (#1681: 8 of 40 states prep-stop, /8 still 6); the sizes are re-drawn
# anyway (SIZEW), with /32 all 40 states compare
PREPDIV = {"tiziano_adr_5x5_param": 32}
STATS = {"tiziano_adr_algorithm": ((0x13350, 512), (0x13290, 48), (0x12ed0, 240))}   # --stats: adr_hist, adr_block_y, adr_block_hist (.bss)
# ours: the OEM glue does not register callbacks (t23_adrlift_irq_set / _event_set_cb return 0; the glue ISR dispatches by
# status bit), so the vendor's registrations are logged apart (cb count) and not compared call by call
ALIAS = {"system_irq_func_set": "t23_adrlift_irq_set", "tisp_event_set_cb": "t23_adrlift_event_set_cb"}
NOCMP = ("system_irq_func_set", "tisp_event_set_cb")
# FUNC -> prep: state = module image after the real init (prep FUNC with a sensor mode, both sides), then every
# non-pointer word of both blobs re-drawn with probability 1/2 (pointer words kept: a word that normalises to a blob /
# heap / code address on either side)
PREP = {"tiziano_adr_algorithm": "tiziano_adr_init", "tiziano_adr_5x5_param": "tiziano_adr_init", "Tiziano_adr_fpga": "tiziano_adr_init",
        "tisp_defog_soft_process": "tiziano_defog_init", "tiziano_defog_algorithm": "tiziano_defog_init"}
TRAPS = ("system_reg_write", "system_reg_read", "tisp_event_set_cb", "tisp_event_push", "system_irq_func_set",
         "private_dma_cache_sync", "isp_printf")
ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("func")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--show", type=int, default=3)
ap.add_argument("--bin", default=None, help="T23 sensor tuning bin: tparams slice from its day bank instead of random words")
ap.add_argument("--redraw", default=None, help="prep image: re-draw a non-pointer word with probability 1/REDRAW; a list "
                "R1,R2,.. is used per state in turn (#1491: 2 alone puts every state into div0/clamp)")
ap.add_argument("--image", type=int, default=0, help="functions without a prep init: every 2nd state starts from the module's initial "
                "blob image (real defaults), each word re-drawn with probability 1/IMAGE")
ap.add_argument("--cap-is-diff", action="store_true", help="a state where only our side reaches the instruction cap counts as a mismatch")
ap.add_argument("--stub-fpga", action="store_true", help="tiziano_adr_algorithm: Tiziano_adr_fpga is trapped on both sides (its 16 "
                "arguments logged): the caller alone, on any random state")
ap.add_argument("--stats", action="store_true", help="tiziano_adr_algorithm: plausible ADR statistics (histogram, block sums, "
                "block histograms scaled to the frame size) in 7 of 8 states instead of the redraw mix")
ap.add_argument("--perturb", type=int, default=None, help="--bin: replace a tparams word by a random one with probability 1/PERTURB")
a = ap.parse_args()
# #1491: default per FUNC.  tiziano_adr_algorithm on redraw 2 (half of the prep words random): 9 of 16 states divide
# by zero in the stock Tiziano_adr_fpga (0x2b25c, fix_point_div_32 from 0x2b744 / 0x2b84c), 5 compared; on 64: 10
# compared; on the pure prep state 14 (the zero divisors come from re-drawn / perturbed words, vendor-undefined).
# --perturb (--bin) likewise: 8 -> 10 of 24 compared (7 div0 from 0x2b84c), 32 -> 16 of 24
REDRAWDEF = {"tiziano_adr_algorithm": "64"}
PERTURBDEF = {"tiziano_adr_algorithm": 32}
if a.perturb is None: a.perturb = PERTURBDEF.get(a.func, 8)
REDRAW = [int(x) for x in str(a.redraw or REDRAWDEF.get(a.func, "2,64")).split(",")]
if a.func == "tisp_defog_soft_process":     # #1491: reads its 5th+ arguments from the caller frame (stock 0x35a80)
    sys.exit("oracle: tisp_defog_soft_process has no standalone state (stack arguments): use tiziano_defog_algorithm")
ARGS, TPS, PTRS, CTRL = FUNCS[a.func]
ROFF = {r: o for r, o, _, _ in RANGES}; size = {r: n for r, _, n, _ in RANGES}
V = KoEmu(a.vendor, max_insns=int(os.environ.get("VMAX", 4_000_000))); O = KoEmu(a.ours, max_insns=int(os.environ.get("OMAX", 8_000_000)))
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)
secidx = {s.name: i for i, s in enumerate(V.elf.iter_sections())}
base = {id(V): {r: V.secbase[secidx["." + r]] + off for r, off, _, _ in RANGES},
        id(O): {r: O.symaddr[sym] for r, _, _, sym in RANGES}}
FN = {id(V): V.symaddr[a.func], id(O): O.symaddr["LD_" + a.func]}
VSIZE = next(s["st_size"] for s in V.elf.get_section_by_name(".symtab").iter_symbols() if s.name == a.func)
TP = {id(e): e.symaddr["tparams"] + TPS[0] for e in (V, O)}
CODE = {}
for e, strip in ((V, ""), (O, "LD_")):
    st = e.elf.get_section_by_name(".symtab"); m = {}
    for s in st.iter_symbols():
        if s["st_info"]["type"] == "STT_FUNC" and s.name in e.symaddr:
            m.setdefault(e.symaddr[s.name], s.name[len(strip):] if s.name.startswith(strip) else s.name)
    CODE[id(e)] = m
VTXT = {}
for sy in V.elf.get_section_by_name(".symtab").iter_symbols():
    if sy["st_info"]["type"] == "STT_FUNC" and sy["st_shndx"] == secidx[".text"]: VTXT.setdefault(sy["st_value"], sy.name)
# our module init runs t23_adrlift_blob_relocate (the OEM .rel.data pointer initializers of the blob, openimp #1413)
O.call("t23_adrlift_blob_relocate")
INIT = {id(e): {r: list(struct.unpack("<%dI" % (size[r] // 4), e.read(base[id(e)][r], size[r]))) for r in size} for e in (V, O)}
# every vendor .data pointer initializer inside the blob must hold the matching address of ours (same target region +
# offset); the vendor side gets its loader-applied values from KoEmu
from elftools.elf.relocation import RelocationSection
_rs = V.elf.get_section_by_name(".rel.data"); _st = V.elf.get_section(_rs["sh_link"]); _nrel = 0
_raw = V.elf.get_section_by_name(".data").data()
for _r in _rs.iter_relocations():
    _o = _r["r_offset"]
    if not RANGES[0][1] <= _o < RANGES[0][1] + RANGES[0][2]: continue
    _sy = _st.get_symbol(_r["r_info_sym"]); _sh = _sy["st_shndx"]; _sec = V.elf.get_section(_sh).name if isinstance(_sh, int) else ""
    _t = _sy["st_value"] + (struct.unpack_from("<I", _raw, _o)[0] if _sy["st_info"]["type"] == "STT_SECTION" else 0)
    _rg = "data" if _sec == ".data" else "bss" if _sec == ".bss" else None
    _want = base[id(O)][_rg] + _t - ROFF[_rg] if _rg and ROFF[_rg] <= _t < ROFF[_rg] + size[_rg] else None
    _have = INIT[id(O)]["data"][(_o - RANGES[0][1]) // 4]
    if _want is None or _have != _want:
        sys.exit("oracle_t23_adr_deep: blob word %#x (.rel.data) holds %#x, want %s (openimp #1413)" % (_o, _have, _want and hex(_want)))
    _nrel += 1
def norm(e, w):
    for r in size:
        b = base[id(e)][r]
        if b <= w < b + size[r]: return (r, w - b)
    if w in CODE[id(e)]: return ("fn", CODE[id(e)][w])
    if MARK[id(e)] <= w < e.heap_ptr: return ("heap", w - MARK[id(e)])
    if e is O:      # lift VA space of the OEM layer (vendor .data / .bss / .text addresses, translated on use)
        for r, off, n, _ in RANGES:
            vb = (0x14000000 if r == "data" else 0x19000000) + off
            if vb <= w < vb + n: return (r, w - vb)
        if 0x2000000 <= w < 0x2100000 and (w - 0x2000000) in VTXT: return ("fn", VTXT[w - 0x2000000])
    return w
def cstr(e, p):
    try: return e.read(p, 96).split(b"\0")[0].decode("latin1")
    except Exception: return "?%x" % p
LOG = {id(V): [], id(O): []}; RD = [0]
def mk(e, name):
    def call(_e=None):
        g = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
        if name == "isp_printf": LOG[id(e)].append((name, cstr(e, g[1]))); return 0
        if name == "system_reg_write": LOG[id(e)].append((name, g[0], g[1])); return 0      # register values raw (no pointers)
        if name == "Tiziano_adr_fpga":     # --stub-fpga: the 16 arguments (stock: stack words 4..15; ours: the frame passed as csp)
            sp = e.get_reg(UC_MIPS_REG_SP); fr = sp if e is V else struct.unpack("<I", e.read(sp + 16, 4))[0]
            LOG[id(e)].append((name,) + tuple(norm(e, x) for x in g + list(struct.unpack("<12I", e.read(fr + 16, 48))))); return 0
        LOG[id(e)].append((name,) + tuple(norm(e, x) for x in g[:2 if name == "system_reg_write" else 3 if name in ("tisp_event_set_cb", "system_irq_func_set") else 1 if name == "system_reg_read" else 4]))
        if name == "system_reg_read":
            k = len([x for x in LOG[id(e)] if x[0] == name]); return (g[0] * 2654435761 + k * 40503 + RD[0]) & 0xffffffff
        return 0
    return call
if a.stub_fpga: TRAPS += ("Tiziano_adr_fpga",); ALIAS["Tiziano_adr_fpga"] = "LD_Tiziano_adr_fpga"
for e in (V, O):
    for name in TRAPS:
        f = mk(e, name); sym = ALIAS.get(name, name) if e is O else name
        if sym in e.symaddr:
            ad = e.symaddr[sym]
            def h(uc, addr, sz, ud, f=f, e=e):
                v = f(); e.set_reg(UC_MIPS_REG_V0, v); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
            e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
        else: e.hle[name] = f
def valloc(e):
    n = e.get_reg(UC_MIPS_REG_A0)
    if n == 0 or n > (1 << 20): return 0
    return e.alloc(n, bytes(n))
from ko_emu import _q, _arg64b, _ret64
for e in (V, O):
    e.hle["div64_u64"] = lambda e: _ret64(_q(e) // _arg64b(e) if _arg64b(e) else 0)
    e.hle["div_u64"] = lambda e: _ret64(_q(e) // e.get_reg(UC_MIPS_REG_A2) if e.get_reg(UC_MIPS_REG_A2) else 0)
    for nm in ("vmalloc", "private_vmalloc", "kmalloc", "__kmalloc", "private_kmalloc"): e.hle[nm] = valloc
    for nm in ("vfree", "private_vfree", "kfree", "private_kfree"): e.hle[nm] = lambda e: 0
    # #1491: stock tisp_defog_soft_process takes its seven scratch buffers with kmem_cache_alloc(kmalloc_caches[7..10])
    # (128..1024 bytes; ours: a fixed pool, t23_adrlift_slab_alloc): a fresh zeroed 1024-byte block per call
    e.hle["kmem_cache_alloc"] = lambda e: e.alloc(1024, bytes(1024))
# openimp #1391 (beyond vendor, user OK 2026-12-12): our subsection clamps its histogram bin index to 0..511, the stock
# does not.  The four stock bin loads (subsection 0x2a780 / 0x2a8b8 / 0x2aa1c / 0x2aa20) flag a state whose index
# leaves the 512 bins; such a state is counted as "clamp" and not compared (outside the vendor-defined domain).
OOB = [False]
_vt = V.secbase[secidx[".text"]]
for _pc, _rg in ((0x2a780, UC_MIPS_REG_V0), (0x2a8b8, UC_MIPS_REG_V0), (0x2aa1c, UC_MIPS_REG_FP), (0x2aa20, UC_MIPS_REG_V0)):
    def _bin(uc, ad, sz, ud, _rg=_rg):
        bins = struct.unpack("<I", V.read(V.get_reg(UC_MIPS_REG_SP) + 112, 4))[0]
        d = (V.get_reg(_rg) - bins) & 0xffffffff
        if d >= 512 * 4: OOB[0] = True
    V.uc.hook_add(UC_HOOK_CODE, _bin, None, _vt + _pc, _vt + _pc)
# openimp #1435 (beyond vendor, user OK 2026-12-15): the vendor knot searches (subsection_map 0x2a4d0, subsection
# 0x2a6ec / 0x2a81c / 0x2a958 / 0x2aabc) interpolate from knot[i - 1] also when the first knot matches (i == 0) and read
# the s16 in front of the knot table; ours clamps to knot 0.  Such a state is counted as "knot-1" and not compared.
KNOT = [False]
for _pc, _rg in ((0x2a4d0, UC_MIPS_REG_V0), (0x2a6ec, UC_MIPS_REG_V1), (0x2a81c, UC_MIPS_REG_V1), (0x2a958, UC_MIPS_REG_V1),
                 (0x2aabc, UC_MIPS_REG_V1)):
    def _kn(uc, ad, sz, ud, _rg=_rg):
        if V.get_reg(_rg) == 0: KNOT[0] = True
    V.uc.hook_add(UC_HOOK_CODE, _kn, None, _vt + _pc, _vt + _pc)
# openimp #1429: a vendor div / divu by zero has no defined result (MIPS: LO/HI unpredictable; Unicorn gives x / 1, the
# hardware something else); every div / divu of the vendor .text flags a zero divisor, such a state is counted as "div0"
# and not compared (same rule as diff_ae_leaf.py)
DIV0 = [False]
_tx = V.elf.get_section_by_name(".text").data()
for _i in range(0, len(_tx), 4):
    _w = struct.unpack_from("<I", _tx, _i)[0]
    if _w >> 26 == 0 and (_w & 0x3f) in (0x1a, 0x1b) and (_w >> 6) & 0x3ff == 0:      # div / divu rs, rt
        def _d0(uc, ad, sz, ud, _rt=(_w >> 16) & 31):
            if _rt == 0 or V.uc.reg_read(UC_MIPS_REG_0 + _rt) == 0:
                if os.environ.get("DIV0_SHOW") and not DIV0[0]: print("div0 at %#x ra %#x" % (ad - _vt, V.get_reg(UC_MIPS_REG_RA) - _vt), flush=True)
                DIV0[0] = True
        V.uc.hook_add(UC_HOOK_CODE, _d0, None, _vt + _i, _vt + _i)
if os.environ.get("TRACE_FN"):     # log the entry of these callees (a0..a3, o32 stack words 4..8, normalised) on both sides
    for _fn in os.environ["TRACE_FN"].split(","):
        for e in (V, O):
            def _ent(uc, ad, sz, ud, e=e, _fn=_fn):
                g = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
                sp = e.get_reg(UC_MIPS_REG_SP); fr = sp if e is V else struct.unpack("<I", e.read(sp + 16, 4))[0]
                st = list(struct.unpack("<5I", e.read(fr + 16, 20)))
                cr = ()
                if _fn == "subsection":     # content of knot_x / knot_y (a2 / a3, 129 s16) and the 512 bins (stack word 4)
                    import zlib
                    cr = tuple(zlib.crc32(bytes(e.read(p_, n_))) for p_, n_ in ((g[2], 258), (g[3], 258), (st[0], 2048)))
                LOG[id(e)].append(("@" + _fn,) + tuple(norm(e, x) for x in g[1:] + st) + cr)      # a0: out buffer on the stack
                ra = e.get_reg(UC_MIPS_REG_RA); hd = []
                def _ret(uc, ad2, sz2, ud2, e=e, _fn=_fn, a0=g[0], hd=hd):
                    o = tuple(struct.unpack("<9i", e.read(a0, 36))) if _fn == "subsection" else ()
                    LOG[id(e)].append(("<" + _fn, e.get_reg(UC_MIPS_REG_V0), e.get_reg(UC_MIPS_REG_V1) if _fn != "subsection" else 0) + o)
                    e.uc.hook_del(hd[0])
                hd.append(e.uc.hook_add(UC_HOOK_CODE, _ret, None, ra, ra))
            ad = e.symaddr[_fn if e is V else "LD_" + _fn]; e.uc.hook_add(UC_HOOK_CODE, _ent, None, ad, ad)
SNAP = {}
if os.environ.get("PRINT_FN"):     # print the entry a0..a3 + o32 stack words 4..7 of these callees (stdout only, not compared)
    for _fn in os.environ["PRINT_FN"].split(","):
        for e in (V, O):
            def _pe(uc, ad, sz, ud, e=e, _fn=_fn):
                g = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
                sp = e.get_reg(UC_MIPS_REG_SP); fr = sp if e is V else struct.unpack("<I", e.read(sp + 16, 4))[0]
                print("F %s %s %s" % (_fn, "VO"[e is O], [norm(e, x) for x in g + list(struct.unpack("<4I", e.read(fr + 16, 16)))]), flush=True)
                SNAP[id(e)] = {r: struct.unpack("<%dI" % (size[r] // 4), e.read(base[id(e)][r], size[r])) for r in size}
                if id(V) in SNAP and id(O) in SNAP:      # both sides reached FUNC: blob words that differ at its entry
                    d_ = ["%s+%#x %s/%s" % (r, 4 * i, norm(V, x), norm(O, y)) for r in size for i, (x, y) in
                          enumerate(zip(SNAP[id(V)][r], SNAP[id(O)][r])) if x != y and norm(V, x) != norm(O, y)]
                    print("F %s entry: %d words differ: %s" % (_fn, len(d_), "; ".join(d_[:12])), flush=True); SNAP.clear()
            e.uc.hook_add(UC_HOOK_CODE, _pe, None, e.symaddr[_fn if e is V else "LD_" + _fn], e.symaddr[_fn if e is V else "LD_" + _fn])
if os.environ.get("WATCH"):       # removed (openimp #1429): a UC_HOOK_MEM_WRITE makes Unicorn 2.1 re-execute stores in
    sys.exit("oracle: WATCH is gone - memory-write hooks re-execute delay-slot stores (#1429); use DUMPW / PRINT_FN")   # delay slots
SEEN = set()
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: SEEN.add(ad), None, FN[id(V)], FN[id(V)] + VSIZE - 1)
stk = O.alloc(64, bytes(64))
MARK = {id(e): e.heap_ptr for e in (V, O)}
X = [a.seed or 1]
def nx():
    x = X[0]; x ^= (x << 13) & 0xffffffff; x ^= x >> 17; x ^= (x << 5) & 0xffffffff; X[0] = x; return x
def word():
    x = nx()
    if (x & 15) < 13: return nx()
    k = (x >> 4) % 5
    return nx() & 0xff if k == 4 else (0, 1, 0xffffffff, 0x80000000)[k]
BINW = None
if a.bin:
    _b = open(a.bin, "rb").read()[0x18 + TPS[0] - 0x13100:][:TPS[1]]
    if len(_b) != TPS[1]: sys.exit("oracle: %s too short for the tparams slice" % a.bin)
    BINW = list(struct.unpack("<%dI" % (TPS[1] // 4), _b))
# #1491: tisp_init runs tiziano_gamma_init (tx-isp-t23.ko 0x17520) before tiziano_adr_init (0x17588); its
# tiziano_gamma_params_refresh (0x1ba8c..0x1bacc) copies tparams+0x15998 / +0x15a9a (258 bytes each) into
# tiziano_gamma_lut / tiziano_gamma_lut_wdr, which tiziano_adr_gamma_refresh reads back through
# tisp_gamma_param_array_get (0x32f5c).  Both LUTs lie outside the blobs (not compared), so the harness does that copy
# on both sides (from --bin, else from the vendor tparams .data); left at their .bss zero the ADR curve is flat and
# the stock subsection bin index leaves the 512 bins ("clamp", openimp #1391)
GLUTS = (("tiziano_gamma_lut", 0x15998), ("tiziano_gamma_lut_wdr", 0x15a9a))
GLUT = {}
for _nm, _o in GLUTS:
    GLUT[_nm] = (open(a.bin, "rb").read()[0x18 + _o - 0x13100:][:258] if a.bin else V.read(V.symaddr["tparams"] + _o, 258))
    if len(GLUT[_nm]) != 258: sys.exit("oracle: no gamma LUT at tparams+%#x" % _o)
# #1491: the ADR curves are monotone sensor tables, not per-frame state.  tiziano_adr_params_refresh copies
# tparams+0x275d8 / +0x276da (258 bytes, tx-isp-t23.ko 0x33ee0..0x33f08) into param_adr_gam_x_array (.data 0x2f1cc) /
# param_adr_gam_y_array (0x2efc4); tiziano_adr_gamma_refresh maps the gamma LUT through them with the .data tables
# histSub_4096 (0x2e5b8) / histSub_4096_diff (0x2e598) into param_adr_gam_y_array_def (0x2f0c8).  --perturb leaves
# the tparams curve words (no --bin: the vendor tparams .data words), --redraw keeps the curve words the prep wrote,
# and the two histSub tables keep their vendor .data values (random knots break the order the stock subsection
# relies on -> its bin index leaves the 512 bins = "clamp").  CURVE_RND=1: the old fully random curves.
def _wi(lo, n, base): return set(range((lo - base) // 4, (lo + n + 3 - base) // 4))
KTP = set().union(*(_wi(o, 258, TPS[0]) for o in (0x275d8, 0x276da) if TPS[0] <= o and o + 258 <= TPS[0] + TPS[1]))
KD = set().union(*(_wi(o, 258, ROFF["data"]) for o in (0x2f1cc, 0x2efc4, 0x2f0c8)))
CD = {i: struct.unpack("<I", V.read(base[id(V)]["data"] + 4 * i, 4))[0]
      for i in set().union(*(_wi(o, n_, ROFF["data"]) for o, n_ in ((0x2e5b8, 0x24), (0x2e598, 0x20))))}
TPDEF = {i: struct.unpack("<I", V.read(TP[id(V)] + 4 * i, 4))[0] for i in KTP}
if os.environ.get("CURVE_RND"): KTP, KD, CD = set(), set(), {}
def glut(e):
    if os.environ.get("NO_GLUT"): return       # debug: the old harness (LUTs left at zero)
    for _nm, _ in GLUTS: e.write(e.symaddr[_nm], GLUT[_nm])
bad = 0; cv = {}; stops = {}
for n in range(a.n):
    img = {r: [word() for _ in range(size[r] // 4)] for r in size}; tpi = [word() for _ in range(TPS[1] // 4)]
    if a.image and a.func not in PREP and n % 2:
        for r in size:
            for i in range(size[r] // 4):
                if INIT[id(V)][r][i] == INIT[id(O)][r][i] and nx() % a.image: img[r][i] = INIT[id(V)][r][i]
    if BINW:      # day bank of a real tuning bin, a few words replaced (file offset = 0x18 header + tparams offset - 0x13100)
        tpi = [w if nx() % a.perturb or i in KTP else t for i, (w, t) in enumerate(zip(BINW, tpi))]
    else:
        for i in KTP: tpi[i] = TPDEF[i]
    for i, w in CD.items(): img["data"][i] = w
    args = []
    for k in ARGS:
        if k == "mode":
            w, h = MODES[n % len(MODES)] if n % 4 or os.environ.get("MODES_ONLY") else (64 + nx() % 4032, 64 + nx() % 4032); args += [w, h]
        elif k == "small": args.append(nx() & 3)
        else: args.append(nx())
    RD[0] = nx()
    for k, c in enumerate(CTRL):     # (region, offset[, 2 = enable flag: 0/1 only, #1491: a random flag word runs
        r, off = c[0], c[1]           # tiziano_adr_5x5_param_distance into the instruction cap on both sides = prep-stop)
        rv = nx(); v = (c[3] if len(c) > 3 else (0, 1, None))[(n // 4 + k) % (c[2] if len(c) > 2 else 3)]   # c[3]: own value cycle
        if v is None: v = rv
        if r == "tp": tpi[(off - TPS[0]) // 4] = v
        else: img[r][(off - ROFF[r]) // 4] = v
    DIV0[0] = False
    if a.func in PREP:
        pa = [nx()] + [x // PREPDIV.get(a.func, 1) for x in MODES[n % (6 if os.environ.get("PREP_FAST") else len(MODES))]]; pim = {}; PSTOP = [False]   # PREP_FAST: sizes with fixed tables
        for e in (V, O):
            for r in size: e.write(base[id(e)][r], struct.pack("<%dI" % (size[r] // 4), *INIT[id(e)][r]))
            e.write(TP[id(e)], struct.pack("<%dI" % len(tpi), *tpi)); e.heap_ptr = MARK[id(e)]; glut(e)
            pr = e.call(PREP[a.func], *pa) if e is V else e.call("LD_" + PREP[a.func], *(pa + [0]), stack_args=(stk,))
            if pr.stop or pr.insns >= e.max_insns: PSTOP[0] = True      # emu_start(count=) ends silently at the cap (#1429)
            if os.environ.get("ORACLE_TRACE") and (pr.stop or pr.insns >= e.max_insns):
                pc = e.get_reg(UC_MIPS_REG_PC); fa = max((x for x in CODE[id(e)] if x <= pc), default=0)
                print("case %d prep %s: %d insns, stop %s, pc %s+%#x, redraw %d" % (n, "VO"[e is O], pr.insns, pr.stop,
                      CODE[id(e)].get(fa, "?"), pc - fa, REDRAW[n % len(REDRAW)]), flush=True)
            pim[id(e)] = {r: list(struct.unpack("<%dI" % (size[r] // 4), e.read(base[id(e)][r], size[r]))) for r in size}
        for r in size:
            for i in range(size[r] // 4):
                wv, wo = pim[id(V)][r][i], pim[id(O)][r][i]
                if isinstance(norm(V, wv), tuple) or isinstance(norm(O, wo), tuple) or wv != wo: img[r][i] = None
                elif nx() % REDRAW[n % len(REDRAW)] or (r == "data" and i in KD): img[r][i] = wv       # else: keep the random word of this state
        HP = {id(e): e.heap_ptr for e in (V, O)}
        if a.stats and a.func in STATS and n % 8 != 7:     # plausible statistics for the frame size of the prep init
            _ar = pa[1] * pa[2]; _lim = (2 * (_ar // (4, 4, 8, 64)[nx() % 4]) // 512 + 2, (_ar // 4) * (1, 8, 60, 250)[nx() % 4] // 16 + 2,
                                         (_ar >> 10) // (1, 2, 8)[nx() % 3] + 2)
            for (_o, _n), _m in zip(STATS[a.func], _lim):
                for i in range(_n): img["bss"][(_o - ROFF["bss"]) // 4 + i] = nx() % _m
    for r, va, m, m8 in SIZEW.get(a.func, ()):
        img[r][(va - ROFF[r]) // 4] = nx() % (m if n % 8 else m8)
    res = []; OOB[0] = False; KNOT[0] = False; IM = {}
    for e in (V, O):
        im = {r: list(img[r]) for r in size}; psl = set()
        if a.func in PREP:
            for r in size:
                for i, w in enumerate(im[r]):
                    if w is None: im[r][i] = pim[id(e)][r][i]; psl.add((r, i))
        for k, (r, off, ch) in enumerate(PTRS):
            tr, ta = ch[(n + k) % len(ch)]; im[r][(off - ROFF[r]) // 4] = base[id(e)][tr] + ta - ROFF[tr]; psl.add((r, (off - ROFF[r]) // 4))
        if a.stub_fpga and n % 4 != 3:     # a rising EV list where adr_ev_list_now points, the EV on / between / outside its knots
            _t = norm(e, im["data"][(0x2eeb0 - ROFF["data"]) // 4]); _rn = random.Random(a.seed * 7919 + n); _k = n % 20
            _ev = sorted(_rn.sample(range(1, 1 << 20), 9))
            if isinstance(_t, tuple) and _t[0] in size and _t[1] + 36 <= size[_t[0]]:
                im[_t[0]][_t[1] // 4:_t[1] // 4 + 9] = _ev
                im["bss"][(0x13e8c - ROFF["bss"]) // 4] = (_ev[0] - 1 if _k == 0 else _ev[_k - 1] if _k < 10 else _ev[8] + 5 if _k == 18 else
                                                           _rn.randrange(_ev[_k - 10] + 1, _ev[_k - 9] + 1) if _k < 18 else _rn.getrandbits(32))
                im["bss"][(0x13e88 - ROFF["bss"]) // 4] = 0 if n % 16 == 5 else 1      # ev_changed
            if n % 5 == 2:     # first block: map_kneepoint_y (= _pre) on / next to its caps 0xff5 + knee (the copy arm of the step limit)
                for _j in range(11):
                    im["data"][(0x2ea28 - ROFF["data"]) // 4 + _j] = im["data"][(0x2e608 - ROFF["data"]) // 4 + _j] = 0xff5 + _j + _rn.randrange(-1, 2)
        for r in size: e.write(base[id(e)][r], struct.pack("<%dI" % len(im[r]), *im[r]))
        e.write(TP[id(e)], struct.pack("<%dI" % len(tpi), *tpi))
        LOG[id(e)] = []; e.heap_ptr = HP[id(e)] if a.func in PREP else MARK[id(e)]; glut(e)
        r_ = e.call(FN[id(e)], *args) if e is V else e.call(FN[id(e)], *(args + [0] * (4 - len(args))), stack_args=(stk,))
        out = {r: [(w, norm(e, w)) if w != w0 or (r, i) in psl else (w, w)
                   for i, (w, w0) in enumerate(zip(struct.unpack("<%dI" % (size[r] // 4), e.read(base[id(e)][r], size[r])), im[r]))] for r in size}
        tpo = list(struct.unpack("<%dI" % len(tpi), e.read(TP[id(e)], TPS[1])))
        LOG[id(e)] = [x for x in LOG[id(e)] if x[0] not in NOCMP]
        v0n = norm(e, r_.v0)
        res.append((r_.stop or ("max_insns" if r_.insns >= e.max_insns else None), out, tpo, list(LOG[id(e)]), v0n)); IM[id(e)] = im
        if os.environ.get("DUMPW"):      # DUMPW=data:0x2d54:9: print these blob words per state and side
            _r, _o, _k = os.environ["DUMPW"].split(":"); _o = int(_o, 0) // 4
            print("dump %d %s %s" % (n, "VO"[e is O], " ".join("%x" % out[_r][_o + i][0] for i in range(int(_k)))), flush=True)
        if os.environ.get("ORACLE_TRACE"):
            pc = e.get_reg(UC_MIPS_REG_PC); fa = max((x for x in CODE[id(e)] if x <= pc), default=0)
            print("case %d %s: %d insns, stop %s, %d calls, pc %s+%#x" % (n, "VO"[e is O], r_.insns, r_.stop, len(LOG[id(e)]),
                  CODE[id(e)].get(fa, "?"), pc - fa), flush=True)
    key = "mode" if n % 4 else "rndsize"; cv[key] = cv.get(key, 0) + 1
    for k in (0, 1):
        if res[k][0] is not None: stops["%s:%s" % ("VO"[k], res[k][0])] = stops.get("%s:%s" % ("VO"[k], res[k][0]), 0) + 1
    if a.func in PREP and PSTOP[0]:
        cv["prep-stop"] = cv.get("prep-stop", 0) + 1; continue  # the prep init did not finish on one side: states differ
    if DIV0[0]:
        cv["div0"] = cv.get("div0", 0) + 1; continue      # vendor divided by zero (prep or FUNC): undefined, not compared
    if OOB[0]:
        cv["clamp"] = cv.get("clamp", 0) + 1; continue      # stock bin index out of range: #1391 clamp domain
    if KNOT[0]:
        cv["knot-1"] = cv.get("knot-1", 0) + 1; continue    # #1435: vendor read knot[-1], ours clamps to knot 0
    if res[0][0] is not None and res[1][0] is not None and "max_insns" not in (res[0][0], res[1][0]):
        cv["both-stop"] = cv.get("both-stop", 0) + 1; continue     # both sides fault (random pointer word): counted, not compared
    if a.cap_is_diff and res[0][0] is None and res[1][0] == "max_insns":
        bad += 1; cv["o-cap"] = cv.get("o-cap", 0) + 1
        if bad <= a.show: print("case %d: only our side reaches the instruction cap" % n)
        continue
    if "max_insns" in (res[0][0], res[1][0]):
        cv["max_insns"] = cv.get("max_insns", 0) + 1; continue     # runaway loop on random tables: not compared, counted
    cv["compared"] = cv.get("compared", 0) + 1     # #1491: states that reached the comparison (MIN_COMPARED guard)
    weq = all(x[0] == y[0] or x[1] == y[1] for r in size for x, y in zip(res[0][1][r], res[1][1][r]))
    if not weq or res[0][2:] != res[1][2:] or (res[0][0] is None) != (res[1][0] is None):
        bad += 1
        if bad <= a.show:
            d = ["%s+%#x v=%s o=%s (in %s/%s)" % (r, i * 4, x[1], y[1], norm(V, IM[id(V)][r][i]), norm(O, IM[id(O)][r][i])) for r in size for i, (x, y) in enumerate(zip(res[0][1][r], res[1][1][r])) if x[0] != y[0] and x[1] != y[1]]
            d += ["tp+%#x v=%x o=%x" % (TPS[0] + 4 * i, x, y) for i, (x, y) in enumerate(zip(res[0][2], res[1][2])) if x != y]
            ind = ["%s+%#x %s/%s" % (r, i * 4, norm(V, x), norm(O, y)) for r in size for i, (x, y) in enumerate(zip(IM[id(V)][r], IM[id(O)][r]))
                   if x != y and norm(V, x) != norm(O, y)]
            print("  case %d: %d input words differ V/O after prep: %s" % (n, len(ind), "; ".join(ind[:8])))
            lv, lo = res[0][3], res[1][3]; j = next((i for i in range(min(len(lv), len(lo))) if lv[i] != lo[i]), min(len(lv), len(lo)))
            print("case %d args %s: stop %s/%s; log %d/%d first diff @%d v=%s o=%s; v0 %s/%s; %d words differ: %s" % (
                  n, ["%x" % x for x in args], res[0][0], res[1][0], len(lv), len(lo), j, lv[j] if j < len(lv) else "-",
                  lo[j] if j < len(lo) else "-", res[0][4], res[1][4], len(d), "; ".join(d[:6])))
miss = sorted(set(range(FN[id(V)], FN[id(V)] + VSIZE, 4)) - SEEN)
if os.environ.get("COVMAP"):      # never-run vendor ranges (module .text offsets)
    _o = V.symaddr[a.func] - V.secbase[secidx[".text"]] - FN[id(V)]; _rr = []
    for x in miss:
        if _rr and x == _rr[-1][1] + 4: _rr[-1][1] = x
        else: _rr.append([x, x])
    print("never run:", " ".join("%x-%x" % (b + _o, c + _o) for b, c in _rr))
print("oracle_t23_adr_deep %s: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s; stops %s" % (
      a.func, a.n, bad, len(SEEN), VSIZE // 4, " ".join("%x" % (x - FN[id(V)] + V.symaddr[a.func] - V.secbase[secidx[".text"]]) for x in miss[:10]) or "-",
      " ".join("%s:%d" % kv for kv in sorted(cv.items())), stops or "-"))
if os.environ.get("COVOUT"):      # executed vendor instruction addresses (module .text offsets), for merging shards
    open(os.environ["COVOUT"], "w").write("".join("%x\n" % (x - V.secbase[secidx[".text"]]) for x in sorted(SEEN)))
# #1491: an oracle whose states all land in not-compared domains passes with 0 mismatches and proves nothing.
# #1681: the default is half of --n (MIN_COMPARED overrides it), so a blind entry fails without an extra setting
MINC = int(os.environ.get("MIN_COMPARED", (a.n + 1) // 2))
if cv.get("compared", 0) < MINC:
    print("oracle_t23_adr_deep %s: only %d of %d states compared (MIN_COMPARED=%d): harness blind" % (a.func, cv.get("compared", 0),
          a.n, MINC)); sys.exit(1)
sys.exit(1 if bad else 0)
