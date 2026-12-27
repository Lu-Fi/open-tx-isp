#!/usr/bin/env python3
"""t30_dn_strength_2546.py [--mutate] [repo]   (openimp #2546, beyond vendor)

T30: sinter, temper and defect pixel strength stay across a day/night switch.  Host run of the driver's functions on day
and night tables, with the library's own scaling (column 1 * ratio / 100, rounded down).
"""
import os
import re
import subprocess
import sys
import tempfile

F, R = 'driver/t30/tx_isp_t30_tuning_ctl.h', 'driver/t30/tx_isp_t30_recovered.c'
C = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int32_t s32;
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define GFP_ATOMIC 0
#define TCTL_DIR_SET 0
static int live, nomem;
static void *kzalloc(size_t n, int f) { (void)f; if (nomem) return NULL; live++; return calloc(1, n); }
static void kfree(void *p) { live -= p != NULL; free(p); }
struct tx_isp_t30_lookup_table { void *ptr; u16 rows, cols, width; };
@DEFS@
static u8 live_tbl[256][256]; static u32 live_len[256];
static int32_t apical_api_calibration(u32 id, u32 dir, uintptr_t d, u32 n, uintptr_t st) { (void)st; if (dir) return 1; memcpy(live_tbl[id], (void *)d, n); live_len[id] = n; return 0; }
static struct tx_isp_t30_lookup_table *bank[2][256]; static int dn;
static struct tx_isp_t30_lookup_table *tctl_table(void *t, void *c, u32 i) { (void)t; (void)c; return bank[dn][i]; }
@CODE@
#define OK(c) do { if (!(c)) { printf("line %d: %s (id %02x p %u)\n", __LINE__, #c, id, p); bad = 1; } } while (0)
static u16 day16[] = { 0, 40, 256, 90, 512, 133, 768, 250, 1024, 0 }, night16[] = { 0, 55, 300, 100, 600, 177, 900, 1000 };
static u8 day8[] = { 0, 10, 4, 77, 9, 200 }, night8[] = { 1, 33, 5, 128 };
static struct tx_isp_t30_lookup_table d16 = { day16, 5, 2, 2 }, n16 = { night16, 4, 2, 2 }, d8 = { day8, 3, 2, 1 }, n8 = { night8, 2, 2, 1 };
static void scale(void *out, const struct tx_isp_t30_lookup_table *t, u32 p)
{
	u32 r;
	memcpy(out, t->ptr, t->rows * 2 * t->width);
	for (r = 0; r < t->rows; r++)
		if (t->width == 1) { u32 v = ((u8 *)t->ptr)[2 * r + 1] * p / 100; ((u8 *)out)[2 * r + 1] = v > 255 ? 255 : v; }
		else { u32 v = ((u16 *)t->ptr)[2 * r + 1] * p / 100; ((u16 *)out)[2 * r + 1] = v > 65535 ? 65535 : v; }
}
static void reload(int m) { unsigned int i; dn = m; for (i = 0; i < 3; i++) { struct tx_isp_t30_lookup_table *t = bank[m][tctl_ratio[i].index]; memcpy(live_tbl[tctl_ratio[i].id], t->ptr, t->rows * 2 * t->width); } tctl_ratio_replay(bank[m]); }
int main(void)
{
	static const u32 P[] = { 0, 1, 30, 50, 99, 100, 101, 128, 150, 200 };
	static const u32 ids[3][2] = { { 0x84, 0xcd }, { 0x6d, 0x2e }, { 0x53, 0x88 } };
	int bad = 0, w; u32 i, k, id = 0, p = 0; u8 u[64], e[64];

	for (w = 1; w <= 2; w++) for (k = 0; k < 3; k++) {
		id = ids[k][0];
		for (i = 0; i < 3; i++) { bank[0][ids[i][1]] = w == 1 ? &d8 : &d16; bank[1][ids[i][1]] = w == 1 ? &n8 : &n16; }
		for (i = 0; i < ARRAY_SIZE(P); i++) {
			struct tx_isp_t30_lookup_table *d = bank[0][ids[k][1]], *n = bank[1][ids[k][1]];
			u32 ds = d->rows * 2 * d->width, ns = n->rows * 2 * n->width, r, o = ids[(k + 1) % 3][0];

			p = P[i];
			if (w == 1 && p > 127) continue;	/* the library wraps a byte: not a ratio */
			tctl_ratio_reset(); dn = 0;
			scale(u, d, p);
			tctl_ratio_learn(NULL, NULL, id, u, ds);
			reload(1);
			for (r = 0; r < n->rows; r++) {		/* within one unit in 100 of the wanted night table */
				u32 got = tctl_cell(live_tbl[id], 2 * r + 1, n->width), b = tctl_cell(n->ptr, 2 * r + 1, n->width), want = b * p / 100;
				OK(got + 1 + b / 100 >= want && got <= want + 1 + b / 100);
				OK(tctl_cell(live_tbl[id], 2 * r, n->width) == tctl_cell(n->ptr, 2 * r, n->width));
			}
			if (p >= 101 || p <= 99) OK(memcmp(live_tbl[id], n->ptr, ns));
			else OK(!memcmp(live_tbl[id], n->ptr, ns));
			OK(!memcmp(live_tbl[o], n->ptr, ns));	/* the other tables are the bank's */
			reload(0); OK(!memcmp(live_tbl[id], u, ds));	/* back at day: exactly the user's table */
			reload(1); reload(0); OK(!memcmp(live_tbl[id], u, ds));	/* does not add up */
			tctl_ratio_reset(); reload(0); OK(!memcmp(live_tbl[id], d->ptr, ds));
			OK(!live);
		}
	}
	/* not a scaled table: the switch gives the bank's, as on stock; and it ends an earlier strength */
	id = 0x6d;
	for (i = 0; i < 7; i++) {
		tctl_ratio_reset(); dn = 0; scale(e, &d16, 150); tctl_ratio_learn(NULL, NULL, id, e, 20); OK(tctl_ratio[1].percent == 150);
		scale(u, &d16, 150);
		if (i == 0) ((u16 *)u)[2] = 7;		/* gain column changed */
		if (i == 1) ((u16 *)u)[3] += 40;	/* one row more */
		if (i == 2) ((u16 *)u)[9] = 1;		/* a zero row got a value */
		if (i == 5) ((u16 *)u)[1] -= 20;	/* the first row less */
		if (i == 6) ((u16 *)u)[7] = 376;	/* at least 151 % there, at most 150 % in row 2 */
		tctl_ratio_learn(NULL, NULL, id, u, i == 3 ? 16 : 20);
		if (i == 4) { d16.cols = 1; d16.rows = 10; tctl_ratio_learn(NULL, NULL, id, u, 20); d16.cols = 2; d16.rows = 5; }
		OK(tctl_ratio[1].percent == 100);
	}
	n16.width = 4; tctl_ratio[1].percent = 150; live_len[id] = 0; tctl_ratio_replay(bank[1]); OK(!live_len[id]); n16.width = 2;
	nomem = 1; tctl_ratio_replay(bank[1]); OK(!live_len[id]); nomem = 0;
	tctl_ratio[1].percent = 70000; tctl_ratio_replay(bank[1]); OK(((u16 *)live_tbl[id])[1] == 38500 && ((u16 *)live_tbl[id])[7] == 65535);	/* limit, no wrap */
	tctl_ratio_learn(NULL, NULL, 0x99, u, 20); OK(tctl_ratio[1].percent == 70000);
	return bad;
}
'''


def func(s, name):
    m = re.search(r'^static [^\n;]*\b%s\([^;{]*\)\n\{.*?^\}\n' % name, s, re.M | re.S)
    if not m:
        raise SystemExit('t30_dn_strength_2546: %s not found' % name)
    return m.group(0)


def order(what, body, *names):
    at = -1
    for n in names:
        at = body.find(n, at + 1)
        if at < 0:
            return '%s: "%s" missing after the previous one' % (what, n)
    return None


def run(src, tmp):
    s, r = src[F], src[R]
    e = (order('set', func(s, 'tctl_table_set'), 'apical_api_calibration(info.id, 0,', 'if (ret)', 'else\n\t\ttctl_ratio_learn(tuning, core, info.id, data, size);', 'kfree(data);')
         or order('reload', func(s, 'tx_isp_t30_daynight_reload'), 'i < ARRAY_SIZE(tctl_dn_tables)', 'tctl_ratio_replay(tbl);', 'tctl_dn_regs[i][1]')
         or order('core init', func(r, 'tx_isp_t30_load_parameters'), 'tx_isp_t30_install_parameters(param);', 'tctl_ratio_reset();'))
    if e:
        return e
    defs = '\n'.join(re.findall(r'^#define TCTL_(?:CAL|TBL)_(?:TEMPER|SINTER|DP)_\w+\s+0x\w+', s, re.M))
    st = re.search(r'^static struct \{[^}]*\} tctl_ratio\[\].*?^\};\n', s, re.M | re.S).group(0)
    code = st + '\n'.join(func(s, n) for n in ('tctl_cell', 'tctl_ratio_of', 'tctl_ratio_learn', 'tctl_ratio_replay', 'tctl_ratio_reset'))
    p = os.path.join(tmp, 'h')
    with open(p + '.c', 'w') as f:
        f.write(C.replace('@DEFS@', defs).replace('@CODE@', code))
    q = subprocess.run([os.environ.get('CC', 'gcc'), '-std=gnu99', '-O1', '-w', '-o', p, p + '.c'], capture_output=True, text=True)
    if q.returncode:
        return 'compile: ' + q.stderr[:1200]
    q = subprocess.run([p], capture_output=True, text=True, timeout=60)
    return None if q.returncode == 0 else (q.stdout or q.stderr or 'rc %d' % q.returncode)[:600]


MUT = [(F, a, b) for a, b in (
    ('	tctl_ratio_replay(tbl);	/* openimp #2546 */\n', ''),
    ('size != (u32)t->rows * 2 * t->width || t->width > 2)\n		return 100;\n	for', 't->width > 2)\n		return 100;\n	for'),
    ('		if (tctl_cell(user, 2 * r, t->width) != tctl_cell(t->ptr, 2 * r, t->width))\n			return 100;\n', ''), ('			if (u)\n				return 100;\n', ''),
    ('(100 * u + b - 1) / b;', '100 * u / b;'), ('(100 * (u + 1) + b - 1) / b - 1;', '(100 * (u + 1) + b - 1) / b;'), ('		lo = max(lo, l);\n', '		lo = l;\n'), ('		hi = min(hi, h);\n', '		hi = h;\n'),
    ('	if (lo > hi || hi', '	if (hi'), ('		return 100;\n	return lo;', '		return 100;\n	return lo + 1;'), ('		if (p == 100 || !t', '		if (!p || p == 100 || !t'),
    ('|| !t->width || t->width > 2)\n			continue;', '|| !t->width)\n			continue;'), ('((u8 *)buf)[2 * r + 1] = min(v, 0xffU);', '((u8 *)buf)[2 * r] = min(v, 0xffU);'), ('= min(v, 0xffffU);', '= v;'),
    ('* p >> 2) / 25;', '* p >> 2) / 24;'), ('		kfree(buf);\n	}\n}\n\n/* core', '	}\n}\n\n/* core'), ('		tctl_ratio[i].percent = 100;', '		;'), ('		if (tctl_ratio[i].id == id)\n', ''))] + [
    (R, '	tctl_ratio_reset();	/* openimp #2546 */\n', '')]


def main():
    a = [x for x in sys.argv[1:] if x != '--mutate']
    repo = a[0] if a else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
    src = {f: open(os.path.join(repo, f), encoding='utf-8', errors='surrogateescape').read() for f in (F, R)}
    with tempfile.TemporaryDirectory() as tmp:
        e = run(src, tmp)
        if e:
            print('t30_dn_strength_2546: FAIL ' + e.strip())
            return 1
        if '--mutate' in sys.argv:
            for f, x, y in MUT:
                if src[f].count(x) != 1:
                    print('t30_dn_strength_2546: mutant applies %d times: %s' % (src[f].count(x), x[:80]))
                    return 1
                e = run(dict(src, **{f: src[f].replace(x, y)}), tmp)
                if not e or e.startswith('compile'):
                    print('t30_dn_strength_2546: mutant %s: %s' % (e or 'survived', x[:100]))
                    return 1
            print('t30_dn_strength_2546: %d mutants killed' % len(MUT))
    print('t30_dn_strength_2546: ok')
    return 0


sys.exit(main())
