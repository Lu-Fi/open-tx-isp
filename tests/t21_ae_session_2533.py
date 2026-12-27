#!/usr/bin/env python3
"""t21_ae_session_2533.py [--mutate] [repo]   (openimp #2533, beyond vendor)

T21: a new session starts with the exposure of the last one.  Host run of driver/t21/tx_isp_t21_ae_keep.h and of the
functions of tx_isp_t21_recovered.c around it.
"""
import os
import re
import subprocess
import sys
import tempfile

H, R = 'driver/t21/tx_isp_t21_ae_keep.h', 'driver/t21/tx_isp_t21_recovered.c'
C = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
#define min(a, b) ((a) < (b) ? (a) : (b))
#define ACCESS_ONCE(x) (x)
#include "tx_isp_t21_ae_keep.h"
struct t21_ae_ctrls_view { u32 manual_mode, r[8], ev_q10, total_gain_log2, again_log2, s, it_manual, t[2]; };
struct sens { u16 total_height; }; struct t21_sensor_bridge_runtime { struct sens *sensor; u32 fps; };
static struct sens sens = { 1125 }; static struct t21_sensor_bridge_runtime core = { &sens, 25 << 16 | 1 }, *g_ispcore = &core;
static u8 _ae_result[16] __attribute__((aligned(4))), tisp_ae_ctrls[64] __attribute__((aligned(4))), _exp_parameter[44] __attribute__((aligned(4))), _AePointPos[8] __attribute__((aligned(4))) = { 10 },
	trig_cal[4] __attribute__((aligned(4))), _ae_wm_q[60] __attribute__((aligned(4))), _ae_stat[20] __attribute__((aligned(4))), tparams[40000];
