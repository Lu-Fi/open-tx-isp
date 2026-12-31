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
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define HZ 100
#define T21_AES_PROBE 2U
static unsigned long jiffies = 1000;
#include "tx_isp_t21_ae_keep.h"
struct t21_ae_ctrls_view { u32 manual_mode, r[8], ev_q10, total_gain_log2, again_log2, s, it_manual, t[2]; };
struct sens { u16 total_height; }; struct t21_sensor_update { u32 pending, value; };
struct t21_sensor_bridge_runtime { struct sens *sensor; u32 fps, analog_gain_pending, w[7]; };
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
static u8 oem_expt_first_frame[4] __attribute__((aligned(4)));
static u32 total_gain_old, again_old, evs, evv[16];
static int tisp_event_push(u32 *ev) { evs = evs << 4 | ev[2]; evv[ev[2]] = ev[4]; return 0; }
static u64 L_fix_point_mult2_32(u32 q, u32 a, u32 b, u32 c, u32 d) { return (u64)a * b >> q; }
static u64 L_tisp_log2_fixed_to_fixed(u32 v, u32 a, u32 b, u32 c, u32 d) { return v + a * b; }
static u32 next[4], mean, target;
static u32 sentc, sentv[8]; static int32_t t21_sensor_forward_ioctl(void *a, int32_t c, void *v) { sentc = sentc << 4 | (c & 15); sentv[c & 7] = *(u32 *)v; return a ? 0 : -1; }
static int32_t t21_ae_process_run(void) { runs++; memcpy(_ae_result, next, 16); ((u32 *)_ae_wm_q)[14] = mean; ((u32 *)_ae_stat)[0] = target; ftune = 0; ((u32 *)trig_cal)[0] = 1; ((u32 *)oem_expt_first_frame)[0] = 0; return 7; }
static int adrs, adrw; static void t21_adr_regs(void) { adrw++; } static u32 L_tisp_adr_process(u32 a, u32 b, u32 c, u32 d, u32 e) { adrs++; return 0; }
@CODE@
#define RES ((u32 *)_ae_result)
#define UPD ((struct t21_sensor_update *)&core.analog_gain_pending)
#define CT ((u32 *)tisp_ae_ctrls)
#define OK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
static void step(u32 dg, u32 it, u32 ag, u32 m, u32 t) { next[1] = dg; next[2] = it; next[3] = ag; mean = m; target = t; tisp_ae_process(); }
static int kept(u32 dg, u32 it, u32 ag) { return RES[1] == dg && RES[2] == it && RES[3] == ag && s_it == it && s_ag == ag && dg1 == (dg << 16 | dg) && dg2 == dg1; }
#define BIN (RES[2] == 9 && !t21_ae_start.armed && !t21_ae_start_first)
#define ARMED (t21_ae_start.armed && t21_ae_start.wait == 4 && t21_ae_start_first)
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
	OK(ARMED); memcpy(next, _ae_result, 16);
	runs = evs = 0; for (i = 0; i < 4; i++) { OK(tisp_ae_process() == 7 && runs == i + 1); OK(evs == 0x645); }	/* once: EV, total, analog gain */
	OK(evv[6] == CT[9] && total_gain_old == (4096 * 1200 >> 10) << 6 && evv[4] == total_gain_old + 256 && CT[10] == evv[4]);
	OK(again_old == 4096 << 6 && evv[5] == again_old + 256 && CT[11] == evv[5]);
	step(1100, 480, 4096, 60, 60); OK(RES[2] == 480);
	exp[2] = 300; exp[3] = 3000; exp[4] = 1050;				/* limits of this session */
	tiziano_ae_init(1080, 1920, 1); OK(kept(1050, 300, 3000)); exp[2] = 1121; exp[3] = 16 << 10; exp[4] = 4 << 10;
	core.fps = 15 << 16 | 1; sens.total_height = 1875; tiziano_ae_init(1080, 1920, 1); OK(ARMED);	/* same line rate */
	core.fps = 25 << 16 | 1; sens.total_height = 1130; tiziano_ae_init(1080, 1920, 1); OK(ARMED);	/* rounding */
	sens.total_height = 1125; tiziano_ae_init(1080, 1920, 1);
	for (i = 0; i < 5; i++) {						/* another mode: the bin, then it counts */
		step(1200, 500, 4096, 60, 60); tiziano_ae_init(1080, 1920, 1);
		step(1200, 500, 4096, 60, 60); s_it = 0;
		if (i == 2) core.fps = 30 << 16 | 1;
		if (i == 3) core.fps = 25 << 16;
		if (i == 4) g_ispcore = 0;
		tiziano_ae_init(1080 - 8 * (i == 0), 1920 - 8 * (i == 1), 1); OK(BIN);
		tiziano_ae_init(1080 - 8 * (i == 0), 1920 - 8 * (i == 1), 1); OK(BIN);
		core.fps = 25 << 16 | 1; g_ispcore = &core;
	}
	core.fps = 0; tiziano_ae_init(1080, 1920, 1); step(1200, 500, 4096, 60, 60); tiziano_ae_init(1080, 1920, 1); OK(BIN);	/* rate unknown */
	core.fps = 25 << 16 | 1; tiziano_ae_init(1080, 1920, 1); step(1200, 500, 4096, 60, 60);
	initrc = 1; OK(tiziano_ae_init(1080, 1920, 1) == -1 && !t21_ae_start.armed); initrc = 0;
	t21_ae_session_keep = 0; tiziano_ae_init(1080, 1920, 1); OK(BIN); t21_ae_session_keep = 1;
	/* manual AE: no wait, not kept */
	for (i = 0; i < 14; i += 13) {
		tiziano_ae_init(1080, 1920, 1); OK(ARMED); CT[i] = 1; runs = evs = 0; step(2000, 7, 9000, 255, 60);
		OK(runs == 1 && RES[2] == 7 && !t21_ae_start.armed && !t21_ae_start_first && !evs); tiziano_ae_init(1080, 1920, 1); OK(kept(1200, 500, 4096));
	}
	/* openimp #2591: a night exposure; stream-off, pause, init, stream-on */
	for (i = 0; i < 6; i++) {
		static const struct { unsigned long t0, pause; int keep; } c[] = { { 1000, 200, 1 }, { 1000, 500, 1 }, { 1000, 501, 0 }, { 1000, 3000, 0 }, { -100UL, 200, 1 }, { -100UL, 3000, 0 } };

		jiffies = c[i].t0; t21_ae_session_stream(&sens, 1); step(4096, 1000, 16 << 10, 60, 60);
		t21_ae_session_stream(&sens, 0); jiffies += c[i].pause; t21_ae_session_stream(&sens, 0);
		OK(!*(u32 *)oem_expt_first_frame); tiziano_ae_init(1080, 1920, 1);
		OK(*(u32 *)oem_expt_first_frame == 1);	/* #2650: the delay lines start with this exposure (vendor 0x2c8e4 fills them once) */
		OK(ARMED && (c[i].keep ? kept(4096, 1000, 16 << 10) : kept(1024, 1121, 2048)));
		OK(t21_ae_start.probe == (c[i].keep ? 0 : 2242) && t21_ae_start.brief == (c[i].keep ? 2242 : 0) && t21_ae_start.kept == 64000);
		sentc = adrw = 0;
		UPD[0] = (struct t21_sensor_update){ 1, 11 }; UPD[2] = (struct t21_sensor_update){ 1, 13 }; UPD[3] = (struct t21_sensor_update){ 1, 14 };
		t21_ae_session_stream(&sens, 1); OK(sentc == 0x652 && sentv[6] == 11 && sentv[5] == 13 && sentv[2] == 14 && !UPD[0].pending && !UPD[2].pending && !UPD[3].pending);
		adrs = 0; tisp_adr_process(); tisp_adr_process(); OK(!adrs); tisp_adr_process(); OK(adrs == 1 && adrw == 1);	/* #2605: not the statistics of the black picture */
		UPD[0].pending = 1; t21_ae_session_stream(&sens, 1); OK(sentc == 0x652); UPD[0].pending = 0;	/* only once per session */
		tisp_adr_process(); OK(adrs == 2);
		tiziano_ae_init(1080, 1920, 1); t21_ae_session_stream(&sens, 1); tisp_adr_process(); OK(adrs == 2);	/* ends after one ADR run */
		t21_ae_session_keep = 0; tiziano_ae_init(1080, 1920, 1); OK(BIN); tisp_adr_process(); OK(adrs == 3); t21_ae_session_keep = 1;	/* a stock start: none left out */
		/* openimp #2630: a kept start that ended before its stream-on leaves nothing to send for the stock start after it */
		tiziano_ae_init(1080, 1920, 1); OK(ARMED && t21_ae_start_send); t21_ae_session_keep = 0; tiziano_ae_init(1080, 1920, 1); OK(BIN);
		sentc = 0; UPD[0].pending = 1; t21_ae_session_stream(&sens, 1); OK(!sentc && UPD[0].pending); UPD[0].pending = 0; t21_ae_session_keep = 1;
	}
	return bad;
}
'''


def func(s, name):
    m = re.search(r'^(?:static )?[^\n;=]*\b%s\([^;{]*\)\n\{.*?^\}\n' % name, s, re.M | re.S)
    if not m:
        raise SystemExit('t21_ae_session_2533: %s not found' % name)
    return m.group(0)


def run(src, tmp):
    repo_ = REPO
    code = '#include "tx_isp_ae_start.h"\nstatic struct tx_isp_ae_start t21_ae_start;\nstatic struct t21_ae_keep t21_aek;\nstatic bool t21_ae_start_first, t21_ae_start_send;\nstatic u32 t21_adr_skip;\n' + re.search(r'^#define T21_ADR_SKIP.*\n', src[R], re.M).group(0) + '\n'.join(func(src[R], n) for n in (
        't21_ae_result_send', 't21_ae_session_start', 't21_ae_session_stream', 't21_ae_push', 't21_ae_session_events', 't21_ae_session_step', 'tisp_ae_process', 'tiziano_ae_init', 'tisp_adr_process'))
    p = os.path.join(tmp, 'h')
    with open(os.path.join(tmp, 'tx_isp_t21_ae_keep.h'), 'w') as f:
        f.write(src[H])
    with open(p + '.c', 'w') as f:
        f.write(C.replace('@CODE@', code))
    q = subprocess.run([os.environ.get('CC', 'gcc'), '-std=gnu99', '-O1', '-fno-strict-aliasing', '-w', '-I' + tmp, '-I' + os.path.join(repo_, 'driver/common'), '-o', p, p + '.c'], capture_output=True, text=True)
    if q.returncode:
        return 'compile: ' + q.stderr[:1500]
    q = subprocess.run([p], capture_output=True, text=True, timeout=60)
    return None if q.returncode == 0 else q.stdout or 'rc %d' % q.returncode


MUT = [(H, a, b) for a, b in (
    ('k->res[2] && k->res[3] && k->res[1] && lps', 'lps'), ('&& lps && w', '&& w'), ('&& w == k->w', ''), ('&& h == k->h', ''), ('&& d <= lps / 64', '&& d + 1'), ('d <= lps / 64', 'd == 0'),
    ('	if (!same)\n		k->res[2] = 0;\n', ''), ('	return on && same;', '	return same;'),
    ('min(k->res[1], max_dg)', 'k->res[1]'), ('min(k->res[2], max_it)', 'k->res[2]'), ('min(k->res[3], max_ag)', 'k->res[3]'), ('#define T21_AEK_HOLD	4U', '#define T21_AEK_HOLD	3U'))] + [
    (R, a, b) for a, b in (
    ('	LIFT_CALL(L_tisp_set_sensor_analog_gain, res[3], 0, 0, 0);\n', ''), ('	*(u32 *)(void *)trig_cal = 0;	/* the next', '	/* the next'), ('	((struct t21_ae_ctrls_view *)(void *)tisp_ae_ctrls)->ev_q10 =\n', '	(void)\n'),
    ('core && core->sensor && (core->fps & 0xffff)', 'core && core->sensor'), ('	t21_ae_result_send();\n	*(u32 *)', '	*(u32 *)'), ('	if (!ctrls[0] && !ctrls[13])\n		memcpy', '	if (!ctrls[0])\n		memcpy'),
    ('	if (ctrls[0] || ctrls[13])\n		t21_ae_start.armed', '	if (ctrls[0])\n		t21_ae_start.armed'), ('	tx_isp_ae_start_arm(&t21_ae_start, T21_AEK_HOLD);\n', ''), ('	t21_ae_start_first = true;\n', ''), ('	*(u32 *)(void *)oem_expt_first_frame = 1;', '	;'),
    ('	t21_ae_start.armed = 0;\n	t21_ae_start_first = false;\n	t21_ae_start_send', '	t21_ae_start_send'), ('	t21_ae_start_send = false;	/* nor of one that ended before its stream-on */\n', ''),
    ('	if (!ret)\n		t21_ae_session_start', '	t21_ae_session_start'), ('	t21_ae_session_step();\n	return ret;', '	return ret;'), ('		t21_ae_session_events();\n', '		;\n'), ('else if (t21_ae_start_first)', 'else'),
    ('	total_gain_old = (u32)LIFT', '	u32 z_ = (u32)LIFT'), ('	again_old = res[3] << 6;\n', ''),
    ('	tx_isp_ae_start_on(&t21_ae_start, jiffies, HZ);\n', ''), ('		tx_isp_ae_start_off(&t21_ae_start, jiffies);\n		return;', '		return;'), ('		res[1] = 1 << q;	/*', '		/*'),
    ('		res[2] = exp[2];\n', ''), ('		res[3] = T21_AES_PROBE << q;\n', ''), ('	t21_ae_start_send = false;\n', ''), ('	t21_ae_start_send = true;\n', ''), ('		u[i].pending = 0;\n', ''), ('#define T21_ADR_SKIP	2U', '#define T21_ADR_SKIP	1U'), ('#define T21_ADR_SKIP	2U', '#define T21_ADR_SKIP	3U'), ('		t21_adr_skip--;\n', ''), ('	t21_adr_skip = T21_ADR_SKIP;\n', ''), ('	t21_adr_skip = 0;	/*', '	/*'), ('	t21_adr_regs();		/*', '	/*'), ('res[2] << q, res[3], res[1]) >> q))', 'res[2] << q, res[3], res[1])))'))]


def main():
    a = [x for x in sys.argv[1:] if x != '--mutate']
    repo = a[0] if a else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
    global REPO
    REPO = repo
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
