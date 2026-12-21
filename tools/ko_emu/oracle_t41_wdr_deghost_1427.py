#!/usr/bin/env python3
"""oracle_t41_wdr_deghost_1427.py STOCK_T41_KO OUR_RECOVERED_O [--n 2000] [--seed 1] [--bins DIR] [--dump FILE] [--quiet]

openimp #1427: stock Tiziano_wdr_deghost_fpga (tx-isp-t41.ko a7149dfe 0x39e74, 0xa9c bytes) against ours
(driver/t41/tx_isp_t41_wdr_deghost.h in a Kbuild-flag build of tx_isp_t41_recovered.c, the .o) in Unicorn.
Both sides run their own helpers natively: tisp_wdr_exptime_update, tisp_wdr_degweight_ev, tisp_wdr_getVar,
tisp_wdr_interplate (so the helpers are proven with it; their stock instructions count for the coverage).
Hooked on both sides (calls logged and compared): private_kmalloc / kfree (GCC may inline them into __kmalloc /
kfree: those are hooked too).  kmalloc model: the requested bytes filled with 0xe7 (the vendor clears them all).
Inputs: the WDR parameter blocks (0x72c bytes at file offset 64 + 0x20ac, day and night bank) of the T41 tuning
bins in --bins, mutated (mode 0 / 1 / other, variance and strength knots, degweight configuration, exposure knots,
weight curves), plus random blocks; ext (short / long / previous exposure, total gain), hw, work (6 histograms of
256 bins: realistic pixel-count histograms, matched pairs, empty, single bin, saturated, wrapping sums), the
global wdr_frm_num.  Compared after the call: par, ext, hw, work, wdr_frm_num and the hook logs.  A case where a
stock div/divu (deghost or a helper) sees a zero divisor is vendor-undefined (reported, not a pass/fail case).
Coverage: every stock instruction of the five functions must execute.  Exit 0 = all equal + full cover.
--dump FILE writes per case the FNV-1a 64 hash of the stock outputs (frozen results for tests/).
Nothing of the vendor module is stored here.
"""
import argparse, glob, os, random, re, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ko_emu
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE, UC_HOOK_BLOCK, UC_HOOK_MEM_READ_UNMAPPED, UC_HOOK_MEM_WRITE_UNMAPPED
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0
import unicorn.mips_const as MC

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--bins", default="/mnt/NVMe/git/ingenic-sdk-tg/sdk/ISVP-T41-1.2.5-20241024/ISVP-T41-1.2.5-20241024/sdk/"
                "Ingenic-SDK-T41-1.2.5-20241024-en/resource/sensor_settings_t41")
ap.add_argument("--dump"); ap.add_argument("--quiet", action="store_true")
a = ap.parse_args()

PAR, EXT, HW, WORK = 0x72c, 0x70, 0x40c, 0x27d8
FN = "Tiziano_wdr_deghost_fpga"
# stock functions whose instructions must all execute (nm a7149dfe: address, size)
COVER = (("Tiziano_wdr_deghost_fpga", 0x39e74, 0xa9c), ("tisp_wdr_getVar", 0x378bc, 0xd4),
         ("tisp_wdr_degweight_ev", 0x37174, 0x130), ("tisp_wdr_exptime_update", 0x370e8, 0x20),
         ("tisp_wdr_interplate", 0x370bc, 0x2c))

banks = []
for f in sorted(glob.glob(os.path.join(a.bins, "*.bin"))):
    d = open(f, "rb").read()
    if len(d) < 64 + 2 * 126984: continue
    for base in (64 + 0x20ac, 64 + 126984 + 0x20ac):
        banks.append((os.path.basename(f), bytes(d[base:base + PAR])))
if not banks:
    print("oracle_t41_wdr_deghost_1427: no tuning bins in %s, random blocks only" % a.bins)


