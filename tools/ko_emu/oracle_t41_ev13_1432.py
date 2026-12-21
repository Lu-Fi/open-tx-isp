#!/usr/bin/env python3
"""oracle_t41_ev13_1432.py STOCK_T41_KO OUR_RECOVERED_O [--n 2000] [--seed 1] [--bins DIR] [--quiet]

openimp #1432: the handlers event 13 (tisp_wdr_process) reaches that were not vendor-proven, stock tx-isp-t41.ko
a7149dfe against ours (a Kbuild-flag build of tx_isp_t41_recovered.c, the .o) in Unicorn:
  tisp_tmo_timeratio_curve_adjust (0x68640, called by the WDR fusion), tisp_tmo_ev_interp (0x682a0) and
  tisp_tmo_detailen_ev_interp (0x67fd0) - driver/t41/tx_isp_t41_tmo_tr.h - and tisp_wdr_params_hard_refresh
  (0x3bb0c, tisp_wdr_process every frame), and the producer of event 13, tisp_wdr_interrupt_static (0x3c4fc:
  channel 0, bank register 0..3; reg read, cache sync, get_data and event push hooked and compared).
Each TMO case calls one of the three TMO functions (the callees run natively on both sides); compared: the TMO
parameter block, the 201-point curve, the 790-byte runtime image, the byte timeratio_curve_adjust_flag and the
return value of tisp_tmo_ev_interp (the vendor returns 0; the vendor returns of the other two are undefined /
unused).  Inputs: the TMO blocks (6044 bytes at file offset 64 + 0x3a0 + 9272, day and night bank) of the T41
tuning bins in --bins, mutated (mode 0 / 1 / other, detail enable, knots sorted / equal / shuffled, weights,
curves, detail tables), plus random blocks; EV below / on / between / above the knots, saturated; the curve
adjust arguments as the fusion passes them (8.8 exposure ratio, WDR mode, enable, limit, ramp length, manual
gain) plus edges.  Then --n params_hard_refresh cases (random blocks, hw image compared).
A stock div/divu with a zero divisor is vendor-undefined (reported, not a pass/fail case).  Coverage: every stock
instruction of the four functions must execute.  Exit 0 = all equal + full cover.  No vendor bytes stored here.
"""
import argparse, glob, os, random, re, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ko_emu
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE, UC_HOOK_BLOCK, UC_HOOK_MEM_READ_UNMAPPED, UC_HOOK_MEM_WRITE_UNMAPPED
from unicorn.mips_const import UC_MIPS_REG_PC
import unicorn.mips_const as MC

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=2000); ap.add_argument("--seed", type=int, default=1)
ap.add_argument("--bins", default="/mnt/NVMe/git/ingenic-sdk-tg/sdk/ISVP-T41-1.2.5-20241024/ISVP-T41-1.2.5-20241024/sdk/"
                "Ingenic-SDK-T41-1.2.5-20241024-en/resource/sensor_settings_t41")
ap.add_argument("--quiet", action="store_true")
a = ap.parse_args()

TPAR, TOUT, TRT, WPAR, WHW = 6044, 402, 790, 0x72c, 0x40c
COVER = (("tisp_tmo_timeratio_curve_adjust", 0x68640, 0x308), ("tisp_tmo_ev_interp", 0x682a0, 0x34c),
         ("tisp_tmo_detailen_ev_interp", 0x67fd0, 0x2d0), ("tisp_wdr_params_hard_refresh", 0x3bb0c, 0x11c),
         ("tisp_wdr_interrupt_static", 0x3c4fc, 0xac))
banks = []
for f in sorted(glob.glob(os.path.join(a.bins, "*.bin"))):
    d = open(f, "rb").read()
    if len(d) < 64 + 2 * 126984: continue
    for base in (64 + 0x3a0 + 9272, 64 + 126984 + 0x3a0 + 9272):
        banks.append(bytes(d[base:base + TPAR]))
if not banks: print("oracle_t41_ev13_1432: no tuning bins in %s, random blocks only" % a.bins)


