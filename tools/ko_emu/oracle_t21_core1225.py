#!/usr/bin/env python3
"""oracle_t21_core1225.py VENDOR_T21_KO OUR_T21_O [--n 3000] [--seed 1984]

openimp #1984 (T21 driver review lows): vendor tx-isp-t21.ko against ours (tx_isp_t21_recovered.c, Kbuild flags plus
-fno-inline ...) in Unicorn, same random state on both sides:
  pad    find_subdev_link_pad (0x97c4): 16 subdev slots with names drawn from a small alphabet (prefix pairs on
         purpose), random wanted name / pad type / index: v0 as offset into the pad arrays (or 0).  A5.
  link   tx_isp_video_link_stream (0x941c): 16 slots, link_stream trapped with a per-subdev result from
         {0, -515, error}: v0 and the multiset of (subdev, enable) calls (ours rolls back first-to-last, the vendor
         last-to-first: the order is printed, not compared).  A7.
  irq    tx_isp_request_irq (0x698c): NULL arguments, get_irq < 0, request result 0 / error: v0, the line's irq word
         and whether the enable / disable hooks were set.  A6.  Ours' t21_irq_quiesce_pdev (#1812) is trapped.
  again  sensor_set_analog_gain (0x8f90): full 32-bit values, cached value equal / not equal: v0 and the sensor /
         core words (analog gain, combined exposure, pending flags).  A17.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1

ap = argparse.ArgumentParser(); ap.add_argument("a"); ap.add_argument("b")
ap.add_argument("--n", type=int, default=3000); ap.add_argument("--seed", type=int, default=1984)
a = ap.parse_args()
P = lambda ws: struct.pack("<%dI" % len(ws), *[w & 0xffffffff for w in ws])
U = lambda b: struct.unpack("<%dI" % (len(b) // 4), bytes(b))
S32 = lambda v: v - (1 << 32) if v & 0x80000000 else v
W = {"log": [], "res": {}, "irq": 0, "req": 0}
HOOK = "tiziano_ae_init"       # stand-in code address for the link_stream pointer
def t_link(e):
    sd = e.get_reg(UC_MIPS_REG_A0); W["log"].append((W["sdidx"].get(sd, -1), e.get_reg(UC_MIPS_REG_A1))); return W["res"].get(sd, 0) & 0xffffffff
TR = {HOOK: t_link, "private_platform_get_irq": lambda e: W["irq"] & 0xffffffff,
      "private_request_threaded_irq": lambda e: W["req"] & 0xffffffff, "t21_irq_quiesce_pdev": lambda e: 0,
      "tx_isp_disable_irq": lambda e: 0}       # the vendor disables the new line through its hook (0x6a98)
def side(path, names):
    e = KoEmu(path, hle={})
    for n_ in list(e.stubs): e.hle.setdefault(n_, lambda e: 0)
    for name, f in TR.items():
        if name in e.stubs: e.hle[name] = f
        elif name in e.symaddr: e.stubname[e.symaddr[name]] = name; e.hle[name] = f
    e.fn = {}
    for k, cands in names.items():
        e.fn[k] = next((c for c in cands if c in e.symaddr), None)
        if e.fn[k] is None: sys.exit("%s: no symbol %s" % (path, cands))
    return e
NM = {"pad": ["find_subdev_link_pad"], "link": ["tx_isp_video_link_stream"], "irq": ["tx_isp_request_irq"],
      "again": ["sensor_set_analog_gain"], "core": ["g_ispcore"]}
A = side(a.a, NM); B = side(a.b, NM)
rnd = random.Random(a.seed)
def cstr(e, s): return e.alloc(len(s) + 1, s.encode() + b"\0", align=4)
def pad_case(e, c):
    e.heap_reset(); g = e.alloc(0x100, bytes(0x100)); base = {}
    for i, sd in enumerate(c["sd"]):
        if sd is None: continue
        o = e.alloc(0x100, bytes(0x100)); e.write(o + 8, P([cstr(e, sd["name"])]))
        ip = e.alloc(0x24 * 8, bytes(0x24 * 8)); op_ = e.alloc(0x24 * 8, bytes(0x24 * 8)); base[i] = (ip, op_)
        e.write(o + 200, struct.pack("<HH", sd["nout"], sd["nin"])); e.write(o + 204, P([op_, ip]))
        e.write(g + 56 + 4 * i, P([o]))
    d = e.alloc(16, P([cstr(e, c["want"])]) + bytes([c["type"], c["index"]]) + bytes(10))
    r = e.call(e.fn["pad"], g, d)
    if r.stop is not None: return ("stop", r.stop)
    for i, (ip, op_) in base.items():
        for lo, kind in ((ip, "in"), (op_, "out")):
            if lo <= r.v0 < lo + 0x24 * 8: return (i, kind, r.v0 - lo)
    return ("v0", r.v0)
names = ["isp", "isp-w", "isp-w0", "vic", "vic0", "csi", "cs", "", "jxf23", "jxf2"]
bad = 0; npre = 0; nhit = 0
for k in range(a.n):
    sds = [None] * 16
    for i in rnd.sample(range(16), rnd.randrange(1, 6)):
        sds[i] = {"name": rnd.choice(names), "nin": rnd.randrange(0, 3), "nout": rnd.randrange(0, 3)}
    present = [s["name"] for s in sds if s]
    want = rnd.choice(present + names) if rnd.random() < 0.8 else rnd.choice(present) + rnd.choice(["0", "-w", "x"])
    npre += any(p != want and want.startswith(p) for p in present)
    c = {"sd": sds, "want": want, "type": rnd.choice([1, 1, 2, 2, 0, 3]), "index": rnd.randrange(0, 3)}
    va, vb = pad_case(A, c), pad_case(B, c)
    nhit += isinstance(va[0], int)
    if va != vb:
        bad += 1
        if bad <= 3: print("pad case %d: want %r in %r type %d index %d: vendor %s ours %s" % (k, want, present, c["type"], c["index"], va, vb))
print("oracle_t21_core1225 pad: %d mismatches in %d cases (%d with a prefix name present, %d hits)" % (bad, a.n, npre, nhit))
rc = 1 if bad else 0
if not (npre and nhit): print("oracle_t21_core1225 pad: cases missing"); rc = 2
# link
def link_case(e, c):
    e.heap_reset(); g = e.alloc(0x100, bytes(0x100)); W["sdidx"] = {}; W["res"] = {}; W["log"] = []
    vid = e.alloc(16, P([0, e.symaddr[HOOK], 0, 0])); novid = e.alloc(16, bytes(16))
    for i, s in enumerate(c["sd"]):
        if s is None: continue
        o = e.alloc(0x100, bytes(0x100)); ops = e.alloc(16, P([0, vid if s["has"] else novid, 0, 0]))
        e.write(o + 196, P([ops])); e.write(g + 56 + 4 * i, P([o])); W["sdidx"][o] = i; W["res"][o] = s["res"]
    r = e.call(e.fn["link"], g, c["en"])
    fwd = [x for x in W["log"] if x[1] == c["en"]]; back = [x[0] for x in W["log"] if x[1] != c["en"]]
    return (r.stop, S32(r.v0) if r.stop is None else None, fwd, back)
bad = 0; nerr = 0; ntrail = 0; norder = 0
for k in range(a.n):
    sds = [None] * 16
    for i in rnd.sample(range(16), rnd.randrange(1, 7)):
        sds[i] = {"has": rnd.random() < 0.85, "res": rnd.choice([0, 0, 0, -515, -515, -22, 5])}
    c = {"sd": sds, "en": rnd.randrange(0, 2)}
    va, vb = link_case(A, c), link_case(B, c)
    nerr += va[1] not in (0, None); ntrail += any(s and s["has"] and s["res"] == -515 for s in sds)
    norder += va[3] != vb[3]
    # ours rolls back every subdev it started before the failing one (first to last); the vendor runs indices
    # i .. 1 (the failing one, never slot 0): documented in BEYOND_VENDOR
    want_back = [x[0] for x in vb[2][:-1]] if vb[1] not in (0, None) else []
    if va[:3] != vb[:3] or vb[3] != want_back:
        bad += 1
        if bad <= 3: print("link case %d: vendor %s ours %s" % (k, va[:3], vb[:3]))
print("oracle_t21_core1225 link: %d mismatches in %d cases (%d error returns, %d with -515 results; rollback set differs from the vendor's in %d)" % (bad, a.n, nerr, ntrail, norder))
if bad: rc = 1
if not (nerr and ntrail): print("oracle_t21_core1225 link: cases missing"); rc = 2
# irq
def irq_case(e, c):
    e.heap_reset(); pd = e.alloc(0x100, bytes(0x100)); e.write(pd, P([cstr(e, "isp")])); d = e.alloc(0x40, b"\x5a" * 0x40)
    W["irq"] = c["irq"]; W["req"] = c["req"]
    r = e.call(e.fn["irq"], pd if c["pd"] else 0, d if c["d"] else 0)
    w = U(e.read(d, 16))
    return (r.stop, S32(r.v0) if r.stop is None else None, S32(w[0]) if c["d"] else None, [x not in (0x5a5a5a5a, 0) for x in (w[1], w[2])] if c["d"] else None)
bad = 0
for k in range(max(200, a.n // 10)):
    c = {"pd": rnd.random() < 0.8, "d": rnd.random() < 0.8, "irq": rnd.choice([37, 38, -6, -19]), "req": rnd.choice([0, 0, -16, -22])}
    va, vb = irq_case(A, c), irq_case(B, c)
    if va != vb:
        bad += 1
        if bad <= 3: print("irq case %d %s: vendor %s ours %s" % (k, c, va, vb))
print("oracle_t21_core1225 irq: %d mismatches in %d cases (v0, the irq word, hooks set)" % (bad, max(200, a.n // 10)))
if bad: rc = 1
# again
def again_case(e, c):
    e.heap_reset(); core = e.alloc(0x200, bytes(0x200)); sn = e.alloc(0x100, bytes(0x100))
    e.write(core + 288, P([sn])); e.write(sn + 96, P([c["cached"]])); e.write(sn + 140, P([c["comb"]]))
    e.write(e.symaddr[e.fn["core"]], P([core]))
    r = e.call(e.fn["again"], c["v"])
    return (r.stop, U(e.read(sn + 96, 4)), U(e.read(sn + 140, 4)), U(e.read(core + 376, 32)))
bad = 0; nbig = 0
for k in range(a.n):
    v = rnd.choice([rnd.randrange(0, 0x10000), rnd.randrange(0, 1 << 32), 0x10000 | rnd.randrange(0, 0x100)])
    nbig += v > 0xffff
    c = {"v": v, "cached": v if rnd.random() < 0.3 else rnd.choice([v & 0xffff, rnd.randrange(0, 1 << 32)]), "comb": rnd.randrange(0, 1 << 32)}
    va, vb = again_case(A, c), again_case(B, c)
    if va != vb:
        bad += 1
        if bad <= 3: print("again case %d %s: vendor %s ours %s" % (k, c, va, vb))
print("oracle_t21_core1225 again: %d mismatches in %d cases (%d values > 0xffff)" % (bad, a.n, nbig))
if bad: rc = 1
sys.exit(rc)
