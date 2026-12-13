#!/usr/bin/env python3
"""openimp #1291: host selftest of the per-function oracle cache keys (tools/ko_emu/oracle_fncache.py).
A planted change in a callee must change the keys of the callee and of all its transitive callers and nothing else;
tables, macros, enums, preprocessor lines and __LINE__ users are followed; comments and moves are not changes."""
import os, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools', 'ko_emu'))
import oracle_fncache as fc

UNIT = r'''#include <linux/kernel.h>
#define SCALE(x) ((x) * K_MUL)
#define K_MUL 3
enum mode { M_OFF, M_ON = 4 };
struct ctx { int v; };
static int tbl[4] = { 1, 2, 3, 4 };
static int (*ops[])(int) = { leaf_c, NULL };
static DEFINE_MUTEX(lk);
static int leaf_c(int x)
{
	return x + 1;     /* the planted change goes here */
}
static int mid_b(int x) { return leaf_c(x) * 2; }
int top_a(struct ctx *c) { return mid_b(c->v); }
int tab_d(int i) { return tbl[i & 3]; }
int mac_e(int x) { return SCALE(x); }
int enum_g(void) { return M_ON; }
int lock_h(void) { mutex_lock(&lk); return 0; }
int ops_i(int x) { return ops[0](x); }
int line_j(int x) { WARN_ON(x); return 0; }
int solo_f(void)
{
	const char *s = "leaf_c } {";   // names and braces in strings are no references
	return 7;
}
'''


def keys(t):
    k = fc.function_keys(t, 'base')
    assert k is not None, 'unit does not parse'
    return k


def changed(a, b):
    return sorted(f for f in a if a[f] != b.get(f))


fails = []


def expect(name, t2, want, base=UNIT):
    got = changed(keys(base), keys(t2))
    if got != sorted(want):
        fails.append('%s: changed %s, expected %s' % (name, got, sorted(want)))
    else:
        print('ok  %-28s -> %s' % (name, ','.join(got) or '(none)'))


k0 = keys(UNIT)
want_funcs = {'leaf_c', 'mid_b', 'top_a', 'tab_d', 'mac_e', 'enum_g', 'lock_h', 'ops_i', 'line_j', 'solo_f'}
if set(k0) != want_funcs:
    fails.append('functions found %s' % sorted(k0))
expect('callee body (planted)', UNIT.replace('return x + 1;', 'return x + 2;'), ['leaf_c', 'mid_b', 'top_a', 'ops_i'])
expect('middle body', UNIT.replace('* 2;', '* 5;'), ['mid_b', 'top_a'])
expect('comment only', UNIT.replace('the planted change goes here', 'just a note'), [])
expect('whitespace only', UNIT.replace('return leaf_c(x) * 2;', 'return  leaf_c( x )\t* 2;'), [])
expect('asm comment count', UNIT.replace('/* the planted', '/* asm: lw v0 */ /* the planted'), ['leaf_c', 'mid_b', 'top_a', 'ops_i'])
expect('table initialiser', UNIT.replace('{ 1, 2, 3, 4 }', '{ 1, 2, 3, 5 }'), ['tab_d'])
expect('nested macro', UNIT.replace('#define K_MUL 3', '#define K_MUL 4'), ['mac_e'])
expect('enum value', UNIT.replace('M_ON = 4', 'M_ON = 5'), ['enum_g'])
expect('file-scope macro stmt', UNIT.replace('DEFINE_MUTEX(lk)', 'DEFINE_SPINLOCK(lk)'), ['lock_h'])
expect('struct layout', UNIT.replace('struct ctx { int v; };', 'struct ctx { int pad; int v; };'), ['top_a'])
expect('include line', UNIT.replace('<linux/kernel.h>', '<linux/slab.h>'), sorted(want_funcs))
moved = UNIT.replace('int solo_f(void)', '/* one\n two\n three */\nint solo_f(void)')
expect('move down (no __LINE__)', UNIT.replace('int tab_d', '\n\n\nint tab_d'), ['line_j'])
expect('moved after comment', moved, [])
expect('string contents', UNIT.replace('"leaf_c } {"', '"other"'), ['solo_f'])
expect('new #if around one func', UNIT.replace('int solo_f(void)', '#ifdef CONFIG_FOO\nint solo_f(void)') + '#endif\n', ['solo_f'])
expect('#line before line_j', UNIT.replace('int line_j', '#line 900\nint line_j'), ['line_j'])
expect('#undef of a macro', UNIT.replace('int mac_e', '#undef K_MUL\n#define K_MUL 3\nint mac_e'), ['line_j', 'mac_e'])
CH = UNIT + '#ifdef STATS\nstatic int body_x(int a)\n#else\nint isr_x(int a)\n#endif\n{\n\treturn leaf_c(a);\n}\n'
kc = fc.function_keys(CH, 'b')
if not kc or 'isr_x' not in kc or 'body_x' not in kc:
    fails.append('#ifdef around a function header: names %s' % sorted(kc or []))
