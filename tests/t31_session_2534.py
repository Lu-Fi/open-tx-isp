#!/usr/bin/env python3
"""t31_session_2534.py [--mutate] [driver/t31]

openimp #2534: AE, gamma and white balance sets of a session do not reach the next one.  Host run of the code taken out
of tx_isp_tuning.c: session 1 sets values through t31_sess_keep(), the next open puts the bin back.
"""
import os
import re
import subprocess
import sys
import tempfile

HEAD = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define TPARAMS_OFF_DEFLICKER_PARA 0x248
#define TPARAMS_OFF_AE_ZONE_WEIGHT 0x348
#define TX_ISP_T31_AE_SCENE_UNSET -1
#define BANK 0x3000
static int bad, locked, tisp_bank_switch_lock, calls, mode_seen;
#define OK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
static void mutex_lock(int *l) { (void)l; OK(!locked); locked = 1; }
static void mutex_unlock(int *l) { (void)l; OK(locked); locked = 0; }
struct isp_tuning_data { int antiflicker, ae_comp, max_again, max_dgain, brightness; };
static struct { struct isp_tuning_data *tuning_data; int day_night; } dev, *ourISPdev = &dev;
static bool tuning_bin_loaded, t31_sess_kept;
static void *tparams_day, *tparams_night;
static int tisp_ae_backlight_requested = -1, tisp_ae_highlight_requested = -1, ae_freeze;
static u32 t31_flicker_hz = 50, tisp_ae_ctrls[38], tisp_wb_attr[7];
#include "tx_isp_ae_start.h"	/* openimp #2591: the open arms the start law when the AE has run */
#define T31_AES_HOLD 6U
static struct tx_isp_ae_start t31_ae_start;
static struct { u32 data[1]; } _ae_reg;
static u8 ae_comp_x = 0x80, day[BANK], night[BANK], bin[2][BANK];
static uint32_t tisp_csc_version_now; static int csc_calls;	/* openimp #2607 */
static int tisp_set_csc_version(int v) { OK(locked); csc_calls++; tisp_csc_version_now = v; return 1; }
static int tisp_day_or_night_s_ctrl_locked(u32 m)
{
	unsigned int i;

	calls++; mode_seen = m;
	/* everything the switch reads is the bin / the init state already */
	OK(locked); OK(!memcmp(day, bin[0], BANK)); OK(!memcmp(night, bin[1], BANK));
	for (i = 0; i < 38; i++) OK(!tisp_ae_ctrls[i]);
	for (i = 0; i < 7; i++) OK(!tisp_wb_attr[i]);
	OK(ae_comp_x == 0x80 && t31_flicker_hz == 50);
	OK(tisp_ae_backlight_requested == -1 && tisp_ae_highlight_requested == -1);
	return 0;
}
'''

MAIN = r'''
static const u32 cids[] = { 0x980918, 0x8000004, 0x800000a, 0x8000023, 0x8000024, 0x8000025, 0x8000028, 0x8000029, 0x800002a,
	0x800002b, 0x800002d, 0x800002f, 0x8000032, 0x8000034, 0x8000035, 0x8000037, 0x8000038 };
static struct isp_tuning_data tun;

static void sets(int v)	/* what the setters change: banks (stock offsets) and state */
{
	static const struct { int o, n; } w[] = { { 0x248, 12 }, { 0x254, 24 }, { 0x348, 900 }, { 0x6cc, 900 }, { 0xa50, 900 },
		{ 0x10e8, 16 }, { 0x2844, 258 } };
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(w); i++) { memset(day + w[i].o, v, w[i].n); memset(night + w[i].o, v + 1, w[i].n); }
	memset(tisp_ae_ctrls, v, sizeof(tisp_ae_ctrls)); memset(tisp_wb_attr, v, sizeof(tisp_wb_attr));
	tisp_ae_backlight_requested = tisp_ae_highlight_requested = 5; t31_flicker_hz = 60; ae_comp_x = 9; ae_freeze = 1;
	tun.antiflicker = 2; tun.ae_comp = 9; tun.max_again = tun.max_dgain = 7; tun.brightness = 33;
}

