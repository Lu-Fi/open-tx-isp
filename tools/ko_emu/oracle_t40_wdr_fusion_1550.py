#!/usr/bin/env python3
"""oracle_t40_wdr_fusion_1550.py STOCK_T40_KO OUR_RECOVERED_O [--n 2000] [--seed 1] [--dump FILE] [--quiet]

openimp #1550: stock Tiziano_wdr_fusion_fpga (tx-isp-t40.ko b311092b 0x3a92c, 0x2d20 bytes) against ours
(driver/t40/tx_isp_t40_wdr_fusion.h in a Kbuild-flag build of tx_isp_t40_recovered.c, the .o) in Unicorn.
Both sides run their own helpers natively (tisp_wdr_interplate, tisp_wdr_get_lum_s, tisp_wdr_log2,
tisp_wdr_paixu, tisp_wdr_paixu.part.0, tisp_wdr_exptime_update).  Hooked: the allocator (stock kmem_cache_alloc,
ours private_kmalloc / __kmalloc / kmem_cache_alloc: every buffer 512 bytes, filled 0xe7) and kfree (logged by
allocation index and compared).
Input: the WDR parameter record (13980 bytes, the tisp_wdr_main_init allocation): random bytes with structured
flags, sorted knot tables, exposure pairs, block sizes, statistics, plus the fusion globals per case.
Compared after the call: the whole record, the fusion globals (GLOB) and the kfree log.  A case where a stock
div/divu sees a zero divisor is counted as vendor-undefined (reported, not a pass/fail case).  Coverage: every
stock instruction of the function must execute (minus the listed provably unreachable ones).
Exit 0 = all equal + full cover.  --dump FILE writes per case the FNV-1a 64 hash of the stock outputs.
Nothing of the vendor module is stored here.
"""
import argparse, os, random, re, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0
import unicorn.mips_const as MC

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--dump"); ap.add_argument("--quiet", action="store_true")
a = ap.parse_args()

REC = 13980
FN = "Tiziano_wdr_fusion_fpga"
GLOB = (("fix_y_tmp", 10), ("frameSum_fix_y", 1), ("thr_maxvalue_tmp", 2),
        ("ev_change_switch", 2), ("ev_last_switch", 2), ("frameSum", 1), ("wdr_fus_par01_tmp", 8), ("maxvalue_16bit_tmp", 2))
STOCK_FA, STOCK_SZ = 0x3a92c, 0x2d20


def setup(path, ours):
    e = KoEmu(path, hle={}, max_insns=3_000_000)
    e.log = []; e.allocs = []

    def kmalloc(e):
        p = e.alloc(512); e.write(p, b"\xe7" * 512)
        e.allocs.append(p); e.log.append(("kmalloc",)); return p

    def kfree(e):
        p = e.get_reg(UC_MIPS_REG_A0)
        e.log.append(("kfree", e.allocs.index(p) if p in e.allocs else p)); return 0

    hooks = {"kfree": kfree, "private_kfree": kfree}
    for n in (("private_kmalloc", "__kmalloc", "kmem_cache_alloc") if ours else ("kmem_cache_alloc",)):
        hooks[n] = kmalloc
    at = {}
    for name, fn in hooks.items():
        if name not in e.symaddr and name not in e.stubs: continue
        if name in e.symaddr and name not in e.stubs: at[e.symaddr[name]] = fn
        else: e.hle[name] = fn
    def hook(uc, addr, size, ud, e=e):
        fn = at.get(addr)
        if fn is None: return
        v = fn(e); e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    for ad in at: e.uc.hook_add(UC_HOOK_CODE, hook, begin=ad, end=ad)
    for n in (FN,) + tuple(g for g, _ in GLOB):
        if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
    e.rec = e.alloc(REC + 64)
    e.heap0 = e.heap_ptr
    return e


st, ou = setup(a.stock, False), setup(a.ours, True)

OD = os.environ.get("MIPS_OBJDUMP") or os.path.join(os.path.dirname(os.environ.get("T40_CC", "")), "mipsel-linux-objdump")
if not os.access(OD, os.X_OK):
    print("t40_wdr_fusion_1550_oracle: SKIP (mipsel-linux-objdump not found: set MIPS_OBJDUMP or T40_CC)")
    sys.exit(1 if os.environ.get("T40_ORACLE_STRICT") else 0)
fa = st.addr(FN)
# div sites of the fusion and of its helpers (paixu.part.0 0x39c50 .. end of the fusion): zero divisor or
# INT_MIN / -1 = vendor-undefined (the driver's tisp_wdr_interplate returns y0 for x0 == x1, openimp #1043)
HLO = 0x39c50
dis = subprocess.run([OD, "-d", "--no-show-raw-insn", "--start-address=%#x" % HLO, "--stop-address=%#x" % (STOCK_FA + STOCK_SZ),
                      a.stock], capture_output=True, text=True).stdout
