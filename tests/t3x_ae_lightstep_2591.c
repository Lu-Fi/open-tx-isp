/* openimp #2591: closed loop of the real t33_ae_tune (-DTX_ISP_T33) / t32_ae_tune with a synthetic tuning block and the driver
 * start helper (tx_isp_t32_aestart.h); the scene is brighter than the one of the kept exposure.  Mean 8 bit, clipped at 200,
 * LAT runs behind.  argv[1]: the start helper stays off. */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned long long u64;
#include "t32/tx_isp_t32_aestart.h"
#include "t32/tx_isp_t32_rcfg33.h"
#include "t32/tx_isp_t32_iq.h"
#ifdef TX_ISP_T33
#include "t32/tx_isp_t33_aealg.h"
#define WAIT 5U
#define FLOOR 256
#define SHORT 2		/* the short start: this part of the longest integration time */
#else
#include "t32/tx_isp_t32_aechain.h"
#define WAIT 3U
#define FLOOR 0
#define SHORT 1
#endif
#define TARGET 60U
#define LAT ((int)WAIT)
static u8 T[4096], B[16384], R[4096], P[4096], w[64];
static int bad, max_dark;
static double ev(void) { return t32_ld32(R, 576) * (t32_ld32(R, 580) / 1024.0) * (t32_ld32(R, 588) / 1024.0); }
static void hist(void) { t32_wr32(B, 7616, t32_ld32(R, 576)); t32_wr32(B, 7620, t32_ld32(R, 580)); t32_wr32(B, 7628, t32_ld32(R, 588)); }
/* a stream start as the driver does it: the kept state, t32_ae_start_expo before the ISP runs; the sensor word it returns */
static struct t32_ae_keep K;
static unsigned long jiffies = 1000, pause_j;	/* HZ 100 */
#define LONG 501UL
static u32 stream(u32 w, u32 max_it, u32 expo)	/* stream-off, pause, stream-on */
{
	t32_aes.live = 1;
	tx_isp_ae_start_off(&t32_aes, jiffies);
	jiffies += pause_j;
	return t32_ae_start_expo(&K, w, 1440, 30, max_it, expo, 5, WAIT, jiffies, 100);
}
static u32 start(u32 it, u32 ag, u32 dg, u32 max_it)
{
	int i;

	memset(&K, 0, sizeof(K));
	K.valid = true; K.key[0] = 2560; K.key[1] = 1440; K.key[2] = 30;
	for (i = 0; i < 10; i++)
		t32_wr64(K.R, 8 * i, ((u64)it * ag * dg >> 20) << 10);
	for (i = 0; i < 10; i++) { t32_wr32(K.R, 248 + 4 * i, (u64)ag * dg >> 10); t32_wr32(K.R, 288 + 4 * i, dg); t32_wr32(K.R, 328 + 4 * i, ag); }
	t32_wr32(K.R, 576, it); t32_wr32(K.R, 580, ag); t32_wr32(K.R, 588, dg);
	t32_aes.probe = 0;	/* the last session was judged */
	return stream(2560, max_it, it | 77 << 16);
}
static void scene(const char *n, u32 it, u32 ag, u32 dg, double lines, unsigned long pause, int old, int max_white, int max_settle)
{
	double d[16];
	int i, k, white = 0, dark = 0, settle = 0, is_short;
	u8 mode = 0, *flag = &mode;

	memset(T, 0, sizeof(T)); memset(B, 0, sizeof(B)); memset(R, 0, sizeof(R));
#ifdef TX_ISP_T33
	flag = R + T33_AE_R_READY;
#endif
	*flag = 0;
	t32_wr16(T, 1736, 10); t32_wr16(T, 2852, 0x9a); t32_wr16(T, 2854, 50); t32_wr16(T, 2856, 4);
	t32_wr16(T, 2858, 0x200); t32_wr16(T, 2860, 0x200); t32_wr16(T, 2862, 1100); t32_wr16(T, 2864, 950); t32_wr16(T, 2866, 3); t32_wr16(T, 2868, 3);
	t32_wr32(R, 608, 1); t32_wr32(R, 612, 1024); t32_wr32(R, 620, 1024); t32_wr32(R, 624, 1310); t32_wr32(R, 628, 32 << 10); t32_wr32(R, 636, 8 << 10);
	t32_wr32(R, 1540, 1); R[1297] = 1; R[1296] = TARGET;
	t32_wr16(B, 8566, 1); t32_wr16(B, 8570, TARGET); R[1285] = 1;
	t32_wr32(R, 576, it); t32_wr32(R, 580, ag); t32_wr32(R, 588, dg);
	hist();
	t32_wr32(R, 576, 0); t32_wr32(R, 580, 0); t32_wr32(R, 588, 0);	/* as after the init: the first run allocates */
	pause_j = pause;
	i = start(it, ag, dg, 1310);
	if (old) {
		t32_aes.armed = 0;
	} else {
		it = t32_ld32(K.R, 576); ag = t32_ld32(K.R, 580); dg = t32_ld32(K.R, 588);
		if (!i || (i & 0xffff) != it || i >> 16 != (t32_aes.probe ? 5 : 77)) {
			printf("FAIL: %s: sensor word %#x\n", n, i);
			bad = 1;
		}
		t32_wr32(B, 7616, it); t32_wr32(B, 7620, ag); t32_wr32(B, 7628, dg);
	}
	is_short = old ? 0 : t32_aes.probe ? LAT + 1 : t32_aes.brief ? 2 * LAT + 2 : 0;
	for (i = 0; i <= LAT; i++)
		d[i] = it * (ag / 1024.0) * (dg / 1024.0);
	for (i = 1; i <= 120; i++) {
		double e = d[0] / lines * TARGET;
		u32 mean = e > 200 ? 200 : e < 1 ? 1 : (u32)(e + 0.5);

		white += mean >= T32_AES_CLIP;
		dark += mean < TARGET / 3 && i > is_short;	/* the short start is dark until its statistics */
		if (mean > TARGET * 5 / 4 || mean < TARGET * 4 / 5)
			settle = i;
#ifdef TX_ISP_T33
		t33_ae_tune(T, B, R, flag, 0, 0, mean, P, 0, &t32_aec_uops);
#else
		t32_ae_tune(T, B, R, flag, 0, 0, mean, P, w, &t32_aec_uops);
#endif
		R[1285] = 0;
		for (k = 0; k < LAT; k++)
			d[k] = d[k + 1];
		d[LAT] = ev();
		hist();
	}
	printf("%-16s %s white %2d dark %2d settled at %2d (EV %.0f of %.0f)\n", n, old ? "stock law" : "new", white, dark, settle + 1, ev(), lines);
	if (white > max_white || dark > max_dark || settle >= max_settle) {
		printf("FAIL: %s: at most %d white, %d dark, settled by %d\n", n, max_white, max_dark, max_settle);
		bad = 1;
	}
}
/* the state behind the short start, and the starts that have none */
static void words(void)
{
	u32 v, num, den, i;

	pause_j = LONG;
	v = start(1310, 32768, 8192, 1300);
	if (v != (1300 / SHORT | 5 << 16) || t32_aes.probe != 1300 / SHORT || t32_aes.kept != 1300 * 256)
		bad = 1, printf("FAIL: night: word %#x probe %u kept %u\n", v, t32_aes.probe, t32_aes.kept);
	for (i = 0; i < 10; i++)
		if (t32_ld64(K.R, 8 * i) != 1300 / SHORT << 10 || t32_ld32(K.R, 248 + 4 * i) != 1024 || t32_ld32(K.R, 288 + 4 * i) != 1024 || t32_ld32(K.R, 328 + 4 * i) != 1024)
			bad = 1, printf("FAIL: delay line %u\n", i);
	/* a black short start: the exposure for mean 1 (40 x), then the statistics of it decide, up to 8 x per step */
	for (i = 0; i < 2; i++) {
		int act;

		v = start(1310, 32768, 8192, 1300);
		if (t32_ae_start(0, R, 10, 1300 << 10, i, 40, &num, &den) != TX_ISP_AES_SCALE || num != 1300 / SHORT * 40 || den != 1300 / SHORT)
			bad = 1, printf("FAIL: black, mean %u: %u / %u\n", i, num, den);
		for (v = 0; v < WAIT && t32_ae_start(0, R, 10, (u64)1300 * 40 << 10, 2, 40, &num, &den) == TX_ISP_AES_HOLD; v++)
			;
		act = t32_ae_start(0, R, 10, (u64)1300 * 40 << 10, 2, 40, &num, &den);
		if (v != WAIT || act != TX_ISP_AES_SCALE || num != 40 || den != 5)
			bad = 1, printf("FAIL: black start, then mean 2: wait %u act %d %u / %u\n", v, act, num, den);
	}
	/* a kept exposure of up to 1.5 x that one is taken at once */
	start(1310, 40 << 10, 1024, 1300);
	if (t32_ae_start(0, R, 10, 1300 << 10, 1, 40 * SHORT, &num, &den) != TX_ISP_AES_SCALE || num != 1300 * 40 || den != 1300 / SHORT)
		bad = 1, printf("FAIL: still dark: %u / %u\n", num, den);
	/* the short start ends before its first statistics, restarts 2 s later: short again, the exposure held back is not lost */
	v = start(1310, 32768, 8192, 1300);
	pause_j = 200;
	for (i = 0; i < 2; i++) {
		v = stream(2560, 1300, v);
		if (v != (1300 / SHORT | 5 << 16) || t32_aes.probe != 1300 / SHORT || t32_aes.kept != 1300 * 256)
			bad = 1, printf("FAIL: restart of a short start: word %#x probe %u kept %u\n", v, t32_aes.probe, t32_aes.kept);
	}
	if (t32_ae_start(0, R, 10, 1300 << 10, 20, 40, &num, &den) != TX_ISP_AES_SCALE || num != 1300 / SHORT * 2)
		bad = 1, printf("FAIL: restart, judged: %u / %u\n", num, den);
	if (stream(2560, 1300, 1300 | 9 << 16) != (1300 | 9 << 16) || t32_aes.probe)
		bad = 1, printf("FAIL: restart after the judged one\n");
	pause_j = LONG;
	K.valid = false;
	if (stream(2560, 1310, 5) || t32_aes.armed)
		bad = 1, printf("FAIL: no kept exposure\n");
	start(1310, 32768, 8192, 1310);
	if (stream(1920, 1310, 5) || t32_aes.armed)
		bad = 1, printf("FAIL: other picture size\n");
}
/* the pause rule: up to 5 s exactly the kept state and sensor word; also when jiffies wraps in the pause */
static void pauses(void)
{
	static const struct { unsigned long t0, pause; int keep; } c[] = {
		{ 1000, 0, 1 }, { 1000, 200, 1 }, { 1000, 500, 1 }, { 1000, 501, 0 }, { 1000, 3000, 0 }, { -100UL, 200, 1 }, { -100UL, 3000, 0 },
		{ -300UL, 200, 1 }, { (~0UL >> 1) - 300, 200, 1 }, { (~0UL >> 1) - 300, 3000, 0 },
	};
	u32 i, v;

	for (i = 0; i < sizeof(c) / sizeof(c[0]); i++) {
		jiffies = c[i].t0; pause_j = c[i].pause;
		v = start(1310, 32768, 8192, 1310);
		if (v != (c[i].keep ? 1310 | 77 << 16 : 1310 / SHORT | 5 << 16) || t32_ld32(K.R, 580) != (c[i].keep ? 32768 : 1024) ||
		    !t32_aes.probe != c[i].keep || !t32_aes.brief == c[i].keep)
			bad = 1, printf("FAIL: pause %lu: word %#x probe %u brief %u\n", c[i].pause, v, t32_aes.probe, t32_aes.brief);
	}
	if (t32_ae_start_frame_us(30 << 16 | 1) != 33333 || t32_ae_start_frame_us(25 << 16 | 2) != 80000 || t32_ae_start_frame_us(0) ||
	    t32_ae_start_frame_us(1 << 16 | 1) != 200000)
		bad = 1, printf("FAIL: time of a picture\n");
	/* a second stream-off does not shorten the pause; no stream-off seen: unknown = long */
	pause_j = 200; start(1310, 32768, 8192, 1310);
	tx_isp_ae_start_off(&t32_aes, jiffies); jiffies += 3000; tx_isp_ae_start_off(&t32_aes, jiffies);
	v = t32_ae_start_expo(&K, 2560, 1440, 30, 1310, 1310 | 77 << 16, 5, WAIT, jiffies, 100);
	if (v != (1310 / SHORT | 5 << 16))
		bad = 1, printf("FAIL: second stream-off: %#x\n", v);
	start(1310, 32768, 8192, 1310);
	v = t32_ae_start_expo(&K, 2560, 1440, 30, 1310, 1310 | 77 << 16, 5, WAIT, jiffies, 100);
	if (v != (1310 / SHORT | 5 << 16))
		bad = 1, printf("FAIL: unknown pause: %#x\n", v);
	start(1310, 32768, 8192, 1310); start(1310, 2048, 1024, 1310);
	if (t32_aes.brief)
		bad = 1, printf("FAIL: old short exposure kept\n");
}
/* openimp #2627: a setting made before run "at" of a session with the kept exposure, in a scene that needs no correction.  As
 * in the driver the parameter update sets R + 1285 before the run and the caller clears it afterwards. */
