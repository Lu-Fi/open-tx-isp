#!/usr/bin/env python3
"""oracle_t23_defog_soft.py VENDOR_T23_KO OUR_T23_O [--n 400] [--seed 539] [--first K] [--count M] [--freeze DIR]

openimp #539: the vendor tisp_defog_soft_process (tx-isp-t23.ko 0x359f8, 24 arguments) against our readable
LD_tisp_defog_soft_process (OUR_T23_O = a build of tx_isp_t23_core.c) in Unicorn, called directly on the states of
tests/t23_defog_soft_cases.py; tisp_defog_max_filter3 / tisp_defog_img_filter5 run for real on both sides, the
vendor's seven kmem_cache_alloc buffers are fresh zeroed blocks (ours: the glue's scratch pool).  Compared: the
output arrays (block_mean_y_last, block_t_y, transmit_t, air_light_r/g/b, manual_ctrl).  Not compared ("skip", also
in the frozen file): states where the vendor result is undefined - a div / divu by zero or INT_MIN / -1, a fault,
the instruction cap.  Coverage: vendor instructions of tisp_defog_soft_process executed in compared states.
--freeze DIR writes DIR/t23_defog_soft_vendor.crc.  Nothing of the vendor module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../tests"))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_0, UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2
from t23_defog_soft_cases import cases as gen_cases, FIELDS, OUT

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=400); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--first", type=int, default=0); ap.add_argument("--count", type=int, default=0)
ap.add_argument("--freeze", default=None); ap.add_argument("--show", type=int, default=3)
a = ap.parse_args()
def _memset(e):
    p, c, n = (e.get_reg(r) for r in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
    e.write(p, bytes([c & 0xff]) * n); return p


# kmalloc_caches: a table of its own, word i = the cache of 1 << i bytes; the glue takes the slot size from it (openimp #2505)
CACHES = 0x6ff00000
class KmEmu(KoEmu):
    def _stub(self, name): return CACHES if name == "kmalloc_caches" else KoEmu._stub(self, name)


V = KmEmu(a.vendor, max_insns=4_000_000); O = KmEmu(a.ours, max_insns=8_000_000, hle={"memset": _memset})
for e in (V, O):
    e.uc.mem_map(CACHES, 0x1000); e.write(CACHES, struct.pack("<14I", *[CACHES + 0x100 + 16 * i for i in range(14)]))
for e, fn in ((V, "tisp_defog_soft_process"), (O, "LD_tisp_defog_soft_process")):
    if fn not in e.symaddr: sys.exit("%s: no symbol %s" % (e.f.name, fn))
    e.hle["kmem_cache_alloc"] = lambda e: e.alloc(1024, bytes(1024))
    for nm in ("kfree", "private_kfree"): e.hle[nm] = lambda e: 0
secidx = {s.name: i for i, s in enumerate(V.elf.iter_sections())}
_vt = V.secbase[secidx[".text"]]; _tx = V.elf.get_section_by_name(".text").data()
VSYM = {s.name: (s["st_value"], s["st_size"]) for s in V.elf.get_section_by_name(".symtab").iter_symbols()
        if s["st_info"]["type"] == "STT_FUNC" and s["st_shndx"] == secidx[".text"]}
FA, FN = VSYM["tisp_defog_soft_process"]
if (FA, FN) != (0x359f8, 4484): sys.exit("oracle: tisp_defog_soft_process is not at 0x359f8 / 4484 bytes (another vendor build)")
DOM = {}
def dom(k): DOM[k] = True
for _f in ("tisp_defog_max_filter3", "tisp_defog_img_filter5", "tisp_defog_soft_process"):
    for _i in range(VSYM[_f][0], VSYM[_f][0] + VSYM[_f][1], 4):          # div / divu: zero divisor, INT_MIN / -1
        _w = struct.unpack_from("<I", _tx, _i)[0]
        if _w >> 26 == 0 and (_w & 0x3f) in (0x1a, 0x1b) and (_w >> 6) & 0x3ff == 0:
            def _d0(uc, ad, sz, ud, _rs=(_w >> 21) & 31, _rt=(_w >> 16) & 31, _sg=(_w & 0x3f) == 0x1a):
                d = V.uc.reg_read(UC_MIPS_REG_0 + _rt) if _rt else 0
                if d == 0 or (_sg and d == 0xffffffff and V.uc.reg_read(UC_MIPS_REG_0 + _rs) == 0x80000000): dom("div")
            V.uc.hook_add(UC_HOOK_CODE, _d0, None, _vt + _i, _vt + _i)
CUR = set(); SEEN = set()
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: CUR.add(ad), None, _vt + FA, _vt + FA + FN - 1)
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
W = dict(FIELDS)
buf = {id(e): {k: e.alloc(4 * w + 16) + 8 for k, w in FIELDS} for e in (V, O)}
cs = O.alloc(128)
ORDER = [k for k, _ in FIELDS]
bad = 0; cov = {}; fv = open(os.path.join(a.freeze, "t23_defog_soft_vendor.crc"), "w") if a.freeze else None
for n, c in enumerate(gen_cases(a.n, a.seed)):
    if n < a.first or (a.count and n >= a.first + a.count): continue
    DOM.clear(); CUR.clear(); res = []
    for e in (V, O):
        b = buf[id(e)]; hp = e.heap_ptr
        for k, _ in FIELDS: e.write(b[k], P(c[k]))
        ptr = [b[k] for k in ORDER]
        if e is V:
            r = e.call("tisp_defog_soft_process", *ptr[:4], stack_args=ptr[4:])
        else:
            e.write(cs, P([0] * 4 + ptr[4:]))
            r = e.call("LD_tisp_defog_soft_process", *ptr[:4], stack_args=(cs,))
        e.heap_ptr = hp
        stop = r.stop or ("max_insns" if r.insns >= e.max_insns else None)
        res.append((stop, "|".join(",".join(str(x) for x in struct.unpack("<%dI" % W[k], e.read(b[k], 4 * W[k]))) for k in OUT)))
    if res[0][0] is not None: dom("stop")
    if DOM:
        for k in DOM: cov[k] = cov.get(k, 0) + 1
        if fv: fv.write("skip\n")
        continue
    cov["equal" if res[0] == res[1] else "diff"] = cov.get("equal" if res[0] == res[1] else "diff", 0) + 1
    SEEN |= CUR
    if res[0] != res[1]:
        bad += 1
        if bad <= a.show:
            va, oa = res[0][1].split("|"), res[1][1].split("|")
            d = ["%s[%d] v=%s o=%s" % (OUT[i], j, x, y) for i in range(len(OUT)) for j, (x, y) in
                 enumerate(zip(va[i].split(","), oa[i].split(","))) if x != y] if res[1][0] is None else ["ours stops: %s" % res[1][0]]
            print("case %d (manual %d tex %d air %d): %d words differ: %s" % (n, c["manual"][0], c["upd"][0], c["upd"][4], len(d), "; ".join(d[:8])))
    if fv: fv.write("%08x\n" % zlib.crc32(res[0][1].encode()))
never = sorted(x - _vt for x in range(_vt + FA, _vt + FA + FN, 4) if x not in SEEN); rng = []
for x in never:
    if rng and rng[-1][1] == x: rng[-1][1] = x + 4
    else: rng.append([x, x + 4])
print("never run: %s" % (" ".join("%x-%x" % (p, q) for p, q in rng) or "-"))
print("oracle_t23_defog_soft: %d cases, %d mismatches; vendor insns run %d/%d; coverage %s" % (
    sum(cov.values()), bad, FN // 4 - len(never), FN // 4, " ".join("%s:%d" % kv for kv in sorted(cov.items()))))
sys.exit(1 if bad else 0)
