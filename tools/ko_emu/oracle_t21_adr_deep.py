#!/usr/bin/env python3
"""oracle_t21_adr_deep.py VENDOR_T21_KO OUR_T21_O FUNC [--n 1000] [--seed 539] [--show N] [--bin FILE] [--src INC]

openimp #539 (OEM layer, worker oem1213): step 2 of the de-lift order for the big T21 per-frame ADR / defog functions:
the vendor FUNC (tx-isp-t21.ko) against our L_<FUNC> (driver/t21/tx_isp_t21_adr_oem.inc, OUR_T21_O = a build of
tx_isp_t21_recovered.c) in Unicorn, every module callee running for real on both sides (Tiziano_adr_fpga, subsection,
fix_point_*, tisp_math_exp2, Tiziano_defog_fpga ...).  The objects are the lift_vamap entries of INC (vendor
.data / .bss address -> our object), so both sides get the same words in every object the lifted code can reach.
State: every object random, tparams 0x6640.. from the day bank of a real T21 tuning bin (--bin, a few words
perturbed); then the prep init runs on both sides (vendor tiziano_adr_init / tiziano_defog_init against our C
rewrite, a sensor mode as arguments; a prep difference is a mismatch of the init), then the per-frame statistics
objects are re-drawn and every other non-pointer word with probability 1/REDRAW.  Trapped on both sides (logged,
pointers normalised to object + offset / function name): system_reg_write, system_reg_read (a per-call
pseudo-random word), tisp_event_push, private_dma_cache_sync, isp_printf; callback registrations are not compared
(ours: different glue).  memcpy / memset / 64-bit helpers are HLE.  Compared: every object word (raw or
normalised) and the call log; the return value is not compared (void functions).
Domains (counted, not compared): div0 = a vendor div / divu with a zero divisor ran (undefined result, openimp #1429),
oob = the vendor subsection read a histogram bin outside 0..511 (unchecked index, out-of-bounds read), knot-1 = a
vendor knot search matched the first knot and read the word in front of the knot table (layout-dependent),
max_insns, both-stop (both sides fault on a random pointer word), prep-stop.
Counted and compared: uninit-read = a vendor function read a word of its own frame before writing it (both frames are
zeroed at entry; the vendor Tiziano_defog_fpga gets the lift's s4 = 0, openimp #1440, see UREG).
Coverage: vendor instructions executed per function of COVER.  Nothing of the vendor module is stored here.
Debug (env): ORACLE_TRACE=1 (stop pc per side), COVMAP=1 (never-run vendor ranges), DUMPO=name:word:count,
ONLY=n,.. (FUNC only in these states, same random stream), PRINT_FN=f,g (callee entry arguments), STATS=a,b (other statistics objects), COVOUT=file,
PROF=N (top N functions by instructions per equal state, both sides; openimp #1482).
--session (openimp #2605, tisp_adr_process only): ours is the driver's entry tisp_adr_process with t21_adr_skip = 2, as
after the stream-on of a kept session.  Calls 1 and 2 must do nothing but count down (no trapped call, no object word, no
other word of our .data / .bss), call 3 is compared with stock like FUNC, call 4 (stock: its second call) again, and
t21_adr_regs must then repeat the register writes of the stock run (the last 163 of its call log) and change no word.
--scene: the per-frame ADR statistics look like those of a picture (tiziano_adr_get_data: 512-bin histogram with one to three
peaks, 20 blocks with a mean and five bins) and every other object starts with its load-time content, not random words.
MIN_COMPARED=N: fewer than N equal states fail (blind run).
"""
import argparse, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, _q, _arg64b, _ret64
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_0, UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3,
                                UC_MIPS_REG_PC, UC_MIPS_REG_RA, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP, UC_MIPS_REG_S8, UC_MIPS_REG_S4)

MODES = [(1920, 1080), (1280, 720), (2048, 1536), (2304, 1296), (2560, 1440), (2592, 1944), (1440, 1080), (1008, 1008),
         (1296, 1296), (1536, 1536), (1728, 972), (1760, 990), (640, 360), (1280, 960)]
# statistics objects (written per frame by tiziano_adr_get_data / tiziano_defog_get_data from the DMA buffers) + EV
ADR_STATS = ("adr_hist", "adr_block_hist", "adr_block_y", "tisp_adr_ev_now")
DEFOG_STATS = ("defog_meam_block_r", "defog_meam_block_g", "defog_meam_block_b", "defog_meam_block_y",
               "defog_variance_block", "defog_detial_block", "tisp_defog_ev_now")