def setup(path):
    e = KoEmu(path, max_insns=5_000_000, hooks=False)
    e.uc.hook_add(UC_HOOK_CODE, e._on_code, begin=ko_emu.STUB, end=ko_emu.STUB + 0x10 * (len(e.stubs) + 2))
    e.uc.hook_add(UC_HOOK_MEM_READ_UNMAPPED | UC_HOOK_MEM_WRITE_UNMAPPED, e._on_unmapped)
    for n in ("tmo_info", "wdr_info", "timeratio_curve_adjust_flag") + tuple(c[0] for c in COVER):
        if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
    e.trec = e.alloc(48); e.tpar = e.alloc(TPAR + 16); e.tout = e.alloc(TOUT + 16); e.trt = e.alloc(TRT + 16)
    e.wrec = e.alloc(0x1c); e.wpar = e.alloc(WPAR + 16); e.whw = e.alloc(WHW + 16)
    e.write(e.addr("tmo_info"), struct.pack("<2I", e.trec, e.trec))
    e.write(e.addr("wdr_info"), struct.pack("<2I", e.wrec, e.wrec))
    e.write(e.wrec + 12, struct.pack("<3I", e.wpar, 0, e.whw))
    e.watch = []
    e.ilog = []; e.bank = 0; e.dma = 0x00400000
    def h_rd(e): e.ilog.append(("rd", e.get_reg(MC.UC_MIPS_REG_A0))); return e.bank
    def h_sync(e): e.ilog.append(("sync", e.get_reg(MC.UC_MIPS_REG_A0), (e.get_reg(MC.UC_MIPS_REG_A1) - e.dma) & 0xffffffff,
                                  e.get_reg(MC.UC_MIPS_REG_A2), e.get_reg(MC.UC_MIPS_REG_A3))); return 0
    def h_get(e): e.ilog.append(("get", e.get_reg(MC.UC_MIPS_REG_A0), (e.get_reg(MC.UC_MIPS_REG_A1) - e.dma) & 0xffffffff)); return 0
    def h_push(e): e.ilog.append(("push", e.get_reg(MC.UC_MIPS_REG_A0), struct.unpack("<I", e.read(e.get_reg(MC.UC_MIPS_REG_A1) + 8, 4))[0])); return 0
    at = {}
    # GCC may inline private_dma_cache_sync into dma_cache_sync (same arguments): hook both
    for nm, f in (("system_reg_read", h_rd), ("private_dma_cache_sync", h_sync), ("dma_cache_sync", h_sync),
                  ("tisp_wdr_get_data", h_get), ("tisp_event_push", h_push)):
        if nm in e.symaddr and nm not in e.stubs: at[e.symaddr[nm]] = f
        elif nm in e.stubs: e.hle[nm] = f
    def ih(uc, addr, size, ud, e=e):
        f = e.irq_on and at.get(addr)
        if not f: return
        v = f(e); e.set_reg(MC.UC_MIPS_REG_V0, v & 0xffffffff); e.set_reg(UC_MIPS_REG_PC, e.get_reg(MC.UC_MIPS_REG_RA))
    e.irq_on = False
    for ad in at: e.uc.hook_add(UC_HOOK_CODE, ih, begin=ad, end=ad)
    return e


st, ou = setup(a.stock), setup(a.ours)
OD = os.environ.get("MIPS_OBJDUMP") or os.path.join(os.path.dirname(os.environ.get("T40_CC", "")), "mipsel-linux-objdump")
if not os.access(OD, os.X_OK):
    print("t41_ev13_1432_oracle: SKIP (mipsel-linux-objdump not found: set MIPS_OBJDUMP or T40_CC)")
    sys.exit(1 if os.environ.get("T40_ORACLE_STRICT") else 0)
divs = {}; allins = set(); ranges = []
for name, va, sz in COVER:
    fa = st.addr(name)
    dis = subprocess.run([OD, "-d", "--no-show-raw-insn", "--start-address=%#x" % va, "--stop-address=%#x" % (va + sz), a.stock],
                         capture_output=True, text=True).stdout
    for m in re.finditer(r"^\s+([0-9a-f]+):\s+(div|divu)\s+zero,(\w+),(\w+)", dis, re.M):
        divs[fa + int(m.group(1), 16) - va] = getattr(MC, "UC_MIPS_REG_" + m.group(4).upper())
    allins |= set(range(fa, fa + sz, 4)); ranges.append((name, fa, sz))
if len(divs) < 20: sys.exit("objdump: only %d div sites" % len(divs))
covered = set(); st.div0 = False
def blk(uc, addr, size, ud): covered.update(range(addr, addr + size, 4))
def dh(uc, addr, size, ud):
    if uc.reg_read(divs[addr]) == 0: st.div0 = True
for name, fa, sz in ranges: st.uc.hook_add(UC_HOOK_BLOCK, blk, begin=fa, end=fa + sz - 1)
for ad in divs: st.uc.hook_add(UC_HOOK_CODE, dh, begin=ad, end=ad)

rnd = random.Random(a.seed)
R8, R16, R32 = (lambda: rnd.getrandbits(8)), (lambda: rnd.getrandbits(16)), (lambda: rnd.getrandbits(32))
H16 = lambda p, o, v: struct.pack_into("<H", p, o, v & 0xffff)
H32 = lambda p, o, v: struct.pack_into("<I", p, o, v & 0xffffffff)
CURVES = (4950, 5416, 1416, 1818, 2220, 2622, 3024, 3426, 3828, 4230)


