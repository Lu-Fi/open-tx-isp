#!/usr/bin/env python3
"""oracle_t40_wdr_deghost_1554.py STOCK_T40_KO OUR_RECOVERED_O [--n 2000] [--seed 1] [--dump FILE] [--quiet]

openimp #1554: stock Tiziano_wdr_deghost_fpga (tx-isp-t40.ko b311092b 0x3d64c, 0xb78 bytes) with its helpers
tisp_wdr_degweight_ev (0x39e7c) and tisp_wdr_getVar (0x3a5c8) against ours (driver/t40/tx_isp_t40_wdr_deghost.h in a
Kbuild-flag build of tx_isp_t40_recovered.c, the .o) in Unicorn.  Both sides run their own helpers natively
(also tisp_wdr_interplate, tisp_wdr_exptime_update).  Hooked: the allocator (stock kmem_cache_alloc, ours
private_kmalloc / __kmalloc / kmem_cache_alloc: every buffer 1024 bytes, filled 0xe7) and kfree (logged by allocation
index and compared).
Input: the WDR parameter record (13980 bytes): random bytes with structured frame flag, modes, sorted knot tables,
exposure history, statistics, histograms.  Compared after the call: the whole record and the kfree log.  A case where
a stock div/divu sees a zero divisor is counted as vendor-undefined (reported, not a pass/fail case).  Coverage: every
stock instruction of the three functions must execute (minus the listed provably unreachable ones).
Exit 0 = all equal + full cover.  --dump FILE writes per case the FNV-1a 64 hash of the stock record ("-" =
vendor-undefined).  Nothing of the vendor module is stored here.
"""
import argparse, os, random, re, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_BLOCK, UC_HOOK_CODE, UC_HOOK_MEM_READ_UNMAPPED, UC_HOOK_MEM_WRITE_UNMAPPED
from ko_emu import STUB
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0
import unicorn.mips_const as MC

REC = 13980
FN = "Tiziano_wdr_deghost_fpga"
# stock ranges (b311092b): the deghost and the two helpers it alone calls
RANGES = ((0x3d64c, 0xb78), (0x39e7c, 0x130), (0x3a5c8, 0xd4))
OD = os.environ.get("MIPS_OBJDUMP") or os.path.join(os.path.dirname(os.environ.get("T40_CC", "")), "mipsel-linux-objdump")
if not os.access(OD, os.X_OK):      # openimp #1679 (rest of #1636): no fixed host path
    print("t40_wdr_deghost_1554_oracle: SKIP (mipsel-linux-objdump not found: set MIPS_OBJDUMP or T40_CC)")
    sys.exit(1 if os.environ.get("T40_ORACLE_STRICT") else 0)


def setup(path, ours):
    # per-instruction KoEmu hook only over the import stubs (speed); emu_start's count bounds a run
    e = KoEmu(path, hle={}, max_insns=3_000_000, hooks=False)
    sa = sorted(e.stubname)
    e.uc.hook_add(UC_HOOK_CODE, e._on_code, begin=sa[0], end=sa[-1] + 3)
    e.uc.hook_add(UC_HOOK_MEM_READ_UNMAPPED | UC_HOOK_MEM_WRITE_UNMAPPED, e._on_unmapped)
    e.log = []; e.allocs = []

    def kmalloc(e):
        p = e.alloc(1024); e.write(p, b"\xe7" * 1024)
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
    if FN not in e.symaddr: sys.exit("%s: no symbol %s" % (path, FN))
    e.rec = e.alloc(REC + 64)
    e.heap0 = e.heap_ptr
    return e


def stock_hooks(st, path):
    """coverage + zero-divisor flag on the stock side; returns (covered set, function base)"""
    fa = st.addr(FN); base = fa - RANGES[0][0]
    divs = {}
    for lo, sz in RANGES + ((0x39dc4, 0x2c),):     # + tisp_wdr_interplate (its div is on the path)
        dis = subprocess.run([OD, "-d", "--no-show-raw-insn", "--start-address=%#x" % lo, "--stop-address=%#x" % (lo + sz), path],
                             capture_output=True, text=True).stdout
        for m in re.finditer(r"^\s+([0-9a-f]+):\s+(div|divu)\s+zero,(\w+),(\w+)", dis, re.M):
            divs[base + int(m.group(1), 16)] = (m.group(2) == "div", getattr(MC, "UC_MIPS_REG_" + m.group(3).upper()),
                                                getattr(MC, "UC_MIPS_REG_" + m.group(4).upper()))
    if len(divs) < 8: sys.exit("objdump: only %d div sites found" % len(divs))
    covered = set(); st.div0 = False
    def blk(uc, addr, size, ud):     # coverage per basic block (much faster than a per-instruction hook)
        covered.update(range(addr, addr + size, 4))
    def dv(uc, addr, size, ud):
        d = divs[addr]
        n, q = uc.reg_read(d[1]), uc.reg_read(d[2])
        if q == 0 or (d[0] and n == 0x80000000 and q == 0xffffffff): st.div0 = True
    for lo, sz in RANGES + ((0x39dc4, 0x2c),):
        st.uc.hook_add(UC_HOOK_BLOCK, blk, begin=base + lo, end=base + lo + sz - 1)
    for ad in divs: st.uc.hook_add(UC_HOOK_CODE, dv, begin=ad, end=ad)
    return covered, base


