#!/usr/bin/env python3
"""binoracle_tools_539_check.py [--mutate]: selftest of the t33_binoracle / specgen harness features of openimp #539
(2026-12-22).  No vendor input needed.
  - VPTR: OFF=TSYM[+ADD][*N[/STEP]] expands to one pointer word per row
  - PTRSYM: tokens also for undefined imports (stub slot, init_net), section-relative statics (.bss+OFF) and returned addresses
  - bv:N: a struct by value (o32 words) on the vendor side
  - GBANK VSYM+OFF: bank address inside the vendor array
  - OURS+OFF alias rows: one of our tables cut into the vendor objects it holds (symtok ranges)
  - specgen: soc= rows (T31 tparams_active bank at tparams + 0x111c0, tparams_day ptr, IspAeExp vptr, gb_blc split),
    ___ratelimit QUIET + HLE "suppress", kernel data imports become PTRSYM
--mutate: wrong variants of each helper must make the checks fail."""
import os, struct, sys, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ko_emu'))
import t33_binoracle as B  # noqa: E402
import specgen as G  # noqa: E402


class FakeEmu:
    def __init__(s, syms, stubs, mem=None):
        s.symaddr = dict(syms); s.stubs = dict(stubs); s.secname = {3: '.bss', 4: '.data'}; s.secbase = {3: 0x10050000, 4: 0x10040000}
        s.mem = mem or {}

    def addr(s, n): return s.symaddr[n]

    def read(s, a, n): return s.mem[a][:n]


def check():
    bad = []
    rows = B.parse_vptr(['IspAeExp', '0=ae_exp_th*16', '0x40=x+8', '0x50=y*2/8'])
    if len(rows) != 19: bad.append('VPTR rows %d != 19' % len(rows))
    if rows[:2] != [('IspAeExp', 0, 'ae_exp_th', 0), ('IspAeExp', 4, 'ae_exp_th', 4)]: bad.append('VPTR *N rows %s' % rows[:2])
    if rows[15] != ('IspAeExp', 60, 'ae_exp_th', 60): bad.append('VPTR last word %s' % (rows[15],))
    if rows[16] != ('IspAeExp', 0x40, 'x', 8): bad.append('VPTR +ADD %s' % (rows[16],))
    if rows[17:] != [('IspAeExp', 0x50, 'y', 0), ('IspAeExp', 0x54, 'y', 8)]: bad.append('VPTR /STEP %s' % rows[17:])
    v = FakeEmu({'blk': 0x10001000, 'tparams': 0x10070000}, {'init_net': 0x70000280})
    o = FakeEmu({'blk_o': 0x10020000}, {'init_net': 0x70000400})
    B.ptrsyms[:] = [('blk', 'blk_o', 0x100), ('init_net', 'init_net', 1)]
    tv, to = B.ptr_tokens(v, True), B.ptr_tokens(o, False)
    if B.tok_of(tv, 0x10001010) != B.tok_of(to, 0x10020010): bad.append('PTRSYM inside object not equal')
    if B.tok_of(tv, 0x10001100) == B.tok_of(to, 0x10020100): bad.append('PTRSYM one past the object tokenised')
    if B.tok_of(tv, 0x70000280) != B.tok_of(to, 0x70000400): bad.append('PTRSYM import stub not tokenised')
    if B.tok_of(tv, 5) != 5: bad.append('PTRSYM plain value changed')
    try:
        if B.sym_or_stub(v, '.bss+0x2010') != 0x10052010 or B.sym_or_stub(v, '.data') != 0x10040000: bad.append('section-relative name')
    except KeyError:
        bad.append('section-relative name not resolved')
    B.ptrsyms[:] = []
    if B.byval_words(b'\x01\0\0\0\x02\x03') != [1, 0x302]: bad.append('bv: by-value words %s' % B.byval_words(b'\x01\0\0\0\x02\x03'))
    if G.ARGS.get('tisp_ae_s_at_list') != ['bv:40']: bad.append('tisp_ae_s_at_list bv:40 row')
    if G.SOC_ALIAS_DATA.get('t31', {}).get('data_a0df0') != 'IspAeFlag+0x10': bad.append('T31 IspAeFlag alias')
    if B.gbank_addr(v, 'tparams+0x111c0') != 0x100811c0 or B.gbank_addr(v, 'tparams') != 0x10070000: bad.append('GBANK +OFF')
    al = {('tbl', 0): ('r', 0), ('tbl', 0x24): ('gr', 0), 'whole': ('vw', 8)}
    cut = B.cut_object(0x1000, 0x48, 'tbl', al)
    if cut != [(0x1000, 0x24, 'r', 0), (0x1024, 0x24, 'gr', 0)]: bad.append('cut_object split %s' % cut)
    if B.cut_object(0x2000, 16, 'whole', al) != [(0x2000, 16, 'vw', 8)]: bad.append('cut_object rename')
    if B.cut_object(0x3000, 16, 'other', al) != [(0x3000, 16, 'other', 0)]: bad.append('cut_object plain')
    if B.cut_object(0x4000, 0x30, 'tbl', {('tbl', 0x10): ('m', 0)}) != [(0x4000, 0x10, 'tbl+0x0', 0), (0x4010, 0x20, 'm', 0)]:
        bad.append('cut_object head piece')
    t31 = G.SOC_GLOBALS.get('t31', {})
    if t31.get('tparams_active') != ('bank', ('tparams+0x111c0', 0x137f0)): bad.append('T31 active bank row %s' % (t31.get('tparams_active'),))
    if t31.get('tparams_day') != ('ptr', 0x137f0): bad.append('T31 tparams_day ptr row')
    if t31.get('IspAeExp') != ('vptr', '0=ae_exp_th*16'): bad.append('T31 IspAeExp vptr row')
    if G.GLOBALS.get('tparams_day', ('',))[0] != 'bank': bad.append('plain tparams_day bank row (T23) lost')
    if 'tparams_active' in G.SOC_GLOBALS.get('t23', {}): bad.append('soc row leaked to t23')
    if [o_ for o_, _ in G.SPLIT_AL.get('t31', {}).get('tisp_gb_blc_offset', [])] != [0, 0x24, 0x48, 0x6c, 0x90]: bad.append('gb_blc split rows')
    if not G.QUIET.match('___ratelimit') or B.KERNEL_HLE['___ratelimit'](None) != (0, 0): bad.append('___ratelimit not quiet/suppressed')
    if 'init_net' not in G.KERNEL_DATA: bad.append('init_net not a kernel data import')
    # STATE (openimp #2376): parse (w: word set, at: names) and the compared view (selected words, PTRSYM tokens)
    with tempfile.NamedTemporaryFile('w', suffix='.conf', delete=False) as f:
        f.write('STATE q@40 q_o 32 w:0:16:2:0,4 at:h1,h2\n')
    try:
        B.parse(f.name)
    finally:
        os.unlink(f.name)
    if B.states != [('q@40', 'q_o', 32, [0, 4, 16, 20], {'h1', 'h2'})]: bad.append('STATE parse %s' % B.states)
    sv = FakeEmu({'q@40': 0x10001000, 'q': 0x10001000}, {}, {0x10001000: struct.pack('<8I', 0x10001010, 0x200, 7, 8, 0x10001000, 0x100, 9, 9)})
    so = FakeEmu({'q_o': 0x10030000}, {}, {0x10030000: struct.pack('<8I', 0x10030010, 0x200, 1, 2, 0x10030000, 0x100, 3, 3)})
    B.ptrsyms[:] = [('q', 'q_o', 32)]
    if B.state_view(sv, True, B.states[0]) != B.state_view(so, False, B.states[0]): bad.append('STATE view: same links not equal')
    so.mem[0x10030000] = struct.pack('<8I', 0x10030010, 0x201, 1, 2, 0x10030000, 0x100, 3, 3)
    if B.state_view(sv, True, B.states[0]) == B.state_view(so, False, B.states[0]): bad.append('STATE view: POISON word not compared')
    so.mem[0x10030000] = struct.pack('<8I', 0x10030000, 0x200, 1, 2, 0x10030000, 0x100, 3, 3)
    if B.state_view(sv, True, B.states[0]) == B.state_view(so, False, B.states[0]): bad.append('STATE view: wrong link not red')
    B.ptrsyms[:] = []; del B.states[:]
    if G._soc_col(['a', 'b', 'soc=t31,t23']) != (['a', 'b'], {'t31', 't23'}) or G._soc_col(['a', 'b']) != (['a', 'b'], None):
        bad.append('_soc_col')
    return bad


