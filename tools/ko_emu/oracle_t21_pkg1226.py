#!/usr/bin/env python3
"""oracle_t21_pkg1226.py VENDOR_T21_KO OUR_T21_O [--n 300] [--seed 1226] [--only PART]

T21 driver package 2026-12-26, functions run in Unicorn (OUR_T21_O: Kbuild flags plus -fno-inline).
Vendor against ours:
  af    af_interrupt_static 0x2e1a4 (openimp #1972): random statistics page, grid, tilt, weights; AFParam_Fv,
        AFParam_FvWmean, AFParam_Fv_Alt and the page address of the cache sync are equal.  Ours only: a page index
        above 3 and a zero weight sum leave without a crash.
Ours, a stated rule (the vendor differs on purpose, docs/BEYOND_VENDOR.md):
  ev    tisp_g_ev_attr (#2531): exposure time = lines * line time in 64 bit; equal to the vendor up to 4294 lines
  act   ispcore_activate_module (#1986): a refused activate leaves clocks and channel states as before
  rel   isp_core_tunning_release (#1986): the node stays closed when the core clocks are off
  csc   t21_csc_core_on (#1986)
  msg   t21_param_msg_ok (#1988): a set must carry the whole array, offsets inside 64 KiB, CAP_NET_ADMIN
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1

ap = argparse.ArgumentParser(); ap.add_argument("a"); ap.add_argument("b")
ap.add_argument("--n", type=int, default=300); ap.add_argument("--seed", type=int, default=1226)
ap.add_argument("--only")
a = ap.parse_args()
P = lambda *w: struct.pack("<%dI" % len(w), *[x & 0xffffffff for x in w])
U = lambda b: struct.unpack("<%dI" % (len(b) // 4), bytes(b))
W = {}; LOG = []; BAD = {}; NUM = {}
def a0(e): return e.get_reg(UC_MIPS_REG_A0)
def a1(e): return e.get_reg(UC_MIPS_REG_A1)
def lg(name, ret=0):
    def f(e): LOG.append((name, a0(e), a1(e))); return ret
    return f
def side(path, tr):
    e = KoEmu(path, hle={})
    for n in list(e.stubs): e.hle.setdefault(n, lambda e: 0)
    for n, f in tr.items():
        if n in e.stubs: e.hle[n] = f
        elif n in e.symaddr: e.stubname[e.symaddr[n]] = n; e.hle[n] = f
        else: sys.exit("%s: cannot trap %s" % (path, n))
    return e
def div64(e):  # __div64_32(u64 *n, u32 base) -> remainder
    p, b = a0(e), a1(e); v, = struct.unpack("<Q", bytes(e.read(p, 8))); e.write(p, struct.pack("<Q", v // b)); return v % b
def chk(part, ok, msg):
    NUM[part] = NUM.get(part, 0) + 1
    if not ok:
        BAD[part] = BAD.get(part, 0) + 1
        if BAD[part] <= 3: print("%s: %s" % (part, msg))
def rr32(r, *w): return r.choice(w)
rnd = random.Random(a.seed)
def on(*p): return not a.only or a.only in p
common = {"system_reg_read": lambda e: W["reg"]}
A = side(a.a, dict(common, dma_cache_sync=lg("sync")))
B = side(a.b, dict(common, __div64_32=div64, private_dma_cache_sync=lg("sync"), dma_cache_sync=lg("sync"),
                   t21_tuning_state_from_file=lambda e: W["tun"], capable=lambda e: W["cap"],
                   private_clk_enable=lg("en"), private_clk_disable=lg("dis"), private_clk_get_rate=lambda e: 0xffff))
def w(e, sym, b, off=0): e.write(e.symaddr[sym] + off, b)
def rd(e, sym, n, off=0): return bytes(e.read(e.symaddr[sym] + off, n))

# --- af
for n in range(a.n if on("af") else 0):
    rows, cols, q = rnd.randint(1, 15), rnd.randint(1, 15), rnd.choice((4, 8, 10, 6))
    page = rnd.randrange(4); W["reg"] = page
    stat = bytes(rnd.getrandbits(8) for _ in range(rows * cols * 16)).ljust(0x1000, b"\0")
    if n % 5 == 0: stat = b"".join(P(rnd.getrandbits(12), 0, 0, 0) for _ in range(256))
    tilt = P(*[rnd.randint(0, 1 << q) for _ in range(4)], q); wei = P(*[rnd.randint(0, 8) for _ in range(224)], 1)
    if not any(U(wei)[i * 15 + j] for i in range(rows) for j in range(cols)): continue
    mean = P(*[rnd.getrandbits(20) for _ in range(15)]); res = []
    for e in (A, B):
        e.heap_reset(); buf = e.alloc(0x4000, b"\0" * (page * 0x1000) + stat, 4096)
        w(e, "tispinfo", P(buf), 72); w(e, "stAFParam_Zone", P(0, rows, 0, cols)); w(e, "AFParam_Tilt", tilt)
        w(e, "AFWeight_Param", wei); w(e, "AFParam_FvWmean", mean); w(e, "AFParam_Fv", P(0, 0, 0)); LOG[:] = []
        r = e.call("af_interrupt_static")
        res.append((r.stop, r.v0, rd(e, "AFParam_Fv", 12), rd(e, "AFParam_FvWmean", 60),
                    rd(e, "AFParam_Fv_Alt" if e is A else "t21_af_fv_alt", 4), [x[2] - buf for x in LOG]))
    chk("af", res[0] == res[1] and res[1][0] is None, "case %d %dx%d q%d\n  vendor %s\n  ours   %s" % (n, rows, cols, q, res[0], res[1]))
for page, wv in ((4, 1), (0xffffffff, 1), (0, 0)) if on("af") else ():
    W["reg"] = page; B.heap_reset(); buf = B.alloc(0x4000, b"\x55" * 0x4000, 4096); w(B, "tispinfo", P(buf), 72)
    w(B, "stAFParam_Zone", P(0, 40, 0, 40)); w(B, "AFWeight_Param", P(*[wv] * 225)); w(B, "AFParam_Fv", P(7, 7, 7)); LOG[:] = []
    r = B.call("af_interrupt_static"); fv = U(rd(B, "AFParam_Fv", 12))
    chk("af", r.stop is None and r.v0 == 1 and fv == ((7, 7, 7) if page else (0, 0, 0)) and len(LOG) == (0 if page else 1),
        "page %#x weight %d: stop %s v0 %d fv %s" % (page, wv, r.stop, r.v0, fv))
# --- ev
for n in range(a.n if on("ev") else 0):
    fps, den = rnd.choice(((25, 1), (15, 1), (10, 1), (5, 1), (30000, 1001))); vts = rnd.randint(500, 65535)
    it = rnd.choice((1, 1346, 4294, 4295, 4494, 65535, rnd.randint(1, 65535))); us = []
    for e in (A, B):
        e.heap_reset(); out = e.alloc(0x40); w(e, "sensor_info", P(fps << 16 | den), 0x2c); w(e, "sensor_info", struct.pack("<H", vts), 0x3e)
        w(e, "tisp_ae_ctrls", P(1024, 1024, 0, it, 1024, 4096, 1024, 0, 4096, 1 << 14, 0)); r = e.call("tisp_g_ev_attr", out)
        us.append((r.stop, U(e.read(out, 12))[2]))
    exp = it * 1000000 * den // (fps * vts)
    chk("ev", us[1] == (None, exp & 0xffffffff) and (it * den > 4294 or us[0] == us[1]), "%d lines %d/%d vts %d: vendor %s ours %s want %d" % (it, fps, den, vts, us[0], us[1], exp))
# --- act
for badch in (0, 1, 2) if on("act") else ():
    B.heap_reset(); ch = B.alloc(3 * 160); [B.write(ch + i * 160 + 80, P(5 if i == badch else 1)) for i in range(3)]
    clks = B.alloc(8, P(0x1001, 0x1002)); core = B.alloc(0x1a0); dev = B.alloc(0xd8)
    B.write(core + 0xe8, P(1)); B.write(core + 0x14c, P(ch, 3)); B.write(dev + 0xbc, P(clks, 2)); B.write(dev + 0xd4, P(core)); LOG[:] = []
    w(B, "t21_isp_clocks_off", P(1)); r = B.call("ispcore_activate_module", dev)
    st = [U(B.read(ch + i * 160 + 80, 4))[0] for i in range(3)]; cl = [x[:2] for x in LOG if x[0] in ("en", "dis")]
    chk("act", (r.stop, r.v0) == (None, 0xffffffff) and st == [5 if i == badch else 1 for i in range(3)] and U(rd(B, "t21_isp_clocks_off", 4)) == (1,)
        and cl == [("en", 0x1001), ("en", 0x1002), ("dis", 0x1002), ("dis", 0x1001)], "bad channel %d: %s %s %s" % (badch, r.v0, st, cl))
# --- rel, csc
for off, st, width, want in ((0, 3, 0, 2), (1, 3, 0, 1), (1, 1, 1920, 1), (0, 2, 1920, 2)) if on("rel", "csc") else ():
    B.heap_reset(); W["tun"] = B.alloc(0x40d0); B.write(W["tun"] + 0x40c4, P(st)); w(B, "t21_isp_clocks_off", P(off)); w(B, "tispinfo", P(width))
    r = B.call("isp_core_tunning_release", 0, 0); got = U(B.read(W["tun"] + 0x40c4, 4))[0]
    chk("rel", r.stop is None and got == want, "clocks_off %d state %d -> %d, want %d" % (off, st, got, want))
    r = B.call("t21_csc_core_on"); chk("csc", (r.v0 & 0xff) == int(width != 0 and not off), "clocks_off %d width %d -> %d" % (off, width, r.v0))
def done():
    for k in sorted(NUM): print("oracle_t21_pkg1226 %s: %d mismatches in %d checks" % (k, BAD.get(k, 0), NUM[k]))
    sys.exit(1 if BAD else 0)
if not on("msg"): done()
# --- msg
def msg(words, ln, cap=1):
    W["cap"] = cap; r = B.call("t21_param_msg_ok", m, ln)
    if r.stop: chk("msg", False, "stop %s for %s" % (r.stop, words))
    return r.v0 & 0xff
B.heap_reset(); w(B, "opmsg", P(B.alloc(0x10018))); m = B.alloc(0x40); sizes = {}
for i in range(0x19a):
    B.write(m, P(1, i, 0, 0, 0, 0)); lo, hi = 0, 0x10000
    if not msg((1, i), 0x18 + hi): chk("msg", False, "set %#x refused at 64 KiB" % i); continue
    while lo < hi:
        mid = (lo + hi) // 2
        if msg((1, i), 0x18 + mid): hi = mid
        else: lo = mid + 1
    sizes[i] = lo
want = {0x2f: 516, 0x30: 0x18, 0x7c: 4, 0x7d: 0x24, 0xcf: 0x60, 0xd2: 8, 0x185: 0x48, 0x199: 0}
chk("msg", all(sizes.get(k) == v for k, v in want.items()), "array sizes %s" % {k: sizes.get(k) for k in want})
chk("msg", sum(1 for v in sizes.values() if v) >= 0x180, "%d ids with a size" % sum(1 for v in sizes.values() if v))
for t, i, arg, ln, cap, ok in ((3, 2, 0, 0x18, 1, 1), (3, 2, 0xfffc, 0x18, 1, 1), (3, 2, 0x10000, 0x18, 1, 0), (2, 2, 0x1fffc, 0x18, 1, 0), (2, 2, 2, 0x18, 1, 0),
                              (2, 0, 0, 0x57, 1, 0), (2, 0, 0, 0x58, 1, 1), (2, 5, 0, 0x33, 1, 0), (2, 5, 0, 0x34, 1, 1), (3, 0, 0, 0x18, 1, 1), (3, 0, 0, 0x17, 1, 0), (3, 0, 0, 0x18, 0, 0)):
    B.write(m, P(t, i, arg, 0, 0, 0)); chk("msg", msg((t, i), ln, cap) == ok, "type %d id %d arg %#x len %#x cap %d: not %d" % (t, i, arg, ln, cap, ok))
done()
