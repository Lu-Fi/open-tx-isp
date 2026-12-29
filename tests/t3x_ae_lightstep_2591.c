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
#else
#include "t32/tx_isp_t32_aechain.h"
#define WAIT 3U
#define FLOOR 0
#endif
#define TARGET 60U
#define LAT ((int)WAIT)
static u8 T[4096], B[16384], R[4096], P[4096], w[64];
static int bad;
static double ev(void) { return t32_ld32(R, 576) * (t32_ld32(R, 580) / 1024.0) * (t32_ld32(R, 588) / 1024.0); }
static void hist(void) { t32_wr32(B, 7616, t32_ld32(R, 576)); t32_wr32(B, 7620, t32_ld32(R, 580)); t32_wr32(B, 7628, t32_ld32(R, 588)); }
/* a stream start as the driver does it: the kept state, t32_ae_start_expo before the ISP runs; the sensor word it returns */
static struct t32_ae_keep K;
static u32 start(u32 it, u32 ag, u32 dg, u32 max_it)
{
	int i;

	memset(&K, 0, sizeof(K));
	K.valid = true; K.key[0] = 2560; K.key[1] = 1440; K.key[2] = 30;
	for (i = 0; i < 10; i++)
		t32_wr64(K.R, 8 * i, ((u64)it * ag * dg >> 20) << 10);
	for (i = 0; i < 10; i++) { t32_wr32(K.R, 248 + 4 * i, (u64)ag * dg >> 10); t32_wr32(K.R, 288 + 4 * i, dg); t32_wr32(K.R, 328 + 4 * i, ag); }
	t32_wr32(K.R, 576, it); t32_wr32(K.R, 580, ag); t32_wr32(K.R, 588, dg);
	return t32_ae_start_expo(&K, 2560, 1440, 30, max_it, it | 77 << 16, 5, WAIT);
}
static void scene(const char *n, u32 it, u32 ag, u32 dg, double lines, int old, int max_white, int max_settle)
{
	double d[16];
	int i, k, white = 0, dark = 0, settle = 0;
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
	for (i = 0; i <= LAT; i++)
		d[i] = it * (ag / 1024.0) * (dg / 1024.0);
	for (i = 1; i <= 120; i++) {
		double e = d[0] / lines * TARGET;
		u32 mean = e > 200 ? 200 : e < 1 ? 1 : (u32)(e + 0.5);

		white += mean >= T32_AES_CLIP;
		dark += mean < TARGET / 3;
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
	if (white > max_white || dark || settle >= max_settle) {
		printf("FAIL: %s: at most %d white, 0 dark, settled by %d\n", n, max_white, max_settle);
		bad = 1;
	}
}
/* the state behind the short start, and the starts that have none */
static void words(void)
{
	u32 v, num, den, i;

	v = start(1310, 32768, 8192, 1300);
	if (v != (1300 | 5 << 16) || t32_aes.probe != 1300 || t32_aes.kept != 1300 * 256)
		bad = 1, printf("FAIL: night: word %#x probe %u kept %u\n", v, t32_aes.probe, t32_aes.kept);
	for (i = 0; i < 10; i++)
		if (t32_ld64(K.R, 8 * i) != 1300 << 10 || t32_ld32(K.R, 248 + 4 * i) != 1024 || t32_ld32(K.R, 288 + 4 * i) != 1024 || t32_ld32(K.R, 328 + 4 * i) != 1024)
			bad = 1, printf("FAIL: delay line %u\n", i);
	if (t32_ae_start(0, R, 10, 1300 << 10, 1, 40, &num, &den) != TX_ISP_AES_SCALE || num != 1300 * 256 || den != 1300)
		bad = 1, printf("FAIL: still dark: %u / %u\n", num, den);
	K.valid = false;
	if (t32_ae_start_expo(&K, 2560, 1440, 30, 1310, 5, 5, WAIT) || t32_aes.armed)
		bad = 1, printf("FAIL: no kept exposure\n");
	start(1310, 32768, 8192, 1310);
	if (t32_ae_start_expo(&K, 1920, 1440, 30, 1310, 5, 5, WAIT) || t32_aes.armed)
		bad = 1, printf("FAIL: other picture size\n");
}
int main(int argc, char **argv)
{
	int old = argc > 1;

	(void)argv; (void)w;
	scene("same scene", 1000, 1024, 1024, 1000, old, 0, 1);
	scene("2 x brighter", 1000, 1024, 1024, 500, old, 0, 2 * LAT + 3);
	scene("12 x brighter", 1310, 4096, 1024, 437, old, 2 * LAT + 1, 2 * LAT + 3);
	scene("380 x brighter", 1310, 32768, 8192, 884, old, 0, LAT + 3);
	scene("100 x brighter", 1310, 32768, 8192, 3300, old, 0, LAT + 3);
	scene("2000 x brighter", 1310, 32768, 8192, 160, old, 2 * LAT + 2, 3 * LAT + 3);
	if (!old)
		words();
	return bad;
}
