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
	t32_aes.armed = 0;
	t32_aes_wait = WAIT;
	if (!old)
		tx_isp_ae_start_arm(&t32_aes, WAIT);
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
int main(int argc, char **argv)
{
	int old = argc > 1;

	(void)argv; (void)w;
	scene("same scene", 1000, 1024, 1024, 1000, old, 0, 1);
	scene("2 x brighter", 1000, 1024, 1024, 500, old, 0, 2 * LAT + 3);
	scene("12 x brighter", 1310, 4096, 1024, 437, old, 2 * LAT + 1, 2 * LAT + 3);
	scene("380 x brighter", 1310, 32768, 8192, 884, old, 4 * LAT, 5 * LAT + 3);
	return bad;
}
