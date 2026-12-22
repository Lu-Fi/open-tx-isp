#!/usr/bin/env python3
"""oracle_t23_ld_fn.py VENDOR_T23_KO OUR_T23_O FUNC [--n 2000] [--seed 539] [--native] [--freeze DIR] [--show N]

openimp #539 (de-lift, translator E): one T23 ADR / defog OEM-layer function of the vendor tx-isp-t23.ko against our
LD_<FUNC> (lifted or rewritten; driver/t23/tx_isp_t23_adr_oem.inc; OUR_T23_O = tx_isp_t23_core.o) in Unicorn.  Our OEM layer
keeps the vendor data in two blobs that are linear copies of vendor address ranges (oemd_blob_data_2c120 = vendor
.data 0x2c120.., oemd_blob_bss_10a30 = vendor .bss 0x10a30..).  Every state fills both ranges and the ADR / defog
slice of tparams with the same words (xorshift32 stream, the same as tests/t23_ld_fn_host.c), applies the FUNC's
state rules (STATE below: sizes, flags, pointer words aimed at real tables), runs both functions and compares both
ranges word by word (a written pointer into a range compares by range offset), the call log and v0.
Call log: system_reg_write (address, value), isp_printf (level, format text), vmalloc (size) / vfree (allocation
number) and - unless --native - the module callees listed in the FUNC's "stub" (name + their real arguments; they
return 0 and do nothing).  --native runs
those callees for real on both sides (vendor code vs our code).  Coverage: share of the vendor instructions run.
--freeze DIR writes DIR/t23_ld_<FUNC>_vendor.crc (crc32 per state of the canonical vendor result text txt()), the
reference of the host guard tests/t23_ld_fn_check.sh.  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_PC,
                                UC_MIPS_REG_RA, UC_MIPS_REG_V0, UC_MIPS_REG_SP)

RANGES = (("data", 0x2c120, 28064, "oemd_blob_data_2c120"), ("bss", 0x10a30, 19216, "oemd_blob_bss_10a30"))
TP_OFF, TP_LEN = 0x26800, 0x1600      # ADR / defog slice of tparams
# .data adr_mapb1..4_list_now slots: (slot, linear list, WDR list), both lists in .bss
MAPB_NOW = ((0x2eea8, 0x13ddc, 0x13be0), (0x2eea4, 0x13db8, 0x13bbc), (0x2eea0, 0x13d94, 0x13b98), (0x2ee9c, 0x13d70, 0x13b74))
# FUNC: vendor address, size, args (names of state() values), stub (callee, number of logged arguments, mode: 1 = the
# 20 stack-argument words of the caller frame are logged too, 2 = defog_wei_interpcot: crc32 of both maps + LUT),
# state rule (see state()), void (v0 is not a result and not compared)
FUNCS = {
    "tiziano_adr_5x5_param": (0x317dc, 1324, (), (), "adr5", 0),
    "tiziano_adr_params_refresh": (0x33dac, 1396, (), (("tisp_s_adr_str_internal", 1, 0), ("tiziano_adr_gamma_refresh", 0, 0)), "adr_refresh", 0),
    "tisp_s_adr_str_internal": (0x33b64, 584, ("ratio",), (("tiziano_adr_params_init", 0, 0),), "adr_str", 1),
    "tiziano_defog_params_refresh": (0x38114, 1116, (), (), "defog_refresh", 0),
    "tiziano_defog_algorithm": (0x36b7c, 572, (), (("tisp_defog_soft_process", 4, 1),), "defog_alg", 0),
    "defog_3x3_5x5_params_init": (0x38860, 1932, ("w", "h"), (("defog_wei_interpcot", 2, 2),), "defog_35", 0),
    "tisp_adr_set_params": (0x314cc, 268, (), (), "none", 1),
    "tiziano_adr_get_data": (0x2e058, 292, ("page",), (), "adr_page", 0),
}
ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("func")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--native", action="store_true"); ap.add_argument("--freeze", default=None)
ap.add_argument("--show", type=int, default=5)
a = ap.parse_args()
VADDR, VSIZE, ARGS, STUB, RULE, VOID = FUNCS[a.func]
if a.native: STUB = ()
ROFF = {r: o for r, o, _, _ in RANGES}
V = KoEmu(a.vendor, max_insns=80_000_000); O = KoEmu(a.ours, max_insns=160_000_000)
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)
secidx = {s.name: i for i, s in enumerate(V.elf.iter_sections())}
base = {id(V): {r: V.secbase[secidx["." + r]] + off for r, off, _, _ in RANGES},
        id(O): {r: O.symaddr[sym] for r, _, _, sym in RANGES}}
size = {r: n for r, _, n, _ in RANGES}
FN = {id(V): V.secbase[secidx[".text"]] + VADDR, id(O): O.symaddr["LD_" + a.func]}
if V.symaddr.get(a.func) != FN[id(V)]: sys.exit("vendor symbol %s not at %#x" % (a.func, VADDR))
LOG = {id(V): [], id(O): []}
def norm(e, w):     # pointer into a range -> (range, offset); everything else stays the word
    for r in size:
        b = base[id(e)][r]
        if b <= w < b + size[r]: return (r, w - b)
    return w
def ns(w): return ("p%s%x" % (w[0][0], w[1])) if isinstance(w, tuple) else "%x" % w
def cstr(e, p):
    s = b""
    while len(s) < 200:
        c = e.read(p + len(s), 1)
        if c == b"\0": break
        s += c
    return s.decode("latin1")
def rdw(e, ad, n): return struct.unpack("<%dI" % n, e.read(ad, 4 * n))
def trap(e, sym, fn):
    def h(uc, addr, sz, ud):
        LOG[id(e)].append(fn(e, [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    ad = e.symaddr[sym]; e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
def stub_log(name, nargs, mode):
    def f(e, g):
        t = "c%s(%s)" % (name, ",".join(ns(norm(e, x)) for x in g[:nargs]))
        sp = e.get_reg(UC_MIPS_REG_SP)      # o32 caller frame; ours: the lifted ABI passes it as the 5th argument
        if e is O: sp = rdw(e, sp + 16, 1)[0]
        if mode == 1: t += "[%s]" % ",".join(ns(norm(e, x)) for x in rdw(e, sp + 16, 20))
        if mode == 2: t += "[%x,%x,%s]" % (zlib.crc32(e.read(g[2], 4 * g[0] * g[1])), zlib.crc32(e.read(g[3], 4 * g[0] * g[1])),
                                             ns(norm(e, rdw(e, sp + 16, 1)[0])))
        return t + ";"
    return f
VM = {id(V): [], id(O): []}
def vmalloc(e):
    n = e.get_reg(UC_MIPS_REG_A0); LOG[id(e)].append("m%x;" % n); p = e.alloc(max(n, 4), bytes(max(n, 4))); VM[id(e)].append(p); return p
def vfree(e):
    p = e.get_reg(UC_MIPS_REG_A0); LOG[id(e)].append("f%d;" % (VM[id(e)].index(p) if p in VM[id(e)] else -1)); return 0
for e in (V, O): e.hle["vmalloc"] = vmalloc; e.hle["vfree"] = vfree
for e in (V, O):
    trap(e, "system_reg_write", lambda e, g: "r%x=%x;" % (g[0], g[1]))
    trap(e, "isp_printf", lambda e, g: "p%x:%s;" % (g[0], cstr(e, g[1]).strip()))
    for name, nargs, mode in STUB: trap(e, name if e is V else "LD_" + name, stub_log(name, nargs, mode))
SEEN = set()
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: SEEN.add(ad), None, FN[id(V)], FN[id(V)] + VSIZE - 1)
stk = O.alloc(256, bytes(256))
HEAP0 = {id(e): e.heap_ptr for e in (V, O)}
X = [a.seed or 1]
def nx():           # xorshift32, the same stream as tests/t23_ld_fn_host.c
    x = X[0]; x ^= (x << 13) & 0xffffffff; x ^= x >> 17; x ^= (x << 5) & 0xffffffff; X[0] = x; return x
def rnd():          # a random word that is no address of either emulator or of the host harness (top nibble 1, 4, 6, 7)
    w = nx()
    return w ^ 0x80000000 if (0xd2 >> (w >> 28)) & 1 else w
def word():
    x = nx()
    if (x & 15) < 13: return rnd()
    k = (x >> 4) % 5
    return nx() & 0xff if k == 4 else (0, 1, 0xffffffff, 0x80000000)[k]
def D(va): return (va - 0x2c120) // 4
def B(va): return (va - 0x10a30) // 4
def T(off): return (off - TP_OFF) // 4
def state(n, img, tp):
    """the FUNC's state rules (the same in tests/t23_ld_fn_host.c); returns (pointer words [(range, word index, target
    range, target vendor address)], args)"""
    ptr = []; arg = {}; d = img["data"]; b = img["bss"]
    if RULE == "adr5":
        d[D(0x2f8a4)] = nx() % 65 if n % 8 else nx() % 200        # height_def
        d[D(0x2f8a8)] = nx() % 97 if n % 8 else nx() % 300        # width_def
        if n % 4 == 1: d[D(0x2c124)] = nx() % 64                   # tool control[1]: radius scale
        if n % 4 == 2: d[D(0x2c124)] = nx() % 2048
    elif RULE == "adr_refresh":
        tp[T(0x278fc)] = (0, 1, rnd())[n % 3]                       # bank tool control[0]
        if n % 4 < 2: d[D(0x2f8a0)] = 0x80                         # adr_ratio neutral
    elif RULE == "adr_str":
        b[B(0x13e90)] = (0, 1, rnd())[n % 3]                        # adr_wdr_en
        for slot, lin, wdr in MAPB_NOW: ptr.append(("data", D(slot), "bss", wdr if n % 2 else lin))
        arg["ratio"] = (nx() % 0x81, 0x81 + nx() % 0x180, rnd(), 0x80)[n % 4]
        if n % 8 < 6:                                              # realistic map bases and floors
            for off in (0x2797c, 0x27b54):
                for i in range(36): tp[T(off) + i] = nx() % 700
            for i in range(4): d[D(0x2e598) + i] = nx() % 300
    elif RULE == "defog_refresh":
        tp[T(0x26c7c)] = (0, 1, rnd())[n % 3]                       # bank defog_rgbra_list[0]
    elif RULE == "defog_alg":
        b[B(0x15534)] = (0, 1, 2, 0xffff, 0x10000, rnd())[n % 6]   # defog_frm_num
        for k, i in enumerate((2, 6, 7, 8)): d[D(0x32dc8) + i] = (0, 1, rnd())[(n // 3 ** k) % 3]
    elif RULE == "defog_35":
        if n % 64 == 5:                                            # one block column, squared distances beyond 2^31
            arg["w"] = 9 + nx() % 18; arg["h"] = 92680 + nx() % 20000
        else:
            arg["w"] = nx() % 40 if n % 8 == 0 else nx() % 400
            arg["h"] = nx() % 300
        if n % 4 != 3: d[D(0x32dcc)] = nx() % 200                  # defog_rgbra_list[1]: radius scale (percent)
    elif RULE == "adr_page":
        arg["page"] = struct.pack("<1024I", *[word() for _ in range(1024)])   # one statistics page (heap, per emulator)
    return ptr, arg
def txt(st):        # canonical result text (= host harness): call log, written words, v0
    out, log, v0 = st
    t = "".join(log)
    for r in size:
        for i, w in enumerate(out[r]):
            if w != inn[r][i]: t += "%s%x=%s;" % (r[0], 4 * i, ns(w))
    return t + "v%x" % v0
bad = 0; cv = {}
fv = open(os.path.join(a.freeze, "t23_ld_%s_vendor.crc" % a.func), "w") if a.freeze else None
for n in range(a.n):
    img = {r: [word() for _ in range(size[r] // 4)] for r, _, _, _ in RANGES}
    tp = [word() for _ in range(TP_LEN // 4)]
    ptr, arg = state(n, img, tp)
    ime = {}; psl = set((r, i) for r, i, _, _ in ptr)
    for e in (V, O):
        ime[id(e)] = {r: list(img[r]) for r in size}
        for r, i, tr, ta in ptr: ime[id(e)][r][i] = base[id(e)][tr] + ta - ROFF[tr]
    inn = {r: [norm(V, w) if (r, i) in psl else w for i, w in enumerate(ime[id(V)][r])] for r in size}
    res = []
    for e in (V, O):
        im = ime[id(e)]
        for r in size: e.write(base[id(e)][r], struct.pack("<%dI" % len(im[r]), *im[r]))
        e.write(e.symaddr["tparams"] + TP_OFF, struct.pack("<%dI" % len(tp), *tp))
        LOG[id(e)] = []; VM[id(e)] = []; e.heap_ptr = HEAP0[id(e)]
        av = [e.alloc(len(arg[k]), arg[k]) if isinstance(arg[k], bytes) else arg[k] for k in ARGS]
        r_ = e.call(FN[id(e)], *av) if e is V else e.call(FN[id(e)], *(av + [0] * (4 - len(av))), stack_args=(stk,))
        out = {r: [norm(e, w) if w != w0 or (r, i) in psl else w
                   for i, (w, w0) in enumerate(zip(rdw(e, base[id(e)][r], size[r] // 4), im[r]))]
               for r in size}      # only written words are normalised (a random input word may fall into a range)
        if list(rdw(e, e.symaddr["tparams"] + TP_OFF, len(tp))) != tp: out["tparams written"] = 1
        res.append((r_.stop or ("max_insns" if r_.insns >= e.max_insns else None), out, list(LOG[id(e)]), 0 if VOID else r_.v0))
    k = "log%d" % min(len(res[0][2]), 3); cv[k] = cv.get(k, 0) + 1
    k = "v0:%x" % res[0][3] if res[0][3] in (0, 0xffffffff) else "v0:other"; cv[k] = cv.get(k, 0) + 1
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= a.show:
            d = []
            for r in size:
                for i, (x, y) in enumerate(zip(res[0][1][r], res[1][1][r])):
                    if x != y: d.append("%s+%#x v=%s o=%s" % (r, i * 4, ns(x), ns(y)))
            print("case %d: stop %s/%s log %d/%d%s v0 %x/%x; %d words differ: %s" % (n, res[0][0], res[1][0], len(res[0][2]), len(res[1][2]),
                  "" if res[0][2] == res[1][2] else " (differs: %s | %s)" % next(((x, y) for x, y in zip(res[0][2] + ["-"], res[1][2] + ["-"]) if x != y), ("?", "?")),
                  res[0][3], res[1][3], len(d), "; ".join(d[:6])))
    if fv: fv.write("%08x\n" % zlib.crc32(txt(res[0][1:]).encode("latin1")))
miss = sorted(set(range(FN[id(V)], FN[id(V)] + VSIZE, 4)) - SEEN)
print("oracle_t23_ld_fn %s%s: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (
      a.func, " (native)" if a.native else "", a.n, bad, len(SEEN), VSIZE // 4,
      " ".join("%x" % (x - FN[id(V)] + VADDR) for x in miss[:10]) or "-", " ".join("%s:%d" % kv for kv in sorted(cv.items()))))
sys.exit(1 if bad else 0)
