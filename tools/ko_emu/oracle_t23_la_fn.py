#!/usr/bin/env python3
"""oracle_t23_la_fn.py VENDOR_T23_KO OUR_T23_O FUNC [--n 2000] [--seed 539] [--freeze DIR] [--show N]

openimp #539 (de-lift, translator E): one T23 AE OEM-layer function of the vendor tx-isp-t23.ko against our rewritten
LA_<FUNC> (driver/t23/tx_isp_t23_ae_oem.inc; OUR_T23_O = tx_isp_t23_core.o) in Unicorn.  Our AE OEM layer keeps
every vendor AE object as its own oem_<name> array; the object list (vendor address, size, our symbol) is read from
the lifta_vamap table of the driver source.  Every state fills all objects on both sides with the same words
(xorshift32 stream, the same as tests/t23_la_fn_host.c), applies the FUNC's state rules (STATE below: flags, small
limits, pointer words aimed at real objects, heap buffers), runs both functions and compares every object word by
word (a pointer into an object or a heap buffer compares by object + offset), the heap buffers, the call log
(system_reg_write, isp_printf) and v0.  A vendor write into .data / .bss outside the mapped objects is a mismatch.
tisp_math_exp2, fix_point_mult2 and fix_point_div are replaced on both sides by logged stand-ins (--native: they
run for real).  Coverage: share of the vendor instructions run.
--freeze DIR writes DIR/t23_la_<FUNC>_vendor.crc (crc32 per state of the canonical vendor result text), the
reference of the host guard tests/t23_la_fn_check.sh.  Nothing of the vendor module is stored here.
"""
import argparse, os, re, struct, sys, zlib
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from ko_emu import KoEmu, _ret64, _q, _arg64b
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_PC,
                                UC_MIPS_REG_RA, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_SP)

