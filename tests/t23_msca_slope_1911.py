#!/usr/bin/env python3
"""openimp #1911: T23 scaler curve slope and shift come from the profile words, as stock 0x1886c..0x188f4 (were constants).
Expected values: the stock instructions followed by hand.  Vendor oracle: tools/ko_emu/hand_t23/tisp_msca_para_calc.spec
(T23_OEM_KO + T23_CORE_O).  usage: t23_msca_slope_1911.py [--mutate]"""
import os, re, struct, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
CORE = open(os.path.join(HERE, '../driver/t23/tx_isp_t23_core.c')).read()


def stock(p):
    r, half = (p[1] - p[0]) & 0xffff, ((p[1] - p[0]) & 0xffff) >> 1
    for t in range(8, 0, -1):
        v = ((p[3] - p[2]) << t) & 0xffffffff
        v = ((v - half if p[3] < p[2] else v + half) & 0xffffffff) // r if r else 0
        if (v + 128) & 0xffffffff < 257:
            return v, t
    return 0, 8


PTS = [(a, b, c, d) for a, b in ((150, 450), (0, 1), (0, 0), (150, 150), (449, 1023), (900, 150), (0, 70000))
       for c, d in ((128, 128), (0, 255), (64, 129), (129, 64), (255, 0), (0, 3000), (1000, 1001))]


def check(s):
    fns = ''
    for n in ('regtrace_t23_msca_curve_slope', 'tisp_msca_para_calc'):
        m = re.search(r'^(?:static )?(?:void|int32_t) %s\([^;{]*\)\n\{' % n, s, re.M)
        if not m:
            return 'function missing: ' + n
        fns += s[m.start():s.index('\n}\n', m.start()) + 3]
    offs = '\n'.join('#define %s %s' % x for x in re.findall(r'^\s*(T23_MSCA_(?:PARA|CFG)_\w+) = (\w+),', s, re.M))
    c = '''#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define EINVAL 22
%s
static unsigned char msca_ch0_scale_paras[32], msca_ch1_scale_paras[32], msca_ch2_scale_paras[32];
static uint32_t regtrace_t23_get_le32(const unsigned char *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static void regtrace_t23_put_le32(unsigned char *p, uint32_t v) { memcpy(p, &v, 4); }
%s
int main(void)
{
	static const uint32_t t[][6] = { %s };
	unsigned char *par[3] = { msca_ch0_scale_paras, msca_ch1_scale_paras, msca_ch2_scale_paras }; uint32_t cfg[16] = { 0 }, r[8]; unsigned i;
	cfg[T23_MSCA_CFG_FCROP_WIDTH / 4] = 1920; cfg[T23_MSCA_CFG_FCROP_HEIGHT / 4] = 1080;
	cfg[T23_MSCA_CFG_SCALE_WIDTH / 4] = 640; cfg[T23_MSCA_CFG_SCALE_HEIGHT / 4] = 360;
	for (i = 0; i < sizeof(t) / sizeof(t[0]); i++) {
		memcpy(par[i %% 3], t[i], 16);
		if (tisp_msca_para_calc(0, i %% 3, (uintptr_t)cfg)) return 2;
		memcpy(r, par[i %% 3], 32);
		if (memcmp(r, t[i], 16) || r[4] != t[i][4] || r[5] != t[i][5] || r[6] != 3 << 14 || r[7] != 3 << 14) {
			printf("points %%u %%u %%u %%u: slope %%d shift %%u, stock %%d %%u\\n", r[0], r[1], r[2], r[3], (int)r[4], r[5], (int)t[i][4], t[i][5]);
			return 1;
		}
	}
	return tisp_msca_para_calc(0, 0, 0) != -1;
}
''' % (offs, fns, ', '.join('{ %s }' % ', '.join('%uu' % x for x in p + stock(p)) for p in PTS))
    with tempfile.TemporaryDirectory() as t:
        open(t + '/t.c', 'w').write(c)
        r = subprocess.run(['gcc', '-w', '-O1', '-o', t + '/t', t + '/t.c'], capture_output=True, text=True)
        if r.returncode:
            return 'host build: ' + r.stderr[:600]
        r = subprocess.run([t + '/t'], capture_output=True, text=True, timeout=30)
        return (r.stdout.strip() or 'rc %d' % r.returncode) if r.returncode else ''


e = check(CORE)
if e:
    print('t23_msca_slope_1911: ' + e); sys.exit(1)
if '--mutate' in sys.argv:
    M = [('bits = 8; bits; bits--', 'bits = 7; bits; bits--'), ('value - (range >> 1) :', 'value + (range >> 1) :'), ('value + 128U < 257U', 'value + 128U < 256U'),
         ('range ? value / range : 0;', 'range ? (uint32_t)((int32_t)value / (int32_t)range) : 0;'), ('T23_MSCA_PARA_REG70_LOW)) & 0xffffU;', 'T23_MSCA_PARA_REG70_LOW));'),
         ('T23_MSCA_PARA_PHASE, phase);', 'T23_MSCA_PARA_PHASE, 0);'), ('T23_MSCA_PARA_TAPS, shift);', 'T23_MSCA_PARA_TAPS, 8);')]
    for a, b in M:
        assert CORE.count(a) == 1, a
        if not check(CORE.replace(a, b)):
            print('mutant survived: ' + a); sys.exit(1)
    print('t23_msca_slope_1911: %d mutants die' % len(M))
ko, obj = os.environ.get('T23_OEM_KO', ''), os.environ.get('T23_CORE_O', '')
if os.path.isfile(ko) and os.path.isfile(obj):
    emu = os.path.join(HERE, '../tools/ko_emu')
    r = subprocess.run([sys.executable, emu + '/t33_binoracle.py', ko, obj, emu + '/hand_t23/tisp_msca_para_calc.spec', '--n', '300'], capture_output=True, text=True)
    if r.returncode or ' 0 mismatches' not in r.stdout.strip().split('\n')[-1]:
        print('t23_msca_slope_1911: oracle red'); sys.exit(1)
print('t23_msca_slope_1911: ok')
