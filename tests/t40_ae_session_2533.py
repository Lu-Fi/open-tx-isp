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
	OK(!start(3840, 2160, 45000, true));					/* a session without an AE step keeps nothing */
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
#define mutex_lock(m) do { } while (0)
#define mutex_unlock(m) do { } while (0)
static unsigned int regtrace_ae_soft_cur_it, regtrace_ae_soft_cur_again = 27, t40_aek_resend, regtrace_ae_sensor_apply_force_packed, sent, limit;
static uint32_t regtrace_t40_ae_max_it(void) { return limit; }
static void regtrace_ae_sensor_apply_maybe(int ch, const char *why) { (void)ch; (void)why; sent = regtrace_ae_sensor_apply_force_packed; }
static int regtrace_t40_ae_isp_dgain_apply(void) { return 1; }
static void system_reg_set_ae_trig(int a, int b) { (void)a; (void)b; }
@CODE@
static int one(unsigned int it, unsigned int max, unsigned int want)
{
	regtrace_ae_soft_cur_it = it; limit = max; t40_ae_session_send();
	if (sent == (27U << 16 | want) && regtrace_ae_soft_cur_it == want && t40_aek_resend) return 0;
	printf("send: %u lines, limit %u: sensor 0x%x, AE %u, want %u\n", it, max, sent, regtrace_ae_soft_cur_it, want);
	return 1;
}
int main(void) { return one(6700, 2241, 2241) | one(2241, 2241, 2241) | one(500, 2241, 500); }	/* openimp #2582 */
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
         or order('resend', func(r, 'regtrace_ae_sensor_apply_maybe'), 'forced == forced_applied[channel] && !t40_aek_resend', 't40_aek_resend = 0;')
         or order('stream', func(r, 'regtrace_core_event_stream'), 'regtrace_core_event_tisp_bootstrap(', 'if (channel == 0)\n                ae_keep = t40_ae_session_prepare();',
                  'regtrace_framechan_call_vic_stream(channel, 1);', 'if (ae_keep)\n            t40_ae_session_send();', '} else {')
         or order('pass', r, 'READ_ONCE(ta_custom_en[0]) != 1 &&\n        !t40_ae_keep_wait(&t40_aek,', 't40_ae_keep_judge(&t40_aek,', 't40_aek.ran = 1;',
                  'if (judge == T40_AEK_JUMP)', 'if (judge == T40_AEK_RESTART) {', 'changed = true;', 'dgain_changed = true;')
         or order('ADR', src[A], 'if (f->f35[0] != 1 || t40_adr_tone_now) {', 't40_adr_tone_now = t40_ae_keep_tone(&t40_adr_tone_left, !t40_aek.hold && t40_ae_tune_st.stable == 1U);',
                  't40_adr_algorithm(c);'))
    if e:
        return e
    p = os.path.join(tmp, 's')
    with open(p + '.c', 'w') as f:
        f.write(C_SEND.replace('@CODE@', func(r, 't40_ae_session_send')))
    q = subprocess.run([os.environ.get('CC', 'gcc'), '-std=gnu99', '-w', '-o', p, p + '.c'], capture_output=True, text=True)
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
    ('k->ran && lps && w == k->w', 'lps && w == k->w'), ('lps && w == k->w && h', 'lps && h'), ('&& h == k->h', ''), ('&& d <= lps / 64U', '&& d + 1'),
    ('d <= lps / 64U', 'd == 0'), ('k->ran && lps &&', 'k->ran &&'), ('	k->ran = 0;\n', ''), ('k->hold = on && same ?', 'k->hold = same ?'), ('k->judge = on && same;', 'k->judge = same;'),
    ('	return on && same;', '	return same;'), ('	k->lps = lps;\n', ''), ('	k->irqs = irqs;\n	k->passes = 0;\n	return', '	k->passes = 0;\n	return'),
    ('#define T40_AEK_HOLD	4U', '#define T40_AEK_HOLD	3U'), ('++k->passes >=', 'k->passes >='), ('		k->irqs = irqs;\n		k->hold--;', '		k->hold--;'),
    ('	k->judge = 0;\n', ''), ('luma / 3U', 'luma / 2U'), ('luma - luma / 5U', 'luma'), ('!judge || !target ||', '!judge ||'), ('!*again && *dgain', '*dgain'), (' && *dgain <= 1024U', ''),
    ('	if (*it > T40_AEK_START_IT)\n', ''), ('	*again = 0;\n', ''), ('	*dgain = 1024U;\n', ''), ('	k->judge = 2;\n', ''), ('	k->hold = T40_AEK_HOLD;\n	k->passes = 0;\n	if (judge', '	if (judge'),
    ('settled && *left', '*left'), ('#define T40_AEK_TONE_TAIL	3U', '#define T40_AEK_TONE_TAIL	9U'))] + [
    (R, '    regtrace_ae_soft_cur_it = min_t(uint32_t, regtrace_ae_soft_cur_it, regtrace_t40_ae_max_it());\n', ''),
    (R, '    t40_aek_resend = 1;\n', ''), (R, ' && !t40_aek_resend) {', ') {'), (R, '        if (ae_keep)\n            t40_ae_session_send();\n', ''),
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