divs = {}
for m in re.finditer(r"^\s+([0-9a-f]+):\s+(div|divu)\s+zero,(\w+),(\w+)", dis, re.M):
    divs[fa + int(m.group(1), 16) - STOCK_FA] = (m.group(2) == "div", getattr(MC, "UC_MIPS_REG_" + m.group(3).upper()),
                                                 getattr(MC, "UC_MIPS_REG_" + m.group(4).upper()))
if len(divs) < 50: sys.exit("objdump: only %d div sites found" % len(divs))
covered = set(); st.div0 = False
def cov(uc, addr, size, ud):
    if addr >= fa: covered.add(addr)
    d = divs.get(addr)
    if d is not None:
        n, q = uc.reg_read(d[1]), uc.reg_read(d[2])
        if q == 0 or (d[0] and n == 0x80000000 and q == 0xffffffff): st.div0 = True
st.uc.hook_add(UC_HOOK_CODE, cov, begin=fa + HLO - STOCK_FA, end=fa + STOCK_SZ - 1)

rnd = random.Random(a.seed)
R8, R16, R32 = (lambda: rnd.getrandbits(8)), (lambda: rnd.getrandbits(16)), (lambda: rnd.getrandbits(32))
FLAGS16 = (0x30c0, 0x30c6, 0x31b4, 0x31d6, 0x31ca, 0x30ec, 0x35c4, 0x3292, 0x31ea, 0x321a, 0x324a, 0x327a, 0x35b6, 0x32ea)
KNOTS = ((0x3192, 4), (0x31aa, 5), (0x31c0, 5), (0x31d8, 4), (0x35c6, 4), (0x3294, 9), (0x31ec, 11), (0x321c, 11),
         (0x324c, 11), (0x327c, 5), (0x3180, 3), (0x359c, 4), (0x32fc, 6), (0x35e0, 2), (0x35e4, 2), (0x35e8, 2),
         (0x32ec, 2), (0x35ac, 5), (0x32e4, 3), (0x30e0, 2), (0x30f0, 3), (0x30f6, 3), (0x30fe, 3), (0x3104, 3),
         (0x3112, 2), (0x3126, 2), (0x3130, 2), (0x30c8, 2), (0x30d4, 2), (0x30ba, 2), (0x30c2, 2))
EXPK = (0x3154, 0x32d0, 0x32f4, 0x3674)
SIZES = [(3840, 2160), (2880, 1620), (2560, 1440), (1920, 1080), (1280, 720)]


def ksort(n, mx):
    xs = sorted(rnd.choice([R16() >> rnd.choice([0, 4, 6, 8]), rnd.randint(0, mx)]) for _ in range(n))
    if rnd.random() < 0.1 and n > 1: xs[1] = xs[0]
    if rnd.random() < 0.15: xs.reverse()
    return xs