static void set_in_start(int at, int manual, unsigned long pause, u32 dg0)
{
	u32 it = 1000, ag = dg0 > 1024 ? 32768 : 1024, dg = dg0, want = manual ? TARGET : 90, i;
	double d[16], lines = it * (ag / 1024.0) * (dg / 1024.0), e = 0;
	u8 mode = 0, *flag = &mode;

	memset(T, 0, sizeof(T)); memset(B, 0, sizeof(B)); memset(R, 0, sizeof(R));
#ifdef TX_ISP_T33
	flag = R + T33_AE_R_READY;
#endif
	*flag = 0;
	t32_wr16(T, 1736, 10); t32_wr16(T, 2852, 0x9a); t32_wr16(T, 2854, 50); t32_wr16(T, 2856, 4);
	t32_wr16(T, 2858, 0x200); t32_wr16(T, 2860, 0x200); t32_wr16(T, 2862, 1100); t32_wr16(T, 2864, 950); t32_wr16(T, 2866, 3); t32_wr16(T, 2868, 3);
	t32_wr32(R, 608, 1); t32_wr32(R, 612, 1024); t32_wr32(R, 620, 1024); t32_wr32(R, 624, 1310); t32_wr32(R, 628, 32 << 10); t32_wr32(R, 636, 8 << 10);
	t32_wr32(R, 1540, 1); R[1297] = 1; R[1296] = TARGET;
	t32_wr16(B, 8566, 1); t32_wr16(B, 8570, TARGET);
	t32_wr32(R, 576, it); t32_wr32(R, 580, ag); t32_wr32(R, 588, dg);
	hist();
	t32_wr32(R, 576, 0); t32_wr32(R, 580, 0); t32_wr32(R, 588, 0);
	pause_j = pause;
	start(it, ag, dg, 1310);
	it = t32_ld32(K.R, 576); ag = t32_ld32(K.R, 580); dg = t32_ld32(K.R, 588);
	t32_wr32(B, 7616, it); t32_wr32(B, 7620, ag); t32_wr32(B, 7628, dg);
	for (i = 0; i <= LAT; i++)
		d[i] = it * (ag / 1024.0) * (dg / 1024.0);
	for (i = 1; i <= 120; i++) {
		u32 k, mean;

		R[1285] = i == at;
		if (i == at && manual) {
			R[1276] = R[1277] = R[1279] = 1;
			t32_wr32(B, 8608, 700); t32_wr32(B, 8612, 2048); t32_wr32(B, 8620, 1024);
		} else if (i == at) {
			R[1296] = want;
		}
		e = d[0] / lines * TARGET;
		mean = e > 200 ? 200 : e < 1 ? 1 : (u32)(e + 0.5);
#ifdef TX_ISP_T33
		t33_ae_tune(T, B, R, flag, 0, 0, mean, P, 0, &t32_aec_uops);
#else
		t32_ae_tune(T, B, R, flag, 0, 0, mean, P, w, &t32_aec_uops);
#endif
		for (k = 0; k < LAT; k++)
			d[k] = d[k + 1];
		d[LAT] = ev();
		hist();
		if (!ev()) {
			bad = 1, printf("FAIL: run %u allocates no exposure\n", i);
			return;
		}
		if (manual && i >= at && (t32_ld32(R, 576) != 700 || t32_ld32(R, 580) != 2048 || t32_ld32(R, 588) != 1024)) {
			printf("FAIL: exposure set before run %d: run %u has %u lines, gains %u / %u\n", at, i, t32_ld32(R, 576), t32_ld32(R, 580), t32_ld32(R, 588));
			bad = 1;
			return;
		}
	}
	if (!manual && (e < want - 6 || e > want + 6))
		bad = 1, printf("FAIL: target %u set before run %d: mean %.0f\n", want, at, e);
}
int main(int argc, char **argv)
{
	int old = argc > 1;

	(void)argv; (void)w;
	scene("same scene", 1000, 1024, 1024, 1000, LONG, old, 0, 1);
	scene("2 x brighter", 1000, 1024, 1024, 500, LONG, old, 0, 2 * LAT + 3);
	scene("12 x brighter", 1310, 4096, 1024, 437, LONG, old, 2 * LAT + 1, 2 * LAT + 3);	/* 4 x the longest time: kept */
	scene("lit room", 1310, 6 << 10, 1024, 780, LONG, old, 0, LAT + 3);	/* .136 in the cellar, 2026-12-30 */
	scene("20 x, dim", 1310, 32768, 8192, 1310 * 13, LONG, old, 0, LAT + 3);
	scene("3 x, dim", 1310, 32768, 8192, 1310 * 80, LONG, old, 0, 3 * LAT + 4);	/* the short start is black (openimp #2591: was white then) */
	max_dark = LAT + 1;	/* the price: one more step in a room that is still dark */
	scene("same dark room", 1310, 32768, 8192, 1310 * 256, LONG, old, 0, 2 * LAT + 4);
	max_dark = 0;
	scene("cellar light", 1310, 32768, 8192, 354, LONG, old, SHORT > 1 ? 0 : LAT + 1, SHORT > 1 ? LAT + 3 : 2 * LAT + 3);	/* .122: 365 of 1350 lines */
	scene("380 x brighter", 1310, 32768, 8192, 884, LONG, old, 0, LAT + 3);
	scene("100 x brighter", 1310, 32768, 8192, 3300, LONG, old, 0, LAT + 3);
	scene("2000 x brighter", 1310, 32768, 8192, 160, LONG, old, 2 * LAT + 2, 3 * LAT + 3);
	scene("same, 2 s", 1000, 1024, 1024, 1000, 200, old, 0, 1);
	scene("night, 2 s", 1310, 32768, 8192, 1310 * 256, 200, old, 0, 1);
	scene("12 x, 2 s", 1310, 4096, 1024, 437, 200, old, 2 * LAT + 1, 2 * LAT + 3);
	scene("3 x, 2 s", 1310, 32768, 8192, 120000, 200, old, LAT + 1, 2 * LAT + 3);
	scene("380 x, 2 s", 1310, 32768, 8192, 884, 200, old, LAT + 1, 2 * LAT + 3);
	scene("100 x, 2 s", 1310, 32768, 8192, 3300, 200, old, LAT + 1, 2 * LAT + 3);
	scene("2000 x, 2 s", 1310, 32768, 8192, 160, 200, old, 3 * LAT + 3, 4 * LAT + 4);
	if (!old)
		words(), pauses();
	for (argc = 1; !old && argc <= 2 * LAT + 4; argc++) {	/* a restart in the same light, and a night one after a long pause */
		set_in_start(argc, 1, 200, 1024);
		set_in_start(argc, 0, 200, 1024);
		set_in_start(argc, 1, LONG, 8192);
	}
	return bad;
}