def gen_tpar():
    p = bytearray(rnd.choice(banks)) if banks and rnd.random() < 0.85 else bytearray(R8() for _ in range(TPAR))
    r = rnd.random(); H16(p, 1372, 0 if r < 0.45 else 1 if r < 0.9 else rnd.choice([2, 0xffff]))
    r = rnd.random(); H16(p, 480, 1 if r < 0.5 else 0 if r < 0.9 else rnd.choice([2, 0x101]))
    if rnd.random() < 0.5:
        ks = sorted(rnd.choice([0, 1, 20, 100, 1000, R16(), R32() >> 8, R32()]) for _ in range(10))
        if rnd.random() < 0.15: ks[rnd.randrange(1, 10)] = ks[rnd.randrange(10)]
        if rnd.random() < 0.1: rnd.shuffle(ks)
        for i in range(10): H32(p, 1312 + 4 * i, ks[i])
    if rnd.random() < 0.5:
        for i in range(10): H16(p, 1352 + 2 * i, rnd.choice([0, 64, 128, 256, 300, R8(), R16()]))
    if rnd.random() < 0.3:
        for c in rnd.sample(CURVES, 3):
            for j in range(201): H16(p, c + 2 * j, rnd.choice([0, 0x1fff, R16() & 0x1fff, R16()]))
    if rnd.random() < 0.4:
        for j in range(14 * 11): p[5826 + j if j < 66 else 5956 + j - 66] = R8()
    return p


def gen_ev(p):
    ks = [struct.unpack_from("<I", p, 1312 + 4 * i)[0] for i in range(10)]
    r = rnd.random()
    if r < 0.5: ev = rnd.choice(ks) + rnd.choice([-1, 0, 1, rnd.randint(0, 5000)])
    elif r < 0.7:
        i = rnd.randrange(9); lo, hi = sorted((ks[i], ks[i + 1])); ev = rnd.randint(lo, hi)
    else: ev = rnd.choice([0, R16(), R32(), 0xffffffff])
    force = 0 if rnd.random() < 0.85 else rnd.choice([1, 2, 0x400])
    return ev & 0xffffffff, force


def gen_tr():
    r = rnd.random()
    ratio = (rnd.choice([1, 2, 4, 8, 16, 32, 64]) * 256 + rnd.randint(-40, 40) if r < 0.6 else
             rnd.choice([0, 1, 1280, 1281, 2560, 2561, 0xffff, R16()]) if r < 0.9 else R32()) & 0xffffffff
    if rnd.random() < 0.15: ratio &= 0xffff
    mode = 3 if rnd.random() < 0.75 else rnd.choice([0, 1, 2, 4, R8()])
    en = 1 if rnd.random() < 0.75 else rnd.choice([0, 2, R8()])
    lim = rnd.choice([0, 1, 8, 64, 128, 255, R8()]) if rnd.random() < 0.3 else min(255, (ratio >> 5) + rnd.randint(0, 20))
    nsm = rnd.choice([0, 1, 2, 3, 5, 8, 10, 11, 12, 20, 255, R8()])
    manual = 0 if rnd.random() < 0.6 else rnd.choice([1, 1, 2, R8()])
    mg = rnd.choice([0, 100, 2000, 2500, 3400, 5000, R16()])
    return ratio, mode, en, lim & 0xff, nsm & 0xff, manual & 0xff, mg & 0xffff


def run_tmo(e, case):
    fn, ch, p, out, rt, ev, force, flag, tr = case
    e.write(e.tpar, p); e.write(e.tout, out); e.write(e.trt, rt)
    e.write(e.trec, struct.pack("<12I", e.tpar, e.tout, e.trt, 2, 0, 0, 0, 0, ev, force, 0x10000, 0))
    e.write(e.addr("timeratio_curve_adjust_flag"), bytes([flag]))
    if fn == "tisp_tmo_timeratio_curve_adjust":
        r = e.call(fn, ch, tr[0], tr[1], tr[2], stack_args=tr[3:])
    else:
        r = e.call(fn, ch)
    if r.stop or e.unmapped: return ("STOP", r.stop, e.unmapped, e.where(e.get_reg(UC_MIPS_REG_PC)))
    return [e.read(e.tpar, TPAR), e.read(e.tout, TOUT), e.read(e.trt, TRT), e.read(e.addr("timeratio_curve_adjust_flag"), 1),
            e.read(e.trec, 48), r.v0 if fn == "tisp_tmo_ev_interp" else 0]


def run_whr(e, case):
    p, hw, ch = case
    e.write(e.wpar, p); e.write(e.whw, hw)
    r = e.call("tisp_wdr_params_hard_refresh", ch)
    if r.stop or e.unmapped: return ("STOP", r.stop)
    return [e.read(e.whw, WHW), e.read(e.wpar, WPAR), r.v0]