def gen_case():
    p = bytearray(R8() for _ in range(REC))
    if rnd.random() < 0.5:   # small tuning values
        for o in range(0x30ba, REC, 2):
            if rnd.random() < 0.7: struct.pack_into("<H", p, o, rnd.randint(0, 4200))
    p[0] = rnd.choice([0, 1, 1, 1, 0xff, R8()])
    for off in FLAGS16:
        r = rnd.random()
        struct.pack_into("<H", p, off, 1 if r < 0.55 else 0 if r < 0.85 else rnd.choice([2, 0xffff, 0x101]))
    r = rnd.random(); p[0x367c] = 1 if r < 0.7 else 0 if r < 0.9 else R8()
    struct.pack_into("<I", p, 0x3684, rnd.choice([0, 0, 1, 1, 2, R32()]))
    p[0x3142] = rnd.choice([1, 3, 3, 0, R8()])
    # log2line index (p[0x310c] & 0x7f) * 8 + 1 reads past the 122 entry value_log2line table for values > 15: up to 69
    # both sides read the adjacent value_line2log / label_line2log (driver keeps the vendor .data order, openimp #1561);
    # from 70 the vendor reads tisp_fops pointers and AE state, so the domain stops at 69
    p[0x310c] = rnd.choice([rnd.randint(0, 15), rnd.randint(16, 69), 14, 69]) | rnd.choice([0, 0x80])
    for off, n in KNOTS:
        if rnd.random() < 0.8:
            for i, x in enumerate(ksort(n, 4200)): struct.pack_into("<H", p, off + 2 * i, x)
    exp = rnd.choice([1, 100, 1000, 30000, R16(), R32() >> rnd.choice([0, 8, 16])])
    for off in EXPK:
        if rnd.random() < 0.85:
            r = rnd.random()
            if r < 0.3: e0 = exp + rnd.randint(1, 5000); e1 = e0 + rnd.randint(1, 5000)
            elif r < 0.6: e0 = max(0, exp - rnd.randint(1, 5000)); e1 = exp + rnd.randint(1, 5000)
            elif r < 0.9: e1 = max(1, exp - rnd.randint(1, 5000)); e0 = max(0, e1 - rnd.randint(1, 5000))
            else: e0 = rnd.choice([0, exp, R32()]); e1 = rnd.choice([e0, e0 + 1, R32()])
            struct.pack_into("<II", p, off, e0 & 0xffffffff, e1 & 0xffffffff)
    struct.pack_into("<III", p, 0x3684 + 4, rnd.choice([0, 1, 5, 30, R32()]), rnd.choice([0, 10, 100, R16()]), 0)
    struct.pack_into("<I", p, 0x368c, rnd.choice([0, 10, 100, R16(), R32()]))
    ratio = rnd.choice([1, 2, 4, 8, 16, 32, 64]) if rnd.random() < 0.8 else rnd.random() * 300
    lexp = max(1, int(exp / ratio)) if rnd.random() > 0.01 else 0
    struct.pack_into("<II", p, 0xc, lexp & 0xffffffff, exp & 0xffffffff)
    if rnd.random() < 0.3: struct.pack_into("<I", p, 0x28, R32())
    struct.pack_into("<H", p, 0x3140, rnd.choice([1, 10, 50, 100, 225, 226, 255, 0x1ff, R16()]) if rnd.random() < 0.9 else 0)
    w, h = rnd.choice(SIZES) if rnd.random() < 0.9 else (rnd.randint(16, 4096), rnd.randint(16, 4096))
    th, tw = (h - 1) // 15 + 1, (w - 1) // 15 + 1
    rh, rw = (h - th * 14) & 0xffff, (w - tw * 14) & 0xffff
    fs = [(th * rw) & 0xffff, (tw * rh) & 0xffff, (rh * rw) & 0xffff, (th * tw) & 0xffff, ((w * h + 5000) // 10000) & 0xffff]
    if rnd.random() < 0.02: fs[rnd.randrange(5)] = 0
    struct.pack_into("<5H", p, 0x314a, *fs)
    g = fs[3] or 1
    for blk in (0x24c0, 0x2844):
        hi = rnd.choice([g * 4095 // 16, g * 255, 0xffffffff])
        for i in range(225): struct.pack_into("<I", p, blk + 4 * i, rnd.randint(0, hi) if rnd.random() > 0.02 else R32())
    for i in range(160):
        struct.pack_into("<I", p, 0x2bc8 + 4 * i, rnd.choice([0, R8(), R16() >> 6, R32()]) if rnd.random() < 0.3 else rnd.randint(0, 600))
    for off in (0x24a8, 0x24ac, 0x24b0, 0x24b4): struct.pack_into("<I", p, off, rnd.choice([0, R16(), R32()]))
    b0 = struct.unpack_from("<h", p, 0x315c)[0]
    struct.pack_into("<I", p, 0x24bc, rnd.choice([R32(), R16(), (b0 * fs[4] + rnd.choice([-1, 0, 1])) & 0xffffffff, rnd.randint(0, 0x30000)]))
    if rnd.random() < 0.2:   # 16 bit edge values in signed tables
        for off in rnd.sample((0x31b6, 0x31be, 0x31cc, 0x31d4, 0x31e2, 0x31e4, 0x31e6, 0x31e8, 0x32ba, 0x32c4, 0x315c, 0x3162,
                               0x316e, 0x3174, 0x3308, 0x3452, 0x3410, 0x355a), 5):
            struct.pack_into("<H", p, off, rnd.choice([0x8000, 0x7fff, 0xffff, 0x8001, 1]))
    zw = rnd.random() < 0.15     # zero tone weights: the knots become 0 (fix_y steps of 0 / 1)
    if zw: struct.pack_into("<3H", p, 0x3606, 0, 0, 0)
    if rnd.random() < 0.2:       # zero exposure weights: a small maximum value (smoothing downwards)
        for o in range(0x32ba, 0x32ce, 2): struct.pack_into("<H", p, o, rnd.choice([0, 0, 1]))
    fy = [struct.unpack_from("<H", p, 0x35b8 + 2 * i)[0] for i in range(5)]
    if zw: fy = [rnd.choice([0, 1, 2]) for _ in range(5)]
    gl = {"fix_y_tmp": struct.pack("<5H", *[(v + rnd.choice([-2, -1, 0, 1, 2, 300])) & 0xffff if rnd.random() < 0.8 or zw else R16() for v in fy]),
          "frameSum_fix_y": bytes([rnd.choice([0, 0, 1, 20, 21, 255, R8()])]),
          "thr_maxvalue_tmp": struct.pack("<H", rnd.choice([0, 100, 0xfff, R16()])),
          "ev_change_switch": struct.pack("<H", rnd.choice([0, 5, 200, R16()])),
          "ev_last_switch": struct.pack("<H", rnd.choice([exp & 0xffff, (exp + rnd.randint(-200, 200)) & 0xffff, R16()])),
          "frameSum": bytes([rnd.choice([0, 0, 1, 5, 30, 255, R8()])]),
          "wdr_fus_par01_tmp": struct.pack("<II", rnd.choice([0xffd, R16(), R32()]), rnd.choice([0xfff, R16(), R32()])),
          "maxvalue_16bit_tmp": struct.pack("<H", rnd.choice([0xfff, 1, 0, R16(), rnd.randint(0x100, 0x1ff)]))}
    return bytes(p), gl


def run(e, case):
    p, gl = case
    e.heap_ptr = e.heap0; e.log = []; e.allocs = []
    e.write(e.rec, p)
    for n, v in gl.items(): e.write(e.addr(n), v)
    r = e.call(FN, e.rec)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped, e.where(e.get_reg(UC_MIPS_REG_PC)))
    return [e.read(e.rec, REC)] + [e.read(e.addr(n), k) for n, k in GLOB] + [[c for c in e.log if c[0] == "kfree"]]


def fnv(parts):
    h = 0xcbf29ce484222325
    for b in parts:
        for x in b: h = ((h ^ x) * 0x100000001b3) & 0xffffffffffffffff
    return h


NAMES = ["rec"] + [n for n, _ in GLOB] + ["kfree"]
bad = undef = undef_diff = 0; dump = []
ONLY = int(os.environ.get("WDRF_ONLY", "-1"))
for k in range(a.n):
    case = gen_case()
    if ONLY >= 0 and k != ONLY: continue
    if os.environ.get("WDRF_DUMPREC"): open(os.environ["WDRF_DUMPREC"], "wb").write(case[0])
    st.div0 = False
    rs = run(st, case); d0 = st.div0; ro = run(ou, case)
    if a.dump and not d0 and rs[0] != "STOP":
        dump.append(fnv(rs[:1 + len(GLOB)]))
    if d0:
        undef += 1; undef_diff += rs != ro; continue
    if rs != ro:
        bad += 1
        if bad <= 8 and not a.quiet:
            if rs[0] == "STOP" or ro[0] == "STOP": print("MISMATCH case %d: stop stock=%s ours=%s" % (k, rs[:4] if rs[0] == "STOP" else "-", ro[:4] if ro[0] == "STOP" else "-"))
            else:
                diffs = []
                for i, nm in enumerate(NAMES):
                    if rs[i] != ro[i]:
                        if isinstance(rs[i], bytes):
                            offs = [j for j in range(len(rs[i])) if rs[i][j] != ro[i][j]]
                            diffs.append("%s@%s" % (nm, ",".join("%#x:%02x/%02x" % (o, rs[i][o], ro[i][o]) for o in offs[:int(os.environ.get("WDRF_SHOW", "6"))])))
                        else:
                            diffs.append("%s %s / %s" % (nm, rs[i], ro[i]))
                print("MISMATCH case %d: %s" % (k, "; ".join(diffs)))
if a.dump:
    open(a.dump, "w").write("".join("%016x\n" % h for h in dump))
# provably unreachable stock instructions: the "return 0" fallbacks of the five knot searches (the value lies below
# the last knot, so one knot matches) and the zero-result path of the log-to-line reciprocal (value_log2line
# entries are >= 256 inside the table)
UNREACH = (0x3c780, 0x3c784, 0x3c820, 0x3c824, 0x3c8c4, 0x3c8c8, 0x3c964, 0x3c968, 0x3c9f0, 0x3c9f4, 0x3c498, 0x3c49c)
covered |= {fa + u - STOCK_FA for u in UNREACH}
miss = sorted(set(range(fa, fa + STOCK_SZ, 4)) - covered)
print("oracle_t40_wdr_fusion_1550: %d cases, %d mismatches, %d vendor-undefined (zero divisor, %d differ), "
      "stock coverage %d/%d insns%s" % (a.n, bad, undef, undef_diff, len(covered), STOCK_SZ // 4,
                                        "" if not miss else " missing %d: %s" % (len(miss), ",".join("%#x" % (m - fa + STOCK_FA) for m in miss[:64]))))
sys.exit(1 if bad or miss else 0)
