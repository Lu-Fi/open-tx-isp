/* openimp #2591: closed loop of the real T31 ae0_tune2 (wrapper t31_binoracle/ae0tune.c, 32-bit host build) with a scene that is
 * brighter than the one of the kept exposure.  Statistics: 8 bit mean, clipped at 229, the fourth run shows an exposure (.21).
 * argv[1]: the start helper stays off. */
#include <stdio.h>
#include <string.h>
#include "ae0tune.c"
/* the exposure of the session start (tisp_session_expo, sent before the stream-on) */
uint32_t ta_custom_en, data_a0e04;
struct t31_sns { struct { uint32_t max_integration_time; } attr; } sns = { { 1496 } };
struct t31_dev { struct t31_sns *sensor; } dev = { &sns }, *ourISPdev = &dev;
static unsigned long jiffies;
#define HZ 100
static bool manual; static uint32_t dg_reg;
static bool tisp_ae_manual_active(void) { return manual; }
static void tisp_set_sensor_integration_time(uint32_t it) { _ae_reg.data[0] = it > 1496 ? 1496 : it; }
static void tisp_set_ae0_ag(uint32_t ag, uint32_t dg) { ae0_req_ag = _ae_reg.data[1] = ag; ae0_req_dg = _ae_reg.data[2] = dg; }
static void t31_ae_dg_regs(uint32_t q, uint32_t dg) { (void)q; dg_reg = dg; }
#include "t31_expo.h"
/* session end, pause, session start as the driver does it; long: 5.01 s and more */
#define LONG 501UL
static bool restart(unsigned long pause)
{
	t31_ae_start.live = 1;
	tisp_session_off();
	jiffies += pause;
	tx_isp_ae_start_arm(&t31_ae_start, T31_AES_HOLD);
	return tisp_session_expo();
}
#define TARGET 60U
#define LAT 4
int printk(const char *fmt, ...) { (void)fmt; return 0; }
int tisp_event_push(void *event) { (void)event; return 0; }
static int bad;
static double ev(void) { return _ae_reg.data[0] * (ae0_req_ag / 1024.0) * (ae0_req_dg / 1024.0); }
static int set_at, set_kind, set_bad;	/* openimp #2627: before this run 1 = manual integration time 1400, 2 = AE target 90 */
static void scene(const char *n, uint32_t it, uint32_t ag, uint32_t dg, double lines, unsigned long pause, int old, int max_white, int max_settle)
{
	static const uint32_t step[5] = { 154, 51, 4, 1024, 512 }, tol[4] = { 1126, 922, 3, 3 };
	double d[LAT + 1];
	int i, k, white = 0, dark = 0, settle = 0;

	_AePointPos.data[0] = 10; _nodes_num.data[0] = 1;
	memcpy(ae_ev_step.data, step, sizeof(step)); memcpy(ae_stable_tol.data, tol, sizeof(tol));
	ae_exp_th.data[0] = 1496; ae_exp_th.data[1] = 16 << 10; ae_exp_th.data[3] = 4 << 10; ae_exp_th.data[4] = 1; ae_exp_th.data[5] = ae_exp_th.data[7] = 1024;
	_exp_parameter.data[0] = 1496; _exp_parameter.data[1] = 100; _exp_parameter.data[2] = 1;
	for (i = 0; i < 10; i++) { ae0_ev_list.data[i] = (i + 1) << 16; ae_at_list.data[i] = TARGET; }
	memset(_ae_stat.data, 0, sizeof(_ae_stat.data)); _ae_stat.data[0] = TARGET;
	_ae_reg.data[0] = it; ae0_req_ag = ag; ae0_req_dg = dg; IspAeFlag = 0; ftune_wmeans_state = 0; data_a0dfc = 0;
	memset(&t31_ae_start, 0, sizeof(t31_ae_start));
	if (!old && (!restart(pause) || dg_reg != ae0_req_dg)) {
		printf("FAIL: %s: no exposure at the session start\n", n);
		bad = 1;
	}
	for (i = 0; i <= LAT; i++)
		d[i] = ev();
	for (i = 1; i <= 120; i++) {
		double e = d[0] / lines * TARGET;
		uint32_t mean = e > 229 ? 229 : e < 1 ? 1 : (uint32_t)(e + 0.5), nit, nag, ndg;

		white += mean >= T31_AES_CLIP;
		dark += mean < TARGET / 3;
		if (mean > TARGET * 5 / 4 || mean < TARGET * 4 / 5)
			settle = i;
		if (i == set_at && set_kind == 1) {
			tisp_ae_ctrls[13] = 1; tisp_ae_ctrls[3] = 1400; data_a0df8 = 1;
		} else if (i == set_at) {	/* tisp_ae_s_at_list */
			for (k = 0; k < 10; k++)
				ae_at_list.data[k] = 90;
			data_a0dfc = 0; data_a0df4 = 1;
			_ae_stat.data[1] = 0;	/* data_a0df0, ae0_interrupt_static */
		}
		ae0_tune2(mean, 10, mean, &nit, &nag, &ndg);
		_ae_reg.data[0] = nit; ae0_req_ag = nag; ae0_req_dg = ndg;
		if (set_at && set_kind == 1 && i == set_at && nit != 1400) {
			printf("time set before run %d (pause %lu): %u lines\n", set_at, pause, nit);
			set_bad++;
		}
		for (k = 0; k < LAT; k++)
			d[k] = d[k + 1];
		d[LAT] = ev();
	}
	if (set_at) {
		tisp_ae_ctrls[13] = tisp_ae_ctrls[3] = 0;
		if (set_kind == 2 && (d[0] / lines * TARGET < 78 || d[0] / lines * TARGET > 96)) {
			printf("target 90 set before run %d (pause %lu): mean %.0f\n", set_at, pause, d[0] / lines * TARGET);
			set_bad++;
		}
		return;
	}
	printf("%-16s %s white %2d dark %2d settled at %2d (EV %.0f of %.0f)\n", n, old ? "stock law" : "new", white, dark, settle + 1, ev(), lines);
	if (white > max_white || dark || settle >= max_settle) {
		printf("FAIL: %s: at most %d white, 0 dark, settled by %d\n", n, max_white, max_settle);
		bad = 1;
	}
}
/* still dark: one picture decides, then the kept exposure; a manual exposure is never replaced */
static void dark_room(void)
{
	uint32_t it, ag, dg, i;

	{
		_ae_reg.data[0] = 1496; ae0_req_ag = 15872; ae0_req_dg = 4096; data_a0dfc = data_a0e04 = 0; ftune_wmeans_state = 0;
		restart(LONG);
		if (ev() != 2 * 1496 || !data_a0e04 || dg_reg != 1024)
			bad = 1, printf("FAIL: night start with EV %.0f, delay line %u, DG %u\n", ev(), data_a0e04, dg_reg);
		for (i = 0; i < 12; i++) {
			ae0_tune2(i < 4 ? 1 : 4, 10, i < 4 ? 1 : 4, &it, &ag, &dg);
			_ae_reg.data[0] = it; ae0_req_ag = ag; ae0_req_dg = dg;
			if (ev() < 90000)
				bad = 1, printf("FAIL: dark room, run %u: EV %.0f\n", i + 1, ev());
		}
	}
	for (int runs = 0; runs < 3; runs++) {	/* the short start ends before its first statistics (0 runs), then a restart in 2 s, twice */
		_ae_reg.data[0] = 1496; ae0_req_ag = 15872; ae0_req_dg = 4096; data_a0dfc = data_a0e04 = 0; ftune_wmeans_state = 0;
		restart(LONG);
		for (i = 0; i <= runs; i++)
			restart(200);
		if (ev() != 2 * 1496)
			bad = 1, printf("FAIL: restart of a short start: EV %.0f\n", ev());
		for (i = 0; i < 8; i++) {
			ae0_tune2(i < 4 ? 1 : 4, 10, i < 4 ? 1 : 4, &it, &ag, &dg);
			_ae_reg.data[0] = it; ae0_req_ag = ag; ae0_req_dg = dg;
			if (ev() < 90000)
				bad = 1, printf("FAIL: %d restarts of a short start, run %u: EV %.0f, the night exposure is lost\n", runs + 1, i + 1, ev());
		}
		restart(200);	/* judged: the exact exposure again */
		if (ev() < 90000 || t31_ae_start.probe)
			bad = 1, printf("FAIL: restart after the judged one: EV %.0f\n", ev());
	}
	_ae_reg.data[0] = 1496; ae0_req_ag = 10240; ae0_req_dg = 1024; manual = 0;	/* a coarse mean does not raise the kept one */
	restart(LONG);
	ae0_tune2(1, 10, 1, &it, &ag, &dg);
	if (it * (ag / 1024.0) * (dg / 1024.0) > 1496 * 10.1)
		bad = 1, printf("FAIL: the kept exposure was raised: %u %u %u\n", it, ag, dg);
}
static void manual_room(void)
{
	manual = 1;
	_ae_reg.data[0] = 1496; ae0_req_ag = 15872; ae0_req_dg = 4096;
	restart(LONG);
	if (ev() != 1496 * 62.0 || t31_ae_start.probe)
		bad = 1, printf("FAIL: manual exposure replaced: %.0f\n", ev());
	manual = 0;
}
/* the pause rule: up to 5 s exactly the kept exposure from the first picture on; also when jiffies wraps in the pause */
static void pauses(void)
{
	static const struct { unsigned long t0, pause; int keep; } c[] = {
		{ 1000, 0, 1 }, { 1000, 200, 1 }, { 1000, 500, 1 }, { 1000, 501, 0 }, { 1000, 3000, 0 }, { -100UL, 200, 1 }, { -100UL, 3000, 0 },
		{ -300UL, 200, 1 }, { (~0UL >> 1) - 300, 200, 1 }, { (~0UL >> 1) - 300, 3000, 0 },
	};
	uint32_t i, k, it, ag, dg;

	for (i = 0; i < sizeof(c) / sizeof(c[0]); i++) {
		_ae_reg.data[0] = 1496; ae0_req_ag = 15872; ae0_req_dg = 4096; data_a0dfc = data_a0e04 = 0; ftune_wmeans_state = 0;
		jiffies = c[i].t0;
		restart(c[i].pause);
		for (k = 0; k < 12; k++) {
			if (c[i].keep && (ev() < 1496 * 62.0 || ev() > 1496 * 64.0 || (!k && ev() != 1496 * 62.0)))
				bad = 1, printf("FAIL: pause %lu, run %u: EV %.0f\n", c[i].pause, k, ev());
			if (!c[i].keep && !k && ev() != 2 * 1496)
				bad = 1, printf("FAIL: pause %lu: no short start\n", c[i].pause);
			ae0_tune2(4, 10, 4, &it, &ag, &dg);
			_ae_reg.data[0] = it; ae0_req_ag = ag; ae0_req_dg = dg;
		}
	}
	/* a session start without a stream-off seen: the pause is unknown */
	restart(200);
	_ae_reg.data[0] = 1496; ae0_req_ag = 15872; ae0_req_dg = 4096;
	tx_isp_ae_start_arm(&t31_ae_start, T31_AES_HOLD);
	tisp_session_expo();
	if (ev() != 2 * 1496)
		bad = 1, printf("FAIL: unknown pause: EV %.0f\n", ev());
	t31_ae_start.probe = 0;	/* judged */
	/* a night exposure noted by one session does not live on in the next */
	_ae_reg.data[0] = 1496; ae0_req_ag = 15872; ae0_req_dg = 4096;
	restart(200);
	_ae_reg.data[0] = 1496; ae0_req_ag = 8192; ae0_req_dg = 1024;
	restart(200);
	if (t31_ae_start.brief)
		bad = 1, printf("FAIL: old short exposure kept\n");
	/* a second stream-off does not shorten the pause */
	_ae_reg.data[0] = 1496; ae0_req_ag = 15872; ae0_req_dg = 4096;
	tisp_session_off(); jiffies += 3000; tisp_session_off();
	tx_isp_ae_start_arm(&t31_ae_start, T31_AES_HOLD);
	tisp_session_expo();
	if (ev() != 2 * 1496)
		bad = 1, printf("FAIL: second stream-off: EV %.0f\n", ev());
}
int main(int argc, char **argv)
{
	int old = argc > 1;

	(void)argv;
	scene("same scene", 1000, 1024, 1024, 1000, LONG, old, 0, 1);
	scene("2 x brighter", 1496, 2048, 1024, 1496, LONG, old, 0, 8);
	scene("12 x brighter", 1496, 8192, 1024, 997, LONG, old, 5, 12);
	scene("64 x brighter", 1496, 16384, 4096, 1496, LONG, old, 0, 6);
	scene("20 x brighter", 1496, 16384, 4096, 4629, LONG, old, 0, 6);
	scene("400 x brighter", 1496, 16384, 4096, 239, LONG, old, 5, 12);
	scene("kept 2994 lines", 2994, 16384, 2048, 1496, LONG, old, 0, 6);
	scene("same, 2 s", 1000, 1024, 1024, 1000, 200, old, 0, 1);
	scene("night, 2 s", 1496, 16384, 4096, 1496 * 64, 200, old, 0, 1);
	scene("12 x, 2 s", 1496, 8192, 1024, 997, 200, old, 5, 12);
	scene("20 x, 2 s", 1496, 16384, 4096, 4629, 200, old, 5, 12);
	scene("64 x, 2 s", 1496, 16384, 4096, 1496, 200, old, 5, 12);
	scene("400 x, 2 s", 1496, 16384, 4096, 239, 200, old, 10, 17);
	scene("3 x, 2 s", 1496, 16384, 4096, 29000, 200, old, 5, 12);
	scene("12 x (9), 2 s", 1496, 9216, 1024, 750, 200, old, 5, 12);
	if (!old)
		dark_room(), manual_room(), pauses();
	for (set_at = 1; !old && set_at <= 13; set_at++)	/* openimp #2627: a restart in the same light with a setting in its first runs */
		for (set_kind = 1; set_kind <= 2; set_kind++) {
			scene("set", 1000, 1024, 1024, 1000, LONG, old, 0, 1);
			scene("set", 1000, 1024, 1024, 1000, 200, old, 0, 1);
			if (set_kind == 1)
				scene("set", 1496, 16384, 4096, 1496 * 64, LONG, old, 0, 1);
		}
	if (set_bad)
		bad = 1, printf("FAIL: %d settings of the first runs are lost\n", set_bad);
	return bad;
}
