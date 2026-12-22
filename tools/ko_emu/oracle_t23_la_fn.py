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

# FUNC: vendor address, size, args (names of state() values), state rule, void (1: v0 is no result, not compared;
# 2: v0 and v1 are compared, the text ends "v<v0>:<v1>")
FUNCS = {
    "tisp_ae0_ctrls_update": (0x47f50, 0x1ec, (), "ctrls", 0),
    "tiziano_ae_init_exp_th": (0x499bc, 0x298, (), "exp_th", 1),
    "tisp_ae0_get_hist": (0x44af0, 0x338, ("buf", "f1", "f2"), "hist", 1),
    "tisp_ae0_get_statistics": (0x44828, 244, ("buf", "geom"), "stats", 1),
    "tisp_ae0_process": (0x4b008, 116, (), "proc", 0),
    "system_reg_write_ae": (0x48ee8, 140, ("unit", "reg", "val"), "regae", 0),
    "fix_point_mult2_32": (0x13a64, 68, ("q", "x", "y"), "fix", 2),
    "fix_point_mult3_32": (0x13aa8, 44, ("q", "x", "y", "z"), "fix", 2),
    "fix_point_div_32": (0x13ad4, 152, ("q", "x", "y"), "fixdiv", 2),
    "tisp_ae_g_luma": (0x4a770, 92, ("buf",), "luma", 0),
    "AePweightCalculate": (0x44f38, 168, ("q", "x", "y", "z"), "pweight", 0),
}
# module callees of one FUNC, replaced on both sides (also with --native) by logged stand-ins; the host guard has the same
def st_m2(g, stk): return (g[1] * 31 + g[2] * 7 + g[0]) & 0xffffffff | ((g[1] ^ g[2]) & 0xffff) << 32, "cm2(%x,%x,%x);" % (g[0], g[1], g[2])
def st_d32(g, stk): return ((g[1] ^ (g[2] >> 3)) + g[0]) & 0xffffffff | (g[2] & 0xff) << 32, "cd32(%x,%x,%x);" % (g[0], g[1], g[2])
def st_l2(g, stk): return ((g[0] >> 1) ^ g[1]) & 0xffffffff, "cl2(%x,%x,%x);" % (g[0], g[1], g[2])
XSTUB = {
    "tisp_ae0_process": {"tisp_ae0_ctrls_update": lambda g, stk: (0, "cctrls;"), "tisp_ae0_process_impl": lambda g, stk: (0, "cimpl;")},
    "fix_point_mult3_32": {"fix_point_mult2_32": st_m2},
    "AePweightCalculate": {"fix_point_div_32": st_d32, "tisp_log2_fixed_to_fixed": st_l2, "fix_point_mult2_32": st_m2},
}
# module callees replaced on both sides unless --native (the host guard has the same stand-ins): logged with their
# real arguments, result = a fixed function of them.  ours: LA_<name>, 64-bit stack argument behind the 5th argument.
def st_exp2(g, stk): return (g[0] ^ (g[0] >> 7)) & 0x7fff, "cexp2(%x,%x,%x);" % (g[0], g[1], g[2])
def st_mult2(g, stk): return (g[2] * (stk[0] & 0xffff)) & 0xffffffffffffffff, "cmult2(%x,%x,%x:%x,%x:%x);" % (g[0], g[2], g[3], 0, stk[0], stk[1])
def st_div(g, stk):
    n = g[2] | g[3] << 32; d = stk[0] | stk[1] << 32
    return (n // d if d else 0) & 0xffffffff, "cdiv(%x,%x:%x,%x:%x);" % (g[0], g[2], g[3], stk[0], stk[1])
STUBS = {"tisp_math_exp2": st_exp2, "fix_point_mult2": st_mult2, "fix_point_div": st_div}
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
if not a.native:
    for e in (V, O):
        for name, fn in STUBS.items(): stub(e, name, fn)
for e in (V, O):
    for name, fn in XSTUB.get(a.func, {}).items(): stub(e, name, fn)
if a.func == "tisp_ae0_process":    # the stock complete(&ae_algo_comp) while ta_custom_en == 1: ours is in the caller (glue work function)
    V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: V.set_reg(UC_MIPS_REG_PC, V.get_reg(UC_MIPS_REG_RA)), None,
                  V.symaddr["private_complete"], V.symaddr["private_complete"])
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
    elif RULE == "stats":                                          # one statistics page; geom: columns << 28 | rows << 12
        bufs.append([word() for _ in range(0x400)]); arg["buf"] = 0
        arg["geom"] = 0xf001f001 if n % 4 else (nx() % 16) << 28 | (nx() % 16) << 12 | rnd() & 0x0fff0fff
    elif RULE == "proc":
        img["ta_custom_en"][0] = (0, 1, rnd())[n % 3]
    elif RULE == "regae":
        arg["unit"] = (1, 2, 3, 0, 4, rnd())[n % 6]; arg["reg"] = rnd(); arg["val"] = rnd()
    elif RULE in ("fix", "fixdiv", "pweight"):                     # q: mostly a real point position
        arg["q"] = nx() % 32 if n % 8 else (nx() % 64 if RULE == "fix" else 32 + nx() % 8)
        for k in "xyz": arg[k] = (rnd(), nx() & 0xffff, nx() & 0xff, word())[(n >> 3) % 4] if n % 5 else rnd()
        if RULE == "fixdiv":
            if arg["y"] == 0: arg["y"] = 1                         # divu by zero: undefined in the stock code
            if n % 16 == 3: arg["x"] = arg["y"] * (nx() % 5) & 0xffffffff
            if n % 16 == 5: arg["x"] = (arg["y"] >> 1 | arg["y"] * (nx() % 3)) & 0xffffffff     # remainder = den / 2: the early exit
        if RULE == "pweight" and n % 16 == 7: arg["x"] = 0
    elif RULE == "luma":
        bufs.append([word() for _ in range(4)]); arg["buf"] = 0
        if n % 8: img["sensor_info"][0] = 16 + nx() % 4000; img["sensor_info"][1] = 16 + nx() % 3000
        if (img["sensor_info"][0] * img["sensor_info"][1] + 3 & 0xffffffff) < 7:   # pixels / 4 == 0: divu by zero, undefined in the stock code
            img["sensor_info"][0] = 3 + nx() % 100; img["sensor_info"][1] = 2
        if n % 4 == 1:
            for i in range(256): img["tisp_ae_hist"][i] = nx() % 0x2000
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
    return t + ("v%x:%x" % v0 if isinstance(v0, tuple) else "v%x" % v0)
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
        LOG[id(e)] = []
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
        res.append((stop, out, hp, list(LOG[id(e)]), (r_.v0, r_.v1) if VOID == 2 else 0 if VOID else r_.v0))
    v0_ = res[0][4][0] if VOID == 2 else res[0][4]
    k = "v0:%x" % v0_ if v0_ in (0, 0xffffffff) else "v0:other"; cv[k] = cv.get(k, 0) + 1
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
            print("case %d: stop %s/%s log %d/%d v0 %s/%s; %d words differ: %s; args %s" % (n, res[0][0], res[1][0], len(res[0][3]), len(res[1][3]),
                  res[0][4], res[1][4], len(d), "; ".join(d[:6]), " ".join("%s=%x" % (k, arg[k]) for k in ARGS)))
    if fv: fv.write("%08x\n" % zlib.crc32(txt(res[0][1:]).encode("latin1")))
    if os.environ.get("ORACLE_TEXT") and n < int(os.environ["ORACLE_TEXT"]): print("text %d: %s" % (n, txt(res[0][1:])))
miss = sorted(set(range(FN[id(V)], FN[id(V)] + VSIZE, 4)) - SEEN)
print("oracle_t23_la_fn %s%s: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (
      a.func, " (native)" if a.native else "", a.n, bad, len(SEEN), VSIZE // 4, " ".join("%x" % (x - FN[id(V)] + VADDR) for x in miss[:10]) or "-",
      " ".join("%s:%d" % kv for kv in sorted(cv.items()))))
sys.exit(1 if bad else 0)