ADR_CTL = (("tisp_adr_ev_changed", 0),)
DEFOG_CTL = (("tisp_defog_ev_changed", 0),)
# FUNC: (prep init, statistics objects re-drawn after the prep, control words (object, word): state n -> 0 / 1 / random
#        by (n // 4 + k) % 3, vendor functions whose coverage is reported)
FUNCS = {
    "tiziano_adr_algorithm": ("tiziano_adr_init", ADR_STATS, ADR_CTL, ("tiziano_adr_algorithm", "Tiziano_adr_fpga")),
    "tisp_adr_process": ("tiziano_adr_init", ADR_STATS, ADR_CTL, ("tisp_adr_process", "tiziano_adr_algorithm", "Tiziano_adr_fpga")),
    "tiziano_defog_algorithm": ("tiziano_defog_init", DEFOG_STATS, DEFOG_CTL, ("tiziano_defog_algorithm", "Tiziano_defog_fpga")),
    "tisp_defog_process": ("tiziano_defog_init", DEFOG_STATS, DEFOG_CTL, ("tiziano_defog_algorithm", "Tiziano_defog_fpga")),
}
# --modes: Tiziano_adr_fpga mode words (object, word, values): map mode, target-luma mode, contrast-weight mode, slope limit
MODEW = (("adr_map_mode", 0, (0, 1, 2, 3)), ("adr_block_light", 0, (0, 1, 2, 3, 4)), ("adr_block_light", 14, (0, 1, 2)),
         ("adr_light_end", 25, (0, 1, 1, 2)))
TRAPS = ("system_reg_write", "system_reg_read", "tisp_event_set_cb", "tisp_event_push", "system_irq_func_set",
         "private_dma_cache_sync", "isp_printf")
NOCMP = ("system_irq_func_set", "tisp_event_set_cb")
SKIP_OBJ = ("tparams_day", "tparams_night")
TP_BIN = 0x6640           # tparams bytes from here come from the tuning bin (file offset 0x18, 0xed40 bytes)

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("func")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--show", type=int, default=3)
ap.add_argument("--modes", action="store_true", help="ADR: draw the Tiziano_adr_fpga mode words from their small value sets (MODEW)")
ap.add_argument("--bin", default=None, help="T21 sensor tuning bin: tparams 0x6640.. from its day bank")
ap.add_argument("--perturb", type=int, default=16, help="--bin: replace a tparams word by a random one with probability 1/PERTURB")
ap.add_argument("--redraw", type=int, default=16, help="after the prep: re-draw a non-pointer word with probability 1/REDRAW")
ap.add_argument("--src", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../driver/t21/tx_isp_t21_adr_oem.inc"))
ap.add_argument("--session", action="store_true", help="tisp_adr_process: the driver entry over the start of a kept session (#2605)")
ap.add_argument("--scene", action="store_true", help="ADR statistics of a plausible picture (#2605)")
a = ap.parse_args()
if a.session and a.func != "tisp_adr_process": sys.exit("oracle: --session is for tisp_adr_process")
PREPF, STATS, CTRL, COVER = FUNCS[a.func]
V = KoEmu(a.vendor, max_insns=int(os.environ.get("VMAX", 6_000_000))); O = KoEmu(a.ours, max_insns=int(os.environ.get("OMAX", 12_000_000)))
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)
secidx = {s.name: i for i, s in enumerate(V.elf.iter_sections())}
# lift_vamap of the OEM layer: stock VA (0x14 .data / 0x19 .bss + section offset) -> our object (+ offset)
OBJ = []      # (name, vendor addr, our addr, size, lift VA)
for m in re.finditer(r"\{ 0x([0-9a-f]+)u, (\d+)u, \(uintptr_t\)(.*?) \},?\n", open(a.src).read()):
    va, n_, ex = int(m.group(1), 16), int(m.group(2)), m.group(3)
    sec = {0x14: ".data", 0x19: ".bss"}.get(va >> 24)
    mm = re.search(r"&?(\w+)(?: \+ (\d+))?\)*$", ex)
    if not sec or not mm or mm.group(1) in SKIP_OBJ: continue
    if mm.group(1) not in O.symaddr: sys.exit("oracle: our object has no %s" % mm.group(1))
    OBJ.append((mm.group(1), V.secbase[secidx[sec]] + (va & 0xffffff), O.symaddr[mm.group(1)] + int(mm.group(2) or 0), n_ & ~3, va))
OBJ = [o for o in OBJ if o[3] >= 4]
TPO = next(o for o in OBJ if o[0] == "tparams")
if os.environ.get("STATS"): STATS = tuple(os.environ["STATS"].split(","))     # debug: other statistics objects
STATS = [o for o in OBJ if o[0] in STATS]
ONLY = set(int(x) for x in os.environ["ONLY"].split(",")) if os.environ.get("ONLY") else None   # debug: run FUNC only here
CODE = {}
for e, strip in ((V, ""), (O, "L_")):
    m = {}
    for s in e.elf.get_section_by_name(".symtab").iter_symbols():
        if s["st_info"]["type"] == "STT_FUNC" and s.name in e.symaddr:
            m.setdefault(e.symaddr[s.name], s.name[len(strip):] if s.name.startswith(strip) else s.name)
    CODE[id(e)] = m
VTXT = {}
for sy in V.elf.get_section_by_name(".symtab").iter_symbols():
    if sy["st_info"]["type"] == "STT_FUNC" and sy["st_shndx"] == secidx[".text"]: VTXT.setdefault(sy["st_value"], sy.name)