# FUNC: vendor address, size, args (names of state() values), state rule, void (v0 is no result, not compared)
FUNCS = {
    "tisp_ae0_ctrls_update": (0x47f50, 0x1ec, (), "ctrls", 0),
    "tiziano_ae_init_exp_th": (0x499bc, 0x298, (), "exp_th", 1),
    "tisp_ae0_get_hist": (0x44af0, 0x338, ("buf", "f1", "f2"), "hist", 1),
    "tiziano_ae_init": (0x49d48, 0x3e4, ("w", "h", "fps"), "init", 0),
    "tisp_ae0_process_impl": (0x4a974, 0x694, (), "proc", 0),
}
# module callees replaced on both sides unless --native (the host guard has the same stand-ins): logged with their
# real arguments, result = a fixed function of them.  ours: LA_<name>, 64-bit stack argument behind the 5th argument.
def st_exp2(g, stk): return (g[0] ^ (g[0] >> 7)) & 0x7fff, "cexp2(%x,%x,%x);" % (g[0], g[1], g[2])
def st_mult2(g, stk): return (g[2] * (stk[0] & 0xffff)) & 0xffffffffffffffff, "cmult2(%x,%x,%x:%x,%x:%x);" % (g[0], g[2], g[3], 0, stk[0], stk[1])
def st_div(g, stk):
    n = g[2] | g[3] << 32; d = stk[0] | stk[1] << 32
    return (n // d if d else 0) & 0xffffffff, "cdiv(%x,%x:%x,%x:%x);" % (g[0], g[2], g[3], stk[0], stk[1])
STUBS = {"tisp_math_exp2": st_exp2, "fix_point_mult2": st_mult2, "fix_point_div": st_div}
# Whole-function rules (translator I): EVERY module callee is a logged stand-in on both sides: tag, number of logged
# register arguments, result, number of logged stack words (as pointers).  After each stand-in the STIR words of the
# rule change (stir()), so a value read on the wrong side of a call is a mismatch.
# tisp_set_sensor_integration_time[_short] return 0 on every path (vendor 0x43fb0, 0x440b8; ours too), so GCC drops
# the caller's error branch from our object.  Their stand-ins still return non-zero in some states: those states are
# frozen from the vendor for the host guard (which compiles the branch) and not compared with our object ("unreal").
# na: number of logged register arguments or their indices; parg: arguments logged as pointers; oname: our symbol
# when it is not LA_<name>; fx(e, g): the stand-in's memory effect, returns more log text; pure: the real callee
# only computes (fixed-point helpers), so its stand-in does not stir: GCC knows that our callee writes no memory and
# may keep values across the call, where the vendor reads them again
def gen(tag, na, res=None, nstk=0, unreal=0, oname=None, parg=(), fx=None, pure=0):
    return (tag, tuple(range(na)) if isinstance(na, int) else na, res or (lambda g, k: 0), nstk, unreal, oname, parg, fx, pure)
M32 = 0xffffffff
def safe(w):        # a stand-in result that is no address of either emulator or of the host harness (as rnd())
    w &= M32; return w ^ 0x80000000 if (0xd3 >> (w >> 28)) & 1 else w
def safe64(q): return safe(q) | safe(q >> 32) << 32
def fx_dg2reg(e, g):      # JZ_Isp_Ae_Dg2reg(point, out[2], gain, unit[2]): logs both arrays, writes out[]
    t = "[%x,%x,%x,%x]" % tuple(rdw(e, g[1], 2) + rdw(e, g[3], 2))
    e.write(g[1], struct.pack("<2I", safe(g[2] ^ 0x5a5a0000 ^ g[0]), safe(g[2] * 7 + 1))); return t
def fx_event(e, g):       # tisp_event_push(channel, event): type and 64-bit value
    w = rdw(e, g[1], 6); return "[%x,%x,%x]" % (w[2], w[4], w[5])
CALLEES = {"init": {
    "tiziano_ae_params_refresh": gen("pr", 0), "tiziano_ae_init_exp_th": gen("th", 0), "tiziano_ae_para_addr": gen("pa", 0),
    "tiziano_ae_set_hardware_param": gen("hw", 3),
    "tisp_set_sensor_integration_time": gen("it", 1, lambda g, k: int(g[0] & 7 == 3), 0, 1),
    "tisp_set_sensor_analog_gain": gen("ag", 1), "system_reg_write_ae": gen("rw", 3),
    "fix_point_mult3_32": gen("m3", 4, lambda g, k: (g[1] ^ g[2] * 3 ^ g[3] << 5) & 0xffffffff, pure=1),
    "tisp_set_sensor_integration_time_short": gen("its", 1, lambda g, k: int(g[0] & 7 == 5), 0, 1),
    "tisp_set_sensor_analog_gain_short": gen("ags", 1), "tiziano_deflicker_expt": gen("df", 4, None, 2)},
  "proc": {     # by-value structures: 53 / 35 stack words behind the four register words
    "Tiziano_ae0_fpga": gen("fp", 4, None, 53), "tisp_set_ae0_ag": gen("sa", 4, None, 35),
    "tisp_set_sensor_integration_time": gen("it", 1, lambda g, k: int(g[0] & 7 == 3), 0, 1),
    "fix_point_mult3_64": gen("m6", (0, 2, 3), lambda g, k: safe64((g[2] | g[3] << 32) * 3 + k[0] + (k[2] << 7)), 4, pure=1),
    "fix_point_mult2_32": gen("m2", 3, lambda g, k: safe(g[1] * 5 ^ g[2]), pure=1),
    "JZ_Isp_Ae_Dg2reg": gen("d2", (0, 2), fx=fx_dg2reg), "system_reg_write_ae": gen("rw", 3),
    "tisp_ae_g_scene_luma": gen("sl", 0, parg=(0,)), "tisp_log2_fixed_to_fixed": gen("lg", 3, lambda g, k: safe(g[0] >> 3 ^ 0x1234), pure=1),
    "tisp_event_push": gen("ep", 1, oname="t23_aelift_event_push", fx=fx_event)}}
STIR = {"init": [("_exp_parameter", 10), ("_ae_result", 0), ("_ae_result", 1), ("_ae_result", 2), ("_ae_result", 3), ("_ae_result", 4),
                 ("_ae_result", 5), ("_AePointPos", 0), ("sensor_info", 12), ("sensor_info", 18), ("_flicker_t", 0), ("ae_comp_param", 2),
                 ("IspAe0WmeanParam", 9), ("IspAe1WmeanParam", 9), ("tisp_ae_ctrls", 11)],
        "proc": [("_ae_reg", 0), ("_ae_reg", 1), ("_ae_reg", 2), ("_AePointPos", 0), ("ae_ev_init_strict", 0), ("IspAeTuneParam", 0),
                 ("IspAe0WmeanParam", 0), ("IspAeExp", 3)]}
# stir flags of the rule: (object, word, kind, modulus): when h % modulus == 0 "flip" flips bit 0, "step3" steps
# 0 -> 1 -> 2 -> 0, "mod9" moves a value below 9 to another one
STIRF = {"init": (("ta_custom_en", 0, "flip", 5), ("IspAeFlag", 8, "step3", 7)),
         "proc": (("ta_custom_en", 0, "flip", 5), ("IspAeFlag", 8, "step3", 7), ("IspAeFlag", 9, "flip", 3), ("frame_cunt", 0, "flip", 4),
                  ("tisp_ae_ctrls", 0, "flip", 6), ("EffectFrame", 0, "mod9", 3))}
# allocator (the state's heap buffer 0) and vendor-only callees that our core calls itself (no log)
ALLOC = {"init": ("private_kmalloc", "t23_aelift_kmalloc")}
VONLY = {"init": ("system_irq_func_set", "tisp_event_set_cb"), "proc": ()}
ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("func")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None); ap.add_argument("--show", type=int, default=5)
ap.add_argument("--native", action="store_true", help="run the module callees for real instead of the stand-ins")
ap.add_argument("--src", default=os.path.join(HERE, "../../driver/t23/tx_isp_t23_ae_oem.inc"))
a = ap.parse_args()
VADDR, VSIZE, ARGS, RULE, VOID = FUNCS[a.func]
# objects: (name without oem_, vendor section, offset, size), in vendor address order
OBJ = []
for m in re.finditer(r'\{ 0x(1[49][0-9a-f]{6})u, (\d+)u, [^\n]*?&oem_(\w+) \+ 0', open(a.src).read()):
    va = int(m.group(1), 16); OBJ.append((m.group(3), ".data" if va < 0x19000000 else ".bss", va & 0xffffff, int(m.group(2))))
