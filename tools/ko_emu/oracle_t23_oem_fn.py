#!/usr/bin/env python3
"""oracle_t23_oem_fn.py VENDOR_T23_KO OUR_T23_O FUNC [--n 2000] [--seed 539] [--freeze DIR] [--show N]

openimp #539 (de-lift, translator N): one T23 OEM-layer function of the vendor tx-isp-t23.ko against our rewritten
LA_<FUNC> (AE, driver/t23/tx_isp_t23_ae_oem.inc) or LD_<FUNC> (ADR / defog, tx_isp_t23_adr_oem.inc) in Unicorn
(OUR_T23_O = tx_isp_t23_core.o).  Same method as oracle_t23_la_fn.py / oracle_t23_ld_fn.py, for functions that take
pointer and stack arguments: a state names up to four heap buffers, the four register arguments and the o32 stack
words behind them (a value, or a heap buffer by number).
AE: every object of the lifta_vamap table is filled with the same xorshift32 words on both sides.  ADR / defog: the
two blobs that are linear copies of vendor ranges (.data 0x2c120.., .bss 0x10a30..).  Then the FUNC's state rules
apply, both functions run and every object, the heap buffers, the call log and the result are compared (a written
pointer into an object or a heap buffer compares by object + offset).  A vendor write into .data / .bss outside the
objects is a mismatch.
Replaced on both sides by logged stand-ins: the sensor gain setters (they call into the sensor driver) and
tiziano_adr_params_init / tiziano_defog_params_init.  The fixed-point helpers and tisp_ae_g_luma run for real
(vendor code against our code).  Coverage: share of the vendor instructions run.
--freeze DIR writes DIR/t23_oem_<FUNC>_vendor.crc (crc32 per state of the canonical vendor result text), the
reference of the host guard tests/t23_oem_fn_check.sh.  Nothing of the vendor module is stored here.
"""
import argparse, os, re, struct, sys, zlib
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from ko_emu import KoEmu, _ret64, _q, _arg64b
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_PC,
                                UC_MIPS_REG_RA, UC_MIPS_REG_V0, UC_MIPS_REG_V1)

# FUNC: vendor address, size, state rule, result (0 = void: not compared, 1 = v0, 2 = v0 and v1); LD_ functions below
FUNCS = {
    "tisp_ae_target": (0x4560c, 0x1d4, "target", 1),
    "tisp_set_ae0_ag": (0x474e8, 0x1c4, "ag", 0),
    "tisp_ae_g_scene_luma": (0x4a7cc, 0x1a8, "scene", 0),
    "tiziano_deflicker_expt": (0x48d10, 0x19c, "dfk", 0),
    "fix_point_mult2": (0x133a8, 0x1b0, "mult2", 2),
    "tiziano_ae_para_addr": (0x496f0, 0x2cc, "para", 0),
    "fix_point_div_64": (0x13884, 0x178, "div64", 2),
    "fix_point_mult2_64": (0x13670, 0x1a0, "mult2_64", 2),
}
LD_FUNCS = {
    "tisp_adr_param_array_get": (0x330fc, 0x5c4, "adr_get", 1),
    "tisp_adr_param_array_set": (0x336c0, 0x494, "adr_set", 1),
    "tisp_defog_param_array_get": (0x3a260, 0x504, "defog_get", 1),
    "tisp_defog_param_array_set": (0x3a764, 0x410, "defog_set", 1),
    "tiziano_adr_gamma_refresh": (0x32f20, 0x1dc, "gamma", 1),
    "tisp_s_defog_str_internal": (0x3abe0, 0x1b8, "defog_str", 1),      # void; v0 = the last list word, as the lift returned
    "defog_wei_interpcot": (0x386fc, 0x164, "wei", 0),
    "fix_point_div_64": (0x13884, 0x178, "div64", 2),       # the same vendor function, our ADR / defog copy (--ld)
}
TP_OFF, TP_LEN = 0x26800, 0x1600      # ADR / defog slice of tparams (filled for the ADR / defog functions)
LD_OBJ = [("blob_data_2c120", ".data", 0x2c120, 28064), ("blob_bss_10a30", ".bss", 0x10a30, 19216)]
# module callees replaced on both sides (the host guard has the same stand-ins): logged, result = a function of a0
# (gains from 1.0 up, small enough that their fixed-point product is never 0: the vendor divides by it)
STUBS = {"tisp_set_sensor_analog_gain": lambda a0: (0x400 + (a0 & 0x3fff), "cag(%x);" % a0),
         "tisp_set_sensor_digital_gain_short": lambda a0: (0x400 + (a0 & 0x3ff), "cdg(%x);" % a0)}
