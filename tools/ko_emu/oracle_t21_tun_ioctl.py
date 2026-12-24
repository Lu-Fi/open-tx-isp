#!/usr/bin/env python3
"""oracle_t21_tun_ioctl.py VENDOR_T21_KO OUR_T21_O [--n 4000] [--seed 1971] [--verbose]

openimp #1971: the vendor isp_core_tunning_unlocked_ioctl (tx-isp-t21.ko 0x5680) against ours (OUR_T21_O =
tx_isp_t21_recovered.c built with the Kbuild flags plus -fno-inline ..., so the dispatchers stay calls) in Unicorn.
World: file -> private data (+0x70) -> core (+0xc8) -> tuning state (+0x19c), state word +0x40c4 (3 = running, else
other values), the three command classes (0xc008561b get, 0xc008561c set, anything else = generic 12-byte record with
the direction in word 0), control ids incl. 0x8000030 (AE zone), user copies that fail or work, dispatcher results
0 / -515 / errors.  apical_isp_core_ops_g_ctrl / _s_ctrl are trapped on both sides: logged with the record they
get, the getter rewrites the record.  Equal must be: return value and the call log (bytes copied to the user
included).  Ours-only and not exercised: the NULL checks of the private-data walk (the vendor would oops).
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, STACK_TOP
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2

ap = argparse.ArgumentParser(); ap.add_argument("a"); ap.add_argument("b")
ap.add_argument("--n", type=int, default=4000); ap.add_argument("--seed", type=int, default=1971)
ap.add_argument("--verbose", action="store_true")
a = ap.parse_args()
FN = "isp_core_tunning_unlocked_ioctl"
LOG = []; W = {}
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
def reg(e, *rs): return [e.get_reg(r) for r in rs]
def cfu(e):
    dst, src, n = reg(e, UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)
    fail = W["rets"].random() < 0.12
    LOG.append(("cfu", src, n, fail))
    if not fail: e.write(dst, W["user"][:n])
    return n if fail else 0
def ctu(e):
    dst, src, n = reg(e, UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2)
    fail = W["rets"].random() < 0.12
    LOG.append(("ctu", dst, n, fail, e.read(src, n))); return n if fail else 0
def disp(name):
    def f(e):
        tun, ctl = reg(e, UC_MIPS_REG_A0, UC_MIPS_REG_A1)
        LOG.append((name, tun, bytes(e.read(ctl, 8))))
        if name.endswith("g_ctrl"): e.write(ctl, bytes(W["rets"].getrandbits(8) for _ in range(8)))
        return W["rets"].choice((0, 0, 0, 0xfffffdfd, 0xfffffdfd, 0xffffffff, 0xffffffea, 1, 0xfffffff2))
    return f
TRAPS = {"private_copy_from_user": cfu, "private_copy_to_user": ctu,
         "apical_isp_core_ops_g_ctrl": disp("apical_isp_core_ops_g_ctrl"), "apical_isp_core_ops_s_ctrl": disp("apical_isp_core_ops_s_ctrl")}
def side(path):
    e = KoEmu(path, hle=dict(TRAPS))
    if FN not in e.symaddr: sys.exit("%s: no symbol %s" % (path, FN))
    for nm in list(e.stubs): e.hle.setdefault(nm, lambda e: 0)
    seen = set(nm for nm in e.stubs if nm in TRAPS)
    for name, addr in list(e.symaddr.items()):
        if name in TRAPS and addr not in e.stubname: e.stubname[addr] = name; e.hle[name] = TRAPS[name]; seen.add(name)
    if seen != set(TRAPS): sys.exit("%s: cannot trap %s" % (path, sorted(set(TRAPS) - seen)))
    return e
A = side(a.a); B = side(a.b)
CMDS = (0xc008561b, 0xc008561c, 0xc00c56c6, 0xc00c56c6, 0xc00c56c6, 0x800456d0, 0)
CIDS = (0x8000030, 0x8000030, 0x8000030, 0x800002f, 0x8000031, 0x980900, 0x8000164, 0)
bad = 0; rnd = random.Random(a.seed); kinds = set()
for k in range(a.n):
    seed = rnd.getrandbits(32); res = []
    for e in (A, B):
        rr = random.Random(seed); e.heap_reset()
        ti = e.alloc(0x40, b"\0" * 24 + P([0x80000000]) + b"\0" * 36); e.gp = ti
        tun = e.alloc(0x40d0, bytes(rr.getrandbits(8) for _ in range(0x40d0)))
        e.write(tun + 0x40c4, P([3 if rr.random() < 0.85 else rr.choice((0, 1, 2, 4, 0xffffffff))]))
        core = e.alloc(0x1a0, bytes(rr.getrandbits(8) for _ in range(0x1a0))); e.write(core + 0x19c, P([tun]))
        prv = e.alloc(0xcc, bytes(rr.getrandbits(8) for _ in range(0xcc))); e.write(prv + 0xc8, P([core]))
        fil = e.alloc(0x100, bytes(rr.getrandbits(8) for _ in range(0x100))); e.write(fil + 0x70, P([prv]))
        cmd = rr.choice(CMDS) if rr.random() < 0.9 else rr.getrandbits(32)
        arg = rr.getrandbits(32)
        first = rr.choice((0, 0, 1, 1, rr.getrandbits(32)))
        cid = rr.choice(CIDS) if rr.random() < 0.8 else rr.getrandbits(32)
        W["user"] = (P([cid]) if cmd in (0xc008561b, 0xc008561c) else P([first, cid])) + bytes(rr.getrandbits(8) for _ in range(8))
        W["rets"] = random.Random(seed ^ 0x5a5a); LOG[:] = []
        e.write(STACK_TOP - 0x2000, b"\xa5" * 0x2000)
        r = e.call(FN, fil, cmd, arg)
        norm = [tuple("tun" if x == tun else x for x in c) for c in LOG]
        res.append((r.stop, r.v0, norm))
    (sa, va, la), (sb, vb, lb) = res
    kinds |= {(c[0], va) for c in la if c[0] != "cfu"} | {("zone", c[0]) for c in la if c[0].startswith("apical") and c[2][:4] == P([0x8000030])}
    if a.verbose: print("case %d v0 %#x calls %s" % (k, va, [c[0] for c in la]))
    if not (sa is None and sb is None and va == vb and la == lb):
        bad += 1
        if bad <= 3 or a.verbose: print("case %d: stop %s/%s v0 %#x/%#x calls %s / %s" % (k, sa, sb, va, vb, str(la)[:300], str(lb)[:300]))
need = {("zone", "apical_isp_core_ops_g_ctrl"), ("zone", "apical_isp_core_ops_s_ctrl"), ("apical_isp_core_ops_s_ctrl", 0), ("ctu", 0), ("ctu", 0xfffffff2)}
if not need <= kinds: print("oracle_t21_tun_ioctl: paths not reached: %s" % sorted(need - kinds)); sys.exit(2)
print("oracle_t21_tun_ioctl %s: %d mismatches in %d cases" % (FN, bad, a.n))
# Ours only (openimp #1979, beyond vendor): the set wrapper refuses a sensor frame rate word with denominator 0
# before the stock dispatcher (which hands it to the sensor's divide); every other word reaches the dispatcher.
C = KoEmu(a.b, hle={}); SW = "apical_isp_core_ops_s_ctrl"; LD = "L_apical_isp_core_ops_s_ctrl"
for nm in list(C.stubs): C.hle.setdefault(nm, lambda e: 0)
if SW not in C.symaddr or LD not in C.symaddr: sys.exit("%s: no symbol %s / %s" % (a.b, SW, LD))
def ld(e):
    LOG.append(bytes(e.read(e.get_reg(UC_MIPS_REG_A1), 8))); return W["r"]
C.stubname[C.symaddr[LD]] = LD; C.hle[LD] = ld
bad2 = 0; n2 = 0; refused = 0
for k in range(600):
    num = rnd.choice((0, 1, 25, 30, 0xffff, rnd.getrandbits(16))); den = rnd.choice((0, 0, 1, 2, 1001, 0xffff, rnd.getrandbits(16)))
    C.heap_reset(); ti = C.alloc(0x40, b"\0" * 24 + P([0x80000000]) + b"\0" * 36); C.gp = ti
    tun = C.alloc(0x40d0, bytes(0x40d0)); rec = P([0x80000e0, num << 16 | den]); ctl = C.alloc(16, rec + bytes(8))
    W["r"] = rnd.choice((0, 0xfffffdfd, 0xffffffff)); LOG[:] = []
    r = C.call(SW, tun, ctl, 0); n2 += 1
    want = (0xffffffea, []) if den == 0 else (W["r"], [rec])
    refused += den == 0
    if r.stop is not None or (r.v0, list(LOG)) != want:
        bad2 += 1
        if bad2 <= 3: print("fps word %#x: stop %s v0 %#x dispatcher calls %d (expected v0 %#x, %d)" % (num << 16 | den, r.stop, r.v0, len(LOG), want[0], len(want[1])))
print("oracle_t21_tun_ioctl fps_den_guard: %d mismatches in %d cases (%d refused)" % (bad2, n2, refused))
sys.exit(1 if bad or bad2 else 0)
