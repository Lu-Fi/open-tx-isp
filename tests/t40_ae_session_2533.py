#!/usr/bin/env python3
"""t40_ae_session_2533.py [--mutate] [repo]   (openimp #2533, beyond vendor)

T40: a new session starts with the exposure of the last one.  Host run of driver/t40/tx_isp_t40_ae_keep.h as it is; the
places in the driver that call it are checked for their order.
"""
import os
import re
import subprocess
import sys
import tempfile

H, R, A = ('driver/t40/' + f for f in ('tx_isp_t40_ae_keep.h', 'tx_isp_t40_recovered.c', 'tx_isp_t40_adr.h'))
C = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
static inline uint64_t div64_u64(uint64_t a, uint64_t b) { return a / b; }
#include "tx_isp_t40_ae_keep.h"
#define OK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
static struct t40_ae_keep k;
static bool start(uint32_t w, uint32_t h, uint32_t l, bool on) { return t40_ae_keep_start(&k, w, h, l, 100, on); }
int main(void)
{
	int bad = 0, i, n;
	uint32_t it, ag, dg, left;

	OK(!start(3840, 2160, 45000, true) && !t40_ae_keep_wait(&k, 101));	/* first start: nothing to keep */
	OK(!start(3840, 2160, 45000, true));					/* the AE never ran */
	k.ran = 1; OK(start(3840, 2160, 45000, true));
	OK(t40_ae_keep_wait(&k, 100) && k.hold == 4);				/* the interrupt of the start does not count */
	for (i = 1; i <= 4; i++) { OK(t40_ae_keep_wait(&k, 100 + i)); OK(t40_ae_keep_wait(&k, 100 + i) || i == 4); }
	OK(!t40_ae_keep_wait(&k, 105));
	OK(start(3840, 2160, 45000, true));					/* a session without an AE step: still the kept one (openimp #2630) */
	for (i = 0; i < 3; i++) {						/* another size or line rate: the old start, then the new mode counts */
		uint32_t w = 3840 - 2 * (i == 0), h = 2160 - 2 * (i == 1), l = 45000 + 1000 * (i == 2);

		k.ran = 1; start(3840, 2160, 45000, true); k.ran = 1;
		OK(!start(w, h, l, true) && !k.hold && !k.judge);
		k.ran = 1; OK(start(w, h, l, true));
	}
	k.ran = 1; start(3840, 2160, 45000, true); k.ran = 1; OK(start(3840, 2160, 45600, true));	/* rounding of the rate */
	k.ran = 1; OK(start(3840, 2160, 45000, true));
	k.ran = 1; OK(!start(3840, 2160, 0, true));
	k.ran = 1; OK(!start(3840, 2160, 0, true));				/* unknown rate */
	start(3840, 2160, 45000, true); k.ran = 1;
	OK(!start(3840, 2160, 45000, false) && !k.hold && !k.judge);		/* ae_session_keep=0 or a manual AE */
	k.ran = 1; start(3840, 2160, 45000, true);				/* no statistics interrupts: the hold ends */
	for (n = 0; n < 100 && t40_ae_keep_wait(&k, 100); n++) ;
	OK(n == 16);

	/* same light: a normal step, once */
	it = 2000; ag = 5; dg = 2048;
	OK(t40_ae_keep_judge(&k, 179, 60, &it, &ag, &dg) == T40_AEK_STEP && !k.hold && it == 2000);
	OK(t40_ae_keep_judge(&k, 255, 60, &it, &ag, &dg) == T40_AEK_STEP);
	k.judge = 1; OK(t40_ae_keep_judge(&k, 255, 0, &it, &ag, &dg) == T40_AEK_STEP);
	/* the light came on: start exposure, wait, jump, wait */
	k.judge = 1;
	OK(t40_ae_keep_judge(&k, 180, 60, &it, &ag, &dg) == T40_AEK_RESTART && it == 1919 && !ag && dg == 1024 && k.hold == 4);
	for (i = 0; i < 4; i++) OK(t40_ae_keep_wait(&k, 200 + i));
	OK(t40_ae_keep_judge(&k, 75, 60, &it, &ag, &dg) == T40_AEK_JUMP && it == 1919 && k.hold == 4);
	OK(!k.judge);
	k.judge = 2; k.hold = 0; OK(t40_ae_keep_judge(&k, 73, 60, &it, &ag, &dg) == T40_AEK_STEP && !k.hold);
	k.judge = 1; it = 1919; OK(t40_ae_keep_judge(&k, 200, 60, &it, &ag, &dg) == T40_AEK_JUMP);	/* not brighter than the start */
	k.judge = 1; it = 900; ag = 1; OK(t40_ae_keep_judge(&k, 200, 60, &it, &ag, &dg) == T40_AEK_RESTART && it == 900 && !ag);
	k.judge = 1; dg = 1025; OK(t40_ae_keep_judge(&k, 200, 60, &it, &ag, &dg) == T40_AEK_RESTART && dg == 1024);

	/* openimp #2591: a night exposure waits for the first statistics after a long or unknown pause */
#define NIGHT(l, g) ((uint32_t)(l) * (g) << 10)
	for (i = 0; i < 2; i++) {			/* the second round over the jiffies wrap */
		unsigned long off = i ? -100UL : 5000UL;

		k.off = off; k.off_valid = true; k.judge = 1;
		OK(!t40_ae_keep_night(&k, off + 500, 100, 1919, NIGHT(2241, 64)) && k.judge == 1 && !k.off_valid);
		k.off = off; k.off_valid = true;
		OK(t40_ae_keep_night(&k, off + 501, 100, 1919, NIGHT(2241, 64)) && k.judge == 3 && k.kept == NIGHT(2241, 64));
		k.off = -100UL; k.off_valid = true; OK(!t40_ae_keep_night(&k, -50UL, 100, 1919, NIGHT(2241, 64)));
		k.judge = 1;
		OK(t40_ae_keep_night(&k, off + 400, 100, 1919, NIGHT(2241, 64)));	/* no stream-off seen */
	}
	k.judge = 1;
	OK(!t40_ae_keep_night(&k, 0, 100, 1919, NIGHT(1919, 8)) && k.judge == 1);	/* not a night exposure */
	{	/* openimp #2630: a session that ends before its first AE step keeps the exposure, also the one held back */
		struct t40_ae_keep s = k;
		int n;

		k = (struct t40_ae_keep){ 0 };
		start(2560, 1440, 30000, true); k.ran = 1;
		OK(start(2560, 1440, 30000, true) && !k.open); OK(t40_ae_keep_night(&k, 0, 100, 1919, NIGHT(2241, 64)));
		for (n = 0; n < 2; n++) {	/* restarts after 2 s, the driver's exposure is the short one */
			k.off = 1000; k.off_valid = true;
			OK(start(2560, 1440, 30000, true) && k.open);
			OK(t40_ae_keep_night(&k, 1200, 100, 1919, NIGHT(1919, 1)) && k.judge == 3 && k.kept == NIGHT(2241, 64) && !k.open);
		}
		k.ran = 1; k.judge = 3; k.off = 1000; k.off_valid = true;	/* stepped with a manual exposure: nothing is held back */
		OK(start(2560, 1440, 30000, true) && !k.open); OK(!t40_ae_keep_night(&k, 1200, 100, 1919, NIGHT(1919, 1)));
		OK(start(2560, 1440, 30000, true) && !k.open);	/* kept, no step: kept again */
		OK(!start(2560, 1440, 30000, false)); OK(!start(2560, 1440, 30000, true));	/* off: nothing to keep */
		k = s;
	}
	OK(t40_ae_keep_night(&k, 0, 100, 1919, NIGHT(1920, 8)));
	OK(!t40_ae_keep_night(&k, 0, 100, 0, NIGHT(1920, 8)));
	k.judge = 3; k.hold = 0; k.passes = 9; it = 1919; ag = 0; dg = 1024;
	OK(t40_ae_keep_judge(&k, 3, 60, &it, &ag, &dg) == T40_AEK_DAWN && k.hold == 4 && !k.passes && k.judge == 2 && it == 1919);
	k.kept = NIGHT(2241, 64);
	OK(t40_ae_keep_night_ev(&k, NIGHT(1919, 1), 0, 60) == k.kept);		/* black, or no target: what was held back */
	k.kept = NIGHT(2241, 200); OK(t40_ae_keep_night_ev(&k, NIGHT(1919, 1), 1, 60) == k.kept); k.kept = NIGHT(2241, 64);
	OK(t40_ae_keep_night_ev(&k, NIGHT(1919, 1), 9, 0) == k.kept);
	OK(t40_ae_keep_night_ev(&k, NIGHT(1919, 1), 60, 60) == NIGHT(1919, 1));	/* room light */
	OK(t40_ae_keep_night_ev(&k, NIGHT(1919, 1), 240, 60) == NIGHT(1919, 1) / 4);
	OK(t40_ae_keep_night_ev(&k, NIGHT(1919, 1), 2, 60) == NIGHT(1919, 30));
	k.kept = NIGHT(1919, 45); OK(t40_ae_keep_night_ev(&k, NIGHT(1919, 1), 2, 60) == k.kept);	/* nearly as dark: the exact one */
	k.kept = NIGHT(1919, 46); OK(t40_ae_keep_night_ev(&k, NIGHT(1919, 1), 2, 60) == NIGHT(1919, 30));
	OK(t40_ae_keep_night_ev(&k, 2048, 250, 60) == 1024);
	/* closed loop, 8 bit statistics: right after two steps, never white longer than the two waits */
	for (i = 0; i < 5; i++) {
		static const uint32_t scene[5] = { 24000, 60000, 400000, 3000, 440 };	/* luma x 2^20 per line at gain 1 */
		uint32_t ev = NIGHT(1919, 1), luma, j, bright = 0;

		k.judge = 3; k.kept = NIGHT(2241, 64);
		for (j = 0; j < 8; j++) {
			uint64_t l = (uint64_t)(ev >> 10) * scene[i] >> 20;

			luma = l > 255 ? 255 : (uint32_t)l;
			bright += luma > 100;
			it = 1919; ag = 0; dg = 1024;
			switch (t40_ae_keep_judge(&k, luma, 60, &it, &ag, &dg)) {
			case T40_AEK_DAWN: ev = t40_ae_keep_night_ev(&k, ev, luma, 60); break;
			case T40_AEK_JUMP: ev = (uint64_t)ev * 60 / luma; break;
			default: j = 8;
			}
		}
		luma = (uint64_t)(ev >> 10) * scene[i] >> 20;
		if (luma < 45 || luma > 75 || bright > 2) { printf("scene %u: luma %u, %u bright\n", scene[i], luma, bright); bad = 1; }
	}

	/* tone curve: free while the AE settles, 3 passes after it, at most 60 */
	left = T40_AEK_TONE; for (n = 0; t40_ae_keep_tone(&left, false); n++) ; OK(n == 60);
	left = T40_AEK_TONE; for (i = 0; i < 10; i++) t40_ae_keep_tone(&left, false);
	for (n = 0; t40_ae_keep_tone(&left, true); n++) ; OK(n == 3);
	OK(!t40_ae_keep_tone(&left, false));
	return bad;
}
'''


C_SEND = r'''
#include <stdint.h>
#include <stdio.h>
#define min_t(t, a, b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
#include <stdbool.h>
static int regtrace_t40_running_mode_lock, t40_ae_pass_mutex, locks_bad;
static void mutex_lock(int *l) { if (*l || (l == &regtrace_t40_running_mode_lock && t40_ae_pass_mutex)) locks_bad = 1; *l = 1; }
static void mutex_unlock(int *l) { if (!*l) locks_bad = 1; *l = 0; }
static inline uint64_t div64_u64(uint64_t a, uint64_t b) { return a / b; }
#include "tx_isp_t40_ae_keep.h"
#define HZ 100
#define WRITE_ONCE(x, v) ((x) = (v))
static struct t40_ae_keep t40_aek;
static unsigned long jiffies = 1000;
static uint32_t regtrace_ae_isp_dgain_cur = 2048, gain = 1024;
static uint32_t regtrace_t40_again_log2_gain(uint32_t i) { return i; }
static uint32_t tx_isp_exp2_u32(uint32_t v, int a, int b) { (void)a; (void)b; return v ? gain : 1024; }
static uint32_t t40_aet_ev_q10(uint32_t it, uint32_t a, uint32_t d) { return (uint64_t)it * a * d >> 10; }
static unsigned int regtrace_ae_soft_cur_it, regtrace_ae_soft_cur_again = 27, t40_aek_resend, regtrace_ae_sensor_apply_force_packed, sent, limit;
static uint32_t regtrace_t40_ae_max_it(void) { return limit; }
static void regtrace_ae_sensor_apply_maybe(int ch, const char *why) { (void)ch; (void)why; sent = regtrace_ae_sensor_apply_force_packed; }
static int regtrace_t40_ae_isp_dgain_apply(void) { return 1; }
static void system_reg_set_ae_trig(int a, int b) { (void)a; (void)b; }
static unsigned int fan_n, fan_gain, fan_dgain;	/* openimp #2637: what DPC, LCE, ADR, GIB and the noise tables get */
static void regtrace_gc4653_tuning_again_update(uint32_t a)
{
	fan_n++; fan_gain = a; fan_dgain = regtrace_ae_isp_dgain_cur;
	if (!regtrace_t40_running_mode_lock || !t40_ae_pass_mutex) locks_bad = 1;
}
@CODE@
static int one(unsigned int it, unsigned int max, unsigned int want)
{
	fan_n = 0; regtrace_ae_soft_cur_it = it; limit = max; t40_ae_session_send();
	if (!fan_n && sent == (27U << 16 | want) && regtrace_ae_soft_cur_it == want && t40_aek_resend) return 0;
	printf("send: %u lines, limit %u: sensor 0x%x, AE %u, want %u\n", it, max, sent, regtrace_ae_soft_cur_it, want);
	return 1;
}
static int night(unsigned int max, unsigned int want)	/* openimp #2591 */
{
	regtrace_ae_soft_cur_it = 2241; regtrace_ae_soft_cur_again = 27; regtrace_ae_isp_dgain_cur = 2048; gain = 16384; limit = max; fan_n = 0; t40_ae_session_send();
	if (fan_n == 1 && !fan_gain && fan_dgain == 1024 && sent == want && regtrace_ae_soft_cur_it == want && !regtrace_ae_soft_cur_again && regtrace_ae_isp_dgain_cur == 1024 && t40_aek.judge == 3) return 0;
	printf("night: sensor 0x%x\n", sent);
	return 1;
}
int main(void)
{
	int r = one(6700, 2241, 2241) | one(2241, 2241, 2241) | one(500, 2241, 500);	/* openimp #2582 */

	r |= night(2241, 1919) | night(1500, 1500);
	t40_aek.off = 990; t40_aek.off_valid = true; regtrace_ae_soft_cur_again = 27;
	r |= one(2241, 2241, 2241);	/* short pause */
	return r | locks_bad | regtrace_t40_running_mode_lock | t40_ae_pass_mutex;
}
'''


def func(s, name):
    m = re.search(r'^static [^\n;]*\b%s\([^;{]*\)\n\{.*?^\}\n' % name, s, re.M | re.S)
    if not m:
        raise SystemExit('t40_ae_session_2533: %s not found' % name)
    return m.group(0)


def order(what, body, *names):
    at = -1
    for n in names:
        at = body.find(n, at + 1)
        if at < 0:
            return '%s: "%s" missing after the previous one' % (what, n)
    return None


def run(src, tmp):
    r = src[R]
    e = (order('prepare', func(r, 't40_ae_session_prepare'), 'mutex_lock(&t40_ae_pass_mutex);', 'READ_ONCE(t40_ae_session_keep)', '!t40_ae_ex.freeze',
               '!t40_ae_ex.it_manual', '!t40_ae_ex.again_manual', '!t40_ae_ex.ispdgain_manual', 't40_ae_keep_start(&t40_aek,', 't40_adr_tone_left, on ?',
               'if (on) {', 't40_ae_tune_on = false;', 't40_ae_tune_st.stable = 0;', 'mutex_unlock(', 'return keep;')
         or order('send', func(r, 't40_ae_session_send'), 't40_aek_resend = 1;', 'force_packed = (regtrace_ae_soft_cur_again << 16)',
                  'regtrace_ae_sensor_apply_maybe(0, "session");', 'regtrace_t40_ae_isp_dgain_apply()')
         or order('send night', func(r, 't40_ae_session_send'), 't40_ae_keep_night(&t40_aek, jiffies, HZ, lines,', 'regtrace_ae_sensor_apply_maybe(')
         or order('off', func(r, 'regtrace_core_event_stream'), '} else {\n        regtrace_t40_pipe_park_ref(channel);\n        if (channel == 0)\n            t40_ae_keep_off();')
         or order('off mark', func(r, 't40_ae_keep_off'), 't40_aek.off = jiffies;', 't40_aek.off_valid = true;')
         or order('parked off', func(r, 'regtrace_t40_pipe_session_end'), 'if (!vinum)\n            t40_ae_keep_off();', 'regtrace_framechan_call_vic_stream(channel, 0);')
         or order('resend', func(r, 'regtrace_ae_sensor_apply_maybe'), 'forced != forced_applied[channel] || t40_aek_resend', 't40_aek_resend = 0;')
         or order('stream', func(r, 'regtrace_core_event_stream'), 'regtrace_core_event_tisp_bootstrap(', 'if (channel == 0)\n                ae_keep = t40_ae_session_prepare();',
                  'regtrace_framechan_call_vic_stream(channel, 1);', 'if (ae_keep)\n            t40_ae_session_send();', '} else {')
         or order('pass', r, 'READ_ONCE(ta_custom_en[0]) != 1 &&\n        !t40_ae_keep_wait(&t40_aek,', 't40_ae_keep_judge(&t40_aek,', 't40_aek.ran = 1;',
                  'if (judge == T40_AEK_DAWN)\n                    ev1 = t40_ae_keep_night_ev(&t40_aek, ev0, t40_ae_oem_diag[1], t40_ae_oem_diag[3]);', 'if (judge == T40_AEK_JUMP)', 'if (judge == T40_AEK_RESTART) {', 'changed = true;', 'dgain_changed = true;')
         or order('ADR', src[A], 'if (f->f35[0] != 1 || t40_adr_tone_now) {', 't40_adr_tone_now = t40_ae_keep_tone(&t40_adr_tone_left, !t40_aek.hold && t40_ae_tune_st.stable == 1U);',
                  't40_adr_algorithm(c);'))
    if e:
        return e
    with open(os.path.join(tmp, 'tx_isp_t40_ae_keep.h'), 'w') as f:
        f.write(src[H])
    p = os.path.join(tmp, 's')
    with open(p + '.c', 'w') as f:
        f.write(C_SEND.replace('@CODE@', func(r, 't40_ae_session_send')))
    q = subprocess.run([os.environ.get('CC', 'gcc'), '-std=gnu99', '-w', '-I' + tmp, '-o', p, p + '.c'], capture_output=True, text=True)
    if q.returncode:
        return 'compile: ' + q.stderr[:1200]
    q = subprocess.run([p], capture_output=True, text=True, timeout=60)
    if q.returncode:
        return q.stdout or 'rc %d' % q.returncode
    p = os.path.join(tmp, 'h')
    with open(os.path.join(tmp, 'tx_isp_t40_ae_keep.h'), 'w') as f:
        f.write(src[H])
    with open(p + '.c', 'w') as f:
        f.write(C)
    q = subprocess.run([os.environ.get('CC', 'gcc'), '-std=gnu99', '-O1', '-Wall', '-Werror', '-Wno-misleading-indentation', '-I' + tmp, '-o', p, p + '.c'], capture_output=True, text=True)
    if q.returncode:
        return 'compile: ' + q.stderr[:1200]
    q = subprocess.run([p], capture_output=True, text=True, timeout=60)
    return None if q.returncode == 0 else q.stdout or 'rc %d' % q.returncode


MUT = [(H, a, b) for a, b in (
    ('(k->ran || k->judge) && lps', 'lps'), ('(k->ran || k->judge)', 'k->ran'), ('!k->ran && k->judge == 3U', 'k->judge == 3U'), ('k->judge == 3U;', 'k->judge;'), ('		ev = k->kept;\n', ''), ('		quick = false;\n', ''), ('		k->open = false;\n', ''), ('lps && w == k->w && h', 'lps && h'), ('&& h == k->h', ''), ('&& d <= lps / 64U', '&& d + 1'),
    ('d <= lps / 64U', 'd == 0'), ('(k->ran || k->judge) && lps &&', '(k->ran || k->judge) &&'), ('	k->ran = 0;\n', ''), ('k->hold = on && same ?', 'k->hold = same ?'), ('k->judge = on && same;', 'k->judge = same;'),
    ('	return on && same;', '	return same;'), ('	k->lps = lps;\n', ''), ('	k->irqs = irqs;\n	k->passes = 0;\n	return', '	k->passes = 0;\n	return'),
    ('#define T40_AEK_HOLD	4U', '#define T40_AEK_HOLD	3U'), ('++k->passes >=', 'k->passes >='), ('		k->irqs = irqs;\n		k->hold--;', '		k->hold--;'),
    ('	k->judge = 0;\n', ''), ('luma / 3U', 'luma / 2U'), ('luma - luma / 5U', 'luma'), ('!judge || !target ||', '!judge ||'), ('!*again && *dgain', '*dgain'), (' && *dgain <= 1024U', ''),
    ('	if (*it > T40_AEK_START_IT)\n', ''), ('	*again = 0;\n', ''), ('	*dgain = 1024U;\n', ''), ('	k->judge = 2;\n', ''), ('	k->hold = T40_AEK_HOLD;\n	k->passes = 0;\n	if (judge', '	if (judge'),
    ('settled && *left', '*left'),
    ('k->off_valid && now', 'now'), ('	k->off_valid = false;\n', ''), ('now - k->off <= T40', 'now <= k->off + T40'), ('T40_AEK_PAUSE	5UL', 'T40_AEK_PAUSE	6UL'), ('#define T40_AEK_NIGHT	8U', '#define T40_AEK_NIGHT	9U'),
    ('quick || !lines', 'quick'), ('	k->judge = 3;\n', ''), ('	k->kept = ev;\n', ''), ('luma <= 1U ||', '!luma ||'), ('need + need / 2U >=', 'need >='), ('need > 1024U ? (uint32_t)need : 1024U', 'need'),
    ('		k->judge = 2;	/* still', '		/* still'), ('		k->hold = T40_AEK_HOLD;\n		k->passes = 0;\n		k->judge', '		k->judge'), ('#define T40_AEK_TONE_TAIL	3U', '#define T40_AEK_TONE_TAIL	9U'))] + [
    (R, '    regtrace_ae_soft_cur_it = min_t(uint32_t, regtrace_ae_soft_cur_it, regtrace_t40_ae_max_it());\n', ''),
    (R, '        regtrace_ae_soft_cur_it = lines;\n', ''), (R, '        regtrace_ae_soft_cur_again = 0;\n        WRITE', '        WRITE'), (R, '    t40_aek.off_valid = true;\n', ''), (R, '        if (!vinum)\n            t40_ae_keep_off();\n', ''),
    (R, '    lines = min_t(uint32_t, T40_AEK_START_IT, regtrace_t40_ae_max_it());', '    lines = T40_AEK_START_IT;'), (R, '                if (judge == T40_AEK_DAWN)\n', ''),
    (R, '        regtrace_gc4653_tuning_again_update(0);     /* #2637', '        /* #2637'), (R, '        regtrace_gc4653_tuning_again_update(0);     /* #2637', '        regtrace_gc4653_tuning_again_update(27);     /* #2637'),
    (R, '    mutex_lock(&regtrace_t40_running_mode_lock);   /* the fan-out uses', '    /* the fan-out uses'),
    (R, '    t40_aek_resend = 1;\n', ''), (R, ' || t40_aek_resend) {', ') {'), (R, '        if (ae_keep)\n            t40_ae_session_send();\n', ''),
    (R, '                t40_aek.ran = 1;\n', ''), (R, '        t40_ae_tune_st.stable = 0;\n', ''), (A, ' || t40_adr_tone_now) {', ') {')]


def main():
    a = [x for x in sys.argv[1:] if x != '--mutate']
    repo = a[0] if a else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
    src = {f: open(os.path.join(repo, f), encoding='utf-8', errors='surrogateescape').read() for f in (H, R, A)}
    with tempfile.TemporaryDirectory() as tmp:
        e = run(src, tmp)
        if e:
            print('t40_ae_session_2533: FAIL ' + e.strip())
            return 1
        if '--mutate' in sys.argv:
            for f, x, y in MUT:
                if src[f].count(x) != 1:
                    print('t40_ae_session_2533: mutant applies %d times: %s' % (src[f].count(x), x[:80]))
                    return 1
                e = run(dict(src, **{f: src[f].replace(x, y)}), tmp)
                if not e or e.startswith('compile'):
                    print('t40_ae_session_2533: mutant %s: %s' % (e or 'survived', x[:100]))
                    return 1
            print('t40_ae_session_2533: %d mutants killed' % len(MUT))
    print('t40_ae_session_2533: ok')
    return 0


sys.exit(main())