static uintptr_t ftune; static unsigned int t21_ae_session_keep = 1;
static u32 s_it, s_ag, dg1, dg2, runs, initrc;
#define LIFT_CALL(fn, a0, a1, a2, a3) fn((a0), (a1), (a2), (a3), 0)
static u64 L_tisp_set_sensor_integration_time(u32 a, u32 b, u32 c, u32 d, u32 e) { s_it = a; return 0; }
static u64 L_tisp_set_sensor_analog_gain(u32 a, u32 b, u32 c, u32 d, u32 e) { s_ag = a; return 0; }
static u64 L_system_reg_write_ae(u32 a, u32 b, u32 c, u32 d, u32 e) { if (a == 2 && b == 1032) dg1 = c; if (a == 2 && b == 1036) dg2 = c; return 0; }
static u64 L_fix_point_mult3_32(u32 q, u32 a, u32 b, u32 c, u32 d) { return ((u64)a * b >> q) * c >> q; }
static u64 L_tiziano_ae_init(u32 h, u32 w, u32 m, u32 d, u32 e) { memset(tisp_ae_ctrls, 0, 64); if (initrc) return (u32)-1; memcpy(_ae_result, tparams + 29572, 16); s_it = ((u32 *)_ae_result)[2]; ftune = 1; return 0; }
static u32 total_gain_old, again_old, evs, evv[16];
static int tisp_event_push(u32 *ev) { evs = evs << 4 | ev[2]; evv[ev[2]] = ev[4]; return 0; }
static u64 L_fix_point_mult2_32(u32 q, u32 a, u32 b, u32 c, u32 d) { return (u64)a * b >> q; }
static u64 L_tisp_log2_fixed_to_fixed(u32 v, u32 a, u32 b, u32 c, u32 d) { return v + a * b; }
static u32 next[4], mean, target;
static int32_t t21_ae_process_run(void) { runs++; memcpy(_ae_result, next, 16); ((u32 *)_ae_wm_q)[14] = mean; ((u32 *)_ae_stat)[0] = target; ftune = 0; ((u32 *)trig_cal)[0] = 1; return 7; }
@CODE@
#define RES ((u32 *)_ae_result)
#define CT ((u32 *)tisp_ae_ctrls)
#define OK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
static void step(u32 dg, u32 it, u32 ag, u32 m, u32 t) { next[1] = dg; next[2] = it; next[3] = ag; mean = m; target = t; tisp_ae_process(); }
static int kept(u32 dg, u32 it, u32 ag) { return RES[1] == dg && RES[2] == it && RES[3] == ag && s_it == it && s_ag == ag && dg1 == (dg << 16 | dg) && dg2 == dg1; }
#define BIN (RES[2] == 9 && t21_aek.hold == 0)
int main(void)
{
	static const u32 start[4] = { 1, 1024, 9, 2048 };
	u32 *exp = (u32 *)_exp_parameter; int bad = 0, i;

	memcpy(tparams + 29572, start, 16); exp[2] = 1121; exp[3] = 16 << 10; exp[4] = 4 << 10;
	OK(tiziano_ae_init(1080, 1920, 1) == 0 && BIN);				/* first session: the bin */
	OK(tiziano_ae_init(1080, 1920, 1) == 0 && BIN);				/* the AE never ran */
	step(1200, 500, 4096, 60, 60); OK(runs == 1);
	((u32 *)trig_cal)[0] = 1; s_ag = dg1 = 0;
	OK(tiziano_ae_init(1080, 1920, 1) == 0 && kept(1200, 500, 4096));	/* second one: the last exposure, sent */
	OK(CT[9] == (u32)((((u64)(500 << 10) * 4096) >> 10) * 1200 >> 10) && !((u32 *)trig_cal)[0] && ftune == 1);
	runs = evs = 0; for (i = 0; i < 4; i++) { OK(tisp_ae_process() == 0 && !runs && ftune == 1); OK(evs == 0x645); }	/* once: EV, total, analog gain */
	OK(evv[6] == CT[9] && total_gain_old == (4096 * 1200 >> 10) << 6 && evv[4] == total_gain_old + 256 && CT[10] == evv[4]);
	OK(again_old == 4096 << 6 && evv[5] == again_old + 256 && CT[11] == evv[5]);
	step(1100, 480, 4096, 60, 60); OK(runs == 1 && RES[2] == 480);
	exp[2] = 300; exp[3] = 3000; exp[4] = 1050;				/* limits of this session */
	tiziano_ae_init(1080, 1920, 1); OK(kept(1050, 300, 3000)); exp[2] = 1121; exp[3] = 16 << 10; exp[4] = 4 << 10;
	core.fps = 15 << 16 | 1; sens.total_height = 1875; tiziano_ae_init(1080, 1920, 1); OK(t21_aek.hold == 4);	/* same line rate */
	core.fps = 25 << 16 | 1; sens.total_height = 1130; tiziano_ae_init(1080, 1920, 1); OK(t21_aek.hold == 4);	/* rounding */
	sens.total_height = 1125; tiziano_ae_init(1080, 1920, 1);
	for (i = 0; i < 5; i++) {						/* another mode: the bin, then it counts */
		t21_aek.hold = 0; step(1200, 500, 4096, 60, 60); tiziano_ae_init(1080, 1920, 1);
		t21_aek.hold = 0; step(1200, 500, 4096, 60, 60); s_it = 0;
		if (i == 2) core.fps = 30 << 16 | 1;
		if (i == 3) core.fps = 25 << 16;
		if (i == 4) g_ispcore = 0;
		tiziano_ae_init(1080 - 8 * (i == 0), 1920 - 8 * (i == 1), 1); OK(BIN && !t21_aek.judge);
		tiziano_ae_init(1080 - 8 * (i == 0), 1920 - 8 * (i == 1), 1); OK(BIN);
		core.fps = 25 << 16 | 1; g_ispcore = &core;
	}
	core.fps = 0; tiziano_ae_init(1080, 1920, 1); step(1200, 500, 4096, 60, 60); tiziano_ae_init(1080, 1920, 1); OK(BIN);	/* rate unknown */
	core.fps = 25 << 16 | 1; tiziano_ae_init(1080, 1920, 1); step(1200, 500, 4096, 60, 60);
	initrc = 1; OK(tiziano_ae_init(1080, 1920, 1) == -1 && !t21_aek.hold); initrc = 0;
	t21_ae_session_keep = 0; tiziano_ae_init(1080, 1920, 1); OK(BIN && !t21_aek.judge); t21_ae_session_keep = 1;
	/* manual AE: no wait, not kept */
	for (i = 0; i < 14; i += 13) {
		tiziano_ae_init(1080, 1920, 1); OK(t21_aek.hold == 4 && t21_aek.judge); CT[i] = 1; runs = 0; step(2000, 7, 9000, 255, 60);
		OK(runs == 1 && RES[2] == 7 && !t21_aek.judge); tiziano_ae_init(1080, 1920, 1); OK(kept(1200, 500, 4096));
	}
	/* the light came on: the bin's start exposure, wait, then normal; once */
	runs = 0; for (i = 0; i < 4; i++) tisp_ae_process();
	((u32 *)trig_cal)[0] = 1; step(1200, 460, 4096, 180, 60); OK(kept(1024, 9, 2048) && t21_aek.hold == 4 && ftune == 1 && !((u32 *)trig_cal)[0]);
	OK(RES[0] == 1);
	for (i = 0; i < 4; i++) tisp_ae_process();
	OK(runs == 1); step(1200, 460, 4096, 180, 60); OK(RES[2] == 460 && !t21_aek.hold);
	t21_aek.judge = 1; step(1200, 460, 4096, 179, 60); OK(RES[2] == 460 && !t21_aek.judge);
	t21_aek.judge = 1; step(1200, 460, 4096, 180, 0); OK(RES[2] == 460);
	t21_aek.judge = 1; step(1200, 9, 2048, 180, 60); OK(!t21_aek.hold);	/* not above the start exposure */
	t21_aek.judge = 1; step(1200, 9, 2049, 180, 60); OK(t21_aek.hold == 4);
	return bad;
}
'''


def func(s, name):
    m = re.search(r'^(?:static )?[^\n;=]*\b%s\([^;{]*\)\n\{.*?^\}\n' % name, s, re.M | re.S)
    if not m:
        raise SystemExit('t21_ae_session_2533: %s not found' % name)
    return m.group(0)


def run(src, tmp):
    code = 'static struct t21_ae_keep t21_aek;\n' + '\n'.join(func(src[R], n) for n in (
        't21_ae_result_send', 't21_ae_session_start', 't21_ae_push', 't21_ae_session_events', 't21_ae_session_step', 'tisp_ae_process', 'tiziano_ae_init'))
    p = os.path.join(tmp, 'h')
    with open(os.path.join(tmp, 'tx_isp_t21_ae_keep.h'), 'w') as f:
        f.write(src[H])
    with open(p + '.c', 'w') as f:
        f.write(C.replace('@CODE@', code))
    q = subprocess.run([os.environ.get('CC', 'gcc'), '-std=gnu99', '-O1', '-fno-strict-aliasing', '-w', '-I' + tmp, '-o', p, p + '.c'], capture_output=True, text=True)
    if q.returncode:
        return 'compile: ' + q.stderr[:1500]
    q = subprocess.run([p], capture_output=True, text=True, timeout=60)
    return None if q.returncode == 0 else q.stdout or 'rc %d' % q.returncode


MUT = [(H, a, b) for a, b in (
    ('k->res[2] && k->res[3] && k->res[1] && lps', 'lps'), ('&& lps && w', '&& w'), ('&& w == k->w', ''), ('&& h == k->h', ''), ('&& d <= lps / 64', '&& d + 1'), ('d <= lps / 64', 'd == 0'),
    ('	if (!same)\n		k->res[2] = 0;\n', ''), ('k->hold = on && same ?', 'k->hold = same ?'), ('k->judge = on && same;', 'k->judge = same;'), ('	return on && same;', '	return same;'),
    ('min(k->res[1], max_dg)', 'k->res[1]'), ('min(k->res[2], max_it)', 'k->res[2]'), ('min(k->res[3], max_ag)', 'k->res[3]'), ('#define T21_AEK_HOLD	4U', '#define T21_AEK_HOLD	3U'),
    ('	k->judge = 0;\n', ''), ('mean / 3 < target', 'mean / 4 < target'), ('!judge || !target ||', '!judge ||'), ('res[3] <= (u64)', 'res[3] < (u64)'), ('	k->hold = T21_AEK_HOLD;\n', ''))] + [
    (R, a, b) for a, b in (
    ('	LIFT_CALL(L_tisp_set_sensor_analog_gain, res[3], 0, 0, 0);\n', ''), ('	*(u32 *)(void *)trig_cal = 0;	/* the next', '	/* the next'), ('	((struct t21_ae_ctrls_view *)(void *)tisp_ae_ctrls)->ev_q10 =\n', '	(void)\n'),
    ('core && core->sensor && (core->fps & 0xffff)', 'core && core->sensor'), ('	t21_ae_result_send();\n}\n\nstatic void t21_ae_push', '}\n\nstatic void t21_ae_push'), ('		t21_aek.judge = 0;\n		return;', '		return;'),
    ('		ftune = 1;\n		t21_ae_result', '		t21_ae_result'), ('if (!ctrls[0] && !ctrls[13] && t21_ae', 'if (t21_ae'), ('	if (ctrls[0] || ctrls[13]) {', '	if (ctrls[0]) {'),
    ('	if (!ret)\n		t21_ae_session_start', '	t21_ae_session_start'), ('	t21_ae_session_step();\n	return ret;', '	return ret;'), ('			t21_ae_session_events();\n', '			;\n'), ('t21_aek.hold == T21_AEK_HOLD - 1', '1'),
    ('	total_gain_old = (u32)LIFT', '	u32 z_ = (u32)LIFT'), ('	again_old = res[3] << 6;\n', ''))]


def main():
    a = [x for x in sys.argv[1:] if x != '--mutate']
    repo = a[0] if a else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
    src = {f: open(os.path.join(repo, f), encoding='utf-8', errors='surrogateescape').read() for f in (H, R)}
    with tempfile.TemporaryDirectory() as tmp:
        e = run(src, tmp)
        if e:
            print('t21_ae_session_2533: FAIL ' + e.strip())
            return 1
        if '--mutate' in sys.argv:
            for f, x, y in MUT:
                if src[f].count(x) != 1:
                    print('t21_ae_session_2533: mutant applies %d times: %s' % (src[f].count(x), x[:80]))
                    return 1
                e = run(dict(src, **{f: src[f].replace(x, y)}), tmp)
                if not e or e.startswith('compile'):
                    print('t21_ae_session_2533: mutant %s: %s' % (e or 'survived', x[:100]))
                    return 1
            print('t21_ae_session_2533: %d mutants killed' % len(MUT))
    print('t21_ae_session_2533: ok')
    return 0


sys.exit(main())
