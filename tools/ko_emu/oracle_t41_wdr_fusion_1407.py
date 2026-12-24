#!/usr/bin/env python3
"""oracle_t41_wdr_fusion_1407.py STOCK_T41_KO OUR_RECOVERED_O [--n 2000] [--seed 1] [--bins DIR] [--native-paixu]
                                 [--dump FILE] [--quiet]

openimp #1407: stock Tiziano_wdr_fusion_fpga (tx-isp-t41.ko a7149dfe 0x37c20, 0x2254 bytes) against ours
(driver/t41/tx_isp_t41_wdr_fusion.h in a Kbuild-flag build of tx_isp_t41_recovered.c, the .o) in Unicorn.
Both sides run their own tisp_wdr_get_lum_s / tisp_wdr_interplate / tisp_wdr_log2 natively.  Hooked on both
sides (calls logged and compared): tisp_tmo_timeratio_curve_adjust (TMO block, 8 args), private_kmalloc / kfree
(GCC may inline them into __kmalloc / kfree: those are hooked too), and unless --native-paixu tisp_wdr_paixu / tisp_wdr_paixu.part.1 (ours _part_1) with one
Python model of the vendor sort (proven separately: tests/t41_paixu_1407_oracle.sh).
kmalloc model: every buffer is 512 bytes, the requested bytes filled with 0xe7, the slab rest zero (the vendor's
second statistics buffer is 450 bytes, the sums read up to 255 entries; ours allocates 510: sizes compare as
vendor 450 == ours 510, see the header comment).
Inputs: the WDR parameter blocks (0x72c bytes at file offset 64 + 0x20ac, day and night bank) of the T41 tuning
bins in --bins, mutated (flags forced 1 / 0 / other, knots around the values), plus random blocks; ext, hw, work,
FrameSize (tisp_wdr_init formula for real sensor sizes) and the fusion globals per case.
Compared after the call: par, ext, hw, work, fix_y_tmp, thr_maxvalue_tmp, ev_last_switch, frameSum,
the hook logs.  A case where a stock div/divu sees a zero divisor is counted as vendor-undefined (reported, not a
pass/fail case).  Coverage: every stock instruction of the function must execute.  Exit 0 = all equal + full cover.
--dump FILE writes per case the FNV-1a 64 hash of the stock outputs (frozen results for tests/).
Nothing of the vendor module is stored here.
"""
import argparse, glob, os, random, re, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_RA,
                                UC_MIPS_REG_PC, UC_MIPS_REG_V0, UC_MIPS_REG_SP)
import unicorn.mips_const as MC

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--bins", default="/mnt/NVMe/git/ingenic-sdk-tg/sdk/ISVP-T41-1.2.5-20241024/ISVP-T41-1.2.5-20241024/sdk/"
                "Ingenic-SDK-T41-1.2.5-20241024-en/resource/sensor_settings_t41")
ap.add_argument("--native-paixu", action="store_true"); ap.add_argument("--dump"); ap.add_argument("--quiet", action="store_true")
a = ap.parse_args()

PAR, EXT, HW, WORK = 0x72c, 0x70, 0x40c, 0x27d8
FN = "Tiziano_wdr_fusion_fpga"
GLOB = (("fix_y_tmp", 10), ("thr_maxvalue_tmp", 2), ("ev_last_switch", 2), ("frameSum", 1))
SETG = GLOB + (("wdr_frm_num", 1), ("WDRMODE", 1), ("FrameSize", 10))

# ---- banks from the tuning bins ----
banks = []
for f in sorted(glob.glob(os.path.join(a.bins, "*.bin"))):
    d = open(f, "rb").read()
    if len(d) < 64 + 2 * 126984: continue
    for base in (64 + 0x20ac, 64 + 126984 + 0x20ac):
        banks.append((os.path.basename(f), bytes(d[base:base + PAR])))
