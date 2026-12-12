#!/usr/bin/env python3
"""oracle_t23_adr_blob.py VENDOR_T23_KO OUR_T23_O FUNC [--n 2000] [--seed 539] [--freeze DIR]

openimp #539 (de-lift, worker Z6): a T23 ADR/defog OEM-layer function of the vendor tx-isp-t23.ko against our
LD_<FUNC> (driver/t23/tx_isp_t23_adr_oem.inc; OUR_T23_O = tx_isp_t23_core.o) in Unicorn.  Our OEM layer keeps the
vendor data in two blobs that are linear copies of vendor address ranges (oemd_blob_data_2c120 = vendor .data
0x2c120.., oemd_blob_bss_10a30 = vendor .bss 0x10a30..).  Every state fills BOTH ranges with the same random words
(xorshift32 stream, plus the FUNC's control words set to 0 / 1 / random), runs both functions, and compares: both ranges word by
word (a written word that holds a pointer into a range compares by its range offset), the system_reg_write sequence (address,
value; trapped on both sides) and v0.  Coverage: share of the vendor instructions executed.
--freeze DIR writes DIR/t23_adr_<FUNC>_vendor.crc (crc32 per state of the canonical vendor result text txt()).  Nothing of the vendor
module is stored here.
"""
import argparse, os, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_PC, UC_MIPS_REG_RA, UC_MIPS_REG_V0

RANGES = (("data", 0x2c120, 28064, "oemd_blob_data_2c120"), ("bss", 0x10a30, 19216, "oemd_blob_bss_10a30"))
# FUNC: vendor address, vendor size, control words (range, vendor address) that get 0 / 1 / random values,
# pointer words (range, vendor address, [targets (range, vendor address)]): state n, pointer k -> target (n + k) % len
FUNCS = {
    "tiziano_adr_params_init": (0x31d08, 4632, [("bss", 0x13e90)], []),
    "tiziano_defog_params_init": (0x36de0, 4916, [], [("data", 0x2f8b0, [("data", 0x32cbc), ("bss", 0x154d0)]),     # main_para _now
                                                      ("data", 0x2f8b4, [("data", 0x32d60), ("bss", 0x13f00)])]),    # fpga_para _now
}
ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours"); ap.add_argument("func")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=539)
ap.add_argument("--freeze", default=None)
a = ap.parse_args()
VADDR, VSIZE, CTRL, PTRS = FUNCS[a.func]
ROFF = {r: o for r, o, _, _ in RANGES}
V = KoEmu(a.vendor, max_insns=5_000_000); O = KoEmu(a.ours, max_insns=5_000_000)
for e in (V, O): e.gp = e.alloc(8192, bytes(8192), align=8192)
secidx = {s.name: i for i, s in enumerate(V.elf.iter_sections())}
base = {id(V): {r: V.secbase[secidx["." + r]] + off for r, off, _, _ in RANGES},
        id(O): {r: O.symaddr[sym] for r, _, _, sym in RANGES}}
size = {r: n for r, _, n, _ in RANGES}
FN = {id(V): V.secbase[secidx[".text"]] + VADDR, id(O): O.symaddr["LD_" + a.func]}
if V.symaddr.get(a.func) != FN[id(V)]: sys.exit("vendor symbol %s not at %#x" % (a.func, VADDR))
REGW = {id(V): [], id(O): []}
def trap(e):
    def h(uc, addr, sz, ud):
        REGW[id(e)].append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    ad = e.symaddr["system_reg_write"]; e.uc.hook_add(UC_HOOK_CODE, h, None, ad, ad)
for e in (V, O): trap(e)
SEEN = set()
V.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: SEEN.add(ad), None, FN[id(V)], FN[id(V)] + VSIZE - 1)
stk = O.alloc(64, bytes(64))
def norm(e, w):     # pointer into a range -> (range, offset); everything else stays the word
    for r in size:
        b = base[id(e)][r]
        if b <= w < b + size[r]: return (r, w - b)
    return w
X = [a.seed or 1]
def nx():           # xorshift32, the same stream as tests/t23_adr_blob_host.c
    x = X[0]; x ^= (x << 13) & 0xffffffff; x ^= x >> 17; x ^= (x << 5) & 0xffffffff; X[0] = x; return x