def gen_case(rnd):
    R8, R16, R32 = (lambda: rnd.getrandbits(8)), (lambda: rnd.getrandbits(16)), (lambda: rnd.getrandbits(32))
    p = bytearray(R8() for _ in range(REC))
    def u16(o, v): struct.pack_into("<H", p, o, v & 0xffff)
    def u32(o, v): struct.pack_into("<I", p, o, v & 0xffffffff)
    def flag(): r = rnd.random(); return 1 if r < 0.6 else 0 if r < 0.85 else rnd.choice([2, 0xffff, 0x101])
    p[0] = rnd.choice([0, 1, 1, 1, 1, 2, R8()])
    r = rnd.random(); u16(0x30, 1 if r < 0.55 else 0 if r < 0.85 else rnd.choice([2, 0xffff, R16()]))
    # variance knots (getVar results are mostly 0 .. a few 10000)
    for o in (0x32, 0x3c):
        lo = rnd.choice([0, 0, 10, 100, 500, 2000, R16() >> 4, R16()])
        hi = lo + rnd.choice([0, 1, 50, 500, 3000, R16() >> 2]) if rnd.random() < 0.9 else rnd.choice([0, R16()])
        u16(o, lo); u16(o + 2, hi)
    u16(0x36, rnd.choice([0, 4, 8, 16, R8() & 0x1f, R16()])); u16(0x38, rnd.choice([0, 8, 12, 16, R8() & 0x1f, R16()]))
    u16(0x3a, flag())
    u16(0x40, rnd.choice([0, 50, 128, R16()])); u16(0x42, rnd.choice([0, 100, 255, R16()]))
    # degweight: cfg[0..4], 8 exposure knots, 8 weights
    u16(0x46, flag()); u16(0x48, flag())
    dlo = rnd.choice([0, 10, 100, R16() >> 4]); u16(0x4c, dlo); u16(0x4a, dlo + rnd.choice([0, 1, 20, 400, R16() >> 4]) if rnd.random() < 0.9 else R16())
    u16(0x4e, rnd.choice([0, 0xffff, R16(), 1000]))
    exp = rnd.choice([1, 100, 1000, 30000, R16(), R32() >> rnd.choice([0, 8, 16])])
    xs = sorted(rnd.choice([rnd.randint(0, 2 * exp + 10), R32() >> rnd.choice([0, 8, 16])]) for _ in range(8))
    if rnd.random() < 0.1: xs[3] = xs[4]
    if rnd.random() < 0.05: xs.reverse()
    for i, x in enumerate(xs): u32(0x64 + 4 * i, x)
    for i in range(8): u16(0x84 + 2 * i, rnd.choice([0, 16, 32, R8(), R16()]))
    u32(0x100, rnd.choice([0, 1, 2, 4, 8, 16, R8(), R32()]))
    for i in range(4 * 27): u16(0x3a0 + 2 * i, rnd.choice([0, 1, 16, 64, 255, R16() >> 4, R16()]) if rnd.random() < 0.97 else 0)
    ek = sorted(rnd.choice([rnd.randint(0, 2 * exp + 10), R32()]) for _ in range(4))
    if rnd.random() < 0.1: ek[1] = ek[2]
    if rnd.random() < 0.05: ek.reverse()
    for i, x in enumerate(ek): u32(0x478 + 4 * i, x)
    # statistics distance vs threshold
    for i in range(6):
        a = rnd.choice([R16(), R32(), 1000]); u32(0x488 + 4 * i, a)
        u32(0x4a4 + 4 * i, rnd.choice([a, a + rnd.randint(-300, 300), R32(), a ^ 0x80000000]))
    u32(0x4a0, rnd.choice([0, 0, 1, 50, 200, 1000, R32(), 0x80000000]))
    # exposure history: short, long, old long (+0x28), total gain (+0x2c)
    ratio = rnd.choice([1, 2, 4, 8, 16, 32, 64]) if rnd.random() < 0.8 else rnd.random() * 300
    sexp = max(1, int(exp / ratio)) if rnd.random() > 0.02 else 0
    u32(0x0c, sexp); u32(0x10, exp); u32(0x2c, rnd.choice([0, 100, 1000, R16(), R32()]))
    u32(0x28, rnd.choice([exp, exp + rnd.randint(-2000, 2000), R32()]))
    # 6 histograms: similar shapes so the matching is meaningful
    tot = rnd.choice([10000, 100000, 2000000])
    base = [rnd.random() ** rnd.choice([1, 3]) for _ in range(256)]
    for hi in range(6):
        if rnd.random() < 0.08:
            vals = [rnd.choice([0, R8(), R32() >> 4]) for _ in range(256)]
        else:
            sh = rnd.randint(-20, 20); g = rnd.uniform(0.5, 2)
            vals = [int(tot * base[min(255, max(0, j + sh))] * g / 256) for j in range(256)]
            if rnd.random() < 0.2: vals = [0] * rnd.randint(0, 200) + vals[:256]; vals = vals[:256]
        for j, v in enumerate(vals): u32(0xac0 + 0x400 * hi + 4 * j, v)
    return bytes(p)


