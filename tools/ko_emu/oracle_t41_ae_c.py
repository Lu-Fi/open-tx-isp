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
3. --meter N: tisp_ae_weight_mean alone, N random statistics frames per state variant, in the vendor module (stock
   function with its own callees tisp_ae_fliker_detect / tisp_ae_get_bv), BASE_O and NEW_O: the five output words
   (mean, two band ratios, two ROI means), y_arr and the AE state / cache blocks must be equal in all three
   (variants that divide by zero: BASE_O and NEW_O only).
Exit 1 on any difference or when a function named in --list has a body in BASE_O that no test executed.
"""
import argparse, os, random, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import oracle_t41_vae_direct_1480 as D
import oracle_t41_ae_tune as AT
from unicorn import UC_HOOK_CODE

K0 = D.K0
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
def div0(name, regs, stack): return name == 'fix_point_div_32' and regs[2] == 0   # divu by 0: UNPREDICTABLE on the CPU, no trap
def g_m2(r): return [r.choice([0, 1, 16, 32, 63, r.randrange(64)]), 0] + lohi(r64(r)), lohi(r64(r))
def g_m3(r): return [r.randrange(64), 0] + lohi(r64(r)), lohi(r64(r)) + lohi(r64(r))
def g_d(r): return [r.choice([0, 1, 16, 32, 63, r.randrange(70)]), 0] + lohi(r64(r)), lohi(r.choice([0, r64(r), r64(r), r64(r)]))
def g_rnd(r): return lohi(r64(r)) + [r.choice([0, 1, 12, 62, 63, 64, r.randrange(70), r32(r)])], []
def g_itp(r): return [r32(r), r32(r), r.choice([r.randrange(4097), r32(r)])], []
def g_max(r): return lohi(r64(r)) + lohi(r64(r)), []
def g_l2i(r): return [r32(r), r.choice([0, 1, 8, 14, 16, r.randrange(20)]), r.choice([0, 5, 15, r.randrange(16), r.randrange(32)])], []
def g_l2f(r): return [r32(r), r.randrange(32), r.choice([0, 8, 14, r.randrange(20)])], []
LEAF = {'fix_point_mult2_32': (g_m2_32, 0), 'fix_point_mult3_32': (g_m3_32, 0), 'fix_point_div_32': (g_d_32, 0),
        'fix_point_mult2': (g_m2, 1), 'fix_point_mult3': (g_m3, 1), 'fix_point_div': (g_d, 1), 'fix_point_div_64': (g_d, 1),
        'tisp_round_int64': (g_rnd, 1), 'tisp_clm_itp': (g_itp, 0), 'tisp_max': (g_max, 1),
        'tisp_log2_int_to_fixed': (g_l2i, 0), 'tisp_log2_fixed_to_fixed': (g_l2f, 0)}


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
    for name in names:
        if name not in LEAF: continue
        gen, wide = LEAF[name]; rnd = random.Random(539); n = traps = 0; iv = io = ib = 0
        for i in range(a.leaf):
            regs, stack = gen(rnd)
            o = our_leaf(eo, name, regs, stack); b = our_leaf(eb, name, regs, stack)
            r = ve.call(name, *regs, stack_args=stack)
            key = (lambda v0, v1: (v0, v1) if wide else (v0,))
            if o[3] or b[3] or key(o[0], o[1]) != key(b[0], b[1]):
                bad += 1
                if bad <= 8: print('leaf %s%s: new %s base %s' % (name, [hex(x) for x in regs + stack], o, b))
                continue
            if r.stop or div0(name, regs, stack): traps += 1; continue   # vendor undefined (divide by zero): ours gives 0 + guard note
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


def part_meter(a, ve, eo, eb):
    pre = next(p for p, q in AT.recs(a.dumps[0]) if AT.hdr(p)[0] == 0x39353241)
    bad = n = 0; ins = {'vendor': 0, 'new': 0, 'base': 0}
    for vname, pokes in VARIANTS:
        if vname not in METER_VARIANTS: continue
        rnd = random.Random(1539)
        for i in range(a.meter):
            zones = rnd_zones(rnd, 1 + i % 2)
            hist = b''.join(struct.pack('<I', rnd.randrange(0, 1 << rnd.randrange(1, 20))) for _ in range(256))
            gain, hgain = (1, 1) if rnd.randrange(3) == 0 else (rnd.randrange(1, 64), rnd.randrange(1, 64))
            res = {}
            for tag, e in (('vendor', ve), ('new', eo), ('base', eb)):
                if tag == 'vendor':
                    h, bl = vend_state(e, pre); L = AT.LAY; y_sym = 'y_arr'
                else:
                    h, bl = D.load_state(e, pre); L = D.LAY0; y_sym = 'y_arr_storage'
                for blk, off, fmt, val in pokes:
                    e.write(L[blk] + off, struct.pack(fmt, *(val if isinstance(val, tuple) else (val,))))
                e.write(L['st'], hist); e.write(L['st'] + 0x800, zones); e.write(e.addr(y_sym), b'\0' * 900)
                out = L['a2'] + 0x20; e.write(L['a2'], b'\xee' * 0x30)
                if tag == 'vendor':
                    r = e.call('tisp_ae_weight_mean', h[3], out, L['a2'], gain, stack_args=(hgain, L['a3']))
                    stop, k = r.stop, r.insns
                else:
                    e.write(CSP + 16, struct.pack('<2I', hgain, L['a3']))
                    _, _, k, stop = e.kcall('vae_tisp_ae_weight_mean', h[3], out, L['a2'], gain, CSP)
                if stop: print('meter %s %s: stop %s' % (vname, tag, stop)); res[tag] = None; continue
                ins[tag] += k
                res[tag] = (e.read(out, 4), e.read(L['a2'], 16), e.read(e.addr(y_sym), 900), e.read(L['st'], 9752), e.read(L['cache'], 1672))
            n += 1
            for other in ('base', 'vendor'):
                if vname in ('comp-den0', 'grid0') and other == 'vendor': continue     # divide by zero: UNPREDICTABLE in the vendor
                if res['new'] is None or res[other] is None or res['new'] != res[other]:
                    bad += 1
                    if bad <= 6:
                        d = [k for k in range(5) if res['new'] and res[other] and res['new'][k] != res[other][k]]
                        print('meter %s frame %d: new != %s in %s (0 mean, 1 ratios/roi, 2 y_arr, 3 state, 4 cache) %s' % (
                            vname, i, other, d, [(res['new'][k][:16].hex(), res[other][k][:16].hex()) for k in d if k < 2]))
    print('meter: tisp_ae_weight_mean %d frames, %d differences vs vendor / before; insns/call vendor %d, before %d, after %d' % (
        n, bad, ins['vendor'] // max(n, 1), ins['base'] // max(n, 1), ins['new'] // max(n, 1)))
    return bad


def part_chain(a, eo, eb, names):
    pre = next(p for p, q in AT.recs(a.dumps[0]) if AT.hdr(p)[0] == 0x39353241)
    cov = Cover(eb, names)
    bad = 0; tot = {'new': 0, 'base': 0}; nfr = 0
    for vname, pokes in VARIANTS:
        rnd = random.Random(539); frames = [(D.rnd_stats(rnd), rnd_zones(rnd, i % 3)) for i in range(a.chain)]
        outs = {}
        for tag, e in (('new', eo), ('base', eb)):
            h, bl = D.load_state(e, pre); res = []
            for blk, off, fmt, val in pokes:
                e.write(D.LAY0[blk] + off, struct.pack(fmt, *(val if isinstance(val, tuple) else (val,))))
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
            dd = sorted(n for n in set(x[3]) | set(y[3]) if n not in D.IGNORE and x[3].get(n) != y[3].get(n))
            if x[:3] != y[:3] or dd:
                d += 1
                if bad + d <= 4: print('chain %s frame %d: new != before (ret %s/%s, blocks %s, data %s)' % (
                    vname, i, x[:2], y[:2], [k for k in x[2] if x[2][k] != y[2][k]], dd[:6]))
        bad += d; nfr += a.chain
        print('chain %-13s %d frames, %d differ' % (vname, a.chain, d))
    print('chain: %d frames, %d differ; insns/frame before %d, after %d' % (nfr, bad, tot['base'] // nfr, tot['new'] // nfr))
    return bad, cov


if __name__ == '__main__':
    ap = argparse.ArgumentParser(); ap.add_argument('ko'); ap.add_argument('new'); ap.add_argument('--base', required=True)
    ap.add_argument('--dumps', nargs='*', default=[]); ap.add_argument('--chain', type=int, default=0)
    ap.add_argument('--leaf', type=int, default=0); ap.add_argument('--meter', type=int, default=0)
    ap.add_argument('--list', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 't41_vae', 'c_functions.txt'))
    a = ap.parse_args()
    names = [l.strip() for l in open(a.list) if l.strip() and not l.startswith('#')]
    eo = D.ours(a.new); eb = D.ours(a.base)
    rc = 0; tested = set()
    if a.leaf:
        ve = AT.Vend(a.ko).e
        rc |= bool(part_leaf(a, ve, eo, eb, names)); tested |= (set(LEAF) | {'system_reg_set_ae_trig'}) & set(names)
    if a.meter:
        rc |= bool(part_meter(a, AT.Vend(a.ko).e, eo, eb)); tested.add('tisp_ae_weight_mean')
    if a.chain:
        bad, cov = part_chain(a, eo, eb, names); rc |= bool(bad)
        for n, (hit, total) in cov.report().items():
            print('cover %-34s %4d of %4d instructions of the previous body%s' % (n, hit, total, '' if hit or n in tested else '  NOT EXECUTED'))
            if hit: tested.add(n)
    miss = sorted(set(names) - tested)
    if miss and a.leaf and a.chain: print('not exercised by any test:', ' '.join(miss)); rc = 1
    print('oracle_t41_ae_c:', 'FAIL' if rc else 'ok')
    sys.exit(1 if rc else 0)