SORTED = {id(V): sorted((o[1], o[3], o[0]) for o in OBJ), id(O): sorted((o[2], o[3], o[0]) for o in OBJ)}
LIFTVA = sorted((o[4], o[3], o[0]) for o in OBJ)
import bisect
def _find(tab, w):
    i = bisect.bisect_right(tab, (w, 1 << 40, "")) - 1
    if i >= 0 and tab[i][0] <= w < tab[i][0] + tab[i][1]: return (tab[i][2], w - tab[i][0])
    return None
def norm(e, w):
    r = _find(SORTED[id(e)], w)
    if r: return r
    if w in CODE[id(e)]: return ("fn", CODE[id(e)][w])
    if MARK[id(e)] <= w < e.heap_ptr: return ("heap", w - MARK[id(e)])
    if e is O:
        r = _find(LIFTVA, w)
        if r: return r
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
        if name == "system_reg_write": LOG[id(e)].append((name, g[0], g[1])); return 0
        LOG[id(e)].append((name,) + tuple(norm(e, x) for x in g[:3 if name in NOCMP else 1 if name == "system_reg_read" else 4]))
        if name == "system_reg_read":
            k = len([x for x in LOG[id(e)] if x[0] == name]); return (g[0] * 2654435761 + k * 40503 + RD[0]) & 0xffffffff
        return 0
    return call
for e in (V, O):
    for name in TRAPS:
        f = mk(e, name)
        if name in e.symaddr and e.symaddr[name] not in e.stubname:
            ad = e.symaddr[name]
            # v1 is kept: GCC's IPA register allocation lets our callers keep live values in v1 across a call to
            # a same-unit void trap (system_reg_write), so v1 = 0 here broke our prep (openimp #1482)
            def h(uc, addr, sz, ud, f=f, e=e):
                v = f(); e.set_reg(UC_MIPS_REG_V0, v); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
            e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
        else: e.hle[name] = f
def valloc(e):
    n = e.get_reg(UC_MIPS_REG_A0)
    if n == 0 or n > (1 << 20): return 0
    return e.alloc(n, bytes(n))