if not banks:
    # #1826 (user OK 2026-12-24): without the SDK tuning bins the random blocks never reach every stock insn; that is a
    # missing oracle input (SKIP -> INFRA in the gates, HOLD in the batch, red under T40_ORACLE_STRICT), never a coverage FAIL
    print("oracle_t41_wdr_fusion_1407: SKIP (T41_BINS missing: no tuning bins in %s)" % a.bins)
    sys.exit(75)   # rc 75 = missing input (the wrapper prints the SKIP marker)


def paixu_model(e, buf, n, desc):
    t = list(struct.unpack("<225H", e.read(buf, 450)))
    i, dest = 0, 0
    while i != n:
        i = (i + 1) & 0xff
        j = i
        while j < 225:
            if (t[dest] < t[j]) if desc else (t[j] < t[dest]):
                t[dest], t[j] = t[j], t[dest]
            j = (j + 1) & 0xff
        dest += 1
        if dest > 254: break
    e.write(buf, struct.pack("<225H", *t))


def stack_word(e, k):
    return struct.unpack("<I", e.read(e.get_reg(UC_MIPS_REG_SP) + 16 + 4 * k, 4))[0]


def setup(path, ours):
    hle = {}
    e = KoEmu(path, hle=hle, max_insns=3_000_000)
    e.log = []; e.allocs = []

    def kmalloc(e):
        n = e.get_reg(UC_MIPS_REG_A0); p = e.alloc(512)
        e.write(p, b"\xe7" * min(n, 512) + bytes(512 - min(n, 512)))
        e.allocs.append(p); e.log.append(("kmalloc", 510 if n == 450 else n)); return p

    def kfree(e):
        p = e.get_reg(UC_MIPS_REG_A0)
        e.log.append(("kfree", e.allocs.index(p) if p in e.allocs else p)); return 0

    def tmo(e):
        r = [e.get_reg(x) for x in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)]
        r += [stack_word(e, k) for k in range(4)]
        m = (0xffffffff, 0xffff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xffff)
        e.log.append(("tmo",) + tuple(v & mk for v, mk in zip(r, m))); return 0

    def paixu(e):
        buf, n, d = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2)
        e.log.append(("paixu", e.allocs.index(buf) if buf in e.allocs else buf, n, int(d != 0)))
        paixu_model(e, buf, n, d == 0); return n + 1

    def part1(e):
        buf, n = e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)
        e.log.append(("paixu", e.allocs.index(buf) if buf in e.allocs else buf, n, 0))
        paixu_model(e, buf, n, True); return n + 1

    hooks = {"private_kmalloc": kmalloc, "__kmalloc": kmalloc, "private_kfree": kfree, "kfree": kfree,
             "tisp_tmo_timeratio_curve_adjust": tmo}
    if not a.native_paixu:
        hooks["tisp_wdr_paixu"] = paixu; hooks["tisp_wdr_paixu_part_1" if ours else "tisp_wdr_paixu.part.1"] = part1
    at = {}
    for name, fn in hooks.items():
        if name not in e.symaddr and name not in e.stubs: continue
        if name in e.symaddr and name not in e.stubs: at[e.symaddr[name]] = fn
        else: hle[name] = fn; e.hle[name] = fn
    def hook(uc, addr, size, ud, e=e):
        fn = at.get(addr)
        if fn is None: return
        v = fn(e); e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    for ad in at: e.uc.hook_add(UC_HOOK_CODE, hook, begin=ad, end=ad)
    for n in (FN, "wdr_info") + tuple(g for g, _ in SETG):
        if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
    rec = e.alloc(0x1c); e.blk = [e.alloc(n) for n in (PAR, EXT, HW, WORK)]
    e.write(rec + 12, struct.pack("<4I", *e.blk))
    e.write(e.addr("wdr_info"), struct.pack("<2I", rec, rec))
    e.heap0 = e.heap_ptr
    return e


st, ou = setup(a.stock, False), setup(a.ours, True)

