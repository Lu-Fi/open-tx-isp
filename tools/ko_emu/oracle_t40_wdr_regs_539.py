#!/usr/bin/env python3
"""oracle_t40_wdr_regs_539.py STOCK_T40_KO OUR_RECOVERED_O [--n 1500] [--seed 1]

openimp #539 / #1693: three stock WDR register refresh functions and the WDR tuning getter of tx-isp-t40.ko b311092b against ours (a Kbuild-flag
build of driver/t40/tx_isp_t40_recovered.c, tests/t40_recovered_o.sh) in Unicorn:
tisp_wdr_default_reg_refresh (0x3e228, 0x3f0 bytes), tisp_wdr_direct_reg_refresh (0x3e618, 0x374 bytes) and
tisp_wdr_softout_reg_refresh (0x3e98c, 0x25f0 bytes) and the tuning getter tisp_wdr_param_array_get (0x42340,
0x51c bytes; called with a 2668 byte destination and a length word), each for channel 0 and 1 (channel 1 on our side only when the object still has the
seco_wdr_*_para symbols: without a writer the compiler folds them to NULL).  system_reg_write is trapped on both
sides and logged (register, value); tisp_wdr_log2 runs natively.  Inputs per case: the main and second tool blocks
(2668 bytes) and used blocks (13980 bytes) behind main_/seco_wdr_tool_para and main_/seco_wdr_used_para, deghost_en and
wdr_lce_para.  Compared after the call: the write log, the four blocks, deghost_en (4 bytes), wdr_lce_para (12 bytes),
the destination and the length word; for the soft-out function and the getter also the return value (the other
two return what the last callee left in v0).
Coverage: every stock instruction of the four functions must execute.  Exit 0 = all equal + full cover.
Nothing of the vendor module is stored here.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_RA, UC_MIPS_REG_PC, UC_MIPS_REG_V0

ap = argparse.ArgumentParser()
ap.add_argument("stock"); ap.add_argument("ours")
ap.add_argument("--n", type=int, default=1500); ap.add_argument("--seed", type=int, default=1)
a = ap.parse_args()

FNS = (("tisp_wdr_default_reg_refresh", 0x3e228, 0x3f0), ("tisp_wdr_direct_reg_refresh", 0x3e618, 0x374),
       ("tisp_wdr_softout_reg_refresh", 0x3e98c, 0x25f0), ("tisp_wdr_param_array_get", 0x42340, 0x51c),
       ("tisp_wdr_param_array_set_intel", 0x4285c, 0x63c))
TOOL, USED = 2668, 13980
PTRS = ("main_wdr_tool_para", "main_wdr_used_para", "seco_wdr_tool_para", "seco_wdr_used_para")
SIZES = (TOOL, USED, TOOL, USED)
GL = (("deghost_en", 4), ("wdr_lce_para", 12))


def setup(path):
    e = KoEmu(path, hle={}, max_insns=400000)
    e.log = []
    # ours has no writer of the second-sensor pointers (dual sensor is refused): the compiler folds them to NULL
    e.seco = all(n in e.symaddr for n in PTRS[2:])
    for n in PTRS[:2 if not e.seco else 4] + tuple(g for g, _ in GL) + tuple(f for f, _, _ in FNS) + ("system_reg_write",):
        if n not in e.symaddr: sys.exit("%s: no symbol %s" % (path, n))
    def hook(uc, addr, size, ud, e=e):
        e.log.append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    w = e.symaddr["system_reg_write"]
    e.uc.hook_add(UC_HOOK_CODE, hook, begin=w, end=w)
    e.blk = [e.alloc(n) for n in SIZES]
    e.dst = e.alloc(TOOL + 16); e.lenp = e.alloc(16)
    for n, p in zip(PTRS, e.blk):
        if n in e.symaddr: e.write(e.addr(n), struct.pack("<I", p))
    return e


st, ou = setup(a.stock), setup(a.ours)
covered = set()
for fn, fa, fsz in FNS:
    b = st.addr(fn)
    st.uc.hook_add(UC_HOOK_CODE, lambda uc, ad, sz, ud: covered.add(ad), begin=b, end=b + fsz - 1)
rnd = random.Random(a.seed)
R8, R16, R32 = (lambda: rnd.getrandbits(8)), (lambda: rnd.getrandbits(16)), (lambda: rnd.getrandbits(32))
# soft-out level: (-(sum of five tool words / 5) + 256) * 16, clamped at 4095 from above
SUMS = (0, 4, 5, 6, 1275, 1279, 1280, 1281, 1285, 2000, 5 * 0xffff)


def gen(k):
    blocks = [bytearray(rnd.getrandbits(8 * n).to_bytes(n, "little")) for n in SIZES]
    for t in (blocks[0], blocks[2]):
        t[1313] = rnd.choice([1, 1, 1, 0, 2, R8()])
        m = k % 4
        if m:                           # small or edge sums of the five words at +2368
            s = SUMS[(k // 4) % len(SUMS)] if m == 1 else rnd.randrange(0, 3000 if m == 2 else 40000)
            w = [0] * 5
            for _ in range(4):
                i = rnd.randrange(5); d = min(rnd.randrange(0, s + 1), 0xffff - w[i]); w[i] += d; s -= d
            for i in range(5):
                d = min(s, 0xffff - w[i]); w[i] += d; s -= d
            t[2368:2378] = struct.pack("<5H", *w)
    for u in (blocks[1], blocks[3]):
        if k % 3 == 0: u[12442:12444] = struct.pack("<H", rnd.choice([0, 1, 128, 255, 256, 257, 0xffff]))
    return [bytes(b) for b in blocks], bytes(R8() for _ in range(4)), bytes(R8() for _ in range(12))


def run(e, fi, chan, case):
    blocks, dg, lce = case
    e.log = []
    for p, b in zip(e.blk, blocks): e.write(p, b)
    e.write(e.addr("deghost_en"), dg); e.write(e.addr("wdr_lce_para"), lce)
    e.write(e.dst, b"\xa5" * (TOOL + 16)); e.write(e.lenp, b"\x5a" * 16)
    if fi == 4: e.write(e.dst, blocks[3 - 2 * chan][:1313] + bytes([dg[chan] & 1]) + blocks[3 - 2 * chan][1314:TOOL])   # setter: the other channel's bytes
    r = e.call(FNS[fi][0], chan, e.dst, e.lenp)
    if r.stop or e.unmapped:
        u = e.unmapped; e.unmapped = None
        return ("STOP", r.stop, u)
    return [r.v0 if fi >= 2 else 0] + [e.read(p, n) for p, n in zip(e.blk, SIZES)] + [e.read(e.addr(n), k) for n, k in GL] + \
           [e.read(e.dst, TOOL + 16), e.read(e.lenp, 16), list(e.log)]


NAMES = ["ret"] + list(PTRS) + [n for n, _ in GL] + ["dst", "len", "writes"]
bad = 0; total = 0; per = {}; skipped = 0
for k in range(a.n):
    case = gen(k)
    for fi in range(len(FNS)):
        for chan in (0, 1):
            total += 1
            rs = run(st, fi, chan, case)
            if chan and not ou.seco: skipped += 1; ro = rs
            else: ro = run(ou, fi, chan, case)
            if rs[0] == "STOP": sys.exit("stock %s(%d) stopped in case %d: %s" % (FNS[fi][0], chan, k, rs[1:]))
            if rs == ro: continue
            bad += 1; per[(fi, chan)] = per.get((fi, chan), 0) + 1
            if per[(fi, chan)] > 1: continue
            if ro[0] == "STOP": print("MISMATCH case %d %s(%d): ours stopped %s" % (k, FNS[fi][0], chan, ro[1:])); continue
            d = []
            for i, nm in enumerate(NAMES):
                if rs[i] == ro[i]: continue
                if isinstance(rs[i], bytes):
                    d.append("%s@%s" % (nm, ",".join("%#x:%02x/%02x" % (o, rs[i][o], ro[i][o]) for o in range(len(rs[i])) if rs[i][o] != ro[i][o])[:100]))
                elif nm == "writes":
                    j = next((j for j in range(min(len(rs[i]), len(ro[i]))) if rs[i][j] != ro[i][j]), min(len(rs[i]), len(ro[i])))
                    d.append("writes %d/%d, first diff #%d stock %s ours %s" % (len(rs[i]), len(ro[i]), j,
                             "(%#x, %#x)" % rs[i][j] if j < len(rs[i]) else "-", "(%#x, %#x)" % ro[i][j] if j < len(ro[i]) else "-"))
                else: d.append("%s %s / %s" % (nm, rs[i], ro[i]))
            print("MISMATCH case %d %s(%d): %s" % (k, FNS[fi][0], chan, "; ".join(d)))
want = set(); miss = []
for fn, fa, fsz in FNS:
    b = st.addr(fn); want |= set(range(b, b + fsz, 4))
    miss += ["%#x" % (m - b + fa) for m in sorted(set(range(b, b + fsz, 4)) - covered)]
print("oracle_t40_wdr_regs_539: %d calls (%d cases x %d functions x 2 channels), %d mismatches%s, stock coverage %d/%d insns%s" % (
    total, a.n, len(FNS), bad, "" if not per else " (" + ", ".join("%s(%d): %d" % (FNS[f][0][9:], c, n) for (f, c), n in sorted(per.items())) + ")",
    len(covered & want), len(want), "" if not miss else " missing " + ",".join(miss[:16])))
if skipped: print("  channel 1: %d calls stock only (ours folds the never-written seco_wdr_*_para pointers to NULL)" % skipped)
sys.exit(1 if bad or miss else 0)
