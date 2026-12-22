#!/usr/bin/env python3
"""oracle_t21_adr_fpga.py VENDOR_T21_KO OUR_T21_O [--n 400] [--seed 539] [--first K] [--count M] [--freeze DIR]

openimp #539: the vendor Tiziano_adr_fpga (tx-isp-t21.ko 0x132e0, 16 arguments) against our readable
L_Tiziano_adr_fpga (OUR_T21_O = a build of tx_isp_t21_recovered.c) in Unicorn, called directly on the states of
tests/t21_adr_fpga_cases.py; subsection, the fixed-point helpers and tisp_math_exp2 run for real on both sides.
Compared: the output arrays (min_kneepoint_y, ctc_kneepoint_x, ctc_kneepoint_mux, contrast_w_distance,
map_kneepoint_y).  Not compared ("skip", also in the frozen file): states where the vendor result is undefined or
layout-dependent - a div / divu by zero or INT_MIN / -1, a subsection bin index outside the 512 bins (ours clamps,
openimp #1434), a knot search reading knot[-1] (openimp #1435), a fault, the instruction cap.  The vendor frame is
zeroed at entry (uninitialised frame words read as 0).  Coverage: vendor instructions of Tiziano_adr_fpga executed
in compared states.  --freeze DIR writes DIR/t21_adr_fpga_vendor.crc.  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../tests"))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_0, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_S8, UC_MIPS_REG_SP
from t21_adr_fpga_cases import cases as gen_cases, FIELDS, OUT

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--first", type=int, default=0); ap.add_argument("--count", type=int, default=0)
ap.add_argument("--freeze", default=None); ap.add_argument("--show", type=int, default=3)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=8_000_000); O = KoEmu(a.ours, max_insns=16_000_000)
for e, fn in ((V, "Tiziano_adr_fpga"), (O, "L_Tiziano_adr_fpga")):
    if fn not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, fn))
secidx = {s.name: i for i, s in enumerate(V.elf.iter_sections())}
_vt = V.secbase[secidx[".text"]]; _tx = V.elf.get_section_by_name(".text").data()
DOM = {}
def dom(k): DOM[k] = True
for _i in range(0, len(_tx), 4):          # div / divu: zero divisor, INT_MIN / -1
    _w = struct.unpack_from("<I", _tx, _i)[0]
    if _w >> 26 == 0 and (_w & 0x3f) in (0x1a, 0x1b) and (_w >> 6) & 0x3ff == 0:
        def _d0(uc, ad, sz, ud, _rs=(_w >> 21) & 31, _rt=(_w >> 16) & 31, _sg=(_w & 0x3f) == 0x1a):
            d = V.uc.reg_read(UC_MIPS_REG_0 + _rt) if _rt else 0
            if d == 0 or (_sg and d == 0xffffffff and V.uc.reg_read(UC_MIPS_REG_0 + _rs) == 0x80000000): dom("div")
        V.uc.hook_add(UC_HOOK_CODE, _d0, None, _vt + _i, _vt + _i)
for _pc, _rg in ((0x12ed0, UC_MIPS_REG_V0), (0x1300c, UC_MIPS_REG_V0), (0x1316c, UC_MIPS_REG_S8), (0x13170, UC_MIPS_REG_V0)):
    def _bin(uc, ad, sz, ud, _rg=_rg):    # subsection bin loads: stack word 4 = bins (112(sp) after its prologue)
        bins = struct.unpack("<I", V.read(V.get_reg(UC_MIPS_REG_SP) + 112, 4))[0]
        if (V.get_reg(_rg) - bins) & 0xffffffff >= 512 * 4: dom("oob")
    V.uc.hook_add(UC_HOOK_CODE, _bin, None, _vt + _pc, _vt + _pc)
for _pc, _rg in ((0x12e30, UC_MIPS_REG_V1), (0x12f68, UC_MIPS_REG_V1), (0x130a4, UC_MIPS_REG_V1), (0x13204, UC_MIPS_REG_V1),
                 (0x12c60, UC_MIPS_REG_V0)):
    def _kn(uc, ad, sz, ud, _rg=_rg):     # knot searches matching the first knot read knot[-1]
        if V.get_reg(_rg) == 0: dom("knot-1")
    V.uc.hook_add(UC_HOOK_CODE, _kn, None, _vt + _pc, _vt + _pc)
VSYM = {s.name: (s["st_value"], s["st_size"]) for s in V.elf.get_section_by_name(".symtab").iter_symbols()
        if s["st_info"]["type"] == "STT_FUNC" and s["st_shndx"] == secidx[".text"]}
FA, FN = VSYM["Tiziano_adr_fpga"]
if (FA, FN) != (0x132e0, 9516): sys.exit("oracle: Tiziano_adr_fpga is not at 0x132e0 / 9516 bytes (another vendor build)")
_p0 = struct.unpack("<I", V.uc.mem_read(_vt + FA, 4))[0]
if _p0 >> 16 != 0x27bd: sys.exit("oracle: no addiu sp,sp,-N at the entry")
FS = 0x10000 - (_p0 & 0xffff)
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: V.write(V.get_reg(UC_MIPS_REG_SP) - FS, bytes(FS)), None, _vt + FA, _vt + FA)
CUR = set(); SEEN = set()
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: CUR.add(ad), None, _vt + FA, _vt + FA + FN - 1)
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
buf = {id(e): {k: e.alloc(4 * w + 16) + 8 for k, w in FIELDS} for e in (V, O)}
cs = O.alloc(64)
ORDER = [k for k, _ in FIELDS]
bad = 0; cov = {}; fv = open(os.path.join(a.freeze, "t21_adr_fpga_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    if n < a.first or (a.count and n >= a.first + a.count): continue
    DOM.clear(); CUR.clear(); res = []
    for e in (V, O):
        b = buf[id(e)]
        for k, _ in FIELDS: e.write(b[k], P(c[k]))
        ptr = [b[k] for k in ORDER]
        if e is V:
            r = e.call("Tiziano_adr_fpga", *ptr[:4], stack_args=ptr[4:])
        else:
            e.write(cs, P([0] * 4 + ptr[4:]))
            r = e.call("L_Tiziano_adr_fpga", *ptr[:4], stack_args=(cs,))
        stop = r.stop or ("max_insns" if r.insns >= e.max_insns else None)
        res.append((stop, "|".join(",".join(str(x) for x in struct.unpack("<%dI" % dict(FIELDS)[k], e.read(b[k], 4 * dict(FIELDS)[k]))) for k in OUT)))
    if res[0][0] is not None: dom("stop")
    if DOM:
        for k in DOM: cov[k] = cov.get(k, 0) + 1
        if fv: fv.write("skip\n")
        continue
    cov["equal" if res[0] == res[1] else "diff"] = cov.get("equal" if res[0] == res[1] else "diff", 0) + 1
    SEEN |= CUR
    key = "map%d tgt%d w%d lim%d" % (c["map_mode"][0], c["blk_light"][0], c["blk_light"][14], c["light_end"][25])
    if res[0] != res[1]:
        bad += 1
        if bad <= a.show:
            va, oa = res[0][1].split("|"), res[1][1].split("|")
            d = ["%s[%d] v=%s o=%s" % (OUT[i], j, x, y) for i in range(len(OUT)) for j, (x, y) in
                 enumerate(zip(va[i].split(","), oa[i].split(","))) if x != y] if res[1][0] is None else ["ours stops: %s" % res[1][0]]
            print("case %d (%s): %d words differ: %s" % (n, key, len(d), "; ".join(d[:8])))
    if fv: fv.write("%08x\n" % zlib.crc32(res[0][1].encode()))
never = sorted(x - _vt for x in range(_vt + FA, _vt + FA + FN, 4) if x not in SEEN); rng = []
for x in never:
    if rng and rng[-1][1] == x: rng[-1][1] = x + 4
    else: rng.append([x, x + 4])
print("never run: %s" % (" ".join("%x-%x" % (p, q) for p, q in rng) or "-"))
print("oracle_t21_adr_fpga: %d cases, %d mismatches; vendor insns run %d/%d; coverage %s" % (
    sum(cov.values()), bad, FN // 4 - len(never), FN // 4, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