else:
    expect('callee of #if-header func', CH.replace('return x + 1;', 'return x + 2;'), ['leaf_c', 'mid_b', 'top_a', 'ops_i', 'body_x', 'isr_x'], CH)
CI = UNIT + '#ifdef V4L2\nstatic struct ctx cfg = {\n#else\nstatic const struct ctx cfg = {\n#endif\n\t.v = 1,\n};\nint use_cfg(void) { return cfg.v; }\n'
expect('#ifdef around an initialiser', CI.replace('.v = 1', '.v = 2'), ['use_cfg'], CI)
if fc.function_keys(UNIT + '#endif\n', 'b') is not None:
    fails.append('a stray #endif must give None (re-run all)')
expect('new unrelated function', UNIT + 'int new_k(void) { return 1; }\n', [])
if fc.function_keys(UNIT.replace('static int mid_b(int x) {', 'static int mid_b(int x) {{'), 'b') is not None:
    fails.append('unbalanced braces must give None (re-run all)')
else:
    print('ok  unbalanced braces            -> None (all re-run)')
# plan: changed keys + RUN-OURS edges (helper inside a re-run spec, caller of a re-run helper)
prev = {f: (k0[f], 1, set(), ['x'] * 8) for f in k0}
prev['top_a'] = (k0['top_a'], 1, {'mid_b'}, ['x'] * 8)
prev['ops_i'] = (k0['ops_i'], 1, set(), ['x'] * 7 + ['TIMEOUT after 420 s'])
k1 = dict(k0, tab_d='new')
p = fc.plan(k1, prev, list(k0))
if p != {'tab_d', 'ops_i'}:
    fails.append('plan %s' % sorted(p))
p = fc.plan(dict(k0, mid_b='new'), prev, list(k0))
if p != {'mid_b', 'top_a', 'ops_i'}:
    fails.append('plan helper->caller %s' % sorted(p))
p = fc.plan(dict(k0, top_a='new'), prev, list(k0))
if p != {'mid_b', 'top_a', 'ops_i'}:
    fails.append('plan caller->helper %s' % sorted(p))
if fc.plan(None, prev, list(k0)) != set(k0):
    fails.append('plan without keys must re-run all')
if fc.shift_note('x alive:40: a -> b alive:7: c', 3) != 'x alive:43: a -> b alive:10: c':
    fails.append('shift_note')
print('ok  plan / RUN-OURS closure / shift_note' if not fails else '')
# #includes inside the tree: header items join the graph, an .inc inside a body belongs to that function
import shutil, tempfile
tmp = tempfile.mkdtemp(prefix='fncache_check.')
try:
    os.makedirs(tmp + '/include')
    files = {'include/hdr.h': '#ifndef HDR_H\n#define HDR_H\n#define H_GAIN 2\nstruct hs { int a; };\n'
                              'static inline int h_inl(int x) { return x * H_GAIN; }\n#endif\n',
             'body.inc': '\tv += 3;\n',
             'u.c': '#include "include/hdr.h"\n#include <linux/kernel.h>\nint use_inl(int x) { return h_inl(x); }\n'
                    'int use_struct(struct hs *p) { return p->a; }\nint use_inc(int v)\n{\n#include "body.inc"\n\treturn v;\n}\n'
                    'int plain(void) { return 1; }\n'}

    def ukeys(patch=None):
        for f, t in files.items():
            open('%s/%s' % (tmp, f), 'w').write(patch(f, t) if patch else t)
        return fc.function_keys(open(tmp + '/u.c').read(), 'base', None, tmp + '/u.c', [tmp + '/include'])
    h0 = ukeys()
    for name, patch, want in (
            ('header macro', lambda f, t: t.replace('H_GAIN 2', 'H_GAIN 3'), ['h_inl', 'use_inl']),
            ('header struct', lambda f, t: t.replace('int a;', 'int z; int a;'), ['use_struct']),
            ('header comment', lambda f, t: t.replace('#endif', '/* x */\n#endif'), []),
            ('body .inc', lambda f, t: t.replace('v += 3', 'v += 4'), ['use_inc'])):
        got = changed(h0, ukeys(patch))
        if got != want:
            fails.append('%s: changed %s, expected %s' % (name, got, want))
        else:
            print('ok  %-28s -> %s' % (name, ','.join(got) or '(none)'))
finally:
    shutil.rmtree(tmp)
# the base of the keys hashes only the tools a row depends on (not every diff_*.py of tools/ko_emu)
sys.argv = ['x']
import oracle_auto
deps = [os.path.basename(p) for p in oracle_auto.tool_deps()]
if 'specgen.py' not in deps or 't33_binoracle.py' not in deps or any(d.startswith('diff_') for d in deps):
    fails.append('tool_deps %s' % deps)
else:
    print('ok  tool deps                    -> %d files' % len(deps))
if fails:
    print('FAIL\n  ' + '\n  '.join(fails)); sys.exit(1)
print('oracle_fncache_check: PASS')
