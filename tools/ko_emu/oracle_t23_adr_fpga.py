#!/usr/bin/env python3
"""oracle_t23_adr_fpga.py VENDOR_T23_KO OUR_T23_O [--n 400] [--seed 539] [--first K] [--count M] [--freeze DIR]

openimp #539: the vendor Tiziano_adr_fpga (tx-isp-t23.ko 0x2ad7c, 16 arguments) against our LD_Tiziano_adr_fpga
(OUR_T23_O = a build of tx_isp_t23_core.c) in Unicorn, called directly on the states of
tests/t23_adr_fpga_cases.py; subsection, subsection_up, subsection_light, the fixed-point helpers and tisp_math_exp2
run for real on both sides.  Compared: all 16 argument arrays (outputs: ctc_kneepoint_y, min_kneepoint_y,
map_kneepoint_y, light_end words 11..17) and the module arrays the function fills (adr_hist_512, adr_prod,
adr_block_hist_120, adr_block_prod, adr_block_y_24, block_mean_y).  Not compared ("skip", also in the frozen file):
states where the vendor result is undefined or layout-dependent - a div / divu by zero or INT_MIN / -1, a subsection
bin index outside the 512 bins (ours clamps, openimp #1391), a fault, the instruction cap.  The vendor frame is
zeroed at entry (uninitialised frame words read as 0).  Coverage: vendor instructions of Tiziano_adr_fpga,
subsection_up and subsection_light executed in compared states.  --freeze DIR writes DIR/t23_adr_fpga_vendor.crc.
Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../tests"))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_READ
from unicorn.mips_const import UC_MIPS_REG_0, UC_MIPS_REG_SP, UC_MIPS_REG_PC
from t23_adr_fpga_cases import cases as gen_cases, FIELDS, HALF

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--first", type=int, default=0); ap.add_argument("--count", type=int, default=0)
ap.add_argument("--freeze", default=None); ap.add_argument("--show", type=int, default=3)
a = ap.parse_args()
V = KoEmu(a.vendor, max_insns=8_000_000); O = KoEmu(a.ours, max_insns=40_000_000)
for e, fn in ((V, "Tiziano_adr_fpga"), (O, "LD_Tiziano_adr_fpga")):
    if fn not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, fn))
secidx = {s.name: i for i, s in enumerate(V.elf.iter_sections())}
_vt = V.secbase[secidx[".text"]]; _tx = V.elf.get_section_by_name(".text").data()
VSYM = {s.name: (s["st_value"], s["st_size"]) for s in V.elf.get_section_by_name(".symtab").iter_symbols()
        if s["st_info"]["type"] == "STT_FUNC" and s["st_shndx"] == secidx[".text"]}
FA, FN = VSYM["Tiziano_adr_fpga"]
if (FA, FN) != (0x2ad7c, 12840): sys.exit("oracle: Tiziano_adr_fpga is not at 0x2ad7c / 12840 bytes (another vendor build)")
COVFN = ("subsection_up", "subsection_light", "Tiziano_adr_fpga")
DOM = {}
def dom(k): DOM[k] = True
for _f in COVFN + ("subsection", "subsection_map", "fix_point_div_32", "fix_point_mult2_32", "tisp_math_exp2"):
    if _f not in VSYM: continue
    for _i in range(VSYM[_f][0], VSYM[_f][0] + VSYM[_f][1], 4):          # div / divu: zero divisor, INT_MIN / -1
        _w = struct.unpack_from("<I", _tx, _i)[0]
        if _w >> 26 == 0 and (_w & 0x3f) in (0x1a, 0x1b) and (_w >> 6) & 0x3ff == 0:
            def _d0(uc, ad, sz, ud, _rs=(_w >> 21) & 31, _rt=(_w >> 16) & 31, _sg=(_w & 0x3f) == 0x1a):
                d = V.uc.reg_read(UC_MIPS_REG_0 + _rt) if _rt else 0
                if d == 0 or (_sg and d == 0xffffffff and V.uc.reg_read(UC_MIPS_REG_0 + _rs) == 0x80000000): dom("div")
            V.uc.hook_add(UC_HOOK_CODE, _d0, None, _vt + _i, _vt + _i)
GLOB = (("adr_hist_512", 0x10a30, 512), ("adr_prod", 0x11230, 512), ("adr_block_hist_120", 0x11a30, 120),
        ("adr_block_prod", 0x11c10, 120), ("adr_block_y_24", 0x11df0, 24), ("block_mean_y", 0x11e50, 24))
GA = {id(V): {k: V.symaddr[k] for k, _, _ in GLOB}, id(O): {k: O.symaddr["oemd_blob_bss_10a30"] + va - 0x10a30 for k, va, _ in GLOB}}
# subsection reads its bins (adr_prod) unchecked: a read by subsection code next to adr_prod = bin index outside 0..511
_sa, _sn = VSYM["subsection"]; _pb = GA[id(V)]["adr_prod"]
def _oob(uc, acc, addr, size, val, ud):
    if _vt + _sa <= uc.reg_read(UC_MIPS_REG_PC) < _vt + _sa + _sn: dom("oob")
V.uc.hook_add(UC_HOOK_MEM_READ, _oob, None, _pb - 0x40000, _pb - 1); V.uc.hook_add(UC_HOOK_MEM_READ, _oob, None, _pb + 2048, _pb + 0x40000)
_p0 = struct.unpack("<I", V.uc.mem_read(_vt + FA, 4))[0]
if _p0 >> 16 != 0x27bd: sys.exit("oracle: no addiu sp,sp,-N at the entry")
FS = 0x10000 - (_p0 & 0xffff)
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: V.write(V.get_reg(UC_MIPS_REG_SP) - FS, bytes(FS)), None, _vt + FA, _vt + FA)
CUR = set(); SEEN = set()
for _f in COVFN:
    V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: CUR.add(ad), None, _vt + VSYM[_f][0], _vt + VSYM[_f][0] + VSYM[_f][1] - 1)
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
H = lambda ws: struct.pack("<%dh" % len(ws), *ws)
W = dict(FIELDS)
buf = {id(e): {k: e.alloc(4 * w + 16) + 8 for k, w in FIELDS} for e in (V, O)}
cs = O.alloc(128)
ORDER = [k for k, _ in FIELDS]
bad = 0; NC = 0; cov = {}; fv = open(os.path.join(a.freeze, "t23_adr_fpga_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    if n < a.first or (a.count and n >= a.first + a.count): continue
    DOM.clear(); CUR.clear(); res = []; NC += 1
    for e in (V, O):
        b = buf[id(e)]
        for k, _ in FIELDS: e.write(b[k], H(c[k]) if k in HALF else P(c[k]))
        for k, _, w in GLOB: e.write(GA[id(e)][k], P([0x5a000000 + i for i in range(w)]))
        ptr = [b[k] + (2 if k in HALF else 0) for k in ORDER]
        if e is V:
            r = e.call("Tiziano_adr_fpga", *ptr[:4], stack_args=ptr[4:])
        else:
            e.write(cs, P([0] * 4 + ptr[4:]))
            r = e.call("LD_Tiziano_adr_fpga", *ptr[:4], stack_args=(cs,))
        stop = r.stop or ("max_insns" if r.insns >= e.max_insns else None)
        out = [(k, struct.unpack("<%dI" % W[k], e.read(b[k], 4 * W[k]))) for k in ORDER if k not in HALF]
        out += [(k, struct.unpack("<%dI" % w, e.read(GA[id(e)][k], 4 * w))) for k, _, w in GLOB]
        res.append((stop, out))
    if res[0][0] is not None: dom("stop")
    if DOM:
        for k in DOM: cov[k] = cov.get(k, 0) + 1
        if fv: fv.write("skip\n")
        cov["skip"] = cov.get("skip", 0) + 1
        continue
    cov["equal" if res[0] == res[1] else "diff"] = cov.get("equal" if res[0] == res[1] else "diff", 0) + 1
    SEEN |= CUR
    le, bl, mm = c["light_end"], c["blk_light"], c["map_mode"]
    for k in ("up%d" % (le[14] == 1), "clamp%d" % (le[18] == 1), "lim%d" % (le[25] == 1), "edge%d" % (bl[14] == 1),
              "blend%d" % (mm[7] == 1), "tgt%d" % bl[0]): cov[k] = cov.get(k, 0) + 1
    if res[0] != res[1]:
        bad += 1
        if bad <= a.show:
            d = ["%s[%d] v=%d o=%d" % (k, j, x, y) for (k, va), (_, oa) in zip(res[0][1], res[1][1]) for j, (x, y) in
                 enumerate(zip(va, oa)) if x != y] if res[1][0] is None else ["ours stops: %s" % res[1][0]]
            print("case %d (up%d clamp%d lim%d edge%d blend%d tgt%d w%d ev %d/%d): %d words differ: %s" % (
                n, le[14] == 1, le[18] == 1, le[25] == 1, bl[14] == 1, mm[7] == 1, bl[0], bl[1], bl[6], bl[7], len(d), "; ".join(d[:8])))
    if fv: fv.write("%08x\n" % zlib.crc32("|".join(",".join(str(x) for x in w) for _, w in res[0][1]).encode()))
tot = 0; never = []
for _f in COVFN:
    tot += VSYM[_f][1] // 4
    never += sorted(x - _vt for x in range(_vt + VSYM[_f][0], _vt + VSYM[_f][0] + VSYM[_f][1], 4) if x not in SEEN)
rng = []
for x in never:
    if rng and rng[-1][1] == x: rng[-1][1] = x + 4
    else: rng.append([x, x + 4])
print("never run: %s" % (" ".join("%x-%x" % (p, q) for p, q in rng) or "-"))
print("oracle_t23_adr_fpga: %d cases, %d mismatches; vendor insns run %d/%d; coverage %s" % (
    NC, bad, tot - len(never), tot,
    " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
