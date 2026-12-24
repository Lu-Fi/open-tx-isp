#!/usr/bin/env python3
"""oracle_t31_ae0_luma.py VENDOR_T31_KO OUR_O [--n 4000] [--seed 1473] [--quiet]

openimp #1928: the luma phase of the stock ae0_tune2 (tx-isp-t31.ko md5 b5ba5fa8, ae0_tune2+0x400..+0x408 and
+0x44c..+0x504 = 0x50de8 loop setup, 0x50e34..0x50eec: FIFO shift, newest sample, IspAeFlag / _ae_stat[1] / ftune_wmeans selection, weighted mean of the
newest <depth> entries, zero floor) against our ae0_tune2_luma (OUR_O = tests/t31_binoracle/ae0luma.c built by
tests/t33_binoracle/build_emu.sh) in Unicorn.  The stock function takes about 40 arguments and runs the whole AE
step; the slice is entered with the registers and frame slots the stock prologue leaves there (s1 = the FIFO =
param_9, s2 = _exp_parameter[2], sp+196 = _ae_stat[1], sp+540 = the sample) and stops before the first instruction
after the zero floor (s6 = luma).  Compared per case: luma, the 15 FIFO words, ftune_wmeans.  Every instruction of the
stock slice must run at least once.  Exit 1 on a mismatch, a fault or a stock instruction that never ran.
Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu, STACK_TOP
from unicorn import UC_HOOK_CODE, UcError
from unicorn.mips_const import UC_MIPS_REG_0, UC_MIPS_REG_31, UC_MIPS_REG_S1, UC_MIPS_REG_S2, UC_MIPS_REG_S6, UC_MIPS_REG_SP, UC_MIPS_REG_PC

ap = argparse.ArgumentParser(); ap.add_argument("vendor"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=4000); ap.add_argument("--seed", type=int, default=1473); ap.add_argument("--quiet", action="store_true")
a = ap.parse_args()
V = KoEmu(a.vendor); O = KoEmu(a.ours)
ENTRY, END = 0x400, 0x504          # offsets in the stock ae0_tune2 (0x509e8): 0x50de8 (loop setup, branch to +0x44c) .. 0x50eec
SLICE = [0x400, 0x404, 0x408] + list(range(0x44c, END, 4))
FLAG, FTW = "IspAeFlag", "ftune_wmeans.32574"
for k in ("ae0_tune2", FLAG, FTW):
    if k not in V.symaddr: sys.exit("oracle_t31_ae0_luma: no stock symbol %s" % k)
for k in ("bo_ae0_luma", "ae0_ev_fifo", "IspAeFlag", "ftune_wmeans_state", "_exp_parameter", "ae_fifo_depth_override"):
    if k not in O.symaddr: sys.exit("oracle_t31_ae0_luma: no symbol %s in %s" % (k, a.ours))
base = V.symaddr["ae0_tune2"]
# the slice must be the code this oracle was written for (another stock build would silently test other instructions)
def w32(e, ad, v): e.write(ad, struct.pack("<I", v & 0xffffffff))
def r32(e, ad): return struct.unpack("<I", e.read(ad, 4))[0]
want = {0x400: 0x26220004, 0x404: 0x10000011, 0x408: 0x2623003c, 0x44c: 0x8c440000, 0x454: 0x1443fffd, 0x458: 0xac44fff8, 0x45c: 0x8fa2021c,
        0x464: 0xae220038, 0x478: 0x8fa400c4, 0x47c: 0x10830006, 0x484: 0x1000001c, 0x488: 0x8fb6021c, 0x48c: 0x8fa500c4, 0x4a8: 0x2e440010,
        0x4f0: 0x0044001b, 0x4f4: 0x0000b012, 0x4f8: 0x24020001, 0x500: 0x0056b00a, 0x504: 0x14620013}
for off, ins in want.items():
    if r32(V, base + off) != ins: sys.exit("oracle_t31_ae0_luma: stock ae0_tune2+%#x is %08x, not %08x (another module build?)" % (off, r32(V, base + off), ins))
ran = set(); END_S6 = [None]
def on_code(uc, ad, sz, ud):
    if ad == base + END: END_S6[0] = uc.reg_read(UC_MIPS_REG_S6); uc.emu_stop()       # the slice is done: s6 = luma
    else: ran.add(ad - base)
V.uc.hook_add(UC_HOOK_CODE, on_code, None, base + ENTRY, base + END)
vfifo = V.alloc(64, bytes(64)); sp = STACK_TOP - 0x1000
ctx = V.uc.context_save()

def vendor(c):
    V.uc.context_restore(ctx)
    for r in range(UC_MIPS_REG_0, UC_MIPS_REG_31 + 1): V.uc.reg_write(r, 0)
    V.write(vfifo, struct.pack("<16I", *(c["fifo"] + [0x5a5a5a5a])))
    w32(V, V.symaddr[FLAG], c["flag"]); w32(V, V.symaddr[FTW], c["ftw"])
    w32(V, sp + 196, c["stable"]); w32(V, sp + 540, c["sample"])
    V.set_reg(UC_MIPS_REG_SP, sp); V.set_reg(UC_MIPS_REG_S1, vfifo); V.set_reg(UC_MIPS_REG_S2, c["depth"])
    END_S6[0] = None
    try: V.uc.emu_start(base + ENTRY, base + END + 0x100, count=4000)
    except UcError as ex: return ("fault %s" % ex,)
    if END_S6[0] is None: return ("stock slice did not reach +%#x (pc %#x)" % (END, V.get_reg(UC_MIPS_REG_PC)),)
    f = struct.unpack("<16I", V.read(vfifo, 64))
    if f[15] != 0x5a5a5a5a: return ("stock wrote FIFO word 15",)
    return (END_S6[0], f[:15], r32(V, V.symaddr[FTW]))

def ours(c):
    O.write(O.symaddr["ae0_ev_fifo"], struct.pack("<16I", *(c["fifo"] + [0x5a5a5a5a])))
    w32(O, O.symaddr["IspAeFlag"], c["flag"]); w32(O, O.symaddr["ftune_wmeans_state"], c["ftw"])
    O.write(O.symaddr["_exp_parameter"], struct.pack("<11I", 0x11, 0x22, c["depth"], *range(8)))
    w32(O, O.symaddr["ae_fifo_depth_override"], 0)          # our module parameter (default 0 = the bin depth)
    r = O.call("bo_ae0_luma", c["sample"], c["stable"])
    if r.stop: return ("fault %s" % r.stop,)
    f = struct.unpack("<16I", O.read(O.symaddr["ae0_ev_fifo"], 64))
    if f[15] != 0x5a5a5a5a: return ("ours wrote FIFO word 15",)
    return (r.v0, f[:15], r32(O, O.symaddr["ftune_wmeans_state"]))

R = random.Random(a.seed)
EDGE = [0, 1, 2, 0x4f, 0xff, 0x100, 0x3ff, 0xffff, 0x10000, 0x7fffffff, 0x80000000, 0xffffffff]
def word(): return R.choice(EDGE) if R.random() < 0.3 else R.randrange(0, 0x400) if R.random() < 0.7 else R.getrandbits(32)
def case(i):
    kind = R.randrange(4)
    fifo = [0] * 15 if kind == 0 and R.random() < 0.2 else [79] * 15 if kind == 1 and R.random() < 0.3 else [word() for _ in range(15)]
    return dict(fifo=fifo, sample=word(), flag=R.choice([0, 1, 1, 2, R.getrandbits(32)]), stable=R.choice([0, 1, 1, 2, R.getrandbits(32)]),
                ftw=R.choice([0, 1, 1, 2, R.getrandbits(32)]), depth=R.choice(list(range(0, 18)) + [0x10, 0x7fffffff, 0x80000000, 0xffffffff]))
# fixed rows first: frame 1 of a bin that starts stable (the #1928 deviation), frame 1 unstable, later frames
cases = [dict(fifo=[79] * 15, sample=200, flag=1, stable=1, ftw=0, depth=15), dict(fifo=[79] * 15, sample=200, flag=1, stable=1, ftw=1, depth=3),
         dict(fifo=[79] * 15, sample=200, flag=1, stable=0, ftw=0, depth=15), dict(fifo=[0] * 15, sample=0, flag=1, stable=1, ftw=0, depth=15),
         dict(fifo=[0] * 15, sample=0, flag=0, stable=0, ftw=1, depth=0), dict(fifo=list(range(1, 16)), sample=99, flag=0, stable=1, ftw=1, depth=16)]
cases += [case(i) for i in range(a.n)]
bad = 0
for c in cases:
    v, o = vendor(c), ours(c)
    if v != o or len(v) == 1:
        bad += 1
        if bad <= 5 and not a.quiet:
            print("MISMATCH flag %#x stable %#x ftune_wmeans %#x depth %#x sample %#x fifo %s" % (c["flag"], c["stable"], c["ftw"], c["depth"], c["sample"], " ".join("%x" % x for x in c["fifo"])))
            print("  stock %s\n  ours  %s" % (v if len(v) == 1 else ("luma %#x ftune_wmeans %#x fifo %s" % (v[0], v[2], " ".join("%x" % x for x in v[1]))),
                                              o if len(o) == 1 else ("luma %#x ftune_wmeans %#x fifo %s" % (o[0], o[2], " ".join("%x" % x for x in o[1])))))
missing = sorted(set(SLICE) - ran)
print("oracle_t31_ae0_luma: %d cases, %d mismatches, stock slice instructions run %d/%d%s" % (len(cases), bad, len(SLICE) - len(missing), len(SLICE),
      "" if not missing else " (never run: %s)" % " ".join("+%#x" % x for x in missing)))
sys.exit(1 if bad or missing else 0)
