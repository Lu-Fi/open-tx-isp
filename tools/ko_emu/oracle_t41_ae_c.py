#!/usr/bin/env python3
"""oracle_t41_ae_c.py STOCK_T41_KO NEW_O --base BASE_O --dumps DUMP [--leaf N] [--chain N] [--list FILE]
                                                                                   (openimp #539 / #1480)

Proof for the T41 vendor AE functions rewritten into readable C (driver/t41/tx_isp_t41_ae_c.inc).
NEW_O: tx_isp_t41_recovered.o of the tree with the rewrite; BASE_O: the same object built from the tree before the
rewrite (every function still the instruction-by-instruction translation of the vendor module, commit c3c84b766).
Emulators, state layout and dump format: oracle_t41_vae_direct_1480.py / oracle_t41_ae_tune.py.

1. --leaf N: the pure helpers (fixed-point multiply / divide, log2, rounding, max) run with N random and a fixed
   set of edge arguments in the vendor module (stock function, o32 arguments), in BASE_O and in NEW_O (register-form
   entry vae_<name>); all three results must be equal.  Where the vendor traps (divide by zero) only BASE_O and
   NEW_O are compared (both: 0 and a guard note).
2. --chain N: the whole AE frame vae_tisp_ae_calc_process, N frames per state variant (statistics, zone sums and
   histogram random per frame; variants switch on the paths the recorded camera state does not take: compensation,
   BV mix, grids below 15 x 15, zero divisors), BASE_O against NEW_O: return value, AE blocks and every module
   object must be equal after every frame.  Prints the instructions per frame and, per rewritten function, how many
   instructions of its BASE_O body the frames executed (coverage of the comparison).
3. --meter N: tisp_ae_weight_mean with its callees tisp_ae_fliker_detect / tisp_ae_get_bv, N statistics frames per
   state variant (12 frames of a still scene, 12 random, ...; AE blocks and flicker history carried from frame to
   frame), in the vendor module, BASE_O and NEW_O: the five output words (mean, two band ratios, two ROI means),
   y_arr, the AE state / cache blocks, the flicker history fliker_info and ae_ceguang must be equal in all three
   (variants that divide by zero: BASE_O and NEW_O only).
4. --flick N: tisp_ae_fliker_detect alone, N windows of 10 frames with noise of changing amplitude, vendor / BASE_O /
   NEW_O: flicker history and AE cache equal after every frame; the window levels must differ and the decision change.
5. --algo N: tisp_ae_algo_handle (custom AE library) with the sensor_ctrl_main callbacks, N sequences of 8 answers of
   the library, vendor / BASE_O / NEW_O: see part_algo().
6. --expo N: digital gain writers, analog gain / integration time setters, frame rate helpers: see part_expo().
7. --par / --alloc / --hist / --lst N: see part_cases() and the case functions;  --misc N: API entries outside the AE frame and the CLM, see part_misc().
Exit 1 on any difference or when a function named in --list has a body in BASE_O that no test executed.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oracle_t41_vae_direct_1480 as D
import oracle_t41_ae_tune as AT
from unicorn import UC_HOOK_CODE
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_V0, UC_MIPS_REG_PC, UC_MIPS_REG_RA

K0 = D.K0


def div64_32(em):
    """kernel __div64_32(u64 *n, u32 base): *n /= base, returns the remainder (do_div)"""
    from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1
    p = em.get_reg(UC_MIPS_REG_A0); b = em.get_reg(UC_MIPS_REG_A1)
    n = struct.unpack('<Q', em.read(p, 8))[0]
    if not b: return 0
    em.write(p, struct.pack('<Q', n // b)); return n % b


D.HLE['__div64_32'] = div64_32
CSP = K0 | (D.SP_PHYS + 0x8000)
M32 = 0xffffffff
EDGE = [0, 1, 2, 3, 0x7fff, 0x8000, 0xffff, 0x10000, 0x7fffffff, 0x80000000, 0xfffffffe, M32]


def r32(rnd):
    k = rnd.randrange(8)
    if k == 0: return rnd.choice(EDGE)
    if k == 1: return 1 << rnd.randrange(32)
    if k == 2: return (1 << rnd.randrange(1, 33)) - 1
    return rnd.getrandbits(rnd.randrange(1, 33))


def r64(rnd):
    k = rnd.randrange(6)
    if k == 0: return rnd.choice(EDGE) | rnd.choice(EDGE) << 32
    if k == 1: return 1 << rnd.randrange(64)
    return rnd.getrandbits(rnd.randrange(1, 65))


def lohi(x): return [x & M32, x >> 32]


# name -> (argument generator -> (a0..a3 list, stack words), 64-bit result)
def g_m2_32(r): return [r.choice([0, 1, 5, 10, 16, 31, r.randrange(32), r.randrange(40)]), r32(r), r32(r)], []
def g_m3_32(r): return [r.randrange(32), r32(r), r32(r), r32(r)], []
def g_d_32(r): return [r.choice([0, 1, 10, 16, 31, r.randrange(40)]), r32(r), r.choice([0, r32(r), r32(r), r32(r)])], []
def div0(name, regs, stack):      # divu / __div64_32 by 0: UNPREDICTABLE on the CPU, no trap
    return (name == 'fix_point_div_32' and regs[2] == 0) or (name == 'tisp_ae_lib_div_64' and regs[2] == 0) or \
        (name == 'tisp_ae_lib_bilinear_intp' and regs[2] == stack[0])     # low word of |x1 - x0|
def g_m2(r): return [r.choice([0, 1, 16, 32, 63, r.randrange(64)]), 0] + lohi(r64(r)), lohi(r64(r))
def g_m3(r): return [r.randrange(64), 0] + lohi(r64(r)), lohi(r64(r)) + lohi(r64(r))
def g_d(r): return [r.choice([0, 1, 16, 32, 63, r.randrange(70)]), 0] + lohi(r64(r)), lohi(r.choice([0, r64(r), r64(r), r64(r)]))
def g_rnd(r): return lohi(r64(r)) + [r.choice([0, 1, 12, 62, 63, 64, r.randrange(70), r32(r)])], []
def g_itp(r): return [r32(r), r32(r), r.choice([r.randrange(4097), r32(r)])], []
def g_max(r): return lohi(r64(r)) + lohi(r64(r)), []
def g_l2i(r): return [r32(r), r.choice([0, 1, 8, 14, 16, r.randrange(20)]), r.choice([0, 5, 15, r.randrange(16), r.randrange(32)])], []
def g_l2f(r): return [r32(r), r.randrange(32), r.choice([0, 8, 14, r.randrange(20)])], []
def g_ld64(r): return lohi(r64(r)) + lohi(r.choice([0, r32(r), r32(r), r64(r), r64(r) & ~M32])), []
def g_exp2(r): return [r32(r), r.choice([0, 5, 6, 16, r.randrange(32)]), r.choice([0, 16, 30, r.randrange(32)])], []
def g_l2i64(r): return lohi(r64(r)) + [r.choice([0, 1, 8, 16, r.randrange(20)]), r.choice([0, 5, 15, r.randrange(16), r.randrange(32)])], []
def g_bil(r):
    x0 = r64(r); x1 = r.choice([x0, r64(r), r64(r), x0 + r.randrange(1 << 20) & (1 << 64) - 1])
    return lohi(r.choice([r64(r), x0 + r.randrange(1 << 20) & (1 << 64) - 1])) + lohi(x0), lohi(x1) + [r.choice([r32(r), r.randrange(256)]), r.choice([r32(r), r.randrange(256)])]
def g_l2f64(r): return lohi(r64(r)) + [r.randrange(32), r.choice([0, 8, 16, r.randrange(20)])], []
LEAF = {'fix_point_mult2_32': (g_m2_32, 0), 'fix_point_mult3_32': (g_m3_32, 0), 'fix_point_div_32': (g_d_32, 0),
        'fix_point_mult2': (g_m2, 1), 'fix_point_mult3': (g_m3, 1), 'fix_point_div': (g_d, 1), 'fix_point_div_64': (g_d, 1),
        'tisp_round_int64': (g_rnd, 1), 'tisp_clm_itp': (g_itp, 0), 'tisp_max': (g_max, 1),
        'tisp_log2_int_to_fixed': (g_l2i, 0), 'tisp_log2_fixed_to_fixed': (g_l2f, 0),
        'fix_point_mult2_64': (g_m2, 1), 'fix_point_mult3_64': (g_m3, 1), 'tisp_ae_lib_div_64': (g_ld64, 1),
        'tisp_math_exp2': (g_exp2, 0), 'tisp_ae_lib_bilinear_intp': (g_bil, 0), 'tisp_log2_int_to_fixed_64': (g_l2i64, 0), 'tisp_log2_fixed_to_fixed_64': (g_l2f64, 0)}


class Cover:
    """executed instruction addresses inside the BASE_O bodies of the named functions"""
    def __init__(self, e, names):
        self.rng = {}; self.hit = {}
        st = e.elf.get_section_by_name('.symtab')
        for sym in st.iter_symbols():
            if sym.name.startswith('vae_') and sym.name[4:] in names and sym['st_info']['type'] == 'STT_FUNC':
                a = e.symaddr[sym.name]; self.rng[sym.name[4:]] = (a, a + sym['st_size']); self.hit[sym.name[4:]] = set()
        for n, (lo, hi) in self.rng.items():
            def hk(uc, addr, size, ud, n=n): self.hit[n].add(addr)
            e.uc.hook_add(UC_HOOK_CODE, hk, begin=lo, end=hi - 1)
    def report(self):
        out = {}
        for n, (lo, hi) in sorted(self.rng.items()): out[n] = (len(self.hit[n]), (hi - lo) // 4)
        return out


def our_leaf(e, name, regs, stack):
    for k, w in enumerate(stack): e.write(CSP + 16 + 4 * k, struct.pack('<I', w))
    v0, v1, n, stop = e.kcall('vae_' + name, *(regs + [0] * (4 - len(regs))), CSP)
    return v0, v1, n, stop


def part_leaf(a, ve, eo, eb, names):
    bad = 0
    if 'system_reg_set_ae_trig' in names:
        w = []
        for e in (eo, eb): e.regs.clear(); our_leaf(e, 'system_reg_set_ae_trig', [], []); w.append(list(e.regs))
        ok = w[0] == w[1] == [(0x19000, 1)]; bad += not ok
        print('leaf system_reg_set_ae_trig     register write %s %s' % (w[0], '== before' if ok else '!= before %s' % w[1]))
    if 'tisp_ae_sort_H2L' in names:        # sorts 15 values in place and permutes 15 indices with them
        rnd = random.Random(539); n = d = 0
        for i in range(a.leaf):
            vals = [rnd.choice([0, 1, M32, 0x80000000, 2000, (-2000) & M32, r32(rnd), rnd.randrange(-2000, 2001) & M32]) for _ in range(15)]
            buf = struct.pack('<30I', *(vals + list(range(15)))); res = []
            for e, base, fn in ((ve, AT.LOW + 0x8000, None), (eo, K0 | (D.LOW_PHYS + 0x8000), 1), (eb, K0 | (D.LOW_PHYS + 0x8000), 1)):
                e.write(base, buf)
                if fn: e.kcall('vae_tisp_ae_sort_H2L', base, base + 60, 0, 0, CSP)
                else: e.call('tisp_ae_sort_H2L', base, base + 60)
                res.append(e.read(base, 120))
            n += 1; d += not (res[0] == res[1] == res[2])
        print('leaf tisp_ae_sort_H2L           %d arrays, %d differ (vendor / before / new)' % (n, d)); bad += d
    off = (K0 | D.LOW_PHYS) - AT.LOW
    if 'tisp_ae_long_target' in names:     # 15-point target table (u64 exposure values, u16 luma) at base / base + 120
        rnd = random.Random(539); n = d = g = 0
        for i in range(a.leaf):
            pos = rnd.choice([0, 10, 10, 16, rnd.randrange(40)]); tab = [rnd.getrandbits(rnd.choice([12, 24, 40]))  for _ in range(15)]
            if rnd.random() < .8: tab.sort()
            if rnd.random() < .2: tab[rnd.randrange(1, 15)] = tab[0]
            ev = rnd.choice([tab[rnd.randrange(15)] << pos, rnd.randrange(min(tab), max(tab) + 2) << pos | rnd.getrandbits(pos), r64(rnd)]) & (1 << 64) - 1
            buf = struct.pack('<15Q15H', *(tab + [rnd.randrange(1 << rnd.choice([8, 16])) for _ in range(15)]))
            ve.write(AT.LOW + 0x8000, buf); r = ve.call('tisp_ae_long_target', *lohi(ev), AT.LOW + 0x8000, AT.LOW + 0x8000 + 120, stack_args=[pos])
            res = []
            for e in (eo, eb):
                e.write(K0 | (D.LOW_PHYS + 0x8000), buf); e.write(e.addr('vae_faults'), b'\0' * 4)
                o = our_leaf(e, 'tisp_ae_long_target', lohi(ev) + [K0 | (D.LOW_PHYS + 0x8000), (K0 | (D.LOW_PHYS + 0x8000)) + 120], [pos])
                res.append((o[0], o[3], e.read(e.addr('vae_faults'), 4)))
            n += 1
            if res[0][2] != b'\0' * 4: g += 1; d += res[0] != res[1]
            else: d += not (res[0] == res[1] and res[0][0] == r.v0 and not r.stop and not res[0][1])
        print('leaf tisp_ae_long_target        %d tables, %d differ (vendor / before / new; %d with a guard note: new == before)' % (n, d, g)); bad += d
    if 'tisp_ae_calc_convergence_speed' in names:   # band ratios (2 u32) at base, the two speeds (u16) at base + 8 / + 10
        rnd = random.Random(539); n = d = g = 0
        for i in range(a.leaf):
            pos = rnd.choice([10, 10, 10, 0, 16, rnd.randrange(32)]); lim = rnd.choice([pos << 10, r32(rnd)])
            buf = struct.pack('<2I2H', *[rnd.choice([rnd.randrange(1 << 12), r32(rnd)]) for _ in range(2)], rnd.randrange(1 << 16), rnd.randrange(1 << 16))
            k = rnd.choice([rnd.randrange(1 << 8), rnd.randrange(1 << 16)]); res = []
            ve.write(AT.LOW + 0x8000, buf); r = ve.call('tisp_ae_calc_convergence_speed', AT.LOW + 0x8000, AT.LOW + 0x8008, AT.LOW + 0x800a, k, stack_args=[pos, lim])
            res.append((ve.read(AT.LOW + 0x8000, 12), r.stop))
            for e in (eo, eb):
                b0 = K0 | (D.LOW_PHYS + 0x8000); e.write(b0, buf); e.write(e.addr('vae_faults'), b'\0' * 4)
                o = our_leaf(e, 'tisp_ae_calc_convergence_speed', [b0, b0 + 8, b0 + 10, k], [pos, lim])
                res.append((e.read(b0, 12), o[3], e.read(e.addr('vae_faults'), 4)))
            n += 1
            if res[1][2] != b'\0' * 4: g += 1; d += res[1] != res[2]
            else: d += not (res[1] == res[2] and res[1][0] == res[0][0] and not res[0][1] and not res[1][1])
        print('leaf tisp_ae_calc_convergence_speed %d cases, %d differ (vendor / before / new; %d with a guard note: new == before)' % (n, d, g)); bad += d
    for name in names:
        if name not in LEAF: continue
        gen, wide = LEAF[name]; rnd = random.Random(539); n = traps = 0; iv = io = ib = 0
        for i in range(a.leaf):
            regs, stack = gen(rnd)
            if name == 'fix_point_div_32' and regs[2] == 0:   # openimp #1860: new runs on the XBurst2 divu result
                traps += 1; continue                           # (BASE_O: remainder 0); vendor proof: oracle_t41_fix_div32_1860.py
            o = our_leaf(eo, name, regs, stack); b = our_leaf(eb, name, regs, stack)
            r = ve.call(name, *regs, stack_args=stack)
            key = (lambda v0, v1: (v0, v1) if wide else (v0,))
            if o[3] or b[3] or key(o[0], o[1]) != key(b[0], b[1]):
                bad += 1
                if bad <= 8: print('leaf %s%s: new %s base %s' % (name, [hex(x) for x in regs + stack], o, b))
                continue
            if div0(name, regs, stack): traps += 1; continue   # vendor undefined (divide by zero): ours gives 0 + guard note
            if r.stop:
                bad += 1
                if bad <= 8: print('leaf %s%s: vendor stop %s' % (name, [hex(x) for x in regs + stack], r.stop))
                continue
            n += 1; iv += r.insns; io += o[2]; ib += b[2]
            if key(r.v0, r.v1) != key(o[0], o[1]):
                bad += 1
                if bad <= 8: print('leaf %s%s: vendor %#x:%#x new %#x:%#x' % (name, [hex(x) for x in regs + stack], r.v1, r.v0, o[1], o[0]))
        print('leaf %-26s %d cases == vendor == before (+%d divide by zero: new == before); insns/call vendor %d, before %d, after %d' % (
            name, n, traps, iv // max(n, 1), ib // max(n, 1), io // max(n, 1)))
        if not n: bad += 1
    return bad


# state variants: (name, [(block, offset, pack format, value) ...]) applied to the recorded camera state
VARIANTS = [
    ('camera', []),
    ('comp', [('par', 0x68c, '<I', 1), ('par', 0x7b4, '<3H', (40, 24, 16)), ('par', 0x712, '<H', 120)]),
    ('comp-knee255', [('par', 0x68c, '<I', 1), ('par', 0x7b4, '<3H', (3, 900, 7)), ('par', 0x712, '<H', 300)]),
    ('comp-den0', [('par', 0x68c, '<I', 1), ('par', 0x7b4, '<3H', (5, 5, 0))]),
    ('bvmix', [('cache', 0x50d, '<B', 1), ('cache', 0x5f8, '<2I', (3, 5))]),
    ('bvmix0', [('cache', 0x50d, '<B', 1), ('cache', 0x5f8, '<2I', (0, 0)), ('cache', 0x504, '<I', 0)]),
    ('grid9x7', [('par', 0x70a, '<H', 9), ('par', 0x70e, '<H', 7)]),
    ('grid1x1', [('par', 0x70a, '<H', 1), ('par', 0x70e, '<H', 1)]),
    ('grid0', [('par', 0x70a, '<H', 0)]),
    ('pos0', [('par', 0x6c0, '<I', 0)]),
    # tisp_ae_calc_process: WDR mode change (start-value frames, short exposure), retune (sensor parameters read again), custom AE library
    ('wdr', [('sym:tisp_par_info_storage', 120, '<I', 1)]),
    ('retune', [('cache', 0x501, '<B', 1)]),
    ('custom', [('sym:vae_ta_custom_en', 0, '<2I', (1, 1))]),
    ('custom-retune', [('sym:vae_ta_custom_en', 0, '<2I', (2, 2)), ('cache', 0x501, '<B', 1)]),
]


def rnd_zones(rnd, mode):
    """zone luma sums (3 x 225) and pixel counts (2 x 225) of the AE state, +0x800 .. +0x1994"""
    if mode == 0: return None                      # keep the recorded statistics
    hi = (1 << 20) if mode == 1 else (1 << 31)
    return b''.join(struct.pack('<I', rnd.randrange(0, hi)) for _ in range(5 * 225))


def vend_state(ve, pre):
    """recorded camera state -> vendor module (as oracle_t41_vae_direct_1480.part_chain)"""
    h, blocks, info, log = AT.inputs(pre)
    if not getattr(ve, 'k539', 0):
        ve.uc.mem_map(AT.LOW + 0x10000, 0x20000); ve.k539 = 1
        ve.hle.update({'_raw_spin_lock_irqsave': lambda e: 0, '_raw_spin_unlock_irqrestore': lambda e: 0,
                       'printk': lambda e: 0, 'isp_printf': lambda e: 0, 'complete': lambda e: 0})
    ve.write(AT.LOW, b'\0' * 0x10000)
    for k, v in blocks.items(): ve.write(AT.LAY[k], v)
    ve.write(AT.LAY['info'], info)
    ve.write(ve.addr('ae_info') + 4 * h[3], struct.pack('<I', AT.LAY['info']))
    ve.write(ve.addr('ae_cache') + 4 * h[3], struct.pack('<I', AT.LAY['cache']))
    X = AT.LOW + 0x10000
    ve.write(X, b'\0' * 0x20000); ve.write(X + D.FLK_PARA - 0x10000, struct.pack('<4I', 20, 30, 14, 5))
    ve.write(ve.addr('fliker_info'), struct.pack('<I', X)); ve.write(ve.addr('fliker_para'), struct.pack('<I', X + D.FLK_PARA - 0x10000))
    return h, blocks


METER_VARIANTS = ('camera', 'comp', 'comp-knee255', 'comp-den0', 'bvmix', 'grid9x7', 'grid1x1', 'grid0', 'pos0')


def zones_frame(rnd, base, i, pix=None):
    """zone sums / counts of frame i: 12 frames of a still scene (small noise on the sums), then 12 random frames.
    pix (pixels per zone; long 'camera' sequence): frames 0..79 flicker (every zone mean alternates by 1, flicker
    level 256), 80..139 still exactly (level 0), then as above: the level history fills, agrees and the decision
    goes on and off again."""
    w = list(struct.unpack('<1125I', base))
    if pix and i < 140:
        if i < 80 and i % 2:
            for k in range(225): w[k] += pix[k]
        return struct.pack('<1125I', *w)
    if (i // 12) % 2: return rnd_zones(rnd, 1 + i % 2)
    for k in range(675): w[k] = max(0, w[k] + rnd.randrange(-40, 41))
    return struct.pack('<1125I', *w)


def part_meter(a, ve, eo, eb):
    pre = next(p for p, q in AT.recs(a.dumps[0]) if AT.hdr(p)[0] == 0x39353241)
    bad = n = 0; ins = {'vendor': 0, 'new': 0, 'base': 0}; flick = set()
    for vname, pokes in VARIANTS:
        if vname not in METER_VARIANTS: continue
        rnd = random.Random(1539); base = rnd_zones(rnd, 1); skip_vendor = vname in ('comp-den0', 'grid0')   # divide by zero
        frames = []; pix = None; nfr = a.meter
        if vname == 'camera' and a.meter >= 24:
            st = AT.blk(pre, 'st'); zh = struct.unpack_from('<15H', st, 0x21fc); zw = struct.unpack_from('<15H', st, 0x221a)
            pix = [zh[k // 15] * zw[k % 15] for k in range(225)]; nfr = 150
            base = struct.pack('<1125I', *([p * rnd.randrange(20, 200) for p in pix] + [0] * 450 + [p // 5 for p in pix] * 2))
        for i in range(nfr):
            hist = b''.join(struct.pack('<I', rnd.randrange(0, 1 << rnd.randrange(1, 20))) for _ in range(256))
            gain, hgain = (1, 1) if rnd.randrange(3) == 0 else (rnd.randrange(1, 64), rnd.randrange(1, 64))
            frames.append((zones_frame(rnd, base, i, pix), hist, gain, hgain))
        res = {}
        for tag, e in (('vendor', ve), ('new', eo), ('base', eb)):
            if tag == 'vendor':
                h, bl = vend_state(e, pre); L = AT.LAY; y_sym = 'y_arr'; fi = AT.LOW + 0x10000; ceg = 'ae_ceguang'
            else:
                h, bl = D.load_state(e, pre); L = D.LAY0; y_sym = 'y_arr_storage'; fi = K0 | (D.LOW_PHYS + D.FLK_INFO); ceg = 'vae_ae_ceguang'
            for blk, off, fmt, val in pokes:
                e.write(L[blk] + off, struct.pack(fmt, *(val if isinstance(val, tuple) else (val,))))
            e.write(e.addr(ceg), b'\0' * 320); out = []
            for zones, hist, gain, hgain in frames:     # the state (AE blocks, flicker history) is carried from frame to frame
                e.write(L['st'], hist); e.write(L['st'] + 0x800, zones)
                o = L['a2'] + 0x20; e.write(L['a2'], b'\xee' * 0x30)
                if tag == 'vendor':
                    r = e.call('tisp_ae_weight_mean', h[3], o, L['a2'], gain, stack_args=(hgain, L['a3']))
                    stop, k = r.stop, r.insns
                else:
                    e.write(CSP + 16, struct.pack('<2I', hgain, L['a3']))
                    _, _, k, stop = e.kcall('vae_tisp_ae_weight_mean', h[3], o, L['a2'], gain, CSP)
                if stop: print('meter %s %s: stop %s' % (vname, tag, stop)); out.append(None); break
                ins[tag] += k
                out.append((e.read(o, 4), e.read(L['a2'], 16), e.read(e.addr(y_sym), 900), e.read(L['st'], 9752), e.read(L['cache'], 1672),
                            e.read(fi, 10864), e.read(e.addr(ceg), 192)))
            res[tag] = out
        n += nfr
        NAMES = ('mean', 'ratios/roi', 'y_arr', 'state', 'cache', 'fliker_info', 'ae_ceguang')
        for other in ('base', 'vendor'):
            if skip_vendor and other == 'vendor': continue
            for i in range(nfr):
                x = res['new'][i] if i < len(res['new']) else None; y = res[other][i] if i < len(res[other]) else None
                if x is None or y is None or x != y:
                    bad += 1
                    if bad <= 6:
                        d = [k for k in range(7) if x and y and x[k] != y[k]]
                        print('meter %s frame %d: new != %s in %s %s' % (vname, i, other, [NAMES[k] for k in d], [(x[k][:16].hex(), y[k][:16].hex()) for k in d if k < 2]))
                    break
        for o in res['new']:
            if o: flick.add(struct.unpack_from('<2i', o[5], 0xa8d * 4))
    lv = sorted(flick)
    print('meter: tisp_ae_weight_mean %d frames (state carried), %d differences vs vendor / before; insns/call vendor %d, before %d, after %d; '
          'flicker (level, decision) seen: %d different, %s .. %s' % (n, bad, ins['vendor'] // max(n, 1), ins['base'] // max(n, 1), ins['new'] // max(n, 1),
                                                                      len(lv), lv[0], lv[-1]))
    return bad


def part_flick(a, ve, eo, eb):
    """tisp_ae_fliker_detect alone: N windows of 10 frames, zone luma = a fixed picture + noise of an amplitude that
    stays for 1..7 windows (0 = still .. 5000 = clamped differences), so the levels differ from window to window, the
    history agrees and disagrees and the decision changes"""
    pre = next(p for p, q in AT.recs(a.dumps[0]) if AT.hdr(p)[0] == 0x39353241)
    rnd = random.Random(2539); pic = [rnd.randrange(16 * 20, 16 * 200) for _ in range(225)]; frames = []; amp = 0; left = 0
    for w in range(a.flick):
        if not left: amp = rnd.choice([0, 1, 2, 3, 5, 8, 13, 20, 40, 100, 700, 5000]); left = rnd.randrange(1, 8)
        left -= 1
        for k in range(10): frames.append(struct.pack('<225I', *[max(0, p + rnd.randrange(-amp, amp + 1)) for p in pic]))
    res = {}; ins = {}
    for tag, e in (('vendor', ve), ('new', eo), ('base', eb)):
        if tag == 'vendor':
            h, bl = vend_state(e, pre); L = AT.LAY; fi = AT.LOW + 0x10000; yb = AT.LOW + 0x9000
        else:
            h, bl = D.load_state(e, pre); L = D.LAY0; fi = K0 | (D.LOW_PHYS + D.FLK_INFO); yb = K0 | (D.LOW_PHYS + 0x9000)
        out = []; tot = 0
        for y in frames:
            e.write(yb, y)
            if tag == 'vendor':
                r = e.call('tisp_ae_fliker_detect', h[3], yb); stop, k = r.stop, r.insns
            else:
                _, _, k, stop = e.kcall('vae_tisp_ae_fliker_detect', h[3], yb, 0, 0, CSP)
            if stop: print('flick %s: stop %s' % (tag, stop)); break
            tot += k; out.append((e.read(fi, 10864), e.read(L['cache'], 1672)))
        res[tag] = out; ins[tag] = tot
    bad = 0
    for other in ('base', 'vendor'):
        for i in range(len(frames)):
            if i >= len(res['new']) or i >= len(res[other]) or res['new'][i] != res[other][i]:
                bad += 1; print('flick frame %d (window %d): new != %s' % (i, i // 10, other)); break
    seen = {struct.unpack_from('<i', o[0], 0xa8f * 4)[0] for o in res['new']}; dec = {struct.unpack_from('<i', o[0], 0xa8e * 4)[0] for o in res['new']}
    lv = {struct.unpack_from('<i', o[0], 0xa8d * 4)[0] for o in res['new']}
    print('flick: tisp_ae_fliker_detect %d windows, %d differences vs vendor / before; %d different window levels, %d different '
          'accepted levels, decisions %s; insns/frame vendor %d, before %d, after %d' % (
              a.flick, bad, len(seen), len(lv), sorted(dec), ins['vendor'] // len(frames), ins['base'] // len(frames), ins['new'] // len(frames)))
    return bad + (len(seen) < min(a.flick, 20) // 2) + (len(dec) < 2 and a.flick >= 60)


def part_chain(a, eo, eb, names):
    pre = next(p for p, q in AT.recs(a.dumps[0]) if AT.hdr(p)[0] == 0x39353241)
    cov = Cover(eb, names)
    bad = 0; tot = {'new': 0, 'base': 0}; nfr = 0
    for vname, pokes in VARIANTS:
        rnd = random.Random(539); frames = [(D.rnd_stats(rnd), rnd_zones(rnd, i % 3)) for i in range(a.chain)]
        outs = {}
        for tag, e in (('new', eo), ('base', eb)):
            h, bl = D.load_state(e, pre); res = []
            e.hle.setdefault('complete', lambda em: 0); e.write(e.addr('vae_ta_custom_en'), b'\0' * 8); e.write(e.addr('tisp_par_info_storage') + 120, b'\0' * 4)
            for blk, off, fmt, val in pokes:
                e.write((e.addr(blk[4:]) if blk.startswith('sym:') else D.LAY0[blk]) + off, struct.pack(fmt, *(val if isinstance(val, tuple) else (val,))))
            for (y, hist), zones in frames:
                e.write(e.addr('y_arr_storage'), y); e.write(e.addr('vae_tisp_ae_hist'), hist)
                if zones: e.write(D.LAY0['st'] + 0x800, zones)
                v0, v1, n, stop = e.kcall('vae_tisp_ae_calc_process', h[3], 0, 0, 0, CSP)
                tot[tag] += n
                if stop: print('chain %s %s: stop %s' % (vname, tag, stop)); return 1
                res.append((v0, v1, D.read_blocks(e, bl), e.data_image()))
            outs[tag] = res
        d = 0
        for i, (x, y) in enumerate(zip(outs['new'], outs['base'])):
            dd = D.data_diff(x[3], y[3], eo.init_image, eb.init_image)
            if x[:3] != y[:3] or dd:
                d += 1
                if bad + d <= 4: print('chain %s frame %d: new != before (ret %s/%s, blocks %s, data %s)' % (
                    vname, i, x[:2], y[:2], [k for k in x[2] if x[2][k] != y[2][k]], dd[:6]))
        bad += d; nfr += a.chain; D.data_info('chain %s' % vname)
        print('chain %-13s %d frames, %d differ' % (vname, a.chain, d))
    print('chain: %d frames, %d differ; insns/frame before %d, after %d' % (nfr, bad, tot['base'] // nfr, tot['new'] // nfr))
    return bad, cov


def tune_mutation(rnd, pre):
    """one recorded tisp_ae_tune input with random tuning / state words, so that every branch of the function runs"""
    b = bytearray(pre)
    def put(blk, off, fmt, *v): struct.pack_into(fmt, b, AT.OFF[blk][0] + off, *v)
    r = rnd.random
    struct.pack_into('<I', b, 16, rnd.choice([rnd.randrange(1, 256)] * 10 + [rnd.randrange(1, 1 << 16)] * 5 + [0]))   # luma
    if r() < .5:    # target table scaling
        put('par', 0x7c4, '<3H', rnd.choice([1, 1, 0, 2]), rnd.choice([128, rnd.randrange(1 << 16), 0]), rnd.randrange(1 << 16))
        put('par', 0x7d4, '<15H', *[rnd.choice([128, rnd.randrange(1 << 16), 0]) for _ in range(15)])
    if r() < .3: put('par', 0x6c4, '<I', rnd.choice([0, 1, 2]))
    if r() < .5: put('par', 0x7a0, '<H', rnd.choice([0, 1, 2]))
    if r() < .5: put('par', 0x664, '<2I', rnd.getrandbits(32), rnd.getrandbits(32))
    if r() < .6: put('par', 0x75c, '<9H', *[rnd.choice([0, rnd.randrange(64), rnd.randrange(2048), rnd.randrange(1 << 16)]) for _ in range(9)])
    if r() < .6: put('par', 0x690, '<4I', rnd.choice([rnd.randrange(256), 255, 0xffffffff]), rnd.choice([0, rnd.randrange(1 << 20)]),
                     rnd.randrange(300), rnd.choice([0, rnd.randrange(1 << 20)]))
    if r() < .6: put('par', 0x7ac, '<4H', *[rnd.choice([rnd.randrange(4096), rnd.randrange(1 << 16)]) for _ in range(4)])
    if r() < .2: put('par', 0x6c0, '<I', rnd.choice([0, 1, 8, 12, 16, rnd.randrange(24), 0x1000a, rnd.randrange(64)]))
    if r() < .3: put('par', 0x168, '<Q', rnd.choice([0, rnd.getrandbits(20), rnd.getrandbits(40), rnd.getrandbits(64)]))
    if r() < .3: put('st', 0x2176, '<H', 0)
    if r() < .7: put('st', 0x2178, '<2H', rnd.choice([0, 0, 1, 1, 2]), rnd.choice([rnd.randrange(256), rnd.randrange(1 << 16)]))
    if r() < .5: put('st', 0x217e, '<H', rnd.choice([0, 1, 2, rnd.randrange(1 << 16)]))
    if r() < .5: put('st', 0, '<256I', *[rnd.randrange(1 << 14) for _ in range(256)])
    if r() < .3: put('st', 0x1dc0, '<2I', rnd.getrandbits(rnd.choice([8, 16, 32])), rnd.getrandbits(rnd.choice([8, 16, 32])))
    if r() < .3: put('cache', 0x501, '<B', rnd.choice([0, 1]))
    if r() < .5: put('cache', 0x50c, '<2B', rnd.choice([0, 9, 10, 100, 200, 201, 255]), rnd.choice([0, 1]))
    if r() < .5: put('cache', 0x560, '<31I', *[rnd.choice([0, 1, 1]) for _ in range(31)])
    if r() < .5:    # 0 entries: the vendor loops for 2^32 rounds, not a case
        put('cache', 0x600, '<I', rnd.choice([1, 2, 5, 20]))
        put('cache', 0x510, '<20I', *[rnd.getrandbits(rnd.choice([10, 24, 32])) for _ in range(20)])
    put('a3', 0, '<2I', *[rnd.choice([rnd.randrange(300), rnd.randrange(300), 40, 41, 42, rnd.getrandbits(32)]) for _ in range(2)])
    return bytes(b)


def part_tune(a, vd, eo, eb):
    """tisp_ae_tune on the recorded camera steps with mutated tuning and state: new == before in every word and
    stop reason and number of guard notes, and == vendor.  Where our guard noted a divide by zero (luma 0, zero
    tuning divisors; UNPREDICTABLE result on the vendor's CPU, ours gives 0) only new == before counts."""
    cov = Cover(eb, ['tisp_ae_tune']); rnd = random.Random(15391480)
    pres = [p for path in a.dumps for p, q in AT.recs(path) if AT.hdr(p)[0] == 0x39353241 and AT.hdr(q)[0] == 0x39353241]
    n = bad = same_v = stopped = div0 = vbad = 0; iv = io = ib = 0
    vd.e.hle['__div64_32'] = div64_32
    off = (D.K0 | D.LOW_PHYS) - AT.LOW
    for i in range(a.tune):
        pre = tune_mutation(rnd, pres[i % len(pres)])
        for e in (eo, eb): e.write(e.addr('vae_faults'), b'\0' * 4)
        o, ni, stop = D.tune_step(eo, pre); ob, nb, stopb = D.tune_step(eb, pre)
        fo, fb = (struct.unpack('<I', e.read(e.addr('vae_faults'), 4))[0] for e in (eo, eb))
        n += 1
        if stop or stopb: stopped += 1
        if o != ob or stop != stopb or fo != fb:
            bad += 1
            if bad <= 6: print('tune case %d: new != before (stop %s/%s, blocks %s)' % (i, stop, stopb, [k for k in o if o[k] != ob[k]]))
            continue
        if stop: continue
        if fb: div0 += 1; continue
        r, vo, _, _ = vd.run(pre)
        eq = not r.stop
        if r.stop and a.verbose: print('tune case %d: vendor stop %s' % (i, r.stop))
        for k in o:
            for w in range(0, len(o[k]) - 3, 4):
                x, y = struct.unpack_from('<I', o[k], w)[0], struct.unpack_from('<I', vo[k], w)[0]
                if x != y and x != ((y + off) & M32):
                    eq = False
                    if a.verbose: print('tune case %d: vendor differs at %s+0x%x: ours %#x vendor %#x (luma %d)' % (i, k, w, x, y, AT.hdr(pre)[4]))
                    break
            if not eq: break
        if eq: same_v += 1; iv += r.insns; io += ni; ib += nb
        else: vbad += 1
    hit, total = cov.report()['tisp_ae_tune']
    print('tune: %d mutated steps, %d differ (new vs before), %d stopped; %d == vendor, %d != vendor, %d with a guard note (vendor divides by zero)'
          % (n, bad, stopped, same_v, vbad, div0))
    if same_v: print('tune: insns/step on the vendor-equal cases: vendor %d, before %d, after %d' % (iv // same_v, ib // same_v, io // same_v))
    print('cover tisp_ae_tune (mutated steps)        %4d of %4d instructions of the previous body' % (hit, total))
    return bad or vbad or stopped or not same_v


ALGO_FN = ['tisp_ae_algo_handle'] + sorted(AT.SCM_FN.values())
SCM_SHORT = {344: 'sensor_alloc_digital_gain_short', 384: 'sensor_set_digital_gain_short'}
STUBS = 0x1f000         # sensor driver stand-ins (LOW +): code = value >> s, realized value = code << s
ALGO_U = 0x1e000        # the ioctl block of the custom AE library


def sensor_stub(e, at, s):
    """sensor driver stand-in at address at: code = value >> s, realized value = code << s.  The shift is a data word
    behind the code: the code bytes never change (the emulator keeps translated code of an address, a rewritten stub
    ran with the shift of an earlier case)."""
    d = at + 28      # lui t1,hi(d); lw t1,lo(d)(t1); srlv t0,a0,t1; sw t0,0(a2); sllv v0,t0,t1; jr ra; nop; .word s
    e.write(at, struct.pack('<8I', 0x3c090000 | (((d + 0x8000) >> 16) & 0xffff), 0x8d290000 | (d & 0xffff), 0x01244006, 0xacc80000,
                            0x01281004, 0x03e00008, 0, s))


def algo_hooks(e, vendor):
    """capture tisp_event_push (channel, id, two argument words) and, in the vendor module, the ISP register writes"""
    if getattr(e, 'k_algo', 0): return
    e.k_algo = 1; e.events = []
    def ev(uc, addr, size, ud):
        a1 = e.get_reg(UC_MIPS_REG_A1); w = struct.unpack('<12I', e.read(a1, 48))
        e.events.append((e.get_reg(UC_MIPS_REG_A0), w[2], w[4], w[5]))
        e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
    a = e.addr('tisp_event_push'); e.uc.hook_add(UC_HOOK_CODE, ev, begin=a, end=a)
    if vendor:
        e.regs = []
        def rw(uc, addr, size, ud):
            e.regs.append((e.get_reg(UC_MIPS_REG_A0), e.get_reg(UC_MIPS_REG_A1)))
            e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
        def rr(uc, addr, size, ud):
            e.set_reg(UC_MIPS_REG_V0, 0); e.set_reg(UC_MIPS_REG_PC, e.get_reg(UC_MIPS_REG_RA))
        a = e.addr('system_reg_write'); e.uc.hook_add(UC_HOOK_CODE, rw, begin=a, end=a)
        a = e.addr('system_reg_read'); e.uc.hook_add(UC_HOOK_CODE, rr, begin=a, end=a)


def algo_seq(rnd, k):
    """one sequence: sensor stand-ins, WDR word, steps (8 words of the library each; values repeat so that the
    'unchanged, no event' branches run)"""
    kind = ('plain', 'wdr', 'plain', 'wdr', 'no-it-fn', 'wdr-no-it-fn', 'wdr-no-dgain-short-fn', 'no-again-fn')[k % 8]
    sh = {196: rnd.choice([0, 8, 12]), 200: rnd.choice([0, 8, 12]), 204: rnd.choice([0, 10, 16]), 208: rnd.choice([0, 10, 16]),
          212: rnd.choice([0, 1, 3]), 216: rnd.choice([0, 1, 2])}
    null = {'no-it-fn': [212], 'wdr-no-it-fn': [212], 'wdr-no-dgain-short-fn': [208], 'no-again-fn': [196]}.get(kind, [])
    def gain():
        r = rnd.random()
        return rnd.getrandbits(32) if r < .03 else rnd.randrange(1, 1024) if r < .08 else rnd.choice([1024, rnd.randrange(1024, 65536), rnd.randrange(1024, 1 << 20)])
    def lines(): return rnd.choice([rnd.randrange(8, 3000), rnd.randrange(8, 65536), rnd.getrandbits(32) | 8])
    steps = []; cur = None
    for i in range(8):
        if cur is None or rnd.random() < .6:
            cur = [lines(), gain(), gain(), gain(), lines(), gain(), gain(), gain()]
        elif rnd.random() < .5:
            cur = list(cur); cur[rnd.randrange(8)] = gain()
        wdr = 1 if kind.startswith('wdr') else rnd.choice([0, 0, 2, rnd.getrandbits(32) & ~1 | 2])
        steps.append((tuple(cur), wdr))
    return kind, sh, null, steps, (k // 8) % 2      # channel: both AE channels share the recorded state


def algo_run(e, pre, seq, vendor):
    kind, sh, null, steps, ch = seq
    if vendor:
        h, bl = vend_state(e, pre); L = AT.LAY; low = AT.LOW; pfx = ''
        scm = bytearray(AT.blk(pre, 'scm'))
        for o, n in list(AT.SCM_FN.items()) + list(SCM_SHORT.items()): struct.pack_into('<I', scm, o, e.addr(n))
        e.write(e.addr('sensor_ctrl_main'), bytes(scm))
        e.write(low + D.CORE, b'\0' * 0x6000)
        for c in range(2): e.write(low + D.CORE + c * 96 + 360, struct.pack('<I', low + D.SENS))
        e.write(e.addr('g_ispcore'), struct.pack('<I', low + D.CORE))
        for k, n in enumerate(('gib_info', 'blc_info')):
            e.write(e.addr(n), struct.pack('<2I', low + 0x16000 + 0x2000 * k, low + 0x16000 + 0x2000 * k))
    else:
        h, bl = D.load_state(e, pre); L = D.LAY0; low = K0 | D.LOW_PHYS; pfx = 'vae_'
        scm = e.addr('sensor_ctrl_main_storage')
        for o, n in SCM_SHORT.items(): e.write(scm + o, struct.pack('<I', e.addr(n)))    # the driver's own (sensor_init), not part of the translation
        e.write(e.addr('t41_vae_events'), struct.pack('<I', 0xffffffff)); e.write(e.addr('vae_faults'), b'\0' * 4)
    algo_hooks(e, vendor)
    for k, o in enumerate(sorted(sh)):
        sensor_stub(e, low + STUBS + 32 * k, sh[o])
        e.write(low + D.SENS + o, struct.pack('<I', 0 if o in null else low + STUBS + 32 * k))
    ta = [pfx + n for n in ('ta_custom_again', 'ta_custom_ev', 'ta_custom_ev_short', 'ta_custom_tgain', 'ta_custom_tgain_short')]
    for n in ta: e.write(e.addr(n), b'\0' * 8)
    info, cch = pfx + 'ae_info' if vendor else 'ae_info', 'ae_cache'
    e.write(e.addr('ae_info') + 4 * ch, e.read(e.addr('ae_info') + 4 * h[3], 4)); e.write(e.addr(cch) + 4 * ch, e.read(e.addr(cch) + 4 * h[3], 4))
    out = []; ins = 0
    for words, wdr in steps:
        e.write(L['info'] + 12, struct.pack('<I', wdr))
        e.write(low + ALGO_U, struct.pack('<12I', 0, ch, 0, 0, *words))
        e.events.clear(); e.regs.clear()
        if vendor:
            r = e.call('tisp_ae_algo_handle', ch, low + ALGO_U); stop, n, f = r.stop, r.insns, 0
        else:
            _, _, n, stop = e.kcall('vae_tisp_ae_algo_handle', ch, low + ALGO_U, 0, 0, CSP)
            f = struct.unpack('<I', e.read(e.addr('vae_faults'), 4))[0]
        ins += n
        out.append((stop, f, list(e.events), list(e.regs), {k: e.read(L[k], len(v)) for k, v in bl.items()},
                    e.read(low + D.CORE, 0x1000), e.read(low + D.SENS, 0x1000), e.read(low + 0x16000, 0x4000),
                    b''.join(e.read(e.addr(n), 8) for n in ta), e.read(low + ALGO_U, 48)))
        if stop: break
    return out, ins


def algo_same(x, y, off):
    """two step results; off: address difference of the two layouts (pointer words may differ by it)"""
    def eqb(p, q):
        if p == q: return True
        if not isinstance(p, bytes) or len(p) != len(q): return False
        for w in range(0, len(p) - 3, 4):
            a, b = struct.unpack_from('<I', p, w)[0], struct.unpack_from('<I', q, w)[0]
            if a != b and a != ((b + off) & M32): return False
        return True
    if x[0] != y[0] or x[2] != y[2] or x[3] != y[3]: return False
    return all(eqb(x[4][k], y[4][k]) for k in x[4]) and all(eqb(x[i], y[i]) for i in range(5, 10))


def part_algo(a, ve, eo, eb):
    """tisp_ae_algo_handle with the sensor_ctrl_main callbacks, sequences of 8 library answers (state carried), in the
    vendor module, BASE_O and NEW_O: events, ISP register writes, AE blocks, sensor block, change records, gib / blc
    blocks and the ta_custom_* words must be equal after every step; the channel changes every 8 sequences.  The sensor driver is a stand-in that rounds.
    sensor_ctrl_main + 344 / + 384 (short digital gain) are not part of the translation: the driver's own functions
    (sensor_init) in both objects."""
    pre = next(p for p, q in AT.recs(a.dumps[0]) if AT.hdr(p)[0] == 0x39353241)
    rnd = random.Random(5391480); cov = Cover(eb, ALGO_FN)
    off = (K0 | D.LOW_PHYS) - AT.LOW
    n = bad = vsame = vbad = vguard = 0; ins = {'vendor': 0, 'new': 0, 'base': 0}; nev = set(); nst = 0; vsteps = 0; bykind = {}; stopped = 0
    for k in range(a.algo):
        seq = algo_seq(rnd, k); kind = seq[0]; wdr = kind.startswith('wdr')
        on, i_n = algo_run(eo, pre, seq, False)
        ob, i_b = algo_run(eb, pre, seq, False)
        n += 1
        if any(x[0] for x in on + ob): stopped += 1
        if len(on) != len(ob) or any(not algo_same(x, y, 0) or x[1] != y[1] for x, y in zip(on, ob)):
            bad += 1
            if bad <= 6:
                i = next((i for i, (x, y) in enumerate(zip(on, ob)) if not algo_same(x, y, 0) or x[1] != y[1]), -1)
                print('algo seq %d (%s) step %d: new != before; events %s / %s' % (k, kind, i, on[i][2] if i >= 0 else '', ob[i][2] if i >= 0 else ''))
            continue
        for x in on: nev |= {e[1] for e in x[2]}
        if kind == 'no-again-fn': vguard += 1; continue       # the vendor jumps to address 0
        ov, i_v = algo_run(ve, pre, seq, True)
        clean = next((i for i, x in enumerate(on) if x[1]), len(on))     # steps before the first guard note
        guard = clean < len(on)
        eq = len(on) == len(ov) and all(algo_same(x, y, off) for x, y in zip(on[:clean], ov[:clean]))
        if eq: vsteps += clean; bykind[kind] = bykind.get(kind, 0) + clean
        if eq and not guard:
            vsame += 1; nst += len(on); ins['vendor'] += i_v; ins['new'] += i_n; ins['base'] += i_b
        elif guard and eq: vguard += 1
        else:
            vbad += 1
            if vbad <= 6:
                i = next((i for i, (x, y) in enumerate(zip(on[:clean], ov[:clean])) if not algo_same(x, y, off)), -1)
                d = [j for j in (0, 2, 3, 5, 6, 7, 8, 9) if i >= 0 and x_ne(on[i][j], ov[i][j], off)] if i >= 0 else []
                print('algo seq %d (%s) step %d: new != vendor in %s; events %s / %s' % (k, kind, i, d, on[i][2] if i >= 0 else '', ov[i][2] if i >= 0 else ''))
    print('algo: tisp_ae_algo_handle %d sequences of 8 steps, %d differ (new vs before), %d stopped; %d == vendor, %d != vendor, %d with a guard note '
          '(vendor divides by zero / jumps to 0; vendor-equal before it); event ids seen %s' % (n, bad, stopped, vsame, vbad, vguard, sorted(nev)))
    print('algo: steps == vendor (up to the first guard note of a sequence): %d; per kind %s' % (vsteps, sorted(bykind.items())))
    if nst: print('algo: insns/step on the vendor-equal sequences: vendor %d, before %d, after %d' % (ins['vendor'] // nst, ins['base'] // nst, ins['new'] // nst))
    for nm in ('sensor_start_changes', 'sensor_end_changes'):      # empty in the vendor module and in both objects
        r = [e.kcall('vae_' + nm, 1, 2, 3, 4, CSP)[3] for e in (eo, eb)] + [ve.call(nm, 1, 2).stop]
        if any(r): bad += 1; print('algo %s: stop %s' % (nm, r))
    rep = cov.report()
    for nm, (hit, total) in rep.items(): print('cover %-34s %4d of %4d instructions of the previous body (algo sequences)' % (nm, hit, total))
    return bad or vbad or stopped or not vsame, {nm for nm, (hit, total) in rep.items() if hit or not total}


def x_ne(p, q, off):
    if isinstance(p, bytes) and isinstance(q, bytes) and len(p) == len(q):
        return any(struct.unpack_from('<I', p, w)[0] not in (struct.unpack_from('<I', q, w)[0], (struct.unpack_from('<I', q, w)[0] + off) & M32) for w in range(0, len(p) - 3, 4))
    return p != q


EXPO_FN = ['tisp_blc_ae_write_dgain', 'tisp_gib_ae_write_dgain', 'tisp_set_sensor_analog_gain', 'tisp_set_sensor_short_analog_gain',
           'tisp_set_ae_long_ag', 'tisp_set_ae_short_ag', 'tisp_ae_long_set_sensor_integration_time',
           'tisp_ae_short_set_sensor_integration_time', 'tisp_ae_fps_calc_max_exp', 'tisp_ae_max_exp_calc_fps', 'tisp_set_ae_sensor_fps',
           'tisp_ae_long_ev_alloc', 'tisp_ae_short_ev_alloc', 'tisp_ae_clac_deflicker_cfg']
FPS_STUB = STUBS + 0x400    # stand-in for sensor_ctrl_main + 420 (sensor_set_fps): returns at once, the call is recorded


def expo_case(rnd):
    def gain(): return rnd.choice([1024, rnd.randrange(1024, 65536), rnd.randrange(1024, 1 << 20), rnd.randrange(1, 1024), rnd.getrandbits(32)])
    def dg(): return rnd.choice([0, 1024, rnd.randrange(1 << 12), rnd.randrange(1 << 16), rnd.randrange(1 << 20), rnd.getrandbits(32)])
    ag, ags = gain(), gain(); pos = rnd.choice([10, 10, 10, 8, 16, 0, 0x1000a])
    fps = rnd.choice([25 << 10, rnd.randrange(1, 120 << 10), rnd.getrandbits(32)]); lo, hi = sorted([rnd.randrange(1, 60 << 10), rnd.randrange(1, 60 << 10)])
    if rnd.random() < .2: lo, hi = hi, lo
    cl = hi if hi < fps else lo if fps < lo else fps
    code = ((((cl << 1) & M32) >> (pos & 31)) << 16) + 2 & M32
    return dict(
        pokes=[('cache', 0x240, '<4I', (rnd.choice([rnd.randrange(1 << 16), rnd.getrandbits(32)]), ag, rnd.getrandbits(32), gain())),
               ('cache', 0x250, '<4I', (rnd.choice([rnd.randrange(1 << 16), rnd.getrandbits(32)]), ags, rnd.getrandbits(32), gain())),
               ('cache', 0x270, '<I', rnd.randrange(4000)), ('cache', 0x27c, '<I', rnd.choice([1024, gain(), M32])),
               ('cache', 0x29c, '<I', rnd.choice([1024, gain(), M32])),
               ('cache', 0x4ec, '<3I', (rnd.choice([25 << 10, rnd.randrange(1, 120 << 10), rnd.getrandbits(32)]), lo, hi)),
               ('cache', 0x4fb, '<B', rnd.choice([0, 0, 0, 1])), ('cache', 0x4ff, '<B', rnd.choice([0, 0, 0, 1])), ('cache', 0x500, '<B', rnd.choice([0, 0, 0, 0, 1])),
               ('st', 0x1dc4, '<I', rnd.choice([ag, ag, gain()])), ('st', 0x1dd4, '<I', rnd.choice([ags, ags, gain()])),
               ('st', 0x216a, '<H', rnd.choice([rnd.randrange(100, 3000), rnd.randrange(1 << 16)])),
               ('par', 0x678, '<I', fps), ('par', 0x6c4, '<I', rnd.choice([0, 1, 1, 1, 2])), ('par', 0x6c0, '<I', pos),
               # delay lines of the applied exposure (tisp_ae_long_ev_alloc / short): delay up to 30 runs one line into the next
               ('par', 0x670, '<I', rnd.choice([0, 1, 2, 2, 3, 5, 9, 12, 30]) | rnd.choice([0, 0, 0x10000, 0x7fff0000])),
               ('par', 0x4c6, '<2H', (rnd.choice([0, 16, 64, rnd.randrange(1 << 16)]), rnd.choice([0, 1, 1, 2]))),
               ('par', 0x168, '<Q', rnd.getrandbits(rnd.choice([20, 40, 64]))),
               ('cache', 0, '<144I', tuple(rnd.getrandbits(rnd.choice([12, 20, 32])) for _ in range(144))),
               ('cache', 0x680, '<2B', (rnd.choice([0, 0, 3]), rnd.choice([0, 0, 2]))),
               ('st', 0x2178, '<H', rnd.choice([0, 0, 1])), ('cache', 0x501, '<B', rnd.choice([0, 1])),
               ('info', 12, '<I', rnd.choice([0, 1, 1, 2])), ('par', 0x674, '<I', rnd.choice([50, 60, 50, 0, rnd.randrange(1, 400), rnd.getrandbits(32)]))],
        margin=rnd.randrange(3000), par_fps=rnd.choice([code, code, 0, rnd.getrandbits(32)]),
        blc=(dg(), dg()), gib=(dg(), rnd.choice([0, 1, 255])),
        sh={196: rnd.choice([0, 8, 12]), 200: rnd.choice([0, 8, 12])},
        calls=[('tisp_blc_ae_write_dgain', (rnd.randrange(2), dg(), dg()), (dg(),)), ('tisp_gib_ae_write_dgain', (dg(), dg(), dg()), (dg(),)),
               ('tisp_set_ae_long_ag', (), ()), ('tisp_set_ae_short_ag', (), ()), ('tisp_ae_long_set_sensor_integration_time', (), ()),
               ('tisp_ae_short_set_sensor_integration_time', (), ()),
               ('tisp_ae_fps_calc_max_exp', (rnd.choice([25 << 10, rnd.randrange(1, 120 << 10), rnd.getrandbits(32), 0]),), ()),
               ('tisp_ae_max_exp_calc_fps', (rnd.choice([rnd.randrange(8000), rnd.getrandbits(32)]),), ()), ('tisp_set_ae_sensor_fps', (), ()),
               ('tisp_ae_long_ev_alloc', (), ()), ('tisp_ae_long_ev_alloc', (), ()), ('tisp_ae_short_ev_alloc', (), ()), ('tisp_ae_short_ev_alloc', (), ()),
               ('tisp_ae_clac_deflicker_cfg', (), ())])


def expo_run(e, pre, case, vendor):
    if vendor:
        h, bl = vend_state(e, pre); L = AT.LAY; low = AT.LOW; scm_n, par_n = 'sensor_ctrl_main', 'tisp_par_info'
        scm = bytearray(AT.blk(pre, 'scm'))
        for o, n in list(AT.SCM_FN.items()) + list(SCM_SHORT.items()): struct.pack_into('<I', scm, o, e.addr(n))
        e.write(e.addr(scm_n), bytes(scm))
        e.write(low + D.CORE, b'\0' * 0x6000)
        for c in range(2): e.write(low + D.CORE + c * 96 + 360, struct.pack('<I', low + D.SENS))
        e.write(e.addr('g_ispcore'), struct.pack('<I', low + D.CORE))
        for k, n in enumerate(('gib_info', 'blc_info')):
            e.write(e.addr(n), struct.pack('<2I', low + 0x16000 + 0x2000 * k, low + 0x16000 + 0x2000 * k))
    else:
        h, bl = D.load_state(e, pre); L = D.LAY0; low = K0 | D.LOW_PHYS; scm_n, par_n = 'sensor_ctrl_main_storage', 'tisp_par_info_storage'
        for o, n in SCM_SHORT.items(): e.write(e.addr(scm_n) + o, struct.pack('<I', e.addr(n)))
        e.write(e.addr('vae_faults'), b'\0' * 4); e.write(e.addr('t41_vae_events'), struct.pack('<I', 0xffffffff))
    algo_hooks(e, vendor)
    if not getattr(e, 'k_fps', 0):
        e.k_fps = 1
        def hk(uc, addr, size, ud):
            e.events.append(('fps', e.get_reg(UC_MIPS_REG_A0), struct.unpack('<I', e.read(e.get_reg(UC_MIPS_REG_A1) + 12, 4))[0]))
        e.uc.hook_add(UC_HOOK_CODE, hk, begin=low + FPS_STUB, end=low + FPS_STUB)
    e.write(low + FPS_STUB, struct.pack('<2I', 0x03e00008, 0))
    ch = h[3]
    e.write(e.addr(scm_n) + 420, struct.pack('<I', low + FPS_STUB)); e.write(e.addr(scm_n) + ch * 108 + 52, struct.pack('<I', case['margin']))
    e.write(e.addr(par_n), b'\0' * 504); e.write(e.addr(par_n) + ch * 160 + 48, struct.pack('<I', case['par_fps']))
    for k, o in enumerate(sorted(case['sh'])):
        sensor_stub(e, low + STUBS + 32 * k, case['sh'][o]); e.write(low + D.SENS + o, struct.pack('<I', low + STUBS + 32 * k))
    e.write(low + ALGO_U, b'\0' * 48)
    hist_n = ('tisp_ae_hist', 'tisp_ae_hist_last', 'ae_api_tmp') if vendor else ('vae_tisp_ae_hist', 'tisp_ae_hist_last', 'ae_api_tmp_storage')
    ext = {'hist': e.addr(hist_n[0]), 'hist_last': e.addr(hist_n[1]), 'scm': e.addr(scm_n) + ch * 108, 'tpi': e.addr(par_n) + ch * 160}
    for blk, off, fmt, val in case['pokes']:
        e.write((ext[blk] if blk in ext else L[blk]) + off, struct.pack(fmt, *(val if isinstance(val, tuple) else (val,))))
    blc, gib = low + 0x18000, low + 0x16000
    e.write(blc + 12, struct.pack('<I', case['blc'][0])); e.write(blc + 44, struct.pack('<I', case['blc'][1]))
    e.write(gib + 16, struct.pack('<I', case['gib'][0])); e.write(gib + 41, bytes([case['gib'][1]]))
    out = []; ins = {}
    for name, regs, stack in case['calls']:
        e.events.clear(); e.regs.clear()
        stack = [low + ALGO_U + x[1] if isinstance(x, tuple) else x for x in stack]      # ('out', n): result words
        if regs == 'SCM':       # sensor_ctrl_main by value: words 0..2 in a1..a3, the rest on the stack
            w = struct.unpack('<106I', e.read(e.addr(scm_n), 424)); regs, stack = w[:3], w[3:]
        if vendor:
            r = e.call(name, ch, *regs, stack_args=stack); stop, n, f, v0 = r.stop, r.insns, 0, r.v0
        else:
            for k, w in enumerate(stack): e.write(CSP + 16 + 4 * k, struct.pack('<I', w))
            v0, _, n, stop = e.kcall('vae_' + name, *([ch] + list(regs) + [0] * (3 - len(regs))), CSP)
            f = struct.unpack('<I', e.read(e.addr('vae_faults'), 4))[0]
        ins[name] = n
        out.append((stop, f, list(e.events), list(e.regs), {k: e.read(L[k], len(v)) for k, v in bl.items()},
                    e.read(low + D.CORE, 0x1000), e.read(low + D.SENS, 0x1000), e.read(e.addr(par_n), 504),
                    v0 if 'calc_' in name else 0, e.read(low + ALGO_U, 16) + (e.read(ext['hist'], 2104) + e.read(ext['hist_last'], 2104) + e.read(e.addr(hist_n[2]), 900) if case.get('hist') else b'')))
        if stop: break
    return out, ins


def part_expo(a, ve, eo, eb):
    """The digital gain writers (ISP registers), the analog gain / integration time setters with the sensor_ctrl_main
    callbacks, the frame rate helpers and tisp_ae_long_ev_alloc / tisp_ae_short_ev_alloc (delay lines, events; twice
    each): N random states, 13 calls each (state carried), vendor / BASE_O / NEW_O:
    return values of the two calculators, ISP register writes, callback calls, AE blocks, sensor block, change
    records and tisp_par_info equal after every call.  After a guard note (divide by zero) only BASE_O / NEW_O count."""
    pre = next(p for p, q in AT.recs(a.dumps[0]) if AT.hdr(p)[0] == 0x39353241)
    rnd = random.Random(15395); cov = Cover(eb, EXPO_FN); off = (K0 | D.LOW_PHYS) - AT.LOW
    n = bad = stopped = vbad = 0; calls = {}; ins = {}; fpsc = 0; ranges = set()
    for k in range(a.expo):
        case = expo_case(rnd)
        on, i_n = expo_run(eo, pre, case, False); ob, i_b = expo_run(eb, pre, case, False); n += 1
        if any(x[0] for x in on + ob): stopped += 1
        if len(on) != len(ob) or any(not algo_same(x, y, 0) or x[1] != y[1] for x, y in zip(on, ob)):
            bad += 1
            if bad <= 6:
                i = next((i for i, (x, y) in enumerate(zip(on, ob)) if not algo_same(x, y, 0) or x[1] != y[1]), -1)
                d = [j for j in (0, 1, 2, 3, 5, 6, 7, 8) if i >= 0 and x_ne(on[i][j], ob[i][j], 0)] + [b for b in (on[i][4] if i >= 0 else {}) if on[i][4][b] != ob[i][4][b]]
                w = [(b, o, on[i][4][b][o:o + 4].hex(), ob[i][4][b][o:o + 4].hex()) for b in d if isinstance(b, str) for o in range(0, len(on[i][4][b]), 4) if on[i][4][b][o:o + 4] != ob[i][4][b][o:o + 4]][:4]
                ov, _ = expo_run(ve, pre, case, True)
                who = 'vendor == new' if i < len(ov) and algo_same(on[i], ov[i], off) else 'vendor == before' if i < len(ov) and algo_same(ob[i], ov[i], off) else 'vendor differs from both'
                print('expo case %d call %d %s: new != before (%s) in %s %s %s' % (k, i, case['calls'][i][0] if i >= 0 else '?', who, d, w, [(on[i][j], ob[i][j]) for j in d if j in (0, 1, 2, 3, 8)][:2]))
                if a.verbose and i >= 0: print('   pokes', [(b, hex(o), v) for b, o, f, v in case['pokes'] if b != 'cache' or o], 'faults', on[i][1], ob[i][1], 'vendor cache', [(o, ov[i][4]['cache'][o:o + 4].hex()) for o in (368, 488, 528, 592, 596, 604)] if i < len(ov) else '')
            continue
        ov, i_v = expo_run(ve, pre, case, True)
        for i, (name, _, _) in enumerate(case['calls']):
            if i >= len(on): break
            fpsc += sum(1 for ev in on[i][2] if ev[0] == 'fps'); ranges |= {v for r, v in on[i][3] if r in (0x202c, 0x2038, 0x803c)}
            if on[i][1] != (on[i - 1][1] if i else 0): break          # guard note in this call: the vendor divides by zero
            if i >= len(ov) or not algo_same(on[i], ov[i], off):
                vbad += 1
                if vbad <= 6:
                    d = [j for j in (0, 2, 3, 5, 6, 7, 8) if i < len(ov) and x_ne(on[i][j], ov[i][j], off)]
                    print('expo case %d call %s: new != vendor in %s %s' % (k, name, d, [(on[i][j], ov[i][j]) for j in d if j in (0, 2, 3, 8)][:2]))
                    if a.verbose: print('   words', [(j, o, on[i][j][o:o + 4].hex(), ov[i][j][o:o + 4].hex()) for j in d if j in (5, 6, 7) for o in range(0, len(on[i][j]), 4) if on[i][j][o:o + 4] != ov[i][j][o:o + 4]][:8], [p for p in case['pokes'] if p[1] in (0x240, 0x250)], case['sh'])
                break
            calls[name] = calls.get(name, 0) + 1
            t = ins.setdefault(name, [0, 0, 0]); t[0] += i_v[name]; t[1] += i_b[name]; t[2] += i_n[name]
    print('expo: %d states, %d differ (new vs before), %d stopped, %d != vendor; sensor_set_fps calls %d, dgain ranges seen %s' % (n, bad, stopped, vbad, fpsc, sorted(ranges)))
    for name in EXPO_FN:
        if name in calls: print('expo %-42s %4d calls == vendor; insns/call vendor %d, before %d, after %d' % ((name, calls[name]) + tuple(t // calls[name] for t in ins[name])))
    for v in (0, 1, 2):          # tisp_ae_algo_deinit_internal: only a 1 is cleared
        r = []
        for e, sym, fn in ((ve, 'ta_custom_en', None), (eo, 'vae_ta_custom_en', 1), (eb, 'vae_ta_custom_en', 1)):
            e.write(e.addr(sym), struct.pack('<2I', v, 7 - v))
            if fn: e.kcall('vae_tisp_ae_algo_deinit_internal', 0, 0, 0, 0, CSP); e.kcall('vae_tisp_ae_algo_deinit_internal', 1, 0, 0, 0, CSP)
            else: e.call('tisp_ae_algo_deinit_internal', 0); e.call('tisp_ae_algo_deinit_internal', 1)
            r.append(e.read(e.addr(sym), 8)); e.write(e.addr(sym), b'\0' * 8)
        if not r[0] == r[1] == r[2]: bad += 1; print('expo tisp_ae_algo_deinit_internal value %d: %s' % (v, [x.hex() for x in r]))
    rep = cov.report()
    for nm, (hit, total) in rep.items(): print('cover %-34s %4d of %4d instructions of the previous body (expo states)' % (nm, hit, total))
    ok = all(calls.get(nm, 0) for nm in EXPO_FN if 'sensor_analog' not in nm and 'sensor_short_analog' not in nm)
    return bad or vbad or stopped or not ok, {nm for nm, (hit, total) in rep.items() if hit} | {'tisp_ae_algo_deinit_internal'}


PAR_FN = ['tisp_ae_short_expt', 'tisp_ae_sensor_par_ctrls_update', 'tisp_ae_short_sensor_par_ctrls_update', 'tisp_ae_par_calc', 'tisp_ae_par_update_trig']


def par_case(rnd):
    """an expo state plus sensor limits, user limits, frame rates and exposure list; 1 state in 7 may hold zero
    divisors (the vendor divides by zero there: guard note, compared up to it)"""
    c = expo_case(rnd); dirty = rnd.random() < .15
    def gain(): return rnd.choice([1024, rnd.randrange(1024, 65536), rnd.randrange(1024, 1 << 20), rnd.randrange(1, 1024), rnd.getrandbits(32)])
    def lg(): return rnd.choice([0, 0x40000, rnd.randrange(1 << 20), rnd.randrange(1 << 20), rnd.getrandbits(32)])
    def it(): return rnd.choice([1, 2, 4, rnd.randrange(100), rnd.randrange(100, 5000), rnd.randrange(100, 5000), rnd.getrandbits(32)])
    def code():
        num, den = rnd.choice([25, 15, 5, rnd.randrange(1, 121), rnd.randrange(1, 1 << 16)]), rnd.choice([1, 1, 2, rnd.randrange(1, 4), rnd.randrange(1, 1 << 16) if dirty else 1])
        if dirty and rnd.random() < .3: num = 0
        if dirty and rnd.random() < .3: den = 0
        return num << 16 | den
    def lim(i): return (it(), gain(), gain(), gain())[i] if rnd.random() < .8 else rnd.getrandbits(32)
    lst = []
    for i in range(15):
        lst += [rnd.choice([rnd.randrange(100, 40000), rnd.randrange(100, 40000), rnd.randrange(1, 1000000)]), gain(), gain(), rnd.getrandbits(32)]
        if dirty and rnd.random() < .2: lst[-4] = rnd.choice([0, rnd.getrandbits(32)])   # 0 or above a second: frame rate 0
    if rnd.random() < .5:           # the list ends early: the same entry up to the end
        k = rnd.randrange(15)
        for i in range(k + 1, 15): lst[4 * i:4 * i + 3] = lst[4 * k:4 * k + 3]
    hz = rnd.choice([50, 60, 50, rnd.randrange(1, 400)]) if not dirty else rnd.choice([0, 50, rnd.getrandbits(32)])
    c['pokes'] = [p for p in c['pokes'] if not (p[0] == 'par' and p[1] in (0x6c0, 0x674))] + [('par', 0x674, '<I', hz),
        ('par', 0x6c0, '<I', rnd.choice([10, 10, 10, 10, 8, 12, 16, 0, 0x1000a])),
        ('scm', 40, '<4I', (lg(), lg(), it(), it())), ('scm', 88, '<4I', (it(), it(), lg(), lg())),
        ('tpi', 48, '<3I', (code(), code(), code())), ('tpi', 72, '<2H', (rnd.getrandbits(16), rnd.choice([rnd.randrange(100, 3000), rnd.getrandbits(16)]))),
        ('par', 0x1b8, '<16I', tuple(lim(i % 4) for i in range(16))), ('par', 0x4da, '<16B', tuple(rnd.choice([0, 1, 1, 2]) for _ in range(16))),
        ('par', 0x6c8, '<I', rnd.choice([0, 0, 0, 1])), ('par', 0x258, '<60I', tuple(lst)),
        ('par', 0x384, '<64I', tuple(rnd.getrandbits(32) for _ in range(64))), ('par', 0x67c, '<2I', (code(), code())),
        ('st', 0x2609, '<9B', tuple(rnd.choice([0, 1]) for _ in range(9))), ('st', 0x21a0, '<8I', tuple(rnd.choice([gain(), rnd.randrange(1 << 16)]) for _ in range(8)))]
    bits = rnd.choice([12, 20, 28, 40]); xs = [rnd.getrandbits(bits) for _ in range(15)]
    if rnd.random() < .85: xs.sort()
    c['pokes'] += [('par', 0, '<15Q', tuple(rnd.choice([0, rnd.getrandbits(10), rnd.getrandbits(bits), rnd.getrandbits(bits), rnd.getrandbits(64)]) for _ in range(15))),
                   ('par', 0x78, '<15Q', tuple(xs)), ('par', 0x4c4, '<H', rnd.choice([0, 0, 1, 7])),
                   ('par', 0x7c4, '<H', rnd.choice([0, 1, 1, 2])), ('par', 0x7ca, '<H', rnd.choice([128, 64, rnd.getrandbits(16)]))]
    c['calls'] = [('tisp_ae_short_expt', (), ()), ('tisp_ae_sensor_par_ctrls_update', 'SCM', ()), ('tisp_ae_short_sensor_par_ctrls_update', 'SCM', ()), ('tisp_ae_par_calc', (), ()),
                  ('tisp_ae_par_update_trig', (), ()), ('tisp_ae_par_update_trig', (), ())]
    return c


def part_par(a, ve, eo, eb):
    return part_cases(a, ve, eo, eb, 'par', a.par, par_case, PAR_FN, 7153907)


ALLOC_FN = ['tisp_ae_ev_alloc_calc', 'tisp_ae_short_ev_alloc_calc']


def alloc_case(rnd):
    """tisp_ae_ev_alloc_calc and tisp_ae_short_ev_alloc_calc: limits, keep flags (fixed time / gains), anti-flicker table, 6 + 5 exposure values per
    state.  deflick_n == 0 only where the vendor's period search does not run (it starts at entry 65535 there:
    outside every block).  1 state in 8 may hold zero limits (divide by zero: guard note)."""
    c = expo_case(rnd); dirty = rnd.random() < .12
    def gain(lo=1024): return rnd.choice([lo, lo, rnd.randrange(lo, 65536), rnd.randrange(lo, 1 << 20)])
    pos = rnd.choice([10, 10, 10, 10, 8, 12, 16, 0])
    n = rnd.choice([rnd.randrange(1, 20), rnd.randrange(1, 120), 0 if rnd.random() < .3 else 3])
    p = rnd.randrange(50, 400); per = [(p * (i + 1)) & 0xffff for i in range(n + 1)]; per += [per[-1]] * (120 - len(per))
    if rnd.random() < .1: per = [rnd.getrandbits(16) for _ in range(120)]
    min_it = rnd.choice([1, 2, 4, rnd.randrange(1, 50), rnd.randrange(8, 50)]); max_it = rnd.choice([rnd.randrange(100, 5000), rnd.randrange(100, 5000), rnd.randrange(1, 100), rnd.getrandbits(16)])
    lim = [min_it, rnd.choice([1024, 1024, 1024, gain(1)]), 1024, rnd.choice([1024, 1024, 1024, gain(1)]), max_it, gain(), gain(), rnd.choice([1024, 32767, gain()])]
    if dirty: lim[rnd.choice([0, 1, 3, 4, 5, 7])] = rnd.choice([0, rnd.getrandbits(32)])
    if n == 0: lim[0] = max(1, lim[0] & 0xffff); lim[4] = 30000; per[0] = p       # after the zero limits: the search must not start (entry 65535 is outside every block; our emulator stops there, the vendor's reads its other memory map)
    lims = [rnd.choice([1, 2, rnd.randrange(1, 20), rnd.randrange(6, 20)]), rnd.choice([1024, 1024, 1024, gain(1)]), 1024, rnd.choice([1024, 1024, 1024, gain(1)]),
            rnd.choice([rnd.randrange(20, 800), rnd.randrange(1, 100), rnd.getrandbits(16)]), gain(), gain(), rnd.choice([1024, 32767, gain()])]
    if dirty: lims[rnd.choice([0, 1, 3, 4, 5, 7])] = rnd.choice([0, rnd.getrandbits(32)])
    keep = [0] * 9
    for base in (0, 4):
        if rnd.random() < .6:
            for i in (0, 1, 3): keep[base + i] = rnd.choice([0, 1, 1, 0, 2 if rnd.random() < .1 else 1])
    if rnd.random() < .08: keep[8] = 1
    def ev():
        r = rnd.random()
        if r < .5: return ((rnd.randrange(1, 8000) << pos) * gain() >> 10) * rnd.choice([1024, 1024, gain()]) >> 10
        return rnd.getrandbits(rnd.choice([12, 20, 28, 34, 40, 50, 64]))
    c['pokes'] = [q for q in c['pokes'] if not (q[0] == 'par' and q[1] == 0x6c0)] + [
        ('par', 0x6c0, '<I', pos), ('cache', 0x260, '<8I', tuple(lim)), ('cache', 0x280, '<8I', tuple(lims)),
        ('cache', 0x250, '<4I', (rnd.choice([rnd.randrange(1, 900), rnd.randrange(20), rnd.randrange(6), rnd.getrandbits(32)]), gain(1), rnd.getrandbits(32), gain(1))),
        ('st', 0x21b0, '<4I', (rnd.choice([rnd.randrange(1, 900), rnd.getrandbits(32)]), gain(1), rnd.getrandbits(32), gain(1))), ('cache', 0x4f8, '<9B', tuple(keep)),
        ('cache', 0x240, '<4I', (rnd.choice([rnd.randrange(1, 6000), rnd.randrange(60), rnd.randrange(12), rnd.getrandbits(32)]), gain(1), rnd.getrandbits(32), gain(1))),
        ('st', 0x21a0, '<4I', (rnd.choice([rnd.randrange(1, 6000), rnd.getrandbits(32)]), gain(1), rnd.getrandbits(32), gain(1))),
        ('par', 0x7a0, '<3H', (rnd.choice([0, 1, 1, 2]), rnd.choice([0, 0, 1, 2, 5]), rnd.choice([rnd.randrange(1, 256), 0 if dirty else 64]))),
        ('par', 0x64c, '<I', rnd.choice([0, 1, 3, 1000])), ('cache', 0x4a0, '<I', rnd.choice([0, 0, 2])),
        ('st', 0x2438, '<120H', tuple(per)), ('st', 0x2612, '<B', n)]
    tgt = lambda: rnd.choice([rnd.randrange(1, 256), rnd.randrange(1, 256), 0 if dirty else 80])
    evs = lambda: ev() >> rnd.choice([0, 3, 6])
    edge = rnd.random()
    if edge < .12 and n >= 2 and per[1] > per[0]:
        # anti-flicker: the longest time ends 15 lines below a period count (the search stops inside its 20-line margin)
        k = rnd.randrange(1, n + 1); lim[0] = 1; lim[4] = max(1, per[k] - 15)
        c['pokes'] += [('cache', 0x260, '<8I', tuple(lim)), ('cache', 0x4f8, '<4B', (0, 0, 0, 0)), ('cache', 0x500, '<B', 0), ('par', 0x7a0, '<H', 1)]
    elif edge < .2:
        # short exposure, digital gain fixed at 1.0, 16 fraction bits, time above 2^31: the rest for the analog gain
        # is divided by a divisor above 2^31 (the vendor's 32-bit division there loses the top bit of the remainder)
        mi = rnd.randrange(40000, 50000); itf = mi << 16
        lims = [rnd.randrange(1, 20), 1024, 1024, 1024, mi, rnd.randrange(1100, 1330), 65536, 1 << 20]
        c['pokes'] += [('par', 0x6c0, '<I', 16), ('cache', 0x280, '<8I', tuple(lims)), ('cache', 0x4fc, '<5B', (0, 0, 0, 1, 0)), ('par', 0x4c8, '<H', 0),
                       ('cache', 0x25c, '<I', 65536), ('st', 0x21bc, '<I', 65536)]
        evs = lambda: rnd.randrange(itf + 1, min(1 << 32, itf + (itf >> 4)))
    c['calls'] = [('tisp_ae_ev_alloc_calc', (0,) + tuple(lohi(ev())), (('out', 0), ('out', 4), ('out', 8), tgt())) for _ in range(6)]
    c['calls'] += [('tisp_ae_short_ev_alloc_calc', (0,) + tuple(lohi(evs())), (('out', 0), ('out', 4), ('out', 8))) for _ in range(5)]
    return c


def hist_case(rnd):
    """api_ae_long_process twice: histogram (empty, small, counts that wrap), thresholds of both channels (the
    vendor's 16-byte copy reaches the next channel), pixel count; both API arrays and ae_api_tmp are compared."""
    c = expo_case(rnd); kind = rnd.choice(['empty', 'small', 'small', 'small', 'big'])
    hist = [0 if kind == 'empty' else rnd.getrandbits(rnd.choice([4, 10, 16])) if kind == 'small' else rnd.getrandbits(32) for _ in range(256)]
    if rnd.random() < .2: hist = [h if rnd.random() < .1 else 0 for h in hist]
    def blocks(like=None):
        b = bytearray(rnd.getrandbits(8) for _ in range(2104))
        for chn in range(2):
            t = [rnd.randrange(256) for _ in range(4)]
            if rnd.random() < .8: t.sort()
            b[chn * 1052 + 1044:chn * 1052 + 1048] = bytes(t)
        if like: b[1052:1060] = like[1052:1060]     # openimp #1502: bins 0 and 1 of channel 1 are not ours to copy (valid input: equal)
        return bytes(b)
    last = blocks(); cur = blocks(last)
    c['pokes'] += [('st', 0, '<256I', tuple(hist)), ('st', 0x2164, '<2H', (rnd.choice([1920, rnd.getrandbits(16)]), rnd.choice([1080, rnd.getrandbits(16)]))),
                   ('hist', 0, '<526I', struct.unpack('<526I', cur)), ('hist_last', 0, '<526I', struct.unpack('<526I', last))]
    c['calls'] = [('api_ae_long_process', (), ()), ('api_ae_long_process', (), ())]; c['hist'] = True
    return c


def list_case(rnd):
    """tisp_ae_ev_list_alloc_calc: an alloc state (limits, keep flags in about half of the states, anti-flicker table) plus
    the exposure list of the cache (sorted, ending early, 1 in 10 random; list_ev from it or, 1 state in 3, worked out
    by tisp_ae_par_calc from the bank's list), list_n (1 in 10 random up to 20: inside the cache block), the frame
    rate fields (lowest-rate limit, start-rate limit, start rate; current rate equal to each of them, 0, random), the
    sensor's margin near list times; 6 exposure values per state around the list entries."""
    c = alloc_case(rnd); M64 = (1 << 64) - 1
    pos = next(p[3] for p in reversed(c['pokes']) if p[0] == 'par' and p[1] == 0x6c0); sh = pos & 31
    def gain(lo=1024): return rnd.choice([lo, lo, rnd.randrange(lo, 65536), rnd.randrange(lo, 1 << 20)])
    its = sorted(rnd.randrange(1, 6000) for _ in range(16)); ags = sorted(gain() for _ in range(16)); dgs = sorted(gain() for _ in range(16))
    if rnd.random() < .5:
        k = rnd.randrange(1, 15)
        for i in range(k + 1, 16): its[i], ags[i], dgs[i] = its[k], ags[k], dgs[k]
    if rnd.random() < .1: its = [rnd.randrange(1, 6000) for _ in range(16)]; ags = [rnd.choice([0, gain(1)]) for _ in range(16)]
    if rnd.random() < .08: ags[rnd.randrange(16)] = 0
    evs = [((((it << sh) * ag) >> sh) * dg >> sh) & M64 for it, ag, dg in zip(its, ags, dgs)]
    if rnd.random() < .08: evs = [rnd.getrandbits(rnd.choice([20, 34, 64])) for _ in range(16)]
    n = next((i for i in range(15) if evs[i] == evs[i + 1]), 15)
    if rnd.random() < .1: n = rnd.randrange(21)
    lo, hi = sorted([rnd.randrange(1, 60 << 10), rnd.randrange(1, 60 << 10)]); base = rnd.choice([25 << 10, hi, rnd.randrange(1, 120 << 10)])
    cur = rnd.choice([lo, lo, base, base, 0, hi, rnd.randrange(1, 120 << 10)])
    slow = rnd.choice([its[-1], rnd.randrange(100, 6000), rnd.randrange(1, 100), rnd.getrandbits(32)]); basemax = rnd.choice([rnd.randrange(1, slow + 1), rnd.randrange(100, 3000)])
    flat = []
    for it, ag, dg in zip(its, ags, dgs): flat += [it, ag, dg, rnd.getrandbits(32)]
    c['pokes'] += [('cache', 0x2a4, '<64I', tuple(flat)), ('cache', 0x50, '<16Q', tuple(evs)), ('st', 0x2180, '<H', n),
                   ('st', 0x21ec, '<3I', (slow, basemax, base)), ('cache', 0x4ec, '<3I', (cur, lo, hi)), ('par', 0x6c4, '<I', rnd.choice([1, 1, 1, 1, 0])),
                   ('st', 0x216a, '<H', rnd.choice([rnd.randrange(100, 3000), slow & 0xffff, rnd.randrange(1 << 16)]))]
    if rnd.random() < .5: c['pokes'] += [('cache', 0x4f8, '<9B', (0,) * 9)]
    c['margin'] = rnd.choice([rnd.randrange(3000), rnd.choice(its) + rnd.randrange(-1, 2), 0, rnd.randrange(6000)]) & M32
    dirty = rnd.random() < .08
    def ev():
        r = rnd.random(); k = rnd.randrange(16)
        if r < .3: return max(0, evs[k] + rnd.randrange(-3, 4)) & M64
        if r < .75 and k < 15 and evs[k] < evs[k + 1]: return rnd.randrange(evs[k], evs[k + 1] + 1)
        if r < .85: return max(0, evs[0] - rnd.randrange(1 << 12))
        if r < .93: return (evs[-1] + rnd.randrange(1 << 24)) & M64
        return rnd.getrandbits(rnd.choice([12, 20, 28, 34, 40, 50, 64]))
    tgt = lambda: rnd.choice([rnd.randrange(1, 256), rnd.randrange(1, 256), 0 if dirty else 80])
    c['calls'] = [('tisp_ae_ev_list_alloc_calc', (0,) + tuple(lohi(ev())), (('out', 0), ('out', 4), ('out', 8), tgt())) for _ in range(6)]
    if rnd.random() < .33:
        lst = []
        for i in range(15): lst += [rnd.choice([rnd.randrange(100, 40000), rnd.randrange(100, 40000), rnd.randrange(1, 1000000)]), gain(), gain(), rnd.getrandbits(32)]
        c['pokes'] += [('par', 0x258, '<60I', tuple(lst)), ('par', 0x6c8, '<I', rnd.choice([0, 0, 1])), ('par', 0x67c, '<2I', (25 << 17 | 2, rnd.choice([5, 10, 15]) << 17 | 2))]
        c['calls'] = [('tisp_ae_par_calc', (), ())] + c['calls'][:3] + [('tisp_ae_ev_list_alloc_calc', (0, rnd.getrandbits(22 + sh), 0), (('out', 0), ('out', 4), ('out', 8), tgt())) for _ in range(4)]
    return c


def part_lst(a, ve, eo, eb):
    return part_cases(a, ve, eo, eb, 'lst', a.lst, list_case, ['tisp_ae_ev_list_alloc_calc'], 90210733)


def part_hist(a, ve, eo, eb):
    return part_cases(a, ve, eo, eb, 'hist', a.hist, hist_case, ['api_ae_long_process'], 4410539)


def part_defects(a, eo, eb):
    """openimp #1502 defect inputs, new code only (the vendor reads / writes outside its blocks there): deflick_n == 0 must
    give the result of deflick_n == 1 and deflick_n == 255 that of 119 (table of equal entries), no stop, no guard note; the
    old code must stop or differ on some of them; api_ae_long_process must leave bins 0 and 1 of channel 1 alone."""
    pre = next(p for p, q in AT.recs(a.dumps[0]) if AT.hdr(p)[0] == 0x39353241)
    rnd = random.Random(1502); n = bad = old_bad = 0
    for k in range(a.defects):
        c = alloc_case(rnd); per = rnd.randrange(1, 60); tail = [('par', 0x7a0, '<H', 1), ('st', 0x2438, '<120H', (per,) * 120)]
        res = {}
        for tag, dn, rn in (('0', 0, 1), ('255', 255, 119)):
            for nm, v in (('d', dn), ('r', rn)):
                cc = dict(c); cc['pokes'] = c['pokes'] + tail + [('st', 0x2612, '<B', v)]
                res[tag, nm, 'n'] = expo_run(eo, pre, cc, False)[0]; res[tag, nm, 'o'] = expo_run(eb, pre, cc, False)[0]
            def mask(r):    # the state's own deflick_n byte is the one thing that differs by construction
                out = []
                for x in r:
                    st = bytearray(x[4]['st']); st[0x2612] = 0; out.append(x[:4] + ({**x[4], 'st': bytes(st)},) + x[5:])
                return out
            on, rf = mask(res[tag, 'd', 'n']), mask(res[tag, 'r', 'n']); n += 1
            if any(x[0] for x in on) or len(on) != len(rf) or any(not algo_same(x, y, 0) or x[1] != y[1] for x, y in zip(on, rf)):
                bad += 1
                if bad <= 6: print('defects case %d n=%s: new stops or differs from the clamped state (stops %s, calls %d/%d, same %s)' % (k, tag, [x[0] for x in on], len(on), len(rf), [algo_same(x, y, 0) and x[1] == y[1] for x, y in zip(on, rf)]))
            od = mask(res[tag, 'd', 'o'])
            if any(x[0] for x in od) or len(od) != len(on) or any(not algo_same(x, y, 0) for x, y in zip(od, on)): old_bad += 1
    hb = 0
    for k in range(max(1, a.defects // 10)):
        c = hist_case(rnd); cur = bytearray(struct.pack('<526I', *next(v for b, o, f, v in c['pokes'] if b == 'hist'))); cur[1052:1060] = bytes(rnd.getrandbits(8) for _ in range(8))
        c['pokes'] = c['pokes'] + [('hist', 1052, '<2I', struct.unpack('<2I', bytes(cur[1052:1060]))), ('hist_last', 1052, '<2I', (0x11111111, 0x22222222))]
        o = expo_run(eo, pre, c, False)[0]; ob = expo_run(eb, pre, c, False)[0]
        if any(x[0] for x in o) or o[-1][9][16 + 1052:16 + 1060] != bytes(cur[1052:1060]): hb += 1; print('defects hist case %d: neighbour channel touched' % k)
        if ob[-1][9][16 + 1052:16 + 1060] != bytes(cur[1052:1060]): old_bad += 1
    print('defects: %d search states, %d bad (new), old code stops or differs in %d cases; hist neighbour touched in %d' % (n, bad, old_bad, hb))
    return bad or hb or not old_bad


def part_alloc(a, ve, eo, eb):
    return part_cases(a, ve, eo, eb, 'alloc', a.alloc, alloc_case, ALLOC_FN, 26021539)


MISC_FN = ['tisp_ae_roi_point', 'tisp_ae_algo_init', 'tisp_clm_write_csc_para', 'tisp_clm_ct_interp', 'tisp_clm_write_lut']
CLM_BLK, CLM_PAR = 0x1a000, 0x1b000      # CLM block of channel 0 and its tuning block (LOW +)


def misc_case(rnd):
    """the API entries outside the AE frame: metering rectangle (corners in and out of order, areas around 2^22),
    custom AE takeover / release, CLM: CSC registers, 6 colour temperatures (thresholds mostly sorted, the last
    temperature and the step near the new one, forced or not; 3 in 10 exactly on a table boundary or moved by exactly
    the step) and the LUT write after each rebuilt table"""
    def coord(): return rnd.choice([rnd.randrange(4096), rnd.randrange(4096), rnd.randrange(1 << 16), rnd.getrandbits(32)])
    def s32v(): return rnd.choice([0, rnd.randrange(1 << 8), rnd.randrange(1 << 16), rnd.getrandbits(32), rnd.getrandbits(32) | 0x80000000, (-rnd.randrange(1, 1 << 14)) & M32])
    th = [rnd.randrange(1500, 9000) for _ in range(4)]
    if rnd.random() < .85: th.sort()
    if rnd.random() < .1: th[rnd.randrange(4)] = rnd.getrandbits(16)
    def ct(): return rnd.choice([rnd.choice(th) + rnd.randrange(-2, 3), rnd.randrange(1000, 10000), rnd.randrange(1000, 10000), rnd.getrandbits(17)]) & M32
    clm = bytearray(rnd.getrandbits(8) for _ in range(3256))
    struct.pack_into('<6I', clm, 20, *(s32v() for _ in range(6))); clm[44] = rnd.getrandbits(8); clm[46] = rnd.choice([0, 0, 1, rnd.getrandbits(8)])
    struct.pack_into('<4I', clm, 60, s32v(), s32v(), s32v(), s32v()); struct.pack_into('<I', clm, 80, s32v())
    last = ct(); struct.pack_into('<I', clm, 96, last); struct.pack_into('<H', clm, 2200, rnd.choice([0, 1, 50, 200, rnd.getrandbits(16)]))
    clm[3252] = rnd.choice([0, 1, 2, 3, 4, rnd.randrange(5), rnd.getrandbits(8)])
    par = bytearray(rnd.getrandbits(8) for _ in range(9460)); struct.pack_into('<4H', par, 2, *th)
    calls = []
    for _ in range(3):
        x0, y0 = coord(), coord(); w, h = rnd.choice([rnd.randrange(1, 2100), rnd.randrange(2040, 2056), 0]), rnd.choice([rnd.randrange(1, 2100), rnd.randrange(2040, 2056), 0])
        x1, y1 = (x0 + w, (y0 + h) & 0xffff) if rnd.random() < .8 else (coord(), coord())
        calls.append(('tisp_ae_roi_point', (x0, y0 & 0xffff if rnd.random() < .9 else y0, x1 & M32), (y1 | rnd.choice([0, 0, rnd.getrandbits(16) << 16]),)))
    calls += [('tisp_ae_algo_init', (en, 'U'), ()) for en in (rnd.choice([1, 1, 0, 2]), rnd.choice([0, 1, 2, rnd.getrandbits(32)]), 1)]
    calls.append(('tisp_clm_write_csc_para', (), ()))
    step = struct.unpack_from('<H', clm, 2200)[0]
    for _ in range(6):
        c = rnd.choice([ct(), ct(), (last + rnd.randrange(-60, 61)) & M32]); force = rnd.choice([0, 0, 0, 1, 2])
        edge = rnd.random()
        if edge < .15: c = rnd.choice(th); force = rnd.choice([1, 1, 0])            # exactly on a table boundary
        elif edge < .3: c = (last + rnd.choice([-1, 1]) * (step + rnd.choice([0, 0, 1]))) & M32; force = 0     # moved by exactly the step (or one more)
        last = c
        calls += [('tisp_clm_ct_interp', (c, force), ()), ('tisp_clm_write_lut', (), ())]
    return dict(clm=bytes(clm), par=bytes(par), calls=calls, mode=rnd.choice([0, 1, 1, 2, rnd.getrandbits(32)]), mix=rnd.getrandbits(8),
                real=tuple(rnd.getrandbits(32) for _ in range(8)), lim=tuple(rnd.getrandbits(32) for _ in range(16)),
                thr=bytes(rnd.getrandbits(8) for _ in range(2104)), u=bytes(rnd.getrandbits(8) for _ in range(160)))


def misc_run(e, pre, case, vendor):
    if vendor:
        h, bl = vend_state(e, pre); L = AT.LAY; low = AT.LOW; ci = e.addr('clm_info'); en_n = 'ta_custom_en'
    else:
        h, bl = D.load_state(e, pre); L = D.LAY0; low = K0 | D.LOW_PHYS; ci = e.addr('blc_info') + 4; en_n = 'vae_ta_custom_en'
        e.write(e.addr('vae_faults'), b'\0' * 4)
    algo_hooks(e, vendor); ch = h[3]
    e.write(low + CLM_BLK, case['clm']); e.write(low + CLM_BLK, struct.pack('<I', low + CLM_PAR)); e.write(low + CLM_PAR, case['par'])
    e.write(ci, struct.pack('<I', low + CLM_BLK))
    e.write(L['cache'] + 0x5ec, struct.pack('<I', case['mode'])); e.write(L['cache'] + 0x50d, bytes([case['mix']]))
    e.write(L['st'] + 0x21a0, struct.pack('<8I', *case['real'])); e.write(L['par'] + 0x1b8, struct.pack('<16I', *case['lim']))
    e.write(e.addr('tisp_ae_hist_last'), case['thr']); e.write(low + ALGO_U, case['u']); e.write(e.addr(en_n), struct.pack('<2I', 7, 7))
    out = []; ins = {}
    for name, regs, stack in case['calls']:
        e.events.clear(); e.regs.clear()
        regs = [low + ALGO_U if x == 'U' else x for x in regs]
        if 'clm' not in name: regs = [ch] + regs
        else: regs = [0] + regs
        if vendor:
            r = e.call(name, *regs, stack_args=stack); stop, n, f, v0 = r.stop, r.insns, 0, r.v0
        else:
            for k, w in enumerate(stack): e.write(CSP + 16 + 4 * k, struct.pack('<I', w))
            v0, _, n, stop = e.kcall('vae_' + name, *(regs + [0] * (4 - len(regs))), CSP)
            f = struct.unpack('<I', e.read(e.addr('vae_faults'), 4))[0]
        ins[name] = ins.get(name, 0) + n
        u = bytearray(e.read(low + ALGO_U, 160)); pad = bytes(u[126:128]); u[126:128] = b'\0\0'     # the two bytes the vendor leaves as they were on its stack
        out.append((stop, f, list(e.events), list(e.regs), {k: e.read(L[k], len(v)) for k, v in bl.items()},
                    e.read(low + CLM_BLK, 3256), e.read(low + CLM_PAR, 9460), e.read(e.addr(en_n), 8),
                    0 if 'algo_init' in name else v0, bytes(u), pad))
        if stop: break
    return out, ins


def part_misc(a, ve, eo, eb):
    """N random states of misc_case, 19 calls each (state carried), vendor / BASE_O / NEW_O: return value, ISP
    register writes, AE blocks, CLM block and tuning block, the custom AE attribute block and ta_custom_en equal
    after every call.  tisp_ae_algo_init: bytes 126 / 127 of the attribute block are not set by the vendor (stack
    bytes); they are left out of the comparison and must be 0 in NEW_O."""
    pre = next(p for p, q in AT.recs(a.dumps[0]) if AT.hdr(p)[0] == 0x39353241)
    rnd = random.Random(88172645); cov = Cover(eb, MISC_FN); off = (K0 | D.LOW_PHYS) - AT.LOW
    n = bad = stopped = vbad = padbad = regs = 0; calls = {}; ins = {}; rets = {}
    for k in range(a.misc):
        case = misc_case(rnd)
        on, i_n = misc_run(eo, pre, case, False); ob, i_b = misc_run(eb, pre, case, False); ov, i_v = misc_run(ve, pre, case, True); n += 1
        if any(x[0] for x in on + ob + ov): stopped += 1
        for i, (name, _, _) in enumerate(case['calls']):
            if i >= len(on) or i >= len(ob) or i >= len(ov): break
            if not algo_same(on[i], ob[i], 0) or on[i][1] != ob[i][1]:
                bad += 1
                if bad <= 6: print('misc case %d call %d %s: new != before in %s' % (k, i, name, [j for j in range(10) if x_ne(on[i][j], ob[i][j], 0)]))
                break
            if not algo_same(on[i], ov[i], off) or on[i][1]:
                vbad += 1
                if vbad <= 6: print('misc case %d call %d %s: new != vendor in %s (guard notes %d)' % (k, i, name, [j for j in (0, 2, 3, 4, 5, 6, 7, 8, 9) if x_ne(on[i][j], ov[i][j], off)], on[i][1]))
                break
            if 'algo_init' in name and case['calls'][i][1][0] == 1 and on[i][10] != b'\0\0': padbad += 1
            calls[name] = calls.get(name, 0) + 1; regs += len(on[i][3]); rets.setdefault(name, set()).add(on[i][8])
        for nm in i_n:
            t = ins.setdefault(nm, [0, 0, 0]); t[0] += i_v.get(nm, 0); t[1] += i_b.get(nm, 0); t[2] += i_n[nm]
    print('misc: %d states, %d differ (new vs before), %d stopped, %d != vendor, %d with set pad bytes; %d register writes compared'
          % (n, bad, stopped, vbad, padbad, regs))
    for name in MISC_FN:
        if name in calls: print('misc %-28s %5d calls == vendor; results %s; insns vendor %d, before %d, after %d' % ((name, calls[name], sorted(rets[name])[:4]) + tuple(ins[name])))
    rep = cov.report()
    for nm, (hit, total) in rep.items(): print('cover %-34s %4d of %4d instructions of the previous body (misc states)' % (nm, hit, total))
    return bad or vbad or stopped or padbad or not all(calls.get(nm, 0) for nm in MISC_FN), {nm for nm, (hit, total) in rep.items() if hit}


def part_cases(a, ve, eo, eb, tag, count, case_fn, fns, seed):
    """N random states of case_fn, its calls one after the other (state carried), vendor / BASE_O / NEW_O:
    sensor_set_fps calls, events, AE blocks, sensor block, tisp_par_info and the result words equal after every
    call.  After a guard note (divide by zero) only BASE_O / NEW_O count.  par: tisp_ae_par_update_trig and its three
    own callees (the two limit functions get sensor_ctrl_main by value), tisp_ae_short_expt first.
    alloc: see alloc_case."""
    pre = next(p for p, q in AT.recs(a.dumps[0]) if AT.hdr(p)[0] == 0x39353241)
    rnd = random.Random(seed); cov = Cover(eb, fns); off = (K0 | D.LOW_PHYS) - AT.LOW; PAR_FN = fns
    def quiet(uc, addr, size, ud):       # the vendor's warning about a frame rate with numerator 0: no output here
        ve.set_reg(UC_MIPS_REG_V0, 0); ve.set_reg(UC_MIPS_REG_PC, ve.get_reg(UC_MIPS_REG_RA))
    if not getattr(ve, 'k_quiet', 0): ve.k_quiet = 1; ve.uc.hook_add(UC_HOOK_CODE, quiet, begin=ve.addr('isp_printf'), end=ve.addr('isp_printf'))
    n = bad = stopped = vbad = guard = 0; calls = {}; ins = {}; listn = set(); fpsc = 0
    for k in range(count):
        case = case_fn(rnd)
        on, i_n = expo_run(eo, pre, case, False); ob, i_b = expo_run(eb, pre, case, False); n += 1
        if any(x[0] for x in on + ob): stopped += 1
        if len(on) != len(ob) or any(not algo_same(x, y, 0) or x[1] != y[1] for x, y in zip(on, ob)):
            bad += 1
            if bad <= 6:
                i = next((i for i, (x, y) in enumerate(zip(on, ob)) if not algo_same(x, y, 0) or x[1] != y[1]), -1)
                d = [j for j in (0, 1, 2, 3, 5, 6, 7, 8) if i >= 0 and x_ne(on[i][j], ob[i][j], 0)]
                w = [(b, hex(o), on[i][4][b][o:o + 4].hex(), ob[i][4][b][o:o + 4].hex()) for b in (on[i][4] if i >= 0 else {}) for o in range(0, len(on[i][4][b]), 4) if on[i][4][b][o:o + 4] != ob[i][4][b][o:o + 4]][:6]
                print(tag + ' case %d call %d %s: new != before in %s %s' % (k, i, case['calls'][i][0] if i >= 0 else '?', d + [9] * bool(i >= 0 and on[i][9] != ob[i][9]), w))
            continue
        ov, i_v = expo_run(ve, pre, case, True)
        for i, (name, _, _) in enumerate(case['calls']):
            if i >= len(on): break
            if on[i][1] != (on[i - 1][1] if i else 0): guard += 1; break       # guard note in this call: the vendor divides by zero
            if i >= len(ov) or not algo_same(on[i], ov[i], off):
                vbad += 1
                if vbad <= 6:
                    d = [j for j in (0, 2, 3, 5, 6, 7, 8, 9) if i < len(ov) and x_ne(on[i][j], ov[i][j], off)]
                    w = [(b, hex(o), on[i][4][b][o:o + 4].hex(), ov[i][4][b][o:o + 4].hex()) for b in on[i][4] for o in range(0, len(on[i][4][b]), 4) if i < len(ov) and x_ne(on[i][4][b][o:o + 4], ov[i][4][b][o:o + 4], off)][:6]
                    print(tag + ' case %d call %d %s: new != vendor in %s %s%s' % (k, i, name, d, w, ' (stop: new %s, vendor %s)' % (on[i][0], ov[i][0] if i < len(ov) else '-') if 0 in d else ''))
                break
            fpsc += sum(1 for ev in on[i][2] if ev[0] == 'fps'); listn.add(struct.unpack_from('<H', on[i][4]['st'], 0x2180)[0])
            calls[name] = calls.get(name, 0) + 1
            t = ins.setdefault(name, [0, 0, 0]); t[0] += i_v[name]; t[1] += i_b[name]; t[2] += i_n[name]
    print(tag + ': %d states, %d differ (new vs before), %d stopped, %d != vendor, %d end at a guard note; sensor_set_fps calls %d, list lengths seen %s'
          % (n, bad, stopped, vbad, guard, fpsc, sorted(listn)))
    for name in PAR_FN:
        if name in calls: print(tag + ' %-42s %4d calls == vendor; insns/call vendor %d, before %d, after %d' % ((name, calls[name]) + tuple(t // calls[name] for t in ins[name])))
    rep = cov.report()
    for nm, (hit, total) in rep.items(): print('cover %-34s %4d of %4d instructions of the previous body (%s states)' % (nm, hit, total, tag))
    return bad or vbad or stopped or not all(calls.get(nm, 0) for nm in PAR_FN), {nm for nm, (hit, total) in rep.items() if hit}


if __name__ == '__main__':
    ap = argparse.ArgumentParser(); ap.add_argument('ko'); ap.add_argument('new'); ap.add_argument('--base', required=True)
    ap.add_argument('--dumps', nargs='*', default=[]); ap.add_argument('--chain', type=int, default=0)
    ap.add_argument('--leaf', type=int, default=0); ap.add_argument('--meter', type=int, default=0)
    ap.add_argument('--flick', type=int, default=0)
    ap.add_argument('--tune', type=int, default=0)
    ap.add_argument('--algo', type=int, default=0)
    ap.add_argument('--expo', type=int, default=0)
    ap.add_argument('--par', type=int, default=0)
    ap.add_argument('--alloc', type=int, default=0)
    ap.add_argument('--hist', type=int, default=0)
    ap.add_argument('--defects', type=int, default=0)
    ap.add_argument('--misc', type=int, default=0)
    ap.add_argument('--lst', type=int, default=0)
    ap.add_argument('--verbose', action='store_true')
    ap.add_argument('--list', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 't41_vae', 'c_functions.txt'))
    a = ap.parse_args()
    names = [l.strip() for l in open(a.list) if l.strip() and not l.startswith('#')]
    eo = D.ours(a.new); eb = D.ours(a.base)
    rc = 0; tested = set()
    if a.leaf:
        ve = AT.Vend(a.ko).e; ve.hle['__div64_32'] = div64_32
        rc |= bool(part_leaf(a, ve, eo, eb, names)); tested |= (set(LEAF) | {'system_reg_set_ae_trig', 'tisp_ae_sort_H2L', 'tisp_ae_long_target', 'tisp_ae_calc_convergence_speed'}) & set(names)
    if a.meter:
        rc |= bool(part_meter(a, AT.Vend(a.ko).e, eo, eb)); tested |= {'tisp_ae_weight_mean', 'tisp_ae_fliker_detect', 'tisp_ae_get_bv'}
    if a.flick:
        rc |= bool(part_flick(a, AT.Vend(a.ko).e, eo, eb)); tested |= {'tisp_ae_fliker_detect', 'tisp_ae_sort_H2L'}
    if a.tune:
        rc |= bool(part_tune(a, AT.Vend(a.ko), eo, eb)); tested.add('tisp_ae_tune')
    if a.algo:
        bad, done = part_algo(a, AT.Vend(a.ko).e, eo, eb); rc |= bool(bad); tested |= done & set(names)
    if a.expo:
        bad, done = part_expo(a, AT.Vend(a.ko).e, eo, eb); rc |= bool(bad); tested |= done & set(names)
    if a.par:
        ve = AT.Vend(a.ko).e; ve.hle['__div64_32'] = div64_32
        bad, done = part_par(a, ve, eo, eb); rc |= bool(bad); tested |= done & set(names)
    if a.alloc:
        ve = AT.Vend(a.ko).e; ve.hle['__div64_32'] = div64_32
        bad, done = part_alloc(a, ve, eo, eb); rc |= bool(bad); tested |= done & set(names)
    if a.hist:
        ve = AT.Vend(a.ko).e; ve.hle['__private_spin_lock_irqsave'] = lambda em: 0; ve.hle['private_spin_unlock_irqrestore'] = lambda em: 0
        held = [0, 0]                                       # t41_ae_last_lock (openimp #2161): taken and given back
        def lock(em): held[0] += 1; return 0
        def unlock(em): held[1] += 1; return 0
        for em in (eo, eb): em.hle['_raw_spin_lock_irqsave'] = lock; em.hle['_raw_spin_unlock_irqrestore'] = unlock
        bad, done = part_hist(a, ve, eo, eb); rc |= bool(bad); tested |= done & set(names)
        if held[0] != held[1]: print('hist: lock taken %d times, given back %d times' % tuple(held)); rc = 1
    if a.defects:
        rc |= bool(part_defects(a, eo, eb))
    if a.lst:
        ve = AT.Vend(a.ko).e; ve.hle['__div64_32'] = div64_32
        bad, done = part_lst(a, ve, eo, eb); rc |= bool(bad); tested |= done & set(names)
    if a.misc:
        bad, done = part_misc(a, AT.Vend(a.ko).e, eo, eb); rc |= bool(bad); tested |= done & set(names)
    if a.chain:
        bad, cov = part_chain(a, eo, eb, names); rc |= bool(bad)
        for n, (hit, total) in cov.report().items():
            print('cover %-34s %4d of %4d instructions of the previous body%s' % (n, hit, total, '' if hit or n in tested else '  NOT EXECUTED'))
            if hit: tested.add(n)
    miss = sorted(set(names) - tested)
    if miss and a.leaf and a.chain: print('not exercised by any test:', ' '.join(miss)); rc = 1
    print('oracle_t41_ae_c:', 'FAIL' if rc else 'ok')
    sys.exit(1 if rc else 0)