NAMES = ["par", "out", "runtime", "flag", "record", "ret"]
bad = undef = undef_diff = 0; cnt = {}
for k in range(a.n):
    r = rnd.random()
    fn = ("tisp_tmo_timeratio_curve_adjust" if r < 0.6 else "tisp_tmo_ev_interp" if r < 0.9 else "tisp_tmo_detailen_ev_interp")
    p = gen_tpar(); ev, force = gen_ev(p)
    case = (fn, rnd.getrandbits(1), bytes(p), bytes(R8() for _ in range(TOUT)), bytes(R8() for _ in range(TRT)), ev, force,
            rnd.choice([0, 1, 1, 2]), gen_tr())
    cnt[fn] = cnt.get(fn, 0) + 1
    st.div0 = False
    rs = run_tmo(st, case); d0 = st.div0; ro = run_tmo(ou, case)
    if d0: undef += 1; undef_diff += rs != ro; continue
    if rs != ro:
        bad += 1
        if bad <= 8 and not a.quiet:
            if rs[0] == "STOP" or ro[0] == "STOP": print("MISMATCH %d %s: stop stock=%s ours=%s" % (k, fn, rs[:4] if rs[0] == "STOP" else "-", ro[:4] if ro[0] == "STOP" else "-"))
            else:
                ds = []
                for i, nm in enumerate(NAMES):
                    if rs[i] != ro[i]:
                        if isinstance(rs[i], bytes):
                            offs = [j for j in range(len(rs[i])) if rs[i][j] != ro[i][j]]
                            ds.append("%s@%s" % (nm, ",".join("%d:%02x/%02x" % (o, rs[i][o], ro[i][o]) for o in offs[:6])))
                        else: ds.append("%s %r/%r" % (nm, rs[i], ro[i]))
                print("MISMATCH %d %s mode=%d tr=%s: %s" % (k, fn, struct.unpack_from("<H", case[2], 1372)[0], case[8], "; ".join(ds)))
wbad = 0
for k in range(a.n):
    case = (bytes(R8() for _ in range(WPAR)), bytes(R8() for _ in range(WHW)), rnd.getrandbits(1))
    rs = run_whr(st, case); ro = run_whr(ou, case)
    if rs != ro:
        wbad += 1
        if wbad <= 4 and not a.quiet:
            if rs[0] == "STOP" or ro[0] == "STOP": print("MISMATCH hard_refresh %d: %s / %s" % (k, rs[:2], ro[:2]))
            else: print("MISMATCH hard_refresh %d: hw@%s" % (k, [j for j in range(WHW) if rs[0][j] != ro[0][j]][:8]))
# provably unreachable: the "no segment" exit of the log2 curve search (x is 2..0xffff, the knots run from 1 to 0xffff)
covered |= {st.addr("tisp_tmo_timeratio_curve_adjust") + o for o in (0x98, 0x9c)}
ibad = 0
for k in range(400):
    bank = rnd.choice([0, 1, 2, 3]); dg = rnd.choice([0, 0, 1, R8()])     # hw byte 1031: deghost enable mirror
    res = []
    for e in (st, ou):
        e.irq_on = True; e.ilog = []; e.bank = bank
        e.write(e.wrec, struct.pack("<I", 0) + struct.pack("<I", e.dma) + bytes(0x14))
        e.write(e.wrec + 12, struct.pack("<3I", e.wpar, 0, e.whw)); e.write(e.whw + 1031, bytes([dg]))
        r = e.call("tisp_wdr_interrupt_static", 0)
        e.irq_on = False
        res.append(("STOP", r.stop) if r.stop or e.unmapped else (r.v0, e.ilog))
    if res[0] != res[1]:
        ibad += 1
        if ibad <= 4 and not a.quiet: print("MISMATCH interrupt_static bank %d: %s / %s" % (bank, res[0], res[1]))
miss = sorted(allins - covered)
where = lambda x: next("%s+%#x" % (n, x - fa) for n, fa, sz in ranges if fa <= x < fa + sz)
print("oracle_t41_ev13_1432: %d TMO cases (%d bins banks; %s), %d mismatches, %d vendor-undefined (zero divisor, %d differ); "
      "%d params_hard_refresh cases, %d mismatches; 400 interrupt_static cases, %d mismatches; stock coverage %d/%d insns (5 functions, 2 provably unreachable)%s" % (
          a.n, len(banks), ", ".join("%s %d" % (f.replace("tisp_tmo_", ""), c) for f, c in sorted(cnt.items())), bad, undef, undef_diff,
          a.n, wbad, ibad, len(covered & allins), len(allins), "" if not miss else " missing " + ",".join(where(x) for x in miss[:16])))
sys.exit(1 if bad or wbad or ibad or miss else 0)