LD_STUBS = {"tiziano_adr_params_init": lambda a0: (0, "cinit;"), "tiziano_defog_params_init": lambda a0: (0, "cinit;"),
            "tiziano_defog_set_reg_params": lambda a0: (0, "csetreg;")}
ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("func")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None); ap.add_argument("--show", type=int, default=5)
ap.add_argument("--ld", action="store_true", help="a function both layers have: take our ADR / defog copy")
ap.add_argument("--src", default=os.path.join(HERE, "../../driver/t23/tx_isp_t23_ae_oem.inc"))
a = ap.parse_args()
LD = a.func in LD_FUNCS and (a.ld or a.func not in FUNCS)
VADDR, VSIZE, RULE, RES = (LD_FUNCS if LD else FUNCS)[a.func]
PFX, OPFX = ("LD_", "oemd_") if LD else ("LA_", "oem_")
# objects: (name without the oem prefix, vendor section, offset, size), in vendor address order
OBJ = list(LD_OBJ) if LD else []
if LD: STUBS = LD_STUBS
PURE = RULE in ("mult2", "mult2_64", "div64")       # no object is read or written: none is filled (the same states for both layers)
if PURE: OBJ = []
for m in re.finditer(r'\{ 0x(1[49][0-9a-f]{6})u, (\d+)u, [^\n]*?&oem_(\w+) \+ 0', "" if LD or PURE else open(a.src).read()):
    va = int(m.group(1), 16); OBJ.append((m.group(3), ".data" if va < 0x19000000 else ".bss", va & 0xffffff, int(m.group(2))))
