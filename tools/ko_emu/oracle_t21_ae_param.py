#!/usr/bin/env python3
"""oracle_t21_ae_param.py VENDOR_T21_KO OUR_T21_O [--n 3000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift by rewrite, worker Z): the vendor tisp_ae_param_array_get / _set (tx-isp-t21.ko 0x2d73c /
0x2d8fc) against our rewritten L_tisp_ae_param_array_get / _set (OUR_T21_O = tx_isp_t21_recovered.o built by
check-soc.sh) in Unicorn on the same random state.  memcpy is HLE; isp_printf (format and %s argument as text,
integer arguments incl. the o32 stack words), tiziano_deflicker_expt (6 arguments, pointers by symbol; ours the
lifted helper through the OEM-layer csp) and tiziano_ae_set_hardware_param are trapped and recorded.  Compared: return
value, the destination buffer and length word (get), all 21 AE blocks, trig, force_trig and the call log.
States: ids 0..23 and random, matching and wrong caller lengths.  --freeze DIR writes DIR/t21_ae_param_vendor.crc (crc32 of a canonical text line, see the code)
(cases from tests/t21_ae_param_cases.py).  Nothing of the vendor module is stored here.
"""
import argparse, bisect, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tests'))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_SP, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA
from t21_ae_param_cases import cases as gen_cases, BLK

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
ap.add_argument("--public", action="store_true")   # ours: the global tisp_ae_param_array_get / _set (netlink tuning entry, openimp #1973)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=400_000); O = KoEmu(a.ours, max_insns=400_000)
VN = dict(get="tisp_ae_param_array_get", set="tisp_ae_param_array_set", dfl="tiziano_deflicker_expt", hw="tiziano_ae_set_hardware_param")
ON = dict(get="L_tisp_ae_param_array_get", set="L_tisp_ae_param_array_set", dfl="L_tiziano_deflicker_expt", hw="L_tiziano_ae_set_hardware_param")
if a.public: ON.update(get="tisp_ae_param_array_get", set="tisp_ae_param_array_set")
def objs(e):
    L = []
    for sec in e.elf.iter_sections():
        if sec.name != ".symtab": continue
        for y in sec.iter_symbols():
            if y["st_info"]["type"] == "STT_OBJECT" and isinstance(y["st_shndx"], int) and y["st_shndx"] in e.secbase:
                L.append((e.secbase[y["st_shndx"]] + y["st_value"], max(y["st_size"], 1), y.name))
    L.sort(); return L, [x[0] for x in L]
OBJ = {id(V): objs(V), id(O): objs(O)}
def sym(e, x):
    L, K = OBJ[id(e)]; i = bisect.bisect_right(K, x) - 1
    if i >= 0 and x < L[i][0] + L[i][1]: return "%s+%d" % (L[i][2], x - L[i][0])
    return x
for e, nm in ((V, VN), (O, ON)):
    for k in list(nm.values()) + [n for n, _ in BLK] + ["isp_printf", "trig", "force_trig"]:
        if k not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, k))
LOG = {id(V): [], id(O): []}
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
def cstr(e, ad):
    try: d = e.read(ad, 96)
    except Exception: return "?%#x" % ad
    return d[:d.find(b"\0")].decode("latin-1") if b"\0" in d else d.decode("latin-1")
def mk(e, tag):
    def hook(uc, addr, size, ud):
        g = e.get_reg; a0, a1, a2, a3, sp = g(UC_MIPS_REG_A0), g(UC_MIPS_REG_A1), g(UC_MIPS_REG_A2), g(UC_MIPS_REG_A3), g(UC_MIPS_REG_SP)
        if tag == "printf":
            fmt = cstr(e, a1); n = fmt.count("%d")
            LOG[id(e)].append(("printf", a0, fmt, cstr(e, a2), a3) + tuple(r32(e, sp + 16 + 4 * k) for k in range(max(n - 1, 0))))
        elif tag == "dfl":
            base = sp if e is V else r32(e, sp + 16)
            LOG[id(e)].append(("dfl", a0, a1, a2, a3, sym(e, r32(e, base + 16)), sym(e, r32(e, base + 20))))
        else: LOG[id(e)].append(("hw",))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    return hook
for e, nm in ((V, VN), (O, ON)):
    for tag, fn in (("printf", "isp_printf"), ("dfl", nm["dfl"]), ("hw", nm["hw"])):
        ad = e.addr(fn); e.uc.hook_add(UC_HOOK_CODE, mk(e, tag), None, ad, ad)
stk = O.alloc(64, bytes(64))
buf = {id(e): (e.alloc(1024), e.alloc(16)) for e in (V, O)}
def run(e, nm, c):
    b, lp = buf[id(e)]
    for (k, l), pre in zip(BLK, c["pre"]): e.write(e.addr(k), pre)
    e.write(e.addr("trig"), struct.pack("<I", c["trig0"])); e.write(e.addr("force_trig"), struct.pack("<I", c["trig0"]))
    e.write(b, c["buf"]); e.write(lp, struct.pack("<I", c["len"]))
    del LOG[id(e)][:]
    fn = nm[c["op"]]
    r = e.call(fn, c["id"], b, lp) if e is V else e.call(fn, c["id"], b, lp, 0, stack_args=(stk,))
    return (r.stop, r.v0, e.read(b, 1024), r32(e, lp), tuple(e.read(e.addr(k), l) for k, l in BLK),
            r32(e, e.addr("trig")), r32(e, e.addr("force_trig")), tuple(LOG[id(e)]))
bad = 0; cov = {}
fv = open(os.path.join(a.freeze, "t21_ae_param_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    rv = run(V, VN, c); ro = run(O, ON, c)
    k = "%s/%s" % (c["op"], "ok" if rv[1] == 0 else "err"); cov[k] = cov.get(k, 0) + 1
    if rv[0] is not None or ro[0] is not None:
        bad += 1
        if bad <= 5: print("case %d: emulation stopped: vendor %s ours %s" % (n, rv[0], ro[0]))
    elif rv != ro:
        bad += 1
        if bad <= 5:
            d = [i for i in range(1, len(rv)) if rv[i] != ro[i]]
            print("case %d (%s id %d): fields %s differ; vendor %s / ours %s" % (n, c["op"], c["id"], d, str(rv[d[0]])[:300], str(ro[d[0]])[:300]))
    if fv:
        canon = "%u|%s|%u|%s|%u|%u|%s" % (rv[1], rv[2].hex(), rv[3], ",".join(b.hex() for b in rv[4]), rv[5], rv[6],
                                        ";".join(":".join(str(x) for x in ent) for ent in rv[7]))
        fv.write("%08x\n" % zlib.crc32(canon.encode("latin-1")))
print("oracle_t21_ae_param: %d cases, %d mismatches; coverage %s" % (a.n, bad, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