def setup(path):
    # only the stub page gets a code hook (fast: no per-instruction Python callback in the functions)
    e = KoEmu(path, max_insns=40_000_000, hooks=False)
    e.uc.hook_add(UC_HOOK_CODE, e._on_code, begin=ko_emu.STUB, end=ko_emu.STUB + 0x10 * (len(e.stubs) + 2))
    e.uc.hook_add(UC_HOOK_MEM_READ_UNMAPPED | UC_HOOK_MEM_WRITE_UNMAPPED, e._on_unmapped)
    e.log = []; e.allocs = []

    def kmalloc(e):
        n = e.get_reg(UC_MIPS_REG_A0); p = e.alloc(max(n, 16))
        e.write(p, b"\xe7" * n); e.allocs.append(p); e.log.append(("kmalloc", n)); return p

    def kfree(e):
        p = e.get_reg(UC_MIPS_REG_A0)
        e.log.append(("kfree", e.allocs.index(p) if p in e.allocs else p)); return 0

    hooks = {"private_kmalloc": kmalloc, "__kmalloc": kmalloc, "private_kfree": kfree, "kfree": kfree}
    at = {}
    for name, fn in hooks.items():
        if name in e.symaddr and name not in e.stubs: at[e.symaddr[name]] = fn
        elif name in e.stubs: e.hle[name] = fn
    def hook(uc, addr, size, ud, e=e):
        fn = at.get(addr)
        if fn is None: return
        v = fn(e); e.set_reg(UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    for ad in at: e.uc.hook_add(UC_HOOK_CODE, hook, begin=ad, end=ad)
    for n in (FN, "wdr_info", "wdr_frm_num"):
        if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
    rec = e.alloc(0x1c); e.blk = [e.alloc(n + 16) for n in (PAR, EXT, HW, WORK)]
    e.write(rec + 12, struct.pack("<4I", *e.blk))
    e.write(e.addr("wdr_info"), struct.pack("<2I", rec, rec))
    e.heap0 = e.heap_ptr
    e.watch = []
    return e


st, ou = setup(a.stock), setup(a.ours)
e_regions = lambda e: None

OD = os.environ.get("MIPS_OBJDUMP") or os.path.join(os.path.dirname(os.environ.get("T40_CC", "")), "mipsel-linux-objdump")
if not os.access(OD, os.X_OK):
    print("t41_wdr_deghost_1427_oracle: SKIP (mipsel-linux-objdump not found: set MIPS_OBJDUMP or T40_CC)")
    sys.exit(1 if os.environ.get("T40_ORACLE_STRICT") else 0)
divs = {}; allins = set(); ranges = []
for name, va, sz in COVER:
    fa = st.addr(name)
    if (fa & 0xffff) != (va & 0xffff) and False: pass
    dis = subprocess.run([OD, "-d", "--no-show-raw-insn", "--start-address=%#x" % va, "--stop-address=%#x" % (va + sz), a.stock],
                         capture_output=True, text=True).stdout
    for m in re.finditer(r"^\s+([0-9a-f]+):\s+(div|divu)\s+zero,(\w+),(\w+)", dis, re.M):
        divs[fa + int(m.group(1), 16) - va] = getattr(MC, "UC_MIPS_REG_" + m.group(4).upper())
    allins |= set(range(fa, fa + sz, 4)); ranges.append((name, fa, va, sz))
if len(divs) < 8: sys.exit("objdump: only %d div sites found" % len(divs))
covered = set(); st.div0 = False


def blk(uc, addr, size, ud):
    covered.update(range(addr, addr + size, 4))


def divhook(uc, addr, size, ud):
    if uc.reg_read(divs[addr]) == 0: st.div0 = True


for name, fa, va, sz in ranges: st.uc.hook_add(UC_HOOK_BLOCK, blk, begin=fa, end=fa + sz - 1)
for ad in divs: st.uc.hook_add(UC_HOOK_CODE, divhook, begin=ad, end=ad)

rnd = random.Random(a.seed)
R8, R16, R32 = (lambda: rnd.getrandbits(8)), (lambda: rnd.getrandbits(16)), (lambda: rnd.getrandbits(32))
H16 = lambda p, o, v: struct.pack_into("<H", p, o, v & 0xffff)
H32 = lambda p, o, v: struct.pack_into("<I", p, o, v & 0xffffffff)


def gen_par():
    p = bytearray(rnd.choice(banks)[1]) if banks and rnd.random() < 0.85 else bytearray(R8() for _ in range(PAR))
    r = rnd.random()
    H16(p, 0x1e0, 1 if r < 0.55 else 0 if r < 0.85 else rnd.choice([2, 0xffff, 0x101]))
    if rnd.random() < 0.6:          # variance knots of the blend (index-table variance is ~0..2000)
        lo = rnd.choice([0, 1, 10, 50, 100, 300, R16() >> 4, R16()]); hi = lo + rnd.choice([0, 1, 2, 7, 50, 400, R16() >> 4])
        if rnd.random() < 0.1: lo, hi = hi, lo
        H16(p, 0x1e2, lo); H16(p, 0x1e4, hi)
        H16(p, 0x1e6, rnd.choice([0, 4, 8, 16, R8() & 31, R16()])); H16(p, 0x1e8, rnd.choice([0, 8, 12, 16, R8() & 31, R16()]))
    r = rnd.random()
    H16(p, 0x1ea, 1 if r < 0.6 else 0 if r < 0.9 else rnd.choice([2, 0x101]))
    if rnd.random() < 0.6:
        lo = rnd.choice([0, 1, 20, 100, R16() >> 5, R16()]); hi = lo + rnd.choice([0, 1, 3, 60, 500, R16() >> 3])
        if rnd.random() < 0.1: lo, hi = hi, lo
        H16(p, 0x1ec, lo); H16(p, 0x1ee, hi); H16(p, 0x1f0, rnd.choice([0, 64, 128, R16()])); H16(p, 0x1f2, rnd.choice([0, 128, 255, R16()]))
    if rnd.random() < 0.7:          # tisp_wdr_degweight_ev configuration, exposure knots and weights
        for k in range(5):
            r = rnd.random()
            H16(p, 0x1f6 + 2 * k, (1 if r < 0.5 else 0 if r < 0.8 else rnd.choice([2, R16()])) if k < 2 else rnd.choice([0, 1, 10, 100, 1000, R16() >> 4, R16()]))
        xs = sorted(rnd.choice([0, 100, 1000, R16(), R32() >> 12, R32() >> 8]) for _ in range(8))
        if rnd.random() < 0.15: xs[rnd.randrange(1, 8)] = xs[0]
        if rnd.random() < 0.1: rnd.shuffle(xs)
        for k in range(8): H32(p, 0x2c + 4 * k, xs[k])
        for k in range(8): H16(p, 0x202 + 2 * k, rnd.choice([0, 16, 32, 64, 128, R8(), R16()]))
    if rnd.random() < 0.6:          # exposure knots of the 4 weight curves
        xs = sorted(rnd.choice([0, 50, 500, 5000, R16(), R32() >> 10, R32() >> 6]) for _ in range(4))
        if rnd.random() < 0.15: xs[rnd.randrange(1, 4)] = xs[rnd.randrange(0, 4)]
        if rnd.random() < 0.1: rnd.shuffle(xs)
        for k in range(4): H32(p, 0x7c + 4 * k, xs[k])
    if rnd.random() < 0.5:
        for k in range(108): H16(p, 0x212 + 2 * k, rnd.choice([0, 1, 16, 64, 255, 256, 1024, R16() >> 4, R16()]))
    if rnd.random() < 0.4:
        p[0x71b] = rnd.choice([0, 1, 2, 4, 8, 16, 255, R8()])
    return p


def gen_hist():
    k = rnd.random()
    if k < 0.04: return [0] * 256
    if k < 0.08: h = [0] * 256; h[rnd.randrange(256)] = rnd.choice([1, 1000, 400000, R32()]); return h
    if k < 0.12: return [R32() for _ in range(256)]
    if k < 0.15: return [rnd.choice([0xffffffff, 0x80000000, R32() >> 4]) for _ in range(256)]
    tot = rnd.choice([2880 * 1620, 1920 * 1080, 2560 * 1440, 640 * 360, 100000]) // rnd.choice([1, 4, 16, 64])
    mu = rnd.uniform(-30, 290); sg = rnd.uniform(2, 120)
    w = [2.718 ** (-((i - mu) / sg) ** 2 / 2) + rnd.random() * rnd.choice([0, 0.001, 0.05]) for i in range(256)]
    if rnd.random() < 0.3: w[255] += rnd.uniform(0, 30)                # clipped highlights
    if rnd.random() < 0.3: w[0] += rnd.uniform(0, 30)
    s = sum(w) or 1
    return [int(tot * x / s) for x in w]


def related(h):
    # the other exposure of a pair: shifted by the exposure ratio, noisy
    sh = rnd.choice([0, 1, 2, 3, 4, 5, rnd.randint(0, 255)]); out = [0] * 256
    for i, v in enumerate(h): out[min(255, i * rnd.choice([1, 1, 2, 4]) + sh) if rnd.random() < 0.5 else min(255, i + sh)] += v
    if rnd.random() < 0.5: out = [max(0, v + rnd.randint(-50, 50)) & 0xffffffff for v in out]
    return out


def gen_case():
    p = gen_par()
    ext = bytearray(R8() for _ in range(EXT))
    es = rnd.choice([1, 64, 256, 1000, 1500, R16(), R32() >> rnd.choice([0, 8, 16])]) if rnd.random() > 0.01 else 0
    ratio = rnd.choice([1, 2, 4, 8, 16, 32, 64, 128]) if rnd.random() < 0.8 else rnd.random() * 300
    el = int(es * ratio) & 0xffffffff
    kn = [struct.unpack_from("<I", p, 0x7c + 4 * k)[0] for k in range(4)] + [struct.unpack_from("<I", p, 0x2c + 4 * k)[0] for k in range(8)]
    if rnd.random() < 0.35: el = (rnd.choice(kn) + rnd.choice([-1, 0, 1, 2, 100])) & 0xffffffff
    if rnd.random() < 0.03: es = 0                  # mode 0 divides by it: vendor-undefined
    old = rnd.choice([el, el + rnd.randint(-300, 300), R32(), R16()]) & 0xffffffff
    tg = rnd.choice([0, 100, 1000, R16(), R32(), struct.unpack_from("<H", p, 0x1fe)[0] + rnd.choice([-1, 0, 1])]) & 0xffffffff
    struct.pack_into("<4I", ext, 0, es, el, old, tg)
    hw = bytes(R8() for _ in range(HW))
    work = bytearray(R8() for _ in range(WORK)) if rnd.random() < 0.5 else bytearray(WORK)
    hs = [None] * 6
    for x, y in ((1, 4), (0, 3), (2, 5)):      # matched pairs: cum(4) -> cum(1), cum(3) -> cum(0), cum(5) -> cum(2)
        hs[x] = gen_hist(); hs[y] = related(hs[x]) if rnd.random() < 0.8 else gen_hist()
    for j in range(6):
        for i in range(256): H32(work, 0x38 + 1024 * j + 4 * i, hs[j][i])
    tail = bytes(R8() for _ in range(16)) if rnd.random() < 0.5 else bytes(16)   # read past the work area (getVar idx[256..257])
    return p, bytes(ext), hw, bytes(work) + tail, bytes([rnd.choice([0, 1, 1, 1, 2, 0xff])])


def run(e, case, ch):
    p, ext, hw, work, frm = case
    e.heap_ptr = e.heap0; e.log = []; e.allocs = []
    for b, d in zip(e.blk, (p, ext, hw, work)): e.write(b, d)
    e.write(e.addr("wdr_frm_num"), frm)      # the vendor reads it as a byte
    r = e.call(FN, ch)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped, e.where(e.get_reg(UC_MIPS_REG_PC)))
    return [e.read(b, n) for b, n in zip(e.blk, (PAR, EXT, HW, WORK))] + [e.read(e.addr("wdr_frm_num"), 1), list(e.log)]