OBJ.sort(key=lambda o: (o[1] == ".bss", o[2]))
ALIAS = dict(re.findall(r'^#define (oem_\w+) (\w+)$', open(a.src).read(), re.M))      # objects shared with the core
V = KoEmu(a.vendor, max_insns=20_000_000); O = KoEmu(a.ours, max_insns=40_000_000)
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)
# fix_point_div_64 calls the kernel div64_u64 (u64 / u64, a0:a1 / a2:a3; 0 for a zero divisor)
for e in (V, O): e.hle["div64_u64"] = lambda e: _ret64(_q(e) // _arg64b(e) if _arg64b(e) else 0)
secidx = {s.name: i for i, s in enumerate(V.elf.iter_sections())}
secsz = {s.name: s["sh_size"] for s in V.elf.iter_sections()}
AD = {id(V): {n: V.secbase[secidx[sec]] + off for n, sec, off, _ in OBJ}, id(O): {n: O.symaddr[ALIAS.get(OPFX + n, OPFX + n)] for n, _, _, _ in OBJ}}
SZ = {n: (sz + 3) & ~3 for n, _, _, sz in OBJ}
FN = {id(V): V.secbase[secidx[".text"]] + VADDR, id(O): O.symaddr[PFX + a.func]}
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
def rdw(e, ad, n): return list(struct.unpack("<%dI" % n, e.read(ad, 4 * n)))
def stub(e, name, fn):
    def h(uc, addr, sz, ud):
        v, t = fn(e.get_reg(UC_MIPS_REG_A0)); LOG[id(e)].append(t)
        e.set_reg(UC_MIPS_REG_V0, v); e.set_reg(UC_MIPS_REG_V1, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    ad = e.symaddr[name if e is V else PFX + name]; e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
for e in (V, O):
    for name, fn in STUBS.items(): stub(e, name, fn)
CURVE = [b""]                     # tisp_gamma_param_array_get stand-in (the same core function on both sides): the state's Y nodes
def gamma_get(e):
    def h(uc, addr, sz, ud):
        LOG[id(e)].append("cgam(%x);" % e.get_reg(UC_MIPS_REG_A0)); e.write(e.get_reg(UC_MIPS_REG_A1), CURVE[0])
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    ad = e.symaddr["tisp_gamma_param_array_get"]; e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
if RULE == "gamma":
    for e in (V, O): gamma_get(e)
SEEN = set()
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: SEEN.add(ad), None, FN[id(V)], FN[id(V)] + VSIZE - 1)
STKW = 32                         # o32 argument words kept for our side (word k of the block = stack word k)
stk = O.alloc(4 * STKW, bytes(4 * STKW))
HEAP0 = {id(e): e.heap_ptr for e in (V, O)}
X = [a.seed or 1]
def nx():           # xorshift32, the same stream as tests/t23_oem_fn_host.c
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
B = lambda k: ("buf", k)
def state(n, img):
    """the FUNC's state rules (the same in tests/t23_oem_fn_host.c); returns (heap buffers [words], register
    arguments, stack words {word number: value}); an argument is a value or B(k) = heap buffer k"""
    bufs = []; reg = []; stack = {}; ptr = []; tp = None
    if RULE == "target":            # 10 distinct EV nodes (rising in 3 of 4 states), targets, ev around the node range
        sh = nx() % 13 if n % 8 else 20 + nx() % 12
        lim = 1 << (4 + nx() % 16)
        ev = []
        while len(ev) < 10:
            w = nx() % lim
            if w not in ev: ev.append(w)
        if n % 4: ev.sort()
        bufs = [ev, [nx() % 0x1000 if n % 16 else rnd() for _ in range(10)]]
        k = nx() % 12
        x = nx() % (2 * lim) if k >= 10 else ev[k] if nx() & 1 else ev[k] + nx() % 64
        reg = [(x << sh | nx() & ((1 << sh) - 1)) & 0xffffffff, B(0), B(1), sh]
    elif RULE == "ag":
        img["IspAeFlag"][0] = flag()
        img["tisp_ae_ctrls"][0] = (0, 0, 1, rnd())[nx() % 4]
        img["tisp_ae_ctrls"][17] = flag()
        for o, i in (("tisp_ae_ctrls", 1), ("tisp_ae_ctrls", 2), ("tisp_ae_ctrls", 4), ("ag_new", 0), ("dg_new", 0)):
            if n % 4 != 3: img[o][i] = 0x400 + nx() % 0x40000
        exp = [word(), 0x400 + nx() % 0x40000, 0x400 + nx() % 0x8000, word()]
        old = [word()] + (exp[1:3] if n % 3 == 0 else [word(), exp[2]] if n % 3 == 1 else [exp[1], word()]) + [word()]
        bufs = [old, exp, [nx() % 17], [0x400 + nx() % 0x8000 if n % 5 else rnd()]]
        reg = [rnd(), rnd(), rnd(), rnd()]
        stack = {5: B(0), 6: B(1), 15: B(2), 26: B(3)}
    elif RULE == "scene":
        img["_AePointPos"][0] = nx() % 17
        img["_exp_parameter"][10] = nx() % 9
        if n % 4 != 3:
            img["sensor_info"][0] = 16 + nx() % 4000; img["sensor_info"][1] = 16 + nx() % 4000
            img["tisp_ae_hist"][0] = nx() % 0x200000; img["tisp_ae_hist"][255] = nx() % 0x200000
            img["_ae_parameter"][38] = nx() % 8; img["_ae_parameter"][39] = nx() % 8
            for i in range(20): img["ev0_cache"][i] = nx() % 0x4000000
        else:
            img["sensor_info"][0] = 1 + nx() % 0x10000; img["sensor_info"][1] = 1 + nx() % 0x10000
        p = (img["sensor_info"][0] * img["sensor_info"][1]) & 0xffffffff     # no zero divisor: (area << point_pos) != 0
        p = p - (1 << 32) if p & 0x80000000 else p
        if ((abs(p) // 4 * (1 if p >= 0 else -1)) << img["_AePointPos"][0]) & 0xffffffff == 0:
            img["sensor_info"][0] = 640; img["sensor_info"][1] = 480
        if n % 16 == 7:             # cached EV 0: the scene EV is raised to 1
            for i in range(20): img["ev0_cache"][i] = 0
        if n % 8 == 5:
            for i in range(256): img["tisp_ae_hist"][i] = 0
        bufs = [[word()]]; reg = [B(0)]
    elif RULE == "dfk":             # flicker_hz, fps numerator << 16 | denominator, lines; no zero divisor
        hz = (50, 60, 100, 120, 1 + nx() % 400)[nx() % 5]
        fps = (1 + nx() % 240) << 16 | (1 + nx() % 4)
        bufs = [[word() for _ in range(124)], [word()]]
        reg = [hz, fps, 1 + nx() % 4000, rnd()]
        stack = {4: B(0), 5: B(1)}
    elif RULE in ("mult2", "mult2_64"):     # q (mult2_64: never 0, the vendor code would shift by 64), -, x (a2:a3), y (stack words 4, 5)
        q = nx() % 64 if RULE == "mult2" else 1 + nx() % 63
        v = [rnd(), rnd(), rnd(), rnd()]
        for i in range(4):
            k = nx() % 4
            if k == 0: v[i] = 0
            elif k == 1: v[i] &= 0xffff
        reg = [q, rnd(), v[0], v[1]]; stack = {4: v[2], 5: v[3]}
    elif RULE == "para":
        img["IspAeFlag"][8] = flag()
    elif RULE in ("adr_get", "defog_get"):      # buffer (random: every byte must be written), size word
        bufs = [[word() for _ in range((0xbc8 if RULE == "adr_get" else 0x854) // 4 + 8)], [word()]]
        reg = [rnd(), B(0), B(1), rnd()]
    elif RULE in ("adr_set", "defog_set"):      # the tool's image; the word that asks for the computed blocks: 0 / 1 / random
        bufs = [[word() for _ in range((0xbc8 if RULE == "adr_set" else 0x854) // 4 + 8)]]
        bufs[0][(0x898 if RULE == "adr_set" else 0x46c) // 4] = (0, 1, rnd())[n % 3]
        reg = [rnd(), B(0), rnd(), rnd()]
    elif RULE == "gamma":           # Y nodes of the ISP gamma, the ADR X nodes (both rising in 3 of 4 states), 9 levels
        d = img["blob_data_2c120"]
        ys = [nx() % 0x1000 for _ in range(129)]; xs = [nx() % 0x1000 for _ in range(129)]
        if n % 4: ys.sort(); xs.sort()
        if n % 16 == 9: ys = [1 + nx() % 4] * 129
        CURVE[0] = struct.pack("<129H", *ys)
        for i in range(129):
            w = d[(0x2f1cc - 0x2c120) // 4 + i // 2]; sh = 16 * (i & 1)
            d[(0x2f1cc - 0x2c120) // 4 + i // 2] = (w & ~(0xffff << sh)) | xs[i] << sh
        for i in range(9): d[(0x2e5b8 - 0x2c120) // 4 + i] = nx() % 0x1100 if n % 8 else word()
    elif RULE == "defog_str":       # main parameter word 0, WDR switch, the six pointer words, strength byte
        d = img["blob_data_2c120"]; b = img["blob_bss_10a30"]
        tp = [word() for _ in range(TP_LEN // 4)]
        b[(0x15538 - 0x10a30) // 4] = (0, 1, rnd())[n % 3]
        d[(0x32cbc - 0x2c120) // 4] = nx() % 64 if n % 4 else rnd()
        ptr.append(("blob_data_2c120", (0x2f8b0 - 0x2c120) // 4, "blob_data_2c120", 0x32cbc - 0x2c120))
        for i, t in enumerate((0x1546c, 0x15448, 0x15424, 0x15400, 0x153dc) if n % 2 else (0x13fe4, 0x13fc0, 0x13f9c, 0x13f78, 0x13f54)):
            ptr.append(("blob_data_2c120", (0x2f8cc - 4 * i - 0x2c120) // 4, "blob_bss_10a30", t - 0x10a30))
        bufs = [[(0x80, nx() & 0xff, nx() & 0xff, rnd())[n % 4]]]; reg = [rnd(), B(0)]
    elif RULE == "wei":             # rows x cols class words (0..31) and weights, the 32-word LUT
        rows = nx() % 11; cols = nx() % 19; cnt = rows * cols; top = 1 + nx() % 32
        bufs = [[nx() % top for _ in range(cnt)] + [word()], [nx() % 64 if n % 4 else nx() % 0x100000 for _ in range(cnt)] + [word()],
                [word() for _ in range(34)]]
        reg = [rows, cols, B(0), B(1)]; stack = {4: B(2)}
    elif RULE == "div64":           # q, -, x (a2:a3), y (stack words 4, 5; never 0)
        q = nx() % 41
        v = [rnd(), rnd(), rnd(), rnd()]
        for i in range(4):
            k = nx() % 4
            if k == 0: v[i] = 0
            elif k == 1: v[i] &= 0xffff
        if v[2] == 0 and v[3] == 0: v[2] = 1 + (nx() & 0xff)
        if n % 8 == 3:              # x = y / 2^s: the remainder meets the divisor exactly (the vendor's early way out)
            sh = 1 + nx() % 8
            y = ((v[3] << 32 | v[2]) & ~0xff) or 0x100; x = y >> sh
            v = [x & 0xffffffff, x >> 32, y & 0xffffffff, y >> 32]
        reg = [q, rnd(), v[0], v[1]]; stack = {4: v[2], 5: v[3]}
    return bufs, reg, stack, ptr, tp
def txt(st):        # canonical result text (= host harness): call log, written object words, heap words, result
    out, hp, log, v = st
    t = "".join(log)
    for nm, _, _, _ in OBJ:
        for i, w in enumerate(out[nm]):
            if w != inn[nm][i]: t += "%s+%x=%s;" % (nm, 4 * i, ns(w))
    for k, ws in enumerate(hp):
        for i, w in enumerate(ws):
            if w != bufs[k][i]: t += "heap%d+%x=%s;" % (k, 4 * i, ns(w))
    return t + "v%x:%x" % v
DSEC = [(V.secbase[secidx[s]], secsz[s]) for s in (".data", ".bss")]
bad = 0
fv = open(os.path.join(a.freeze, "t23_oem_%s_vendor.crc" % a.func), "w") if a.freeze else None
for n in range(a.n):
    img = {nm: [word() for _ in range(SZ[nm] // 4)] for nm, _, _, _ in OBJ}
    bufs, reg, stack, ptr, tp = state(n, img)
    res = []; psl = set((o, i) for o, i, _, _ in ptr)
    inn = {nm: list(ws) for nm, ws in img.items()}
    for o_, i_, t_, off_ in ptr: inn[o_][i_] = (t_, off_)
    img0 = img
    for e in (V, O):
        img = {nm: list(ws) for nm, ws in img0.items()}
        for o_, i_, t_, off_ in ptr: img[o_][i_] = AD[id(e)][t_] + off_
        if tp: e.write(e.symaddr["tparams"] + TP_OFF, struct.pack("<%dI" % len(tp), *tp))
        e.heap_ptr = HEAP0[id(e)]; BUF[id(e)] = []
        for ws in bufs:
            p = e.alloc(4 * len(ws), struct.pack("<%dI" % len(ws), *ws)); BUF[id(e)].append((p, 4 * len(ws)))
        for nm in img: e.write(AD[id(e)][nm], struct.pack("<%dI" % len(img[nm]), *img[nm]))
        LOG[id(e)] = []
        val = lambda x: BUF[id(e)][x[1]][0] if isinstance(x, tuple) else x
        av = [val(x) for x in reg] + [0] * (4 - len(reg))
        sw = [val(stack.get(k, 0)) for k in range(STKW)]
        if e is V: r_ = e.call(FN[id(e)], *av, stack_args=sw[4:])
        else:
            e.write(stk, struct.pack("<%dI" % STKW, *sw)); r_ = e.call(FN[id(e)], *av, stack_args=(stk,))
        out = {nm: [norm(e, w) if w != w0 or (nm, i) in psl else w for i, (w, w0) in enumerate(zip(rdw(e, AD[id(e)][nm], len(img[nm])), img[nm]))]
               for nm in img}
        if tp and list(rdw(e, e.symaddr["tparams"] + TP_OFF, len(tp))) != tp: stop_tp = "tparams written"
        else: stop_tp = None
        hp = [[norm(e, w) if w != w0 else w for w, w0 in zip(rdw(e, b, sz // 4), ws)] for (b, sz), ws in zip(BUF[id(e)], bufs)]
        stop = r_.stop or ("max_insns" if r_.insns >= e.max_insns else None) or stop_tp
        if e is V:      # a vendor write outside the mapped objects: our object list misses something
            for ad, ln, _ in r_.writes:
                if any(b <= ad < b + s for b, s in DSEC) and not any(AD[id(V)][nm] <= ad < AD[id(V)][nm] + SZ[nm] for nm in SZ):
                    stop = stop or "vendor write outside the objects: %s" % V.where(ad)
        res.append((stop, out, hp, list(LOG[id(e)]), (r_.v0 if RES else 0, r_.v1 if RES == 2 else 0)))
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
            print("case %d: stop %s/%s log %s / %s result %x:%x/%x:%x; %d words differ: %s" % (n, res[0][0], res[1][0], "".join(res[0][3])[:60],
                  "".join(res[1][3])[:60], *res[0][4], *res[1][4], len(d), "; ".join(d[:6])))
            if os.environ.get("ORACLE_DUMP"):       # inputs of the case: "object:word,word ..."
                for spec in os.environ["ORACLE_DUMP"].split():
                    o_, ws_ = spec.split(":"); print("   %s %s" % (o_, " ".join("%x" % img[o_][int(i)] for i in ws_.split(","))))
    img = img0
    if fv: fv.write("%08x\n" % zlib.crc32(txt(res[0][1:]).encode("latin1")))
    if os.environ.get("ORACLE_TEXT") and n < int(os.environ["ORACLE_TEXT"]): print("text %d: %s" % (n, txt(res[0][1:])))
miss = sorted(set(range(FN[id(V)], FN[id(V)] + VSIZE, 4)) - SEEN)
print("oracle_t23_oem_fn %s: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s" % (
      a.func, a.n, bad, len(SEEN), VSIZE // 4, " ".join("%x" % (x - FN[id(V)] + VADDR) for x in miss[:10]) or "-"))
sys.exit(1 if bad else 0)