for e in (V, O):
    e.hle["div64_u64"] = lambda e: _ret64(_q(e) // _arg64b(e) if _arg64b(e) else 0)
    e.hle["div_u64"] = lambda e: _ret64(_q(e) // e.get_reg(UC_MIPS_REG_A2) if e.get_reg(UC_MIPS_REG_A2) else 0)
    for nm in ("vmalloc", "private_vmalloc", "kmalloc", "__kmalloc", "private_kmalloc"): e.hle[nm] = valloc
    for nm in ("vfree", "private_vfree", "kfree", "private_kfree", "__dynamic_pr_debug", "printk", "_raw_spin_lock_irqsave",
               "_raw_spin_unlock_irqrestore", "warn_slowpath_fmt", "warn_slowpath_null"): e.hle.setdefault(nm, lambda e: 0)
# openimp #1429: a vendor div / divu by zero has no defined result -> state counted as "div0", not compared
DIV0 = [False]
_vt = V.secbase[secidx[".text"]]; _tx = V.elf.get_section_by_name(".text").data()
for _i in range(0, len(_tx), 4):
    _w = struct.unpack_from("<I", _tx, _i)[0]
    if _w >> 26 == 0 and (_w & 0x3f) in (0x1a, 0x1b) and (_w >> 6) & 0x3ff == 0:
        def _d0(uc, ad, sz, ud, _rt=(_w >> 16) & 31):
            if _rt == 0 or V.uc.reg_read(UC_MIPS_REG_0 + _rt) == 0: DIV0[0] = True
        V.uc.hook_add(UC_HOOK_CODE, _d0, None, _vt + _i, _vt + _i)
# the vendor subsection (0x12d44) indexes the 512 histogram bins (stack word 4, 112(sp) after its prologue) unchecked:
# a state whose bin index leaves 0..511 reads outside the object (vendor out-of-bounds read, undefined) -> "oob"
OOB = [False]
for _pc, _rg in ((0x12ed0, UC_MIPS_REG_V0), (0x1300c, UC_MIPS_REG_V0), (0x1316c, UC_MIPS_REG_S8), (0x13170, UC_MIPS_REG_V0)):
    def _bin(uc, ad, sz, ud, _rg=_rg):
        bins = struct.unpack("<I", V.read(V.get_reg(UC_MIPS_REG_SP) + 112, 4))[0]
        if (V.get_reg(_rg) - bins) & 0xffffffff >= 512 * 4: OOB[0] = True
    V.uc.hook_add(UC_HOOK_CODE, _bin, None, _vt + _pc, _vt + _pc)
# the vendor knot searches (4 in subsection, 1 in subsection_map) interpolate from knot[i - 1] also when the first knot
# already matches (i == 0): they read the word in front of the knot table, i.e. the neighbouring object, which differs
# between the vendor and our layout -> "knot-1" (out-of-bounds read, layout-dependent, not compared)
KNOT = [False]
for _pc, _rg in ((0x12e30, UC_MIPS_REG_V1), (0x12f68, UC_MIPS_REG_V1), (0x130a4, UC_MIPS_REG_V1), (0x13204, UC_MIPS_REG_V1),
                 (0x12c60, UC_MIPS_REG_V0)):
    def _kn(uc, ad, sz, ud, _rg=_rg):
        if V.get_reg(_rg) == 0: KNOT[0] = True
    V.uc.hook_add(UC_HOOK_CODE, _kn, None, _vt + _pc, _vt + _pc)
VSYM = {s.name: (s["st_value"], s["st_size"]) for s in V.elf.get_section_by_name(".symtab").iter_symbols()
        if s["st_info"]["type"] == "STT_FUNC" and s["st_shndx"] == secidx[".text"]}
SEEN = set()
for _f in COVER:
    _a, _n = VSYM[_f]; V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: SEEN.add(ad), None, _vt + _a, _vt + _a + _n - 1)
if os.environ.get("PRINT_FN"):     # debug: entry a1..a3 + o32 stack words 4..8 of these callees (normalised), crc of the
    import zlib                   # 512 words behind a2 / a3 / stack word 4 (subsection: knot tables, bins)
    for _fn in os.environ["PRINT_FN"].split(","):
        for e in (V, O):
            def _pe(uc, ad, sz, ud, e=e, _fn=_fn):
                g = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
                sp = e.get_reg(UC_MIPS_REG_SP); fr = sp if e is V else struct.unpack("<I", e.read(sp + 16, 4))[0]
                st_ = list(struct.unpack("<5I", e.read(fr + 16, 20)))
                cr = []
                for p_ in (g[2], g[3], st_[0]):
                    try: cr.append("%08x" % zlib.crc32(e.read(p_, 2048)))
                    except Exception: cr.append("-")
                print("F %s %s %s crc %s" % (_fn, "VO"[e is O], [norm(e, x) for x in g[1:] + st_], " ".join(cr)), flush=True)
            _ad = e.symaddr[_fn if e is V else "L_" + _fn]; e.uc.hook_add(UC_HOOK_CODE, _pe, None, _ad, _ad)
# uninit (openimp #1440): a vendor function of COVER can read a word of its own stack frame that this call has not
# written (an uninitialised local: the vendor result depends on stack garbage, ours on the lift's static frame, e.g.
# Tiziano_defog_fpga frame word 188 at 0x162f4 / 0x160cc in the first block).  Both sides get the same garbage: the
# vendor frame is zeroed at the entry of the function and our static frame of the same size (frame.N of L_<fn>) at
# the entry of L_<fn>; the states with such a read are counted as "uninit-read" and compared.  Loads / stores are
# decoded in a code hook (no mem hooks: Unicorn re-executes delay-slot stores); memcpy / memset (HLE) mark their
# destination.  UNINIT=f,g overrides the function list, UNINIT_SHOW=1 prints frame word + pc, NOZERO=1 = old harness.
# POISON=<word> (openimp #1491): the vendor frame and s4 start with this word instead of 0; a state that then differs
# shows that the comparison sees the uninitialised reads at all.
_PZ = int(os.environ.get("POISON", "0"), 0)
UNIF = [False]; UNI = {}
_RG = [getattr(__import__("unicorn.mips_const", fromlist=["x"]), "UC_MIPS_REG_%d" % r) for r in range(32)]
def _umark(a0, n):
    if "lo" in UNI:
        for x in range(a0 & ~3, a0 + n, 4):
            if UNI["lo"] <= x < UNI["hi"]: UNI["w"].add(x - UNI["lo"])
for _uf in (os.environ["UNINIT"].split(",") if os.environ.get("UNINIT") else COVER):
    _ua, _un = VSYM[_uf]; _p0 = struct.unpack("<I", V.uc.mem_read(_vt + _ua, 4))[0]
    if _p0 >> 16 != 0x27bd or not (_p0 & 0x8000): continue          # no addiu sp,sp,-N prologue: no frame
    _fs = 0x10000 - (_p0 & 0xffff)
    def _ue(uc, ad, sz, ud, fs=_fs):
        f = V.get_reg(UC_MIPS_REG_SP) - fs; UNI.update(lo=f, hi=f + fs, w=set())
        if not os.environ.get("NOZERO"): V.write(f, bytes(fs))
        if _PZ and not os.environ.get("NOZERO"): V.write(f, struct.pack("<I", _PZ) * (fs // 4))
    V.uc.hook_add(UC_HOOK_CODE, _ue, None, _vt + _ua, _vt + _ua)
    _of = [(O.symaddr["%s@%x" % (x.name, x["st_value"])], x["st_size"]) for x in O.elf.get_section_by_name(".symtab").iter_symbols()
           if x.name.startswith("frame.") and x["st_info"]["type"] == "STT_OBJECT" and x["st_size"] == _fs]
    if os.environ.get("UNINIT_SHOW"): print("uninit: %s frame %d, ours %s" % (_uf, _fs, _of), flush=True)
    if len(_of) == 1 and "L_" + _uf in O.symaddr and not os.environ.get("NOZERO"):
        O.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud, f=_of[0]: O.write(f[0], bytes(f[1])), None,
                      O.symaddr["L_" + _uf], O.symaddr["L_" + _uf])
    def _ui(uc, ad, sz, ud):
        iw = struct.unpack("<I", uc.mem_read(ad, 4))[0]; op = iw >> 26
        if op not in (0x20, 0x21, 0x23, 0x24, 0x25, 0x28, 0x29, 0x2b) or "lo" not in UNI: return
        x = (V.get_reg(_RG[(iw >> 21) & 31]) + (iw & 0xffff) - ((iw & 0x8000) << 1)) & 0xffffffff
        if op >= 0x28: _umark(x, 1); return
        if UNI["lo"] <= x < UNI["hi"] and (x - UNI["lo"]) & ~3 not in UNI["w"]:
            if os.environ.get("UNINIT_SHOW") and not UNIF[0]:
                print("uninit: frame word %d read at %#x before written" % ((x - UNI["lo"]) & ~3, ad - _vt), flush=True)
            UNIF[0] = True
    V.uc.hook_add(UC_HOOK_CODE, _ui, None, _vt + _ua, _vt + _ua + _un - 1)
# Uninitialised register (openimp #1440): the vendor Tiziano_defog_fpga reads s4 in the first block before writing it,
# so it sees the caller's s4 = %hi(defog_block_air_light_g) (tiziano_defog_algorithm 0x25320 move s4,a2; the %lo is
# added after the call at 0x25378), i.e. bits of the module load address.  Our lift starts r_s4 at 0.  The harness
# gives the vendor the lift's 0 right after its prologue saved the caller's s4 (0x15bf0 sw s4,248(sp)), so the
# caller still gets its own s4 back.  NOSREG=1 = old harness.
UREG = {"Tiziano_defog_fpga": ((0x15bf4 - 0x15bb0, UC_MIPS_REG_S4),)}    # (offset behind the save, reg)
for _uf, _rl in UREG.items():
    if _uf not in VSYM or os.environ.get("NOSREG"): continue
    for _off, _rg in _rl:
        _ua = VSYM[_uf][0] + _off - 4
        if struct.unpack("<I", V.uc.mem_read(_vt + _ua, 4))[0] != 0xafb400f8:
            sys.exit("oracle: %s+%#x is not sw s4,248(sp)" % (_uf, _off - 4))
        V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud, r=_rg: V.set_reg(r, _PZ), None, _vt + _ua + 4, _vt + _ua + 4)
for _nm in ("memcpy", "memset"):
    if _nm in V.stubs:
        V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: _umark(V.get_reg(UC_MIPS_REG_A0), V.get_reg(UC_MIPS_REG_A2)),
                      None, V.stubs[_nm], V.stubs[_nm])