def fnv(parts):
    h = 0xcbf29ce484222325
    for b in parts:
        for x in b: h = ((h ^ x) * 0x100000001b3) & 0xffffffffffffffff
    return h


NAMES = ["par", "ext", "hw", "work", "wdr_frm_num", "calls"]
bad = undef = undef_diff = 0; dump = []; modes = [0, 0, 0]
for k in range(a.n):
    case = gen_case(); ch = rnd.getrandbits(1)
    st.div0 = False
    rs = run(st, case, ch); d0 = st.div0; ro = run(ou, case, ch)
    m = struct.unpack_from("<H", case[0], 0x1e0)[0]; modes[m if m < 2 else 2] += 1
    if a.dump and not d0 and rs[0] != "STOP":
        dump.append(fnv(rs[:5]))
    if d0:
        undef += 1; undef_diff += rs != ro; continue
    if rs != ro:
        bad += 1
        if bad <= 8 and not a.quiet:
            if rs[0] == "STOP" or ro[0] == "STOP":
                print("MISMATCH case %d: stop stock=%s ours=%s" % (k, rs[:4] if rs[0] == "STOP" else "-", ro[:4] if ro[0] == "STOP" else "-"))
            else:
                diffs = []
                for i, nm in enumerate(NAMES):
                    if rs[i] != ro[i]:
                        if isinstance(rs[i], bytes):
                            offs = [j for j in range(len(rs[i])) if rs[i][j] != ro[i][j]]
                            diffs.append("%s@%s" % (nm, ",".join("%#x:%02x/%02x" % (o, rs[i][o], ro[i][o]) for o in offs[:6])))
                        else:
                            diffs.append("%s %s / %s" % (nm, rs[i][:4], ro[i][:4]))
                print("MISMATCH case %d (mode %d): %s" % (k, m, "; ".join(diffs)))
if a.dump:
    open(a.dump, "w").write("".join("%016x\n" % h for h in dump))
# provably unreachable stock instructions: the "no segment" fallback of the degweight knot search (xs[0] < e <= xs[7],
# so one segment xs[i] < e <= xs[i + 1] exists)
UNREACH = {st.addr("tisp_wdr_degweight_ev") + o for o in (0x128, 0x12c)}
covered |= UNREACH
miss = sorted(allins - covered)
where = lambda x: next("%s+%#x" % (n, x - fa) for n, fa, va, sz in ranges if fa <= x < fa + sz)
print("oracle_t41_wdr_deghost_1427: %d cases (%d bins banks, mode 0/1/other %d/%d/%d), %d mismatches, %d vendor-undefined "
      "(zero divisor, %d differ), stock coverage %d/%d insns (5 functions, 2 provably unreachable)%s" % (
          a.n, len(banks), modes[0], modes[1], modes[2], bad, undef, undef_diff, len(covered & allins), len(allins),
          "" if not miss else " missing " + ",".join(where(x) for x in miss[:16])))
sys.exit(1 if bad or miss else 0)