MUTANTS = {
    'vptr_step': ('parse_vptr', lambda toks: [(r[0], r[1], r[2], r[3] * 2) for r in ORIG['parse_vptr'](toks)]),
    'tok_le': ('tok_of', lambda rng, w: next((tk + (w - lo) for lo, n, tk in rng if lo <= w <= lo + n), w)),
    'tok_nostub': ('ptr_tokens', lambda e, vendor: [(e.symaddr.get(p[0 if vendor else 1], 0), p[2], 0xc0de0000 + (i << 12)) for i, p in enumerate(B.ptrsyms)]),
    'sec_nooff': ('sym_or_stub', lambda e, n: e.symaddr.get(n) or e.stubs.get(n) or next(e.secbase[i] for i, x in e.secname.items() if x == n.partition('+')[0])),
    'bv_nopad': ('byval_words', lambda b: [int.from_bytes(bytes(b)[o:o + 4], 'little') for o in range(0, len(b) - 3, 4)]),
    'gbank_nooff': ('gbank_addr', lambda e, vs: e.symaddr[vs.partition('+')[0]]),
    'state_nopoison': ('state_view', lambda e, vendor, st: ORIG['state_view'](e, vendor, st[:3] + ([0, 16],) + st[4:])),
    'state_notok': ('state_view', lambda e, vendor, st: bytes(e.read(e.addr(st[0] if vendor else st[1]), st[2]))),
    'cut_none': ('cut_object', lambda base, size, name, alias: [(base, size, name, 0)]),
}
ORIG = {}


def main():
    bad = check()
    for b in bad:
        print('FAIL', b)
    if bad:
        return 1
    print('binoracle_tools_539_check: all checks pass')
    if '--mutate' in sys.argv:
        for k, (fn, mut) in MUTANTS.items():
            ORIG[fn] = getattr(B, fn); setattr(B, fn, mut)
            try:
                alive = not check()
            except Exception:  # noqa: BLE001
                alive = False
            setattr(B, fn, ORIG[fn])
            print('mutant %s: %s' % (k, 'ALIVE' if alive else 'dead'))
            if alive:
                return 1
        print('binoracle_tools_539_check: %d/%d mutants dead' % (len(MUTANTS), len(MUTANTS)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
