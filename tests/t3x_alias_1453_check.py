#!/usr/bin/env python3
"""openimp #1453: T32/T33 name map for the per-function oracle (tools/ko_emu/t3x_alias.py + t3x_alias.tsv).
1. rules on a synthetic vendor symbol set: each rule maps its sample (statics included), the near misses stay NOVENDOR
2. frozen sample rows of the committed table, and specgen.vname uses a row only for the unit's own SoC
3. with T33_OEM_KO / T32_OEM_KO: the committed rows of that SoC equal a fresh run of the rules on this tree
4. oracle_auto --headers ownership: each included file has one owner unit (the defog headers on both SoCs)
5. --fncache keys header functions per function (a planted header change re-keys it and its callers only)
--mutate: a planted wrong row must fail 2 and 3 (the check itself is alive)."""
import os, shutil, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__)); TREE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(TREE, 'tools', 'ko_emu'))
import t3x_alias as ta

V = ta.Vendor({'tisp_s_osd_attr': 0x100, 'tisp_set_fps': 0x200, 'tisp_flicker_init': 0x2fa84,
               'normal_ae_dn_par_refresh': 0x300, 'tisp_g_bv': 0x400, 'dupf': 0x500, 'gamma_x.isra.3': 0x600,
               'tisp_lce_top_change_state': 0x700, 'isp_printf': 0x800,
               'tisp_defog_img_filter25': 0x900, 'tisp_ae_tune': 0xa00}, dups={'dupf'})
RULES = [   # our name, comment above it, expected vendor name (None = NOVENDOR), expected rule / reason start
    ('tisp_g_bv', '', 'tisp_g_bv', 'exact'),
    ('gamma_x_isra_3', '', 'gamma_x.isra.3', 'clone'),
    ('t32_tx_os_tisp_s_osd_attr_nl', '', 'tisp_s_osd_attr', 'prefix'),
    ('t33_aec_tisp_set_fps', '', 'tisp_set_fps', 'modprefix'),
    ('t32_defog_img_filter25', '', 'tisp_defog_img_filter25', 'tisp'),
    ('aw_flicker', ' tisp_flicker_init (vendor 0x2fa84): fliker_info zeroed ', 'tisp_flicker_init', 'lead'),   # a static
    ('aw_flicker2', ' tisp_flicker_init (vendor 0x2fa88): wrong address ', None, 'no vendor'),
    ('t33_aec_dn_par_refresh', ' normal_ae_dn_par_refresh: deflicker table ', 'normal_ae_dn_par_refresh', 'suffix'),
    ('aew_deflicker', ' normal_ae_dn_par_refresh (misc1.h): its callees ', None, 'no vendor'),   # comment names context only
    ('aw_none', ' tisp_g_bv: inside the init chain ', None, 'no vendor'),
    ('t33_dupf', '', None, 'ambiguous'),
    ('drv_rd', '', None, 'no vendor'),
]


def part1():
    bad = 0
    for n, c, want, why in RULES:
        got = ta.rule(n, c, V)
        if got[0] != want or not got[1].startswith(why):
            print('FAIL rule %s: got %s, want %s / %s' % (n, got, want, why)); bad += 1
    units = {n: ('u.c', '') for n in ('t32_tx_os_tisp_set_fps', 't32_aec_tisp_set_fps', 't32_tx_os_isp_printf')}
    units.update({'t32_blk_lce_top_change_state': ('u.c', ' tisp_lce_top_change_state: a '),
                  't32_pf_lce_top_change_state': ('u.c', ' tisp_lce_top_change_state: b ')})
    units.update({'t32_ae_tune': ('u.h', ''), 't33_ae_tune': ('v.h', '')})
    rows = ta.build(units, set(units) | {'isp_printf'}, V, 't33')
    want = {'t32_tx_os_tisp_set_fps': 'tisp_set_fps', 't32_aec_tisp_set_fps': None,       # stronger rule wins
            't32_tx_os_isp_printf': None,                                                     # ours has isp_printf too
            't32_blk_lce_top_change_state': None, 't32_pf_lce_top_change_state': None,        # equal claims: none
            't33_ae_tune': 'tisp_ae_tune', 't32_ae_tune': None}                               # own SoC prefix wins
    for n, w in want.items():
        if rows[n][0] != w:
            print('FAIL build %s: got %s, want %s' % (n, rows[n], w)); bad += 1
    return bad


