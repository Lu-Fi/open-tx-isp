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
Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_PC,
                                UC_MIPS_REG_RA, UC_MIPS_REG_V0, UC_MIPS_REG_V1)

RANGES = (("data", 0x2c120, 28064, "oemd_blob_data_2c120"), ("bss", 0x10a30, 19216, "oemd_blob_bss_10a30"))
MODES = [(1920, 1080), (1280, 720), (2048, 1536), (2304, 1296), (2560, 1440), (2592, 1944), (2880, 1620), (1440, 1080),
         (1008, 1008), (1072, 1440), (1080, 1440), (1264, 1264), (1296, 1296), (1536, 1536), (1728, 972), (1760, 990),
         (640, 360), (3840, 2160)]
# FUNC: (args, tparams slice (offset, bytes), pointer words (range, vendor addr, [targets (range, vendor addr)]),
#        control words ("tp", tparams offset) / (range, vendor addr): state n -> 0 / 1 / random by (n // 4 + k) % 3)
# args: "mode" = a1 width, a2 height of MODES (every 4th state a random size 64..4095); "rnd" = random word; "small" = 0..3
FUNCS = {
    "tiziano_adr_init": (["rnd", "mode"], (0x26800, 0x1600), [], [("tp", 0x278fc), ("bss", 0x13e90)]),   # tool ctl[0], adr_wdr_en
    "tiziano_defog_init": (["rnd", "mode"], (0x26800, 0x1600), [("data", 0x2f8b0, [("data", 0x32cbc), ("bss", 0x154d0)]),
                                                                ("data", 0x2f8b4, [("data", 0x32d60), ("bss", 0x13f00)])], []),
}
TRAPS = ("system_reg_write", "system_reg_read", "tisp_event_set_cb", "tisp_event_push", "system_irq_func_set",
         "private_dma_cache_sync", "isp_printf")
ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("func")
ap.add_argument("--n", type=int, default=1000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--show", type=int, default=3)
a = ap.parse_args()
ARGS, TPS, PTRS, CTRL = FUNCS[a.func]
ROFF = {r: o for r, o, _, _ in RANGES}; size = {r: n for r, _, n, _ in RANGES}
V = KoEmu(a.vendor, max_insns=4_000_000); O = KoEmu(a.ours, max_insns=8_000_000)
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
def norm(e, w):
    for r in size:
        b = base[id(e)][r]
        if b <= w < b + size[r]: return (r, w - b)
    if w in CODE[id(e)]: return ("fn", CODE[id(e)][w])
    return w
def cstr(e, p):
    try: return e.read(p, 96).split(b"\0")[0].decode("latin1")
    except Exception: return "?%x" % p
LOG = {id(V): [], id(O): []}; RD = [0]
def mk(e, name):
    def call(_e=None):
        g = [e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
        if name == "isp_printf": LOG[id(e)].append((name, cstr(e, g[1]))); return 0
        LOG[id(e)].append((name,) + tuple(norm(e, x) for x in g[:2 if name in ("system_reg_write", "tisp_event_set_cb", "system_irq_func_set") else 1 if name == "system_reg_read" else 4]))
        if name == "system_reg_read":
            k = len([x for x in LOG[id(e)] if x[0] == name]); return (g[0] * 2654435761 + k * 40503 + RD[0]) & 0xffffffff
        return 0
    return call
for e in (V, O):
    for name in TRAPS:
        f = mk(e, name)
        if name in e.symaddr:
            ad = e.symaddr[name]
            def h(uc, addr, sz, ud, f=f, e=e):
                v = f(); e.set_reg(UC_MIPS_REG_V0, v); e.set_reg(UC_MIPS_REG_V1, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
            e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
        else: e.hle[name] = f
SEEN = set()
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: SEEN.add(ad), None, FN[id(V)], FN[id(V)] + VSIZE - 1)
stk = O.alloc(64, bytes(64))
X = [a.seed or 1]
def nx():
    x = X[0]; x ^= (x << 13) & 0xffffffff; x ^= x >> 17; x ^= (x << 5) & 0xffffffff; X[0] = x; return x
def word():
    x = nx()
    if (x & 15) < 13: return nx()
    k = (x >> 4) % 5
    return nx() & 0xff if k == 4 else (0, 1, 0xffffffff, 0x80000000)[k]
bad = 0; cv = {}; stops = {}
for n in range(a.n):
    img = {r: [word() for _ in range(size[r] // 4)] for r in size}; tpi = [word() for _ in range(TPS[1] // 4)]
    args = []
    for k in ARGS:
        if k == "mode":
            w, h = MODES[n % len(MODES)] if n % 4 else (64 + nx() % 4032, 64 + nx() % 4032); args += [w, h]
        elif k == "small": args.append(nx() & 3)
        else: args.append(nx())
    RD[0] = nx()
    for k, (r, off) in enumerate(CTRL):
        v = (0, 1, nx())[(n // 4 + k) % 3]
        if r == "tp": tpi[(off - TPS[0]) // 4] = v
        else: img[r][(off - ROFF[r]) // 4] = v
    res = []
    for e in (V, O):
        im = {r: list(img[r]) for r in size}; psl = set()
        for k, (r, off, ch) in enumerate(PTRS):
            tr, ta = ch[(n + k) % len(ch)]; im[r][(off - ROFF[r]) // 4] = base[id(e)][tr] + ta - ROFF[tr]; psl.add((r, (off - ROFF[r]) // 4))
        for r in size: e.write(base[id(e)][r], struct.pack("<%dI" % len(im[r]), *im[r]))
        e.write(TP[id(e)], struct.pack("<%dI" % len(tpi), *tpi))
        LOG[id(e)] = []
        r_ = e.call(FN[id(e)], *args) if e is V else e.call(FN[id(e)], *(args + [0] * (4 - len(args))), stack_args=(stk,))
        out = {r: [norm(e, w) if w != w0 or (r, i) in psl else w
                   for i, (w, w0) in enumerate(zip(struct.unpack("<%dI" % (size[r] // 4), e.read(base[id(e)][r], size[r])), im[r]))] for r in size}
        tpo = list(struct.unpack("<%dI" % len(tpi), e.read(TP[id(e)], TPS[1])))
        res.append((r_.stop or ("max_insns" if r_.insns >= e.max_insns else None), out, tpo, list(LOG[id(e)]), r_.v0))
        if os.environ.get("ORACLE_TRACE"): print("case %d %s: %d insns, stop %s, %d calls" % (n, "VO"[e is O], r_.insns, r_.stop, len(LOG[id(e)])), flush=True)
    key = "mode" if n % 4 else "rndsize"; cv[key] = cv.get(key, 0) + 1
    for k in (0, 1):
        if res[k][0] is not None: stops["%s:%s" % ("VO"[k], res[k][0])] = stops.get("%s:%s" % ("VO"[k], res[k][0]), 0) + 1
    if "max_insns" in (res[0][0], res[1][0]):
        cv["max_insns"] = cv.get("max_insns", 0) + 1; continue     # runaway loop on random tables: not compared, counted
    if res[0][1:] != res[1][1:] or (res[0][0] is None) != (res[1][0] is None):
        bad += 1
        if bad <= a.show:
            d = ["%s+%#x v=%s o=%s" % (r, i * 4, x, y) for r in size for i, (x, y) in enumerate(zip(res[0][1][r], res[1][1][r])) if x != y]
            d += ["tp+%#x v=%x o=%x" % (TPS[0] + 4 * i, x, y) for i, (x, y) in enumerate(zip(res[0][2], res[1][2])) if x != y]
            lv, lo = res[0][3], res[1][3]; j = next((i for i in range(min(len(lv), len(lo))) if lv[i] != lo[i]), min(len(lv), len(lo)))
            print("case %d args %s: stop %s/%s; log %d/%d first diff @%d v=%s o=%s; v0 %x/%x; %d words differ: %s" % (
                  n, ["%x" % x for x in args], res[0][0], res[1][0], len(lv), len(lo), j, lv[j] if j < len(lv) else "-",
                  lo[j] if j < len(lo) else "-", res[0][4], res[1][4], len(d), "; ".join(d[:6])))
miss = sorted(set(range(FN[id(V)], FN[id(V)] + VSIZE, 4)) - SEEN)
print("oracle_t23_adr_deep %s: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s; stops %s" % (
      a.func, a.n, bad, len(SEEN), VSIZE // 4, " ".join("%x" % (x - FN[id(V)] + V.symaddr[a.func] - V.secbase[secidx[".text"]]) for x in miss[:10]) or "-",
      " ".join("%s:%d" % kv for kv in sorted(cv.items())), stops or "-"))
sys.exit(1 if bad else 0)
