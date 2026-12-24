#!/usr/bin/env python3
"""oracle_ho1224_t23.py hue VENDOR_T23_KO OUR_T23_CORE_O [--n 4000] [--seed 1224]     (Lu-Fi/openimp#1820)

Hand oracle for T23 tiziano_bcsh_hue_intp (UNGEN in the 2026-12-24 re-validation: our own helper, the stock module has
the code inline in tiziano_bcsh_Tccm_RGBYUV at 0x25090..0x252f4, and the generated caller spec never varied the hue).
The stock tiziano_bcsh_Tccm_RGBYUV(out, M, CCM, Minv) (tx-isp-t23.ko 0x24bcc) and ours run in Unicorn on the same
inputs: the hue byte bcsh_hue takes every value 0..255 (0..120 is what the API reaches; 60 is the table node, below it
the helper runs from entry 0, above from entry 1), M / Minv are the module tables or random, CCM small (register
range), mid or full 32-bit.  Compared: the nine output words and a clean return.  The CosValue / SinValue / HueIndex
tables must be the stock .data on our side as well (checked first), so the helper sees the stock nodes.
OUR_T23_CORE_O = tx_isp_t23_core.o (tests/t23_core_o.sh); its import fix_point_mult2_32 (another unit, own oracle
row) is answered by the stock function.  Nothing of the vendor module is stored here.
Exit 0 = equal, 1 = mismatch, 2 = setup error.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

ap = argparse.ArgumentParser(); ap.add_argument('part', choices=['hue']); ap.add_argument('vendor'); ap.add_argument('ours')
ap.add_argument('--n', type=int, default=4000); ap.add_argument('--seed', type=int, default=1224)
a = ap.parse_args()
FN = 'tiziano_bcsh_Tccm_RGBYUV'; N = 'oracle_ho1224_t23'
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2


def fixmul(e):
    """our object imports fix_point_mult2_32 (another unit of ours, its own oracle row): the stock function answers"""
    r = V.call('fix_point_mult2_32', e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1), e.get_reg(UC_MIPS_REG_A2))
    if r.stop:
        raise RuntimeError('stock fix_point_mult2_32 stopped: %s' % r.stop)
    return (r.v0, r.v1)


try:
    V = KoEmu(a.vendor); O = KoEmu(a.ours, hle={'fix_point_mult2_32': fixmul})
except Exception as ex:  # noqa: BLE001
    print('%s: setup error: %s' % (N, ex)); sys.exit(2)
for e, w in ((V, 'vendor module'), (O, 'our object')):
    for s in (FN, 'bcsh_hue', 'CosValue', 'SinValue', 'HueIndex') + (('fix_point_mult2_32',) if e is V else ()):
        if s not in e.symaddr:
            print('%s: %s missing in the %s' % (N, s, w)); sys.exit(2)
for t in ('CosValue', 'SinValue', 'HueIndex'):
    if V.read(V.symaddr[t], 12) != O.read(O.symaddr[t], 12):
        print('%s: table %s differs from the stock .data' % (N, t)); sys.exit(1)
rd = lambda e, ad: list(struct.unpack('<9i', e.read(ad, 36)))
MM = (rd(V, V.symaddr['MMatrix']), rd(V, V.symaddr['MinvMatrix'])) if 'MMatrix' in V.symaddr and 'MinvMatrix' in V.symaddr else None
if MM is None:
    print('%s: MMatrix / MinvMatrix missing in the vendor module' % N); sys.exit(2)
rnd = random.Random(a.seed)


def mat(kind):
    if kind == 0: return [rnd.randint(-8192, 8191) for _ in range(9)]
    if kind == 1: return [rnd.randint(-(1 << 22), 1 << 22) for _ in range(9)]
    return [rnd.randint(-(1 << 31), (1 << 31) - 1) for _ in range(9)]


bad = 0; hues = set()
for c in range(a.n):
    hue = c if c < 256 else (rnd.randint(0, 120) if c % 8 else rnd.randint(0, 255))
    hues.add(hue)
    m = MM[0] if c % 3 else mat(rnd.choice((0, 1)))
    minv = MM[1] if c % 3 else mat(rnd.choice((0, 1)))
    ccm = mat(0 if c % 4 else rnd.choice((1, 2)))
    outs = []
    for e in (V, O):
        e.heap_reset(); e.write(e.symaddr['bcsh_hue'], bytes([hue]))
        po = e.alloc(64, b'\0' * 64)
        pm, pc, pi = (e.alloc(36, struct.pack('<9i', *x)) for x in (m, ccm, minv))
        r = e.call(FN, po, pm, pc, pi)
        outs.append((rd(e, po), e.read(po + 36, 28), r.stop))
    if outs[0] != outs[1]:
        bad += 1
        if bad <= 5: print('MISMATCH case %d hue %d ccm %s\n  stock %s %s\n  ours  %s %s' % (c, hue, ccm, outs[0][0], outs[0][2], outs[1][0], outs[1][2]))
if len(hues) != 256:
    print('%s: only %d distinct hues ran' % (N, len(hues))); bad = bad or 1
print('%s tiziano_bcsh_hue_intp: %d mismatches in %d cases (%d distinct hues, through %s)' % (N, bad, a.n, len(hues), FN))
sys.exit(1 if bad else 0)