stk = O.alloc(64, bytes(64))
NREGS = 20 * 6 + 5 + 1 + 2 + 2 + 32 + 1      # stock 0x27624..0x27780: the register writes of tisp_adr_process itself
if a.session:
    for _s in ("tisp_adr_process", "t21_adr_regs", "t21_adr_skip"):
        if _s not in O.symaddr: sys.exit("oracle: our object has no %s" % _s)
    OSEC = [(O.secbase[i], s["sh_size"], s.name) for i, s in enumerate(O.elf.iter_sections())
            if i in O.secbase and s["sh_size"] and re.match(r"\.(data|bss)", s.name)] if isinstance(O.secbase, dict) else \
           [(O.secbase[i], s["sh_size"], s.name) for i, s in enumerate(O.elf.iter_sections())
            if O.secbase[i] and s["sh_size"] and re.match(r"\.(data|bss)", s.name)]
def osnap(): return {b: O.read(b, n_) for b, n_, _ in OSEC}
def skipw(v=None):
    if v is not None: O.write(O.symaddr["t21_adr_skip"], struct.pack("<I", v))
    return struct.unpack("<I", O.read(O.symaddr["t21_adr_skip"], 4))[0]
def quiet(fn, left, what):
    """a call of ours that may change nothing but t21_adr_skip (-> LEFT); returns (faults, its call log)"""
    k = skipw(); s0 = osnap(); LOG[id(O)] = []; r = O.call(fn); lg = LOG[id(O)]; f = []
    if r.stop: f.append("%s: stop %s" % (what, r.stop))
    if skipw() != left: f.append("%s: t21_adr_skip %d -> %d" % (what, k, skipw()))
    c = skipw(); skipw(k); s1 = osnap(); skipw(c)
    f += ["%s: %s changed" % (what, nm) for b, _, nm in OSEC if s0[b] != s1[b]]
    return f, lg