int main(void)
{
	unsigned int i;

	for (i = 0; i < BANK; i++) { bin[0][i] = day[i] = i * 7 + 1; bin[1][i] = night[i] = i * 11 + 3; }
	tisp_session_open(); OK(!calls);		/* first open: nothing loaded, no tuning data */
	t31_sess_keep(0x800002b); OK(!t31_sess_kept);	/* no banks yet */
	tparams_day = day; tparams_night = night;
	t31_sess_keep(0x800002b); OK(!t31_sess_kept);	/* a set before the bin is read */
	tuning_bin_loaded = true; dev.tuning_data = &tun;
	for (i = 0; i < 0x20; i++) { t31_sess_keep(0x980900 + i); if (i != 0x18) OK(!t31_sess_kept); t31_sess_kept = false; }
	t31_sess_keep(0x80000e1); OK(!t31_sess_kept);	/* day / night is no set of the picture */
	tisp_session_open(); OK(!calls);
	for (i = 0; i < ARRAY_SIZE(cids); i++) {
		ae_freeze = i & 1; dev.day_night = i & 1;
		t31_sess_keep(cids[i]); OK(t31_sess_kept);
		sets(0x55); t31_sess_keep(cids[i]); sets(0x66);	/* the second set must not keep the first one */
		calls = 0; tisp_session_open();
		OK(calls == 1); OK(mode_seen == (int)(i & 1)); OK(!t31_sess_kept); OK(!locked);
		OK(ae_freeze == (int)(i & 1));	/* the module parameter stays */
		OK(!tun.antiflicker && !tun.ae_comp && tun.max_again == 0x400 && tun.max_dgain == 0x400); OK(tun.brightness == 33);
		tisp_session_open(); OK(calls == 1);
	}
	OK(!t31_ae_start.armed);	/* the AE has not run yet */
	_ae_reg.data[0] = 1; tisp_session_open(); OK(calls == 1); OK(t31_ae_start.armed && t31_ae_start.wait == T31_AES_HOLD);
	/* openimp #2607: the colour matrix goes back to preset 0 with the session, alone (no AE / gamma set) and only when set */
	OK(!csc_calls);
	for (i = 1; i <= 4; i++) {
		tisp_csc_version_now = i; csc_calls = calls = 0;
		tisp_session_open(); OK(csc_calls == 1 && !tisp_csc_version_now && !calls && !locked);
		tisp_session_open(); OK(csc_calls == 1);
	}
	return bad;
}
'''


COMMON = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'driver', 'common')


def func(s, name):
    m = re.search(r'^(static )?(void|int) %s\([^;{]*\)\s*\{.*?^\}\n' % name, s, re.M | re.S)
    if not m:
        raise SystemExit('t31_session_2534: %s not found' % name)
    return m.group(0)


def order(body, *names):
    at = -1
    for n in names:
        at = body.find(n, at + 1)
        if at < 0:
            return 'order: "%s" missing after the previous one' % n
    return None


def run(t, m, tmp):
    e = (order(func(t, 'apical_isp_core_ops_s_ctrl'), 't31_sess_keep(ctrl->cmd);', 'switch (ctrl->cmd)')
         or order(func(t, 'tiziano_load_parameters'), 't31_sess_kept = false;', 'tisp_load_single_bin_file(')
         or order(func(m, 'tx_isp_open'), 'mutex_lock_interruptible(&tx_isp_open_mutex)', 'if (isp->refcnt) {', 'isp->refcnt = 1;',
                  'tisp_session_open();', 'mutex_unlock(&tx_isp_open_mutex);'))
    if e:
        return e
    blk = re.search(r'^static const struct \{ u16 off, len; \} t31_sess_range\[\].*?^static int t31_sess_freeze;[^\n]*\n', t, re.M | re.S)
    if not blk:
        raise SystemExit('t31_session_2534: t31_sess_range not found')
    p = os.path.join(tmp, 'm.c')
    with open(p, 'w') as f:
        f.write(HEAD + blk.group(0) + func(t, 't31_sess_copy') + func(t, 't31_sess_keep') + func(t, 'tisp_session_open') + MAIN)
    r = subprocess.run([os.environ.get('CC', 'gcc'), '-std=gnu99', '-O1', '-w', '-I', COMMON, '-o', p[:-2], p], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit('t31_session_2534: compile failed\n' + r.stderr[:1500])
    r = subprocess.run([p[:-2]], capture_output=True, text=True, timeout=60)
    return None if r.returncode == 0 else (r.stdout or r.stderr or 'rc %d' % r.returncode)


MUT = [('	{ TPARAMS_OFF_DEFLICKER_PARA, 0x24 },', '	{ TPARAMS_OFF_DEFLICKER_PARA, 0x0c },'),
       ('	{ TPARAMS_OFF_AE_ZONE_WEIGHT, 3 * 0x384 },', '	{ TPARAMS_OFF_AE_ZONE_WEIGHT, 0x384 },'), ('	{ 0x10e8, 0x10 },', '	{ 0x10e8, 0x08 },'),
       ('	{ 0x2844, 0x102 },', '	{ 0x2844, 0x100 },'), ('		keep += t31_sess_range[i].len;\n', ''),
       ('	if (!t31_sess_kept && tuning_bin_loaded', '	if (tuning_bin_loaded'), ('t31_sess_kept && tuning_bin_loaded &&', 't31_sess_kept &&'),
       ('		t31_sess_copy(tparams_night, t31_sess_bin[1], false);\n', ''), ('		t31_sess_copy(tparams_night, t31_sess_bin[1], true);\n', ''),
       ('		t31_sess_copy(tparams_day, t31_sess_bin[0], true);\n', ''), ('		tisp_ae_backlight_requested = TX_ISP_T31_AE_SCENE_UNSET;\n		tisp_ae', '		tisp_ae'),
       ('		tisp_ae_highlight_requested = TX_ISP_T31_AE_SCENE_UNSET;\n		t31', '		t31'), ('		t31_flicker_hz = 50;\n', ''),
       ('		ae_comp_x = 0x80;\n', ''), ('		ae_freeze = t31_sess_freeze;\n', '		ae_freeze = 0;\n'), ('		ae_freeze = t31_sess_freeze;\n', ''),
       ('		memset(tisp_ae_ctrls, 0, sizeof(tisp_ae_ctrls));\n		memset(tisp_wb_attr', '		memset(tisp_wb_attr'),
       ('		memset(tisp_wb_attr, 0, sizeof(tisp_wb_attr));\n', ''), ('			tuning->antiflicker = 0;\n			tuning->ae_comp', '			tuning->ae_comp'),
       ('s_ctrl_locked(ourISPdev->day_night ? 1 : 0)', 's_ctrl_locked(0)'), ('    t31_sess_keep(ctrl->cmd);\n', ''),
       ('	if (_ae_reg.data[0])	/* #2591', '	if (1)	/* #2591'), ('		tx_isp_ae_start_arm(&t31_ae_start, T31_AES_HOLD);\n', '		;\n'),
       ('	if (tisp_csc_version_now)\n		tisp_set_csc_version(0);\n', ''), ('	if (tisp_csc_version_now)\n', ''),
       ('	t31_sess_kept = false;\n	default_path', '	default_path')] + \
      [('	case %s:	' % c, '	case 0x%d:	' % (77 + i)) for i, c in enumerate(
          ('0x980918', '0x8000004', '0x800000a', '0x8000023', '0x8000024', '0x8000025', '0x8000028', '0x8000029', '0x800002a', '0x800002b',
           '0x800002d', '0x800002f', '0x8000032', '0x8000034', '0x8000035', '0x8000037', '0x8000038'))]


def main():
    a = [x for x in sys.argv[1:] if x != '--mutate']
    d = a[0] if a else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'driver', 't31')
    t, m = (open(os.path.join(d, f)).read() for f in ('tx_isp_tuning.c', 'tx_isp_module.c'))
    with tempfile.TemporaryDirectory() as tmp:
        e = run(t, m, tmp)
        if e:
            print('t31_session_2534: FAIL ' + e.strip()[:1500])
            return 1
        if '--mutate' in sys.argv:
            for x, y in MUT:
                if t.count(x) != 1:
                    print('t31_session_2534: mutant applies %d times: %s' % (t.count(x), x[:80]))
                    return 1
                if not run(t.replace(x, y), m, tmp):
                    print('t31_session_2534: mutant survived: %s' % x[:80])
                    return 1
            if not run(t, m.replace('    tisp_session_open();', ''), tmp):
                print('t31_session_2534: mutant survived: no call in tx_isp_open')
                return 1
            print('t31_session_2534: %d mutants killed' % (len(MUT) + 1))
    print('t31_session_2534: ok')
    return 0


sys.exit(main())