# stock function range, its div/divu sites (divisor register) for the undefined-result flag, coverage hook
OD = os.environ.get("MIPS_OBJDUMP") or (sorted(__import__("glob").glob("/mnt/NVMe/git/thingino-out/*/host/bin/mipsel-linux-objdump")) or ["mipsel-linux-objdump"])[0]  # no fixed build dir (#1764)
fa = st.addr(FN); fsz = 0x2254
dis = subprocess.run([OD, "-d", "--no-show-raw-insn", "--start-address=0x37c20", "--stop-address=%#x" % (0x37c20 + fsz), a.stock],
                     capture_output=True, text=True).stdout
divs = {}
for m in re.finditer(r"^\s+([0-9a-f]+):\s+(div|divu)\s+zero,(\w+),(\w+)", dis, re.M):
    divs[fa + int(m.group(1), 16) - 0x37c20] = getattr(MC, "UC_MIPS_REG_" + m.group(4).upper())
if len(divs) < 30: sys.exit("objdump: only %d div sites found" % len(divs))
covered = set(); st.div0 = False
def cov(uc, addr, size, ud):
    covered.add(addr)
    r = divs.get(addr)
    if r is not None and uc.reg_read(r) == 0: st.div0 = True
st.uc.hook_add(UC_HOOK_CODE, cov, begin=fa, end=fa + fsz - 1)

rnd = random.Random(a.seed)
R8, R16, R32 = (lambda: rnd.getrandbits(8)), (lambda: rnd.getrandbits(16)), (lambda: rnd.getrandbits(32))
SIZES = [(2880, 1620), (2560, 1440), (1920, 1080), (2304, 1296), (2592, 1944), (1280, 720), (640, 360), (3840, 2160)]
FLAGS16 = (0x2ee, 0x2fc, 0x312, 0x680, 0x324, 0x354, 0x384, 0x3b4, 0x5e6, 0x694, 0x6a8, 0x6d0)
FLAGS8 = (0x725, 0x64)
KNOTS = ((0x2f2, 5), (0x308, 5), (0x326, 11), (0x356, 11), (0x386, 11), (0x3b6, 5), (0x5cc, 4), (0x3cc, 6),
         (0x5fc, 2), (0x600, 2), (0x604, 2), (0x696, 4), (0x6aa, 9), (0x682, 4), (0x5dc, 5), (0x6d2, 2), (0x31e, 3))
EXPK = (0x8c, 0x94, 0x9c)


def gen_par():
    k = rnd.random()
    p = bytearray(rnd.choice(banks)[1]) if banks and k < 0.8 else bytearray(R8() for _ in range(PAR))
    for off in FLAGS16:
        r = rnd.random()
        if r < 0.45: struct.pack_into("<H", p, off, 1)
        elif r < 0.75: struct.pack_into("<H", p, off, 0)
        elif r < 0.8: struct.pack_into("<H", p, off, rnd.choice([2, 0xffff, 0x101]))
    for off in FLAGS8:
        r = rnd.random()
        p[off] = 1 if r < 0.5 else 0 if r < 0.8 else rnd.choice([2, 0xff]) if r < 0.85 else p[off]
    for off, n in KNOTS:
        if rnd.random() < 0.35:
            xs = sorted(rnd.choice([R16() >> rnd.choice([0, 4, 6, 8]), rnd.randint(0, 4200)]) for _ in range(n))
            if rnd.random() < 0.1 and n > 1: xs[1] = xs[0]
            for i, x in enumerate(xs): struct.pack_into("<H", p, off + 2 * i, x)
    for off in EXPK:
        if rnd.random() < 0.5:
            e0 = rnd.choice([0, 100, 1000, R16(), R32() >> 8]); e1 = e0 + rnd.choice([0, 1, 50, 1000, R16()])
            struct.pack_into("<II", p, off, e0, e1)
    if rnd.random() < 0.3:      # mode switch thresholds and counter
        struct.pack_into("<III", p, 0x68, rnd.choice([0, 1, 5, 30]), rnd.choice([0, 10, 100, R16()]), rnd.choice([0, 1000, R32() >> 8]))
    if rnd.random() < 0.3:      # sort length
        struct.pack_into("<H", p, 0x2f0, rnd.choice([1, 10, 50, 225, 226, 255, 0x1ff, R16()]))
    if rnd.random() < 0.2:      # 16 bit edge values in the off_a / blend tables
        for off in rnd.sample((0x68c, 0x68e, 0x690, 0x692, 0x6d4, 0x6d6, 0x6d8, 0x6e4, 0x6da, 0x6f2, 0x704, 0x6f8, 0x70a), 4):
            struct.pack_into("<H", p, off, rnd.choice([0x8000, 0x7fff, 0xffff, 0x8001, 1]))
    return p