def word():
    x = nx()
    if (x & 15) < 13: return nx()
    k = (x >> 4) % 5
    return nx() & 0xff if k == 4 else (0, 1, 0xffffffff, 0x80000000)[k]
def txt(st):        # canonical result text (= host harness): register writes, written words, v0
    out, regw, v0 = st
    t = "".join("r%x=%x;" % w for w in regw)
    for r in size:
        for i, w in enumerate(out[r]):
            if w != inn[r][i]: t += "%s%x=%s;" % (r[0], 4 * i, ("p%s%x" % (w[0][0], w[1])) if isinstance(w, tuple) else "%x" % w)
    return t + "v%x" % v0
bad = 0; cv = {}
fv = open(os.path.join(a.freeze, "t23_adr_%s_vendor.crc" % a.func), "w") if a.freeze else None
for n in range(a.n):
    img = {r: [word() for _ in range(size[r] // 4)] for r, _, _, _ in RANGES}
    ctl = []
    for r, off in CTRL:
        v = 0 if n % 3 == 0 else 1 if n % 3 == 1 else nx(); img[r][(off - ROFF[r]) // 4] = v; ctl.append(v)
    ime = {}; psl = set()
    for e in (V, O):
        ime[id(e)] = {r: list(img[r]) for r in size}
        for k, (r, off, ch) in enumerate(PTRS):
            tr, ta = ch[(n + k) % len(ch)]; ime[id(e)][r][(off - ROFF[r]) // 4] = base[id(e)][tr] + ta - ROFF[tr]; psl.add((r, (off - ROFF[r]) // 4))
    inn = {r: [norm(V, w) if (r, i) in psl else w for i, w in enumerate(ime[id(V)][r])] for r in size}
    res = []
    for e in (V, O):
        im = ime[id(e)]
        for r in size: e.write(base[id(e)][r], struct.pack("<%dI" % len(im[r]), *im[r]))
        if list(struct.unpack("<%dI" % len(im["bss"]), e.read(base[id(e)]["bss"], size["bss"]))) != im["bss"]: sys.exit("oracle: input not written")
        REGW[id(e)] = []
        r_ = e.call(FN[id(e)]) if e is V else e.call(FN[id(e)], 0, 0, 0, 0, stack_args=(stk,))
        out = {r: [norm(e, w) if w != w0 or (r, i) in psl else w
                   for i, (w, w0) in enumerate(zip(struct.unpack("<%dI" % (size[r] // 4), e.read(base[id(e)][r], size[r])), im[r]))]
               for r in size}      # only written words are normalised (a random input word may fall into a range)
        res.append((r_.stop, out, [(x, y) for x, y in REGW[id(e)]], r_.v0))
    for k in ["ctl%d" % (0 if c == 0 else 1 if c == 1 else 2) for c in ctl] + ["ptr%d%s" % (k, PTRS[k][2][(n + k) % len(PTRS[k][2])][0]) for k in range(len(PTRS))]:
        cv[k] = cv.get(k, 0) + 1
    if res[0][0] is not None or res[1][0] is not None or res[0] != res[1]:
        bad += 1
        if bad <= 5:
            d = []
            for r in size:
                for i, (x, y) in enumerate(zip(res[0][1][r], res[1][1][r])):
                    if x != y: d.append("%s+%#x v=%s o=%s" % (r, i * 4, x, y))
            print("case %d: stop %s/%s regw %d/%d%s v0 %x/%x; %d words differ: %s" % (n, res[0][0], res[1][0], len(res[0][2]), len(res[1][2]),
                  "" if res[0][2] == res[1][2] else " (sequence differs)", res[0][3], res[1][3], len(d), "; ".join(d[:6])))
    if fv: fv.write("%08x\n" % zlib.crc32(txt(res[0][1:]).encode()))
miss = sorted(set(range(FN[id(V)], FN[id(V)] + VSIZE, 4)) - SEEN)
print("oracle_t23_adr_blob %s: %d cases, %d mismatches; vendor insns run %d/%d; never run: %s; coverage %s" % (
      a.func, a.n, bad, len(SEEN), VSIZE // 4, " ".join("%x" % (x - FN[id(V)] + VADDR) for x in miss[:10]) or "-",
      " ".join("%s:%d" % kv for kv in sorted(cv.items()))))
sys.exit(1 if bad else 0)