FROZEN = [('t33', 'aw_flicker', 'tisp_flicker_init'), ('t33', 't32_tx_os_tisp_set_fps', 'tisp_set_fps'),
          ('t33', 't33_aec_tisp_set_fps', 'NOVENDOR'),       # the T33 build has the stronger prefix claim above
          ('t33', 't32_defog_img_filter25', 'tisp_defog_img_filter25'),
          ('t33', 't32_tx_os_tisp_s_osd_attr_nl', 'tisp_s_osd_attr'), ('t33', 'drv_rd', 'NOVENDOR'),
          ('t32', 't32_tx_os_tisp_set_fps', 'tisp_set_fps'), ('t32', 't32_aec_tisp_set_fps', 'NOVENDOR'),
          ('t32', 't32_tx_os_tisp_s_hv_flip', 'tisp_s_hv_flip')]


def table(path):
    out = {}
    for ln in open(path):
        c = ln.rstrip('\n').split('\t')
        if not ln.startswith('#') and len(c) >= 4:
            out[(c[0], c[1])] = (c[2], c[3])
    return out


SIG = [('t33', 't32_get_isp_clk', 'sig: ours 1, vendor 0'), ('t33', 't32_lce_get_distance_1dim', 'sig: ours 2, vendor 3'),
       ('t33', 't32_defog_img_filter25', '-'), ('t33', 't32_tx_os_tisp_s_osd_attr_nl', '-')]


def part2(path):
    bad = 0; t = table(path)
    sig = {}
    for ln in open(path):
        c = ln.rstrip('\n').split('\t')
        if not ln.startswith('#') and len(c) >= 5:
            sig[(c[0], c[1])] = c[4]
    for soc, n, w in SIG:      # signature check column (a de-globalized variant: a DEVIATION there is a spec gap)
        if sig.get((soc, n)) != w:
            print('FAIL sig %s %s: %s, want %s' % (soc, n, sig.get((soc, n)), w)); bad += 1
    # MIPS decoding of the vendor argument scan: lw v0,0(a0) reads a0; jr ra; addu v0,a1,a2 reads a1 a2
    if ta._srcs_dst(0x8c820000)[0] != (4,) or not ta._srcs_dst(0x03e00008)[2] or ta._srcs_dst(0x00a61021)[:2] != ((5, 6), 2):
        print('FAIL _srcs_dst decoding'); bad += 1
    if ta.n_params('void') != 0 or ta.n_params('u32 a, u64 b, int (*f)(int, int)') != 4:
        print('FAIL n_params'); bad += 1
    for soc, n, v in FROZEN:
        if t.get((soc, n), ('-',))[0] != v:
            print('FAIL table %s %s: %s, want %s' % (soc, n, t.get((soc, n)), v)); bad += 1
    import specgen
    m = ta.load(path)
    ksym = {'tisp_flicker_init': {'st_info': {'type': 'STT_FUNC'}}}
    saved = specgen.SOC_ALIAS, specgen.CUR_SOC[0]
    try:
        specgen.SOC_ALIAS = m
        specgen.CUR_SOC[0] = 't33'
        if specgen.vname('aw_flicker', ksym, {}) != 'tisp_flicker_init':
            print('FAIL specgen.vname: t33 aw_flicker not mapped'); bad += 1
        specgen.CUR_SOC[0] = 't32'
        if specgen.vname('aw_flicker', ksym, {}) != 'aw_flicker':
            print('FAIL specgen.vname: a t33 row was used for a t32 unit'); bad += 1
    finally:
        specgen.SOC_ALIAS, specgen.CUR_SOC[0] = saved
    return bad