def gen_case():
    p = gen_par()
    w, h = rnd.choice(SIZES) if rnd.random() < 0.9 else (rnd.randint(16, 4096), rnd.randint(16, 4096))
    th, tw = (h - 1) // 15 + 1, (w - 1) // 15 + 1
    rh, rw = (h - th * 14) & 0xffff, (w - tw * 14) & 0xffff
    fs = [(th * rw) & 0xffff, (tw * rh) & 0xffff, (rh * rw) & 0xffff, (th * tw) & 0xffff, ((w * h + 5000) // 10000) & 0xffff]
    if rnd.random() < 0.02: fs[rnd.randrange(5)] = 0
    ext = bytearray(R8() for _ in range(EXT))
    es = rnd.choice([1, 64, 256, 1000, R16(), R32() >> rnd.choice([0, 8, 16])]) if rnd.random() > 0.01 else 0
    ratio = rnd.choice([1, 2, 4, 8, 16, 32, 64, 128]) if rnd.random() < 0.8 else rnd.random() * 300
    el = int(es * ratio) & 0xffffffff
    for off in EXPK + (0x70,):
        if rnd.random() < 0.25:
            el = (struct.unpack_from("<I", p, off + rnd.choice([0, 4]))[0] + rnd.choice([-1, 0, 1, 2])) & 0xffffffff
    struct.pack_into("<II", ext, 0, es, el)
    hw = bytes(R8() for _ in range(HW)) if rnd.random() < 0.5 else bytes(rnd.choice([R8() & 0x0f, R8()]) for _ in range(HW))
    work = bytearray(WORK)
    g = fs[3] or 1
    for blk in (0x1850, 0x1bd4):
        hi = rnd.choice([g * 4095 // 16, g * 255, 0xffffffff])
        for i in range(225): struct.pack_into("<I", work, blk + 4 * i, rnd.randint(0, hi) if rnd.random() > 0.02 else R32())
    for i in range(160): struct.pack_into("<I", work, 0x1f58 + 4 * i, rnd.choice([0, R8(), R16() >> 6, R32()]) if rnd.random() < 0.3 else rnd.randint(0, 600))
    for off in (0x1838, 0x183c, 0x1840, 0x1844): struct.pack_into("<I", work, off, rnd.choice([0, R16(), R32()]))
    b0 = struct.unpack_from("<h", p, 0x6f2)[0]
    struct.pack_into("<I", work, 0x184c, rnd.choice([R32(), R16(), (b0 * fs[4] + rnd.choice([-1, 0, 1])) & 0xffffffff, rnd.randint(0, 0x30000)]))
    for i in range(WORK):
        if (i < 0x1838 or i >= 0x1fd8) and rnd.random() < 0.02: work[i] = R8()
    fy = [struct.unpack_from("<H", p, 0x5e8 + 2 * i)[0] for i in range(5)]
    gl = {
          "fix_y_tmp": struct.pack("<5H", *[(v + rnd.choice([-2, -1, 0, 1, 2, 300])) & 0xffff if rnd.random() < 0.8 else R16() for v in fy]),
          "thr_maxvalue_tmp": struct.pack("<H", rnd.choice([0, 100, 0xfff, R16()])),
          "ev_last_switch": struct.pack("<H", rnd.choice([el & 0xffff, (el + rnd.randint(-200, 200)) & 0xffff, R16()])),
          "frameSum": bytes([rnd.choice([0, 1, 5, 30, 255, R8()])]),
          "wdr_frm_num": bytes([rnd.choice([0, 1, 1, 7])]), "WDRMODE": bytes([rnd.choice([0, 1, 3, 3, 0xff])]),
          "FrameSize": struct.pack("<5H", *fs)}
    return p, bytes(ext), hw, bytes(work), gl


def run(e, case):
    p, ext, hw, work, gl = case
    e.heap_ptr = e.heap0; e.log = []; e.allocs = []
    for b, d in zip(e.blk, (p, ext, hw, work)): e.write(b, d)
    for n, v in gl.items(): e.write(e.addr(n), v)
    r = e.call(FN, rnd_ch[0])
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped, e.where(e.get_reg(UC_MIPS_REG_PC)))
    return ([e.read(b, n) for b, n in zip(e.blk, (PAR, EXT, HW, WORK))] + [e.read(e.addr(n), k) for n, k in GLOB] + [list(e.log)])


def fnv(parts):
    h = 0xcbf29ce484222325
    for b in parts:
        for x in b: h = ((h ^ x) * 0x100000001b3) & 0xffffffffffffffff
    return h


NAMES = ["par", "ext", "hw", "work"] + [n for n, _ in GLOB] + ["calls"]
bad = undef = undef_diff = 0; rnd_ch = [0]; dump = []
for k in range(a.n):
    case = gen_case(); rnd_ch[0] = rnd.getrandbits(1)
    st.div0 = False
    rs = run(st, case); d0 = st.div0; ro = run(ou, case)
    if a.dump and not d0 and rs[0] != "STOP":
        dump.append(fnv(rs[:4 + len(GLOB)]))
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
                            diffs.append("%s@%s" % (nm, ",".join("%#x:%02x/%02x" % (o, rs[i][o], ro[i][o]) for o in offs[:6])))
                        else:
                            diffs.append("%s %s / %s" % (nm, [c for c in rs[i] if c[0] == "tmo"], [c for c in ro[i] if c[0] == "tmo"]))
                print("MISMATCH case %d: %s" % (k, "; ".join(diffs)))
                if os.environ.get("WDRF_DEBUG"):
                    p = case[0]; H = lambda o: struct.unpack_from("<H", p, o)[0]
                    print("  flags 2fc=%d 680=%d lum-in-ext 0x64=%#x  par 682..692=%s ext1=%#x" % (H(0x2fc), H(0x680),
                          struct.unpack_from("<H", rs[1], 0x64)[0], [hex(H(o)) for o in range(0x682, 0x694, 2)], struct.unpack_from("<I", case[1], 4)[0]))
if a.dump:
    open(a.dump, "w").write("".join("%016x\n" % h for h in dump))
# provably unreachable stock instructions: the "return 0" fallbacks of the five knot searches (the value lies below
# the last knot, so one knot matches) and the 0xfff clamp of the default-curve copy (its entries are <= 0xfff)
UNREACH = (0x38d98, 0x38d9c, 0x38e38, 0x38e3c, 0x38ed8, 0x38edc, 0x38f78, 0x38f7c, 0x39008, 0x3900c, 0x39438)
covered |= {fa + u - 0x37c20 for u in UNREACH}
miss = sorted(set(range(fa, fa + fsz, 4)) - covered)
print("oracle_t41_wdr_fusion_1407: %d cases (%d bins banks), %d mismatches, %d vendor-undefined (zero divisor, %d differ), "
      "stock coverage %d/%d insns (%d provably unreachable)%s" % (a.n, len(banks), bad, undef, undef_diff, len(covered), fsz // 4, len(UNREACH),
                                       "" if not miss else " missing " + ",".join("%#x" % (m - fa + 0x37c20) for m in miss[:12])))
sys.exit(1 if bad or miss else 0)
