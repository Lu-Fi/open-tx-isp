#!/usr/bin/env python3
"""oracle_t41_fix_div32_1860.py STOCK_T41_KO NEW_O [--n N] [--mutate K]                      (openimp #1860, #1501)

T41 fix_point_div_32 (stock 0x174e0) against our t41ae_fix_div_32_at (entry vae_fix_point_div_32 of
tx_isp_t41_recovered.o), including the zero divisor that oracle_t41_ae_c.py --leaf leaves out.

The stock function starts with "divu zero,a1,a2" and has no trap.  x / 0 is UNPREDICTABLE in MIPS32 and Unicorn
divides by 1 there; the XBurst2 of the T41 leaves lo = 0, hi = x (measured on the camera, #1501).  The vendor side
therefore runs the stock instructions with that one result put into hi/lo after the divu (hook at 0x174e4) when
a2 == 0.  A Python model of the stock loop is compared as a third value for the zero divisor, so a hook that did not
take effect cannot pass.

Cases: N random (pos, num, den), one third with den == 0, plus fixed edge vectors (the #1860 value: pos 10,
25 << 10, 0 -> 0x3ff).  Every stock instruction of the function body must have run.
--mutate K (the run must FAIL, exit 1):
  1  no XBurst2 divu result on the vendor side (Unicorn's own x / 0)
  2  our result for den == 0 replaced by the pre-#1860 one (remainder 0: 1 << (pos - 1))
  3  divu model with lo = x (wrong quotient)
Exit 1 on any difference, a missing zero-divisor case or an unexecuted stock instruction.
"""
import argparse, os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oracle_t41_vae_direct_1480 as D
import oracle_t41_ae_c as AC
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_HI, UC_MIPS_REG_LO

M32 = 0xffffffff
BODY = 0x88         # 0x174e0 .. 0x17567: 34 instructions


def model_div0(pos, num):
    """stock loop 0x17504..0x1753c with hi = num, lo = 0, den = 0 (the 64-bit shift of the zero quotient adds nothing)"""
    rem, frac, i = num, 0, 0
    while i != pos:
        rem = rem << 1 & M32; frac = frac << 1 & M32
        if 0 < rem:
            frac |= 1
        elif rem == 0:
            frac = (frac | 1) << ((pos - 1 - i) & 31) & M32
            break
        i += 1
    return frac


def main():
    p = argparse.ArgumentParser()
    p.add_argument('stock'); p.add_argument('new'); p.add_argument('--n', type=int, default=900)
    p.add_argument('--mutate', type=int, default=0)
    a = p.parse_args()
    ve = D.vendor_emu(a.stock); eo = D.ours(a.new)
    fa = ve.symaddr['fix_point_div_32']; cur = {}; seen = set()
    ve.ninsn = 0        # counter of the counting hook (kcall sets it; call does not)

    def after_divu(uc, addr, size, ud):
        if cur['den'] == 0 and a.mutate != 1:
            uc.reg_write(UC_MIPS_REG_HI, cur['num']); uc.reg_write(UC_MIPS_REG_LO, cur['num'] if a.mutate == 3 else 0)

    def body(uc, addr, size, ud): seen.add(addr - fa)
    ve.uc.hook_add(UC_HOOK_CODE, body, None, fa, fa + BODY - 1)
    ve.uc.hook_add(UC_HOOK_CODE, after_divu, None, fa + 4, fa + 4)
    ve.uc.ctl_remove_cache(fa, fa + BODY)

    rnd = random.Random(1860)
    cases = [(10, 25 << 10, 0), (10, 0, 0), (0, 5, 0), (1, 1, 0), (16, M32, 0), (31, 0x80000000, 0), (31, 1, 0),
             (10, 25 << 10, 25), (16, 1, 3), (0, 7, 2), (31, M32, 1)]
    for i in range(a.n):
        pos = rnd.choice([0, 1, 10, 16, 31, rnd.randrange(32), rnd.randrange(32)])
        cases.append((pos, AC.r32(rnd), 0 if i % 3 == 0 else AC.r32(rnd)))
    bad = zero = n = 0
    for pos, num, den in cases:
        cur.update(num=num, den=den)
        r = ve.call('fix_point_div_32', pos, num, den)
        o = AC.our_leaf(eo, 'fix_point_div_32', [pos, num, den], [])
        ours = o[0]
        if den == 0:
            zero += 1
            if a.mutate == 2: ours = (1 << ((pos - 1) & 31)) & M32 if pos else 0
        n += 1
        ok = not r.stop and not o[3] and r.v0 == ours and (den != 0 or a.mutate or r.v0 == model_div0(pos, num))
        if not ok:
            bad += 1
            if bad <= 6:
                print('fix_point_div_32(%d, %#x, %#x): vendor %#x%s ours %#x%s%s' % (
                    pos, num, den, r.v0, ' stop %s' % r.stop if r.stop else '', ours, ' stop %s' % o[3] if o[3] else '',
                    ' model %#x' % model_div0(pos, num) if den == 0 else ''))
    miss = sorted(x for x in range(0, BODY, 4) if x not in seen)
    print('oracle_t41_fix_div32_1860: %d cases (%d with divisor 0), %d mismatches; stock instructions run %d of %d%s' % (
        n, zero, bad, len(seen), BODY // 4, ' (missing %s)' % [hex(fa + x) for x in miss[:6]] if miss else ''))
    return 1 if bad or not zero or miss else 0


if __name__ == '__main__':
    sys.exit(main())