def part3(path):
    bad = 0; t = table(path)
    for soc in ta.SOCS:
        ko = os.environ.get('%s_OEM_KO' % soc.upper())
        if not ko or not os.path.exists(ko):
            print('SKIP fresh %s rows (%s_OEM_KO not set)' % (soc, soc.upper())); continue
        units, every = ta.our_funcs(TREE, soc)
        rows = ta.build(units, every, ta.Vendor.from_ko(ko), soc)
        fresh = {(soc, n): (r[0] or 'NOVENDOR', r[1]) for n, r in rows.items()}
        old = {k: x for k, x in t.items() if k[0] == soc}
        # a mapped row (vendor name) must match both ways; NOVENDOR-only drift (a new or renamed glue function of
        # another change) is reported, not failed: it cannot change a mapping
        mapped = lambda d: {k: x for k, x in d.items() if x[0] != 'NOVENDOR'}
        diff = sorted(set(mapped(fresh).items()) ^ set(mapped(old).items()))
        drift = len(set(fresh) ^ set(old))
        if diff:
            print('FAIL %s: mapped rows differ from the rules (%d), first: %s; regenerate: t3x_alias.py --soc %s --write'
                  % (soc, len(diff), diff[:2], soc)); bad += 1
        else:
            print('%s: mapped rows equal a fresh run (%s)%s' % (soc, ta.counts(rows),
                  '; %d NOVENDOR rows drifted (info, regenerate with --write)' % drift if drift else ''))
    return bad


def part4():
    """oracle_auto --headers: every included header has exactly one owner unit, the defog filters are owned on both SoCs"""
    bad = 0
    for soc in ta.SOCS:
        own = ta.header_owner(TREE, soc)
        if own.get('driver/t32/tx_isp_t32_defog.h') is None:
            print('FAIL %s: tx_isp_t32_defog.h has no owner unit' % soc); bad += 1
        if any(f.startswith('driver/%s/' % soc) and f.endswith('.c') and '/' not in f[len('driver/%s/' % soc):] for f in own):
            print('FAIL %s: a unit .c is owned by another unit' % soc); bad += 1
        if 'driver/t32/tx_isp_t32_defog.h' not in ta.build_files(TREE, soc) and \
                os.path.realpath(os.path.join(TREE, 'driver/t32/tx_isp_t32_defog.h')) not in ta.build_files(TREE, soc):
            print('FAIL %s: tx_isp_t32_defog.h is not in the module sources' % soc); bad += 1
    return bad


def part5():
    """oracle_auto --headers --fncache: a function of an included header gets a per-function key; a planted change in
    it changes its key and its callers' keys only"""
    import oracle_fncache as fc
    d = tempfile.mkdtemp(); bad = 0
    unit = '#include "h.h"\nint top(int x) { return hb(x); }\nint solo(void) { return 7; }\n'
    hdr = 'static inline int ha(int x) { return x + 1; }\nstatic inline int hb(int x) { return x * 2; }\n'
    def keys(h):
        open(os.path.join(d, 'h.h'), 'w').write(h); open(os.path.join(d, 'u.c'), 'w').write(unit)
        return fc.function_keys(unit, 'B', {'ha', 'hb', 'top', 'solo'}, os.path.join(d, 'u.c'), [d])
    k0 = keys(hdr); k1 = keys(hdr.replace('x * 2', 'x * 3'))
    if not k0 or set(k0) != {'ha', 'hb', 'top', 'solo'}:
        print('FAIL fncache: header functions not keyed: %s' % sorted(k0 or {})); bad += 1
    else:
        ch = {f for f in k0 if k0[f] != k1[f]}
        if ch != {'hb', 'top'}:
            print('FAIL fncache: a planted change in header hb re-keyed %s, want hb top' % sorted(ch)); bad += 1
    shutil.rmtree(d)
    return bad


def main():
    bad = part1() + part2(ta.TSV) + part3(ta.TSV) + part4() + part5()
    if '--mutate' in sys.argv and not bad:
        with tempfile.NamedTemporaryFile('w', suffix='.tsv', delete=False) as f:
            f.write(open(ta.TSV).read().replace('t33\taw_flicker\ttisp_flicker_init', 't33\taw_flicker\ttisp_set_fps'))
        mb = part2(f.name); os.unlink(f.name)
        if not mb:
            print('FAIL mutant: a wrong t33 aw_flicker row was not caught'); bad += 1
        else:
            print('mutant caught')
    print('t3x_alias_1453_check: %s' % ('FAIL %d' % bad if bad else 'PASS'))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