SES = [0, 0, 0]       # quiet calls, fourth calls, register repeats
MARK = {id(e): e.heap_ptr for e in (V, O)}
X = [a.seed or 1]
def nx():
    x = X[0]; x ^= (x << 13) & 0xffffffff; x ^= x >> 17; x ^= (x << 5) & 0xffffffff; X[0] = x; return x
def word():
    x = nx()
    if (x & 15) < 11: return nx()
    if (x & 15) < 13: return nx() & 0xffff          # statistics / table sized words
    k = (x >> 4) % 5
    return nx() & 0xff if k == 4 else (0, 1, 0xffffffff, 0x80000000)[k]
BINW = None
if a.bin:
    _b = open(a.bin, "rb").read()[0x18:0x18 + 0xed40]
    if len(_b) != 0xed40: sys.exit("oracle: %s too short for the day bank" % a.bin)
    BINW = list(struct.unpack("<%dI" % (len(_b) // 4), _b))
def rd(e, o): return list(struct.unpack("<%dI" % (o[3] // 4), e.read(o[1] if e is V else o[2], o[3])))
def wr(e, o, ws): e.write(o[1] if e is V else o[2], struct.pack("<%dI" % len(ws), *ws))
def isptr(e, w): return isinstance(norm(e, w), tuple)
bad = 0; cv = {}; stops = {}; INS = [0, 0]
PROF = None; PCUR = {}      # PROF=N (env, openimp #1482): instructions per function of the equal cases, top N per side
if os.environ.get("PROF"):
    import collections
    from emu_prof import Prof, funcs
    PROF = {id(e): Prof(e, funcs(p, e)) for e, p in ((V, a.vendor), (O, a.ours))}; PSUM = {id(V): collections.Counter(), id(O): collections.Counter()}
LOAD = {}
if a.scene:
    for o in OBJ:
        LOAD[o[0]] = v_ = rd(V, o); w2 = rd(O, o)
        if any(x != y for x, y in zip(v_, w2)): print("scene: load-time content of %s differs (%d words)" % (o[0], sum(x != y for x, y in zip(v_, w2))))
TPW = TPO[3] // 4; TPB = TP_BIN // 4
for n in range(a.n):
    DIV0[0] = False; OOB[0] = False; KNOT[0] = False; UNIF[0] = False; RD[0] = nx()
    img = {o[0]: [word() for _ in range(o[3] // 4)] for o in OBJ}
    if a.scene: img = {o[0]: list(LOAD[o[0]]) for o in OBJ}
    tp = img["tparams"]
    if BINW:
        for i, w in enumerate(BINW):
            if TPB + i < TPW: tp[TPB + i] = w if nx() % a.perturb else tp[TPB + i]
    w_, h_ = MODES[n % len(MODES)] if n % 4 or os.environ.get("MODES_ONLY") else (64 + nx() % 4032, 64 + nx() % 4032)
    pim = {}; PSTOP = [False]; pres = {}
    for e in (V, O):
        e.heap_ptr = MARK[id(e)]
        for o in OBJ: wr(e, o, img[o[0]])
        LOG[id(e)] = []
        r_ = e.call(PREPF, w_, h_)
        if r_.stop or r_.insns >= e.max_insns: PSTOP[0] = True      # emu_start(count=) ends silently at the cap (#1429)
        pim[id(e)] = {o[0]: rd(e, o) for o in OBJ}; pres[id(e)] = (r_.stop, [x for x in LOG[id(e)] if x[0] not in NOCMP])
    HP = {id(e): e.heap_ptr for e in (V, O)}
    if PSTOP[0]:
        cv["prep-stop"] = cv.get("prep-stop", 0) + 1; continue
    if DIV0[0]:
        cv["div0"] = cv.get("div0", 0) + 1; continue
    # prep (init) compared like FUNC: object words raw or normalised, call log
    pd = ["%s+%#x v=%s o=%s" % (o[0], 4 * i, norm(V, x), norm(O, y)) for o in OBJ for i, (x, y) in
          enumerate(zip(pim[id(V)][o[0]], pim[id(O)][o[0]])) if x != y and norm(V, x) != norm(O, y)
          and not (o[0] == "tparams" and i < TPB)]
    if pd or pres[id(V)][1] != pres[id(O)][1]:
        bad += 1; cv["prep-diff"] = cv.get("prep-diff", 0) + 1
        if bad <= a.show: print("case %d prep %s(%d, %d): %d words differ: %s; log %d/%d" % (
            n, PREPF, w_, h_, len(pd), "; ".join(pd[:6]), len(pres[id(V)][1]), len(pres[id(O)][1])))
        continue
    # per-frame state: statistics objects re-drawn, other non-pointer words with probability 1/REDRAW
    st = {}
    for o in OBJ:
        ws = []
        for i, (wv, wo) in enumerate(zip(pim[id(V)][o[0]], pim[id(O)][o[0]])):
            if isptr(V, wv) or isptr(O, wo) or wv != wo or (o[0] == "tparams" and i < TPB): ws.append(None)
            elif o in STATS or nx() % a.redraw == 0: ws.append(word())
            else: ws.append(wv)
        st[o[0]] = ws
    if a.scene:
        px = w_ * h_ // 4; pk = [(8 + nx() % 496, 2 + nx() % 90) for _ in range(1 + nx() % 3)]
        raw = [sum(max(0, 1000 - 1000 * abs(i - c) // (3 * d)) for c, d in pk) + nx() % 8 for i in range(512)]
        st["adr_hist"] = [min(0xfff, x * 0xffff // (sum(raw) or 1)) for x in raw]      # 12-bit bins
        st["tisp_adr_ev_now"][0] = 1024 << nx() % 12
        for b in range(20):
            sh_ = [1 + nx() % 1000 for _ in range(5)]
            st["adr_block_hist"][5 * b:5 * b + 5] = [x * 255 // sum(sh_) for x in sh_]      # 8-bit bins
            st["adr_block_y"][b] = nx() % 256 * (px // 20) & 0xffffff
    for nm, nv in (("adr_ev_list", "tisp_adr_ev_now"), ("defog_ev_list", "tisp_defog_ev_now")):
        if n % 4 == 2 and nm in st and nv in st:     # every 4th state: a sorted EV list with an equal knot pair, EV near it
            ev_ = sorted(nx() >> (nx() % 24) for _ in range(9)); j_ = 1 + nx() % 8; ev_[j_] = ev_[j_ - 1]
            st[nm] = ev_; st[nv][0] = ev_[j_] + (nx() % 3) - 1 & 0xffffffff
    for k, (nm, i) in enumerate(CTRL):
        if nm in st: st[nm][i] = (0, 1, nx())[(n // 4 + k) % 3]
    if a.modes:
        for nm, i, vals in MODEW:
            if nm in st and st[nm][i] is not None: st[nm][i] = vals[nx() % len(vals)]
    if ONLY is not None and n not in ONLY: continue
    res = []
    for e in (V, O):
        im = {o[0]: [pim[id(e)][o[0]][i] if w is None else w for i, w in enumerate(st[o[0]])] for o in OBJ}
        for o in OBJ: wr(e, o, im[o[0]])
        LOG[id(e)] = []; e.heap_ptr = HP[id(e)]
        if os.environ.get("STACKFILL"):      # debug: fill the emulated stack below the call frame (uninitialised-read test)
            from ko_emu import STACK_TOP
            e.write(STACK_TOP - 0x9000, bytes([int(os.environ["STACKFILL"], 0)]) * 0x8000)
        if PROF: PROF[id(e)].c.clear()
        sf = []
        if a.session and e is O:
            skipw(2)
            for k_ in (1, 0):
                f_, lg_ = quiet(a.func, k_, "call %d" % (2 - k_)); sf += f_; SES[0] += 1
                if lg_: sf.append("call %d: %d trapped calls" % (2 - k_, len(lg_)))
            LOG[id(O)] = []
        if a.session: r_ = e.call(a.func)
        else: r_ = e.call(a.func) if e is V else e.call("L_" + a.func, 0, 0, 0, 0, stack_args=(stk,))
        if PROF: PCUR[id(e)] = collections.Counter(PROF[id(e)].c)
        out = {o[0]: rd(e, o) for o in OBJ}
        res.append((r_.stop or ("max_insns" if r_.insns >= e.max_insns else None), out, [x for x in LOG[id(e)] if x[0] not in NOCMP], r_.insns))
        if os.environ.get("DUMPO"):
            _nm, _o, _k = os.environ["DUMPO"].split(":"); _o = int(_o, 0)
            print("dump %d %s %s" % (n, "VO"[e is O], " ".join("%x" % x for x in out[_nm][_o:_o + int(_k)])), flush=True)
        if os.environ.get("ORACLE_TRACE"):
            pc = e.get_reg(UC_MIPS_REG_PC); fa = max((x for x in CODE[id(e)] if x <= pc), default=0)
            print("case %d %s: %d insns, stop %s, %d calls, pc %s+%#x" % (n, "VO"[e is O], r_.insns, r_.stop, len(LOG[id(e)]),
                  CODE[id(e)].get(fa, "?"), pc - fa), flush=True)
    if sf:
        bad += 1; cv["session-diff"] = cv.get("session-diff", 0) + 1
        if bad <= a.show: print("case %d session: %s" % (n, "; ".join(sf[:6])))
        continue
    key = "mode" if n % 4 else "rndsize"; cv[key] = cv.get(key, 0) + 1
    for k in (0, 1):
        if res[k][0] is not None: stops["%s:%s" % ("VO"[k], res[k][0])] = stops.get("%s:%s" % ("VO"[k], res[k][0]), 0) + 1
    if DIV0[0]:
        cv["div0"] = cv.get("div0", 0) + 1; continue
    if OOB[0]:
        cv["oob"] = cv.get("oob", 0) + 1; continue
    if KNOT[0]:
        cv["knot-1"] = cv.get("knot-1", 0) + 1; continue
    if UNIF[0]: cv["uninit-read"] = cv.get("uninit-read", 0) + 1
    if "max_insns" in (res[0][0], res[1][0]):
        cv["max_insns"] = cv.get("max_insns", 0) + 1; continue
    if res[0][0] is not None and res[1][0] is not None:
        cv["both-stop"] = cv.get("both-stop", 0) + 1; continue
    d = ["%s+%#x v=%s o=%s" % (o[0], 4 * i, norm(V, x), norm(O, y)) for o in OBJ for i, (x, y) in
         enumerate(zip(res[0][1][o[0]], res[1][1][o[0]])) if x != y and norm(V, x) != norm(O, y)
         and not (o[0] == "tparams" and i < TPB)]
    if d or res[0][2] != res[1][2] or (res[0][0] is None) != (res[1][0] is None):
        bad += 1
        if bad <= a.show:
            lv, lo = res[0][2], res[1][2]; j = next((i for i in range(min(len(lv), len(lo))) if lv[i] != lo[i]), min(len(lv), len(lo)))
            print("case %d (%d, %d): stop %s/%s; log %d/%d first diff @%d v=%s o=%s; %d words differ: %s" % (
                  n, w_, h_, res[0][0], res[1][0], len(lv), len(lo), j, lv[j] if j < len(lv) else "-",
                  lo[j] if j < len(lo) else "-", len(d), "; ".join(d[:8])))
    else:
        if a.session and res[0][0] is None:
            f_, lg_ = quiet("t21_adr_regs", 0, "t21_adr_regs"); SES[2] += 1
            if len(lg_) != NREGS or lg_ != res[0][2][-NREGS:]: f_.append("t21_adr_regs: %d writes, not those of the stock run" % len(lg_))
            for e in (V, O): LOG[id(e)] = []
            r4 = [e.call(a.func) for e in (V, O)]; SES[1] += 1      # the next picture
            if not (DIV0[0] or OOB[0] or KNOT[0]):
                l4 = [[x for x in LOG[id(e)] if x[0] not in NOCMP] for e in (V, O)]
                if r4[0].stop or r4[1].stop or l4[0] != l4[1] or any(norm(V, x) != norm(O, y) for o in OBJ if o[0] != "tparams"
                        for x, y in zip(rd(V, o), rd(O, o)) if x != y): f_.append("call 4 differs from stock")
            if f_:
                bad += 1; cv["session-diff"] = cv.get("session-diff", 0) + 1
                if bad <= a.show: print("case %d session: %s" % (n, "; ".join(f_[:6])))
                continue
        cv["equal"] = cv.get("equal", 0) + 1
        INS[0] += res[0][3]; INS[1] += res[1][3]     # openimp #1482: cost of the equal cases
        if PROF: PSUM[id(V)].update(PCUR[id(V)]); PSUM[id(O)].update(PCUR[id(O)])
cov = []
if PROF and cv.get("equal"):
    for e in (V, O):
        print("profile %s (insns per equal case):" % "VO"[e is O])
        for nm, c in PSUM[id(e)].most_common(int(os.environ["PROF"])): print("  %-44s %9.0f" % (nm, c / cv["equal"]))
if INS[0]: print("insns per equal case (%s): vendor %.0f ours %.0f ratio %.3f" % (
      a.func, INS[0] / cv["equal"], INS[1] / cv["equal"], INS[1] / INS[0]))
for _f in COVER:
    _a, _n = VSYM[_f]; run = len([x for x in range(_vt + _a, _vt + _a + _n, 4) if x in SEEN]); cov.append("%s %d/%d" % (_f, run, _n // 4))
    if os.environ.get("COVMAP"):
        miss = [x - _vt for x in range(_vt + _a, _vt + _a + _n, 4) if x not in SEEN]; rr = []
        for x in miss:
            if rr and x == rr[-1][1] + 4: rr[-1][1] = x
            else: rr.append([x, x])
        print("never run %s: %s" % (_f, " ".join("%x-%x" % (b, c) for b, c in rr)))
print("oracle_t21_adr_deep %s: %d cases, %d mismatches; vendor insns run %s; coverage %s; stops %s" % (
      a.func, a.n, bad, ", ".join(cov), " ".join("%s:%d" % kv for kv in sorted(cv.items())), stops or "-"))
if os.environ.get("COVOUT"):      # executed vendor instruction addresses (module .text offsets), for merging shards
    open(os.environ["COVOUT"], "w").write("".join("%x\n" % (x - V.secbase[secidx[".text"]]) for x in sorted(SEEN)))
if a.session: print("session: %d left-out calls, %d register repeats (%d writes each), %d next pictures" % (SES[0], SES[2], NREGS, SES[1]))
if cv.get("equal", 0) < int(os.environ.get("MIN_COMPARED", 0)):
    print("oracle_t21_adr_deep: blind run, only %d states compared" % cv.get("equal", 0)); sys.exit(1)
sys.exit(1 if bad else 0)
