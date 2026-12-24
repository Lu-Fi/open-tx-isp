#!/usr/bin/env python3
"""oracle_clm_1935_t23.py VENDOR_T23_KO OUR_T23_CORE_O [--n 300] [--seed 1935]     (Lu-Fi/openimp#1935)

Real binary oracle for T23 clm_lut2reg (tx-isp-t23.ko 0x3af7c), the packer of the CLM saturation / hue LUTs
(210 groups of five 9-bit saturation entries and five 7-bit hue entries -> two register words each).  The stock
function and ours (tx_isp_t23_core.o, tests/t23_core_o.sh) run in Unicorn on the same random tables; compared are
both 1680-byte register buffers, 64 guard bytes behind each and a clean return.  The function is a leaf: nothing is
stubbed.  The first cases are "one hot" tables (one LUT entry set, all others 0), so every entry of a group must land
in the right bits; the rest is random (9-bit range, and full 16-bit words to check the masks).
Nothing of the vendor module is stored here.  Exit 0 = equal, 1 = mismatch, 2 = setup error.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ko_emu import KoEmu

ap = argparse.ArgumentParser(); ap.add_argument('vendor'); ap.add_argument('ours')
ap.add_argument('--n', type=int, default=300); ap.add_argument('--seed', type=int, default=1935)
a = ap.parse_args()
FN = 'clm_lut2reg'; N = 'oracle_clm_1935_t23'; NE = 1050; OUT = 1680; GUARD = 64
try:
    V = KoEmu(a.vendor); O = KoEmu(a.ours)
except Exception as ex:  # noqa: BLE001
    print('%s: setup error: %s' % (N, ex)); sys.exit(2)
for e, w in ((V, 'vendor module'), (O, 'our object')):
    if FN not in e.symaddr:
        print('%s: %s missing in the %s' % (N, FN, w)); sys.exit(2)
rnd = random.Random(a.seed)


def tables(c):
    """case c -> (s_lut words, h_lut bytes)"""
    if c < 10:      # one hot: entry c % 5 of every group (S for c < 5, H for c >= 5), all bits set
        s = [0xffff if (c < 5 and i % 5 == c) else 0 for i in range(NE)]
        h = [0xff if (c >= 5 and i % 5 == c - 5) else 0 for i in range(NE)]
    elif c % 3 == 0:  # full range: mask check
        s = [rnd.randint(0, 0xffff) for _ in range(NE)]; h = [rnd.randint(0, 0xff) for _ in range(NE)]
    else:           # what the tuning tables hold: 9-bit saturation, 7-bit hue
        s = [rnd.randint(0, 0x1ff) for _ in range(NE)]; h = [rnd.randint(0, 0x7f) for _ in range(NE)]
    return s, h


bad = 0
for c in range(max(a.n, 10)):
    s, h = tables(c); outs = []
    for e in (V, O):
        e.heap_reset()
        ps = e.alloc(NE * 2, struct.pack('<%dH' % NE, *s)); ph = e.alloc(NE, bytes(h))
        fill = bytes([0xa5]) * (OUT + GUARD)
        po = e.alloc(OUT + GUARD, fill); pq = e.alloc(OUT + GUARD, fill)
        r = e.call(FN, ps, ph, po, pq)
        outs.append((e.read(po, OUT + GUARD), e.read(pq, OUT + GUARD), r.stop,
                     e.read(ps, NE * 2), e.read(ph, NE)))
    if outs[0] != outs[1]:
        bad += 1
        if bad <= 3:
            for k, nm in ((0, 'S'), (1, 'H')):
                wv = struct.unpack('<%dI' % (OUT // 4), outs[0][k][:OUT]); wo = struct.unpack('<%dI' % (OUT // 4), outs[1][k][:OUT])
                d = [i for i in range(OUT // 4) if wv[i] != wo[i]]
                if d: print('MISMATCH case %d %s buffer: %d of %d words differ, first word %d stock 0x%08x ours 0x%08x' % (c, nm, len(d), OUT // 4, d[0], wv[d[0]], wo[d[0]]))
            if outs[0][2] != outs[1][2]: print('MISMATCH case %d stop: stock %s ours %s' % (c, outs[0][2], outs[1][2]))
    if outs[0][2]:
        print('%s: the stock function stopped: %s' % (N, outs[0][2])); sys.exit(2)
    if outs[0][0][OUT:] != fill[OUT:] or outs[0][1][OUT:] != fill[OUT:] or outs[0][0][:OUT] == fill[:OUT]:
        print('%s: the stock function did not fill exactly %d bytes per buffer' % (N, OUT)); sys.exit(2)
print('%s clm_lut2reg: %d mismatches in %d cases (2 x %d output bytes each)' % (N, bad, max(a.n, 10), OUT))
sys.exit(1 if bad else 0)
