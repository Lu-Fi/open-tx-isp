#!/usr/bin/env python3
"""oracle_t21_awb_ctdet.py VENDOR_T21_KO OUR_T21_O [--n 400] [--seed 539] [--first K] [--count M] [--freeze DIR]

openimp #539: the vendor Tiziano_Awb_Ct_Detect (tx-isp-t21.ko 0x11474, 19 arguments) against our readable
L_Tiziano_Awb_Ct_Detect (OUR_T21_O = a build of tx_isp_t21_recovered.c) in Unicorn, called directly on the states
of tests/t21_awb_ctdet_cases.py; func_zone_ct_weight, ISPAWBInterpolation1/2 and the fixed-point helpers run for
real on both sides.  Compared: the clamped zone planes, CT, R/G, B/G, status and the four module arrays
(zone_pix_wgh, rgbg_wght, rgbg_dis, rgbg_d_wght; same start values on both sides).  Not compared ("skip", also in
the frozen file): states where the vendor divides by zero (empty sums, zero mesh CT, equal knots), faults or hits
the instruction cap.  The vendor frame is zeroed at entry.  Coverage: vendor instructions of
Tiziano_Awb_Ct_Detect executed in compared states.  --freeze DIR writes DIR/t21_awb_ctdet_vendor.crc.  Nothing of
the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../tests"))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_0, UC_MIPS_REG_V0, UC_MIPS_REG_V1, UC_MIPS_REG_S8, UC_MIPS_REG_SP
from t21_awb_ctdet_cases import cases as gen_cases, FIELDS, OUT

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--first", type=int, default=0); ap.add_argument("--count", type=int, default=0)
ap.add_argument("--freeze", default=None); ap.add_argument("--show", type=int, default=3)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=8_000_000); O = KoEmu(a.ours, max_insns=16_000_000)
for e, fn in ((V, "Tiziano_Awb_Ct_Detect"), (O, "L_Tiziano_Awb_Ct_Detect")):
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
VSYM = {s.name: (s["st_value"], s["st_size"]) for s in V.elf.get_section_by_name(".symtab").iter_symbols()
        if s["st_info"]["type"] == "STT_FUNC" and s["st_shndx"] == secidx[".text"]}
FA, FN = VSYM["Tiziano_Awb_Ct_Detect"]
if (FA, FN) != (0x11474, 5756): sys.exit("oracle: Tiziano_Awb_Ct_Detect is not at 0x11474 / 5756 bytes (another vendor build)")
_p0 = struct.unpack("<I", V.uc.mem_read(_vt + FA, 4))[0]
if _p0 >> 16 != 0x27bd: sys.exit("oracle: no addiu sp,sp,-N at the entry")
FS = 0x10000 - (_p0 & 0xffff)
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: V.write(V.get_reg(UC_MIPS_REG_SP) - FS, bytes(FS)), None, _vt + FA, _vt + FA)
CUR = set(); SEEN = set()
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: CUR.add(ad), None, _vt + FA, _vt + FA + FN - 1)
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
buf = {id(e): {k: e.alloc(4 * w + 16) + 8 for k, w in FIELDS} for e in (V, O)}
cs = O.alloc(96)
GLOB = ("zone_pix_wgh", "rgbg_wght", "rgbg_dis", "rgbg_d_wght")
GA = {id(V): [V.symaddr[g] for g in GLOB], id(O): [O.symaddr["oem_" + g] for g in GLOB]}
W = dict(FIELDS)
bad = 0; cov = {}; fv = open(os.path.join(a.freeze, "t21_awb_ctdet_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    if n < a.first or (a.count and n >= a.first + a.count): continue
    DOM.clear(); CUR.clear(); res = []
    nl, cols, rows = c["scal"]
    for e in (V, O):
        b = buf[id(e)]
        for k, _ in FIELDS: e.write(b[k], P(c[k]))
        for i, g in enumerate(GA[id(e)]): e.write(g, P(c["glob"][225 * i:225 * i + 225]))
        st = [b["ct_thr"], b["ct_wgt"], b["wmesh"], cols, rows, b["rg_pos"], b["bg_pos"], b["ctmesh"], b["zone_w"], b["dis"],
              b["ct_out"], b["lut"], b["point"], b["out"], b["status"]]
        if e is V:
            r = e.call("Tiziano_Awb_Ct_Detect", b["zone"], b["pix"], b["light"], nl, stack_args=st)
        else:
            e.write(cs, P([0] * 4 + st))
            r = e.call("L_Tiziano_Awb_Ct_Detect", b["zone"], b["pix"], b["light"], nl, stack_args=(cs,))
        stop = r.stop or ("max_insns" if r.insns >= e.max_insns else None)
        txt = [",".join(str(x) for x in struct.unpack("<%dI" % W[k], e.read(b[k], 4 * W[k]))) for k in OUT]
        txt += [",".join(str(x) for x in struct.unpack("<225I", e.read(g, 900))) for g in GA[id(e)]]
        res.append((stop, "|".join(txt)))
    if res[0][0] is not None: dom("stop")
    if DOM:
        for k in DOM: cov[k] = cov.get(k, 0) + 1
        if fv: fv.write("skip\n")
        continue
    cov["equal" if res[0] == res[1] else "diff"] = cov.get("equal" if res[0] == res[1] else "diff", 0) + 1
    SEEN |= CUR
    key = "%dx%d q%d ct%d dis%d nl%d" % (rows, cols, c["point"][0], c["ct_wgt"][0], c["dis"][0], nl)
    ON = OUT + GLOB
    if res[0] != res[1]:
        bad += 1
        if bad <= a.show:
            va, oa = res[0][1].split("|"), res[1][1].split("|")
            d = ["%s[%d] v=%s o=%s" % (ON[i], j, x, y) for i in range(len(ON)) for j, (x, y) in
                 enumerate(zip(va[i].split(","), oa[i].split(","))) if x != y] if res[1][0] is None else ["ours stops: %s" % res[1][0]]
            print("case %d (%s): %d words differ: %s" % (n, key, len(d), "; ".join(d[:8])))
    if fv: fv.write("%08x\n" % zlib.crc32(res[0][1].encode()))
never = sorted(x - _vt for x in range(_vt + FA, _vt + FA + FN, 4) if x not in SEEN); rng = []
for x in never:
    if rng and rng[-1][1] == x: rng[-1][1] = x + 4
    else: rng.append([x, x + 4])
print("never run: %s" % (" ".join("%x-%x" % (p, q) for p, q in rng) or "-"))
print("oracle_t21_awb_ctdet: %d cases, %d mismatches; vendor insns run %d/%d; coverage %s" % (
    sum(cov.values()), bad, FN // 4 - len(never), FN // 4, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