OBJ.sort(key=lambda o: (o[1] == ".bss", o[2]))
ALIAS = dict(re.findall(r'^#define (oem_\w+) (\w+)$', open(a.src).read(), re.M))      # objects shared with the core
V = KoEmu(a.vendor, max_insns=20_000_000); O = KoEmu(a.ours, max_insns=40_000_000)
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)
# fix_point_div_64 (vendor and ours) calls the kernel div64_u64 (u64 / u64, a0:a1 / a2:a3; 0 for a zero divisor)
for e in (V, O): e.hle["div64_u64"] = lambda e: _ret64(_q(e) // _arg64b(e) if _arg64b(e) else 0)
secidx = {s.name: i for i, s in enumerate(V.elf.iter_sections())}
secsz = {s.name: s["sh_size"] for s in V.elf.iter_sections()}
AD = {id(V): {n: V.secbase[secidx[sec]] + off for n, sec, off, _ in OBJ}, id(O): {n: O.symaddr[ALIAS.get("oem_" + n, "oem_" + n)] for n, _, _, _ in OBJ}}
SZ = {n: (sz + 3) & ~3 for n, _, _, sz in OBJ}
FN = {id(V): V.secbase[secidx[".text"]] + VADDR, id(O): O.symaddr["LA_" + a.func]}
if V.symaddr.get(a.func) != FN[id(V)]: sys.exit("vendor symbol %s not at %#x" % (a.func, VADDR))
BUF = {id(V): [], id(O): []}      # heap buffers of the state: (address, size)
LOG = {id(V): [], id(O): []}
def norm(e, w):     # pointer into an object / heap buffer -> (name, offset); everything else stays the word
    for n in SZ:
        b = AD[id(e)][n]
        if b <= w < b + SZ[n]: return (n, w - b)
    for k, (b, sz) in enumerate(BUF[id(e)]):
        if b <= w < b + sz: return ("heap%d" % k, w - b)
    return w
def ns(w): return ("p%s+%x" % w) if isinstance(w, tuple) else "%x" % w
def cstr(e, p):
    s = b""
    while len(s) < 200:
        c = e.read(p + len(s), 1)
        if c == b"\0": break
        s += c
    return s.decode("latin1")
def rdw(e, ad, n): return list(struct.unpack("<%dI" % n, e.read(ad, 4 * n)))
def trap(e, sym, fn):
    def h(uc, addr, sz, ud):
        LOG[id(e)].append(fn(e, [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    ad = e.symaddr[sym]; e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
for e in (V, O):
    trap(e, "system_reg_write", lambda e, g: "r%x=%x;" % (g[0], g[1]))
    trap(e, "isp_printf", lambda e, g: "p%x:%s;" % (g[0], cstr(e, g[1]).strip()))
def stub(e, name, fn):
    def h(uc, addr, sz, ud):
        g = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
        sp = e.get_reg(UC_MIPS_REG_SP)
        if e is O: sp = rdw(e, sp + 16, 1)[0]
        v, t = fn(g, rdw(e, sp + 16, 2)); LOG[id(e)].append(t)
        e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(UC_MIPS_REG_V1, (v >> 32) & 0xffffffff)
        e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    ad = e.symaddr[name if e is V else "LA_" + name]; e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
UNREAL = [0]; NUNREAL = 0
CN = {id(V): 0, id(O): 0}      # stand-in calls of the running state
def ww(e, nm, i, w): e.write(AD[id(e)][nm] + 4 * i, struct.pack("<I", w & 0xffffffff))
def stir(e):
    CN[id(e)] += 1; c = CN[id(e)]
    r0 = rdw(e, AD[id(e)][STIR[RULE][1][0]] + 4 * STIR[RULE][1][1], 1)[0]; h = ((r0 ^ r0 >> 9) + c) & 0xffffffff
    for nm, i in STIR[RULE]: ww(e, nm, i, rdw(e, AD[id(e)][nm] + 4 * i, 1)[0] ^ (0x10101 * c & 0xfffffff))
    for nm, i, kind, mod in STIRF[RULE]:
        f = rdw(e, AD[id(e)][nm] + 4 * i, 1)[0]
        if h % mod: continue
        if kind == "flip": ww(e, nm, i, f ^ 1)
        elif kind == "step3" and f < 3: ww(e, nm, i, (f + 1) % 3)
        elif kind == "mod9" and f < 9: ww(e, nm, i, (f + c) % 9)
def stub2(e, name, spec):
    tag, na, res, nstk, unreal, oname, parg, fx, pure = spec
    def h(uc, addr, sz, ud):
        g = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
        sp = e.get_reg(UC_MIPS_REG_SP)
        if e is O: sp = rdw(e, sp + 16, 1)[0]
        k = rdw(e, sp + 16, nstk); r = res(g, k)
        LOG[id(e)].append("c%s(%s)%s;" % (tag, ",".join(["%x" % g[x] for x in na] + [ns(norm(e, g[x])) for x in parg] + [ns(norm(e, w)) for w in k]),
                                        fx(e, g) if fx else ""))
        if not pure: stir(e)
        if unreal and r: UNREAL[0] = 1
        e.set_reg(UC_MIPS_REG_V0, r & M32); e.set_reg(UC_MIPS_REG_V1, r >> 32); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    ad = e.symaddr[name if e is V else oname or "LA_" + name]; e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
def ret(e, sym, val):
    def h(uc, addr, sz, ud):
        e.set_reg(UC_MIPS_REG_V0, val(e)); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    ad = e.symaddr[sym]; e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
if RULE in CALLEES:
    if a.native: sys.exit("--native: not for the whole-function rule of %s" % a.func)
    for e in (V, O):
        for name, spec in CALLEES[RULE].items(): stub2(e, name, spec)
        if RULE in ALLOC: ret(e, ALLOC[RULE][e is O], lambda e: BUF[id(e)][0][0])
    for name in VONLY[RULE]: ret(V, name, lambda e: 0)
elif not a.native:
    for e in (V, O):
        for name, fn in STUBS.items(): stub(e, name, fn)
SEEN = set()
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: SEEN.add(ad), None, FN[id(V)], FN[id(V)] + VSIZE - 1)
stk = O.alloc(256, bytes(256))
HEAP0 = {id(e): e.heap_ptr for e in (V, O)}
X = [a.seed or 1]
def nx():           # xorshift32, the same stream as tests/t23_la_fn_host.c
    x = X[0]; x ^= (x << 13) & 0xffffffff; x ^= x >> 17; x ^= (x << 5) & 0xffffffff; X[0] = x; return x
def rnd():          # a random word that is no address of either emulator or of the host harness (top nibble 0, 1, 4, 6, 7)
    w = nx()
    return w ^ 0x80000000 if (0xd3 >> (w >> 28)) & 1 else w
def word():
    x = nx()
    if (x & 15) < 13: return rnd()
    k = (x >> 4) % 5
    return nx() & 0xff if k == 4 else (0, 1, 0xffffffff, 0x80000000)[k]
def flag():         # an enable word: mostly 0 / 1
    x = nx()
    if x & 1: return 1
    return 0 if x & 2 else rnd()
def state(n, img):
    """the FUNC's state rules (the same in tests/t23_la_fn_host.c); returns (pointer words [(object, word index, target
    object or heap buffer number, byte offset)], heap buffers [words], args)"""
    ptr = []; bufs = []; arg = {}
    if RULE in ("ctrls", "exp_th"):
        if n % 4 != 3:
            for i in range(16): img["ae_exp_th"][i] = nx() % 0x8000
            for i in range(8, 12): img["sensor_ctrl"][i] = nx() % 0x8000
    if RULE == "ctrls":
        for i in range(8): img["ae_extra_at_list_wdr"][i] = flag()
        for i in range(16): ptr.append(("IspAeExp", i, "ae_exp_th", 4 * ((i + 8) % 16 if n % 2 else i)))
        bufs.append([word() for _ in range(0x3580 // 4)]); ptr.append(("ae_show_info", 0, 0, 0))
    elif RULE == "hist":
        bufs.append([word() for _ in range(0x200)])
        arg["buf"] = 0; arg["f1"] = (0, 1, rnd())[n % 3]; arg["f2"] = (0, 1, rnd())[(n // 3) % 3]
        if n % 8 == 5:                                             # empty histogram: all five zone sums are 0
            bufs[0] = [0] * 0x200
            for i in range(0x200): img["IspAeStatic"][0x546 + i] = 0
    elif RULE == "init":
        img["ta_custom_en"][0] = flag(); img["IspAeFlag"][8] = (0, 1, 2, rnd())[nx() % 4]
        ptr.append(("IspAeExp", 4, "dg0_cache", 8) if n % 2 else ("IspAeExp", 4, "ae_exp_th", 16))
        bufs.append([word() for _ in range(0x3580 // 4)])
        arg["w"] = rnd(); arg["h"] = rnd(); arg["fps"] = rnd()
    elif RULE == "proc":        # the delay lines hold 10 / 9 slots: EffectFrame 0..8
        N = nx() % 9; img["_exp_parameter"][10] = N
        img["ta_custom_en"][0] = flag() if nx() % 8 == 0 else 0
        img["IspAeFlag"][8] = (0, 1, 2, rnd())[nx() % 4]; img["IspAeFlag"][9] = flag()
        img["frame_cunt"][0] = (0, 0, 1, word())[nx() % 4]
        img["tisp_ae_ctrls"][0] = flag() if nx() % 4 == 0 else 0
        if n % 3 == 0: img["total_gain_old"][0] = img["ad0_cache"][N] << 6 & M32             # unchanged total gain
        if n % 3 == 1 and N: img["again_old"][0] = img["ag0_cache"][N - 1] << 6 & M32      # unchanged analog gain
        bufs.append([word() for _ in range(0x3580 // 4)]); ptr.append(("ae_show_info", 0, 0, 0))
    return ptr, bufs, arg
def txt(st):        # canonical result text (= host harness): call log, written object words, heap words, v0
    out, hp, log, v0 = st
    t = "".join(log)
    for nm, _, _, _ in OBJ:
        for i, w in enumerate(out[nm]):
            if w != inn[nm][i]: t += "%s+%x=%s;" % (nm, 4 * i, ns(w))
    for k, ws in enumerate(hp):
        for i, w in enumerate(ws):
            if w != bufs[k][i]: t += "heap%d+%x=%s;" % (k, 4 * i, ns(w))
    return t + "v%x" % v0
DSEC = [(V.secbase[secidx[s]], secsz[s]) for s in (".data", ".bss")]
bad = 0; cv = {}
fv = open(os.path.join(a.freeze, "t23_la_%s_vendor.crc" % a.func), "w") if a.freeze else None
for n in range(a.n):
    img = {nm: [word() for _ in range(SZ[nm] // 4)] for nm, _, _, _ in OBJ}
    ptr, bufs, arg = state(n, img)
    psl = set((o, i) for o, i, _, _ in ptr); res = []; inn = None
    for e in (V, O):
        e.heap_ptr = HEAP0[id(e)]; BUF[id(e)] = []
        for ws in bufs:
            p = e.alloc(4 * len(ws), struct.pack("<%dI" % len(ws), *ws)); BUF[id(e)].append((p, 4 * len(ws)))
        im = {nm: list(ws) for nm, ws in img.items()}
        for o, i, t, off in ptr: im[o][i] = (BUF[id(e)][t][0] if isinstance(t, int) else AD[id(e)][t]) + off
        if e is V: inn = {nm: [norm(V, w) if (nm, i) in psl else w for i, w in enumerate(im[nm])] for nm in im}
        for nm in im: e.write(AD[id(e)][nm], struct.pack("<%dI" % len(im[nm]), *im[nm]))
        LOG[id(e)] = []; CN[id(e)] = 0
        if e is V: UNREAL[0] = 0
        elif UNREAL[0]: res.append(res[0]); NUNREAL += 1; continue
        av = [BUF[id(e)][arg[k]][0] if k == "buf" else arg[k] for k in ARGS]
        r_ = e.call(FN[id(e)], *av) if e is V else e.call(FN[id(e)], *(av + [0] * (4 - len(av))), stack_args=(stk,))
        out = {nm: [norm(e, w) if w != w0 or (nm, i) in psl else w for i, (w, w0) in enumerate(zip(rdw(e, AD[id(e)][nm], len(im[nm])), im[nm]))]
               for nm in im}
        hp = [[norm(e, w) if w != w0 else w for w, w0 in zip(rdw(e, b, sz // 4), ws)] for (b, sz), ws in zip(BUF[id(e)], bufs)]
        stop = r_.stop or ("max_insns" if r_.insns >= e.max_insns else None)
        if e is V:      # a vendor write outside the mapped objects: our object list misses something
            for ad, ln, _ in r_.writes:
                if any(b <= ad < b + s for b, s in DSEC) and not any(AD[id(V)][nm] <= ad < AD[id(V)][nm] + SZ[nm] for nm in SZ):
                    stop = stop or "vendor write outside the objects: %s" % V.where(ad)
        res.append((stop, out, hp, list(LOG[id(e)]), 0 if VOID else r_.v0))
    k = "v0:%x" % res[0][4] if res[0][4] in (0, 0xffffffff) else "v0:other"; cv[k] = cv.get(k, 0) + 1
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= a.show:
            d = []
            for nm in res[0][1]:
                for i, (x, y) in enumerate(zip(res[0][1][nm], res[1][1][nm])):
                    if x != y: d.append("%s+%#x v=%s o=%s" % (nm, i * 4, ns(x), ns(y)))
            for k, (x_, y_) in enumerate(zip(res[0][2], res[1][2])):
                for i, (x, y) in enumerate(zip(x_, y_)):
                    if x != y: d.append("heap%d+%#x v=%s o=%s" % (k, i * 4, ns(x), ns(y)))
            print("case %d: stop %s/%s log %d/%d v0 %x/%x; %d words differ: %s" % (n, res[0][0], res[1][0], len(res[0][3]), len(res[1][3]),
                  res[0][4], res[1][4], len(d), "; ".join(d[:6])))
    if fv: fv.write("%08x\n" % zlib.crc32(txt(res[0][1:]).encode("latin1")))
    if os.environ.get("ORACLE_TEXT") and n < int(os.environ["ORACLE_TEXT"]): print("text %d: %s" % (n, txt(res[0][1:])))
miss = sorted(set(range(FN[id(V)], FN[id(V)] + VSIZE, 4)) - SEEN)
if NUNREAL: print("%d states with a callee result the real callee never returns: vendor frozen, our object not compared" % NUNREAL)
print("oracle_t23_la_fn %s%s: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (
      a.func, " (native)" if a.native else "", a.n, bad, len(SEEN), VSIZE // 4, " ".join("%x" % (x - FN[id(V)] + VADDR) for x in miss[:10]) or "-",
      " ".join("%s:%d" % kv for kv in sorted(cv.items()))))
sys.exit(1 if bad else 0)