def run(e, rec):
    e.heap_ptr = e.heap0; e.log = []; e.allocs = []
    e.write(e.rec, rec)
    r = e.call(FN, e.rec)
    stop = r.stop or (None if e.get_reg(UC_MIPS_REG_PC) == STUB else "no return (%d insn limit)" % e.max_insns)
    if stop or e.unmapped: return ("STOP", stop, e.unmapped, e.where(e.get_reg(UC_MIPS_REG_PC)))
    return [e.read(e.rec, REC), [c for c in e.log if c[0] == "kfree"]]


def fnv(b):
    h = 0xcbf29ce484222325
    for x in b: h = ((h ^ x) * 0x100000001b3) & 0xffffffffffffffff
    return h


# provably unreachable stock instructions (stock offsets): the "v = 0" fallthrough of the degweight knot search
# (0x39fa4 b, 0x39fa8 delay slot): it runs only when xs[0] < e <= xs[7] and no i has xs[i] < e <= xs[i + 1],
# but a sequence that starts below e and ends at or above e crosses e between two neighbours
UNREACH = (0x39fa4, 0x39fa8)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("stock"); ap.add_argument("ours")
    ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--dump"); ap.add_argument("--quiet", action="store_true")
    a = ap.parse_args()
    st, ou = setup(a.stock, False), setup(a.ours, True)
    covered, base = stock_hooks(st, a.stock)
    rnd = random.Random(a.seed)
    bad = undef = undef_diff = 0; dump = []
    for k in range(a.n):
        rec = gen_case(rnd)
        st.div0 = False
        rs = run(st, rec); d0 = st.div0; ro = run(ou, rec)
        if a.dump: dump.append("-" if d0 or rs[0] == "STOP" else "%016x" % fnv(rs[0]))
        if d0:
            undef += 1; undef_diff += rs != ro; continue
        if rs != ro:
            bad += 1
            if bad <= 8 and not a.quiet:
                if rs[0] == "STOP" or ro[0] == "STOP":
                    print("MISMATCH case %d: stop stock=%s ours=%s" % (k, rs if rs[0] == "STOP" else "-", ro if ro[0] == "STOP" else "-"))
                else:
                    offs = [j for j in range(REC) if rs[0][j] != ro[0][j]]
                    print("MISMATCH case %d: rec@%s%s" % (k, ",".join("%#x:%02x/%02x" % (o, rs[0][o], ro[0][o]) for o in offs[:8]),
                                                         "" if rs[1] == ro[1] else " kfree %s / %s" % (rs[1], ro[1])))
    if a.dump: open(a.dump, "w").write("".join(x + "\n" for x in dump))
    covered |= {base + u for u in UNREACH}
    allins = set()
    for lo, sz in RANGES: allins |= set(range(base + lo, base + lo + sz, 4))
    miss = sorted(allins - covered)
    print("oracle_t40_wdr_deghost_1554: %d cases, %d mismatches, %d vendor-undefined (zero divisor, %d differ), "
          "stock coverage %d/%d insns%s" % (a.n, bad, undef, undef_diff, len(allins & covered), len(allins),
                                            "" if not miss else " missing %d: %s" % (len(miss), ",".join("%#x" % (m - base) for m in miss[:64]))))
    return 1 if bad or miss else 0


if __name__ == "__main__":
    sys.exit(main())
