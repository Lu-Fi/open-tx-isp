/* openimp #539 (worker Z4): host harness for the rewritten T23 ae0_tune2 (LA_ae0_tune2 and its t23_fp_* wrappers, cut
 * out of driver/t23/tx_isp_t23_ae_oem.inc by t23_ae0_tune2_check.sh into t23_ae0_tune2.inc).  Reads the cases of
 * t23_ae0_tune2_cases.py, runs the function with the trapped callees and models of tools/ko_emu/oracle_t23_ae0_tune2.py
 * and prints the crc32 of the canonical result text (oracle txt(); any argument prints the text).  The OEM layer
 * passes addresses as 32-bit words: built -no-pie and the function runs on a stack mapped below 4 GiB. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#define noinline __attribute__((noinline))
#define T23_AE_WORDS(obj) ((uint32_t *)(void *)(obj))
#define T23_AE_VA(obj) ((uint32_t)(uintptr_t)(obj))
#define T23_AE_DFK_LUT_WORDS 120u	/* oem__deflick_lut: 480 bytes (openimp #1389) */
/* statics of the driver at their real sizes */
static uint8_t oem_IspAeFlag[44] __attribute__((aligned(4))), oem_ftune_wmeans_36425[4] __attribute__((aligned(4)));
static uint8_t oem_ae_ev_init_en[4] __attribute__((aligned(4))), oem_ae_ev_init_strict[4] __attribute__((aligned(4)));
static uint8_t oem__ae_ev[8] __attribute__((aligned(4))), oem_tisp_ae_ctrls[176] __attribute__((aligned(4)));
/* argument blocks (oracle ARGS order) */
#define NB 25
static const char *const bname[NB] = { "exp", "evl", "atl", "res", "reg", "stat", "wmq", "lut", "dfk", "step", "th", "tol",
				      "pq", "pnodes", "sc", "evo", "ato", "fac", "itM", "agM", "dgM", "itm", "agm", "dgm",
				      "rblk" };
static const int bn[NB] = { 11, 10, 10, 3, 3, 5, 15, 32, 3, 5, 4, 4, 1, 1, 3, 10, 10, 10, 1, 1, 1, 1, 1, 1, 4 };
enum { EXP, EVL, ATL, RES, REG, STAT, WMQ, LUT, DFK, STEP, TH, TOL, PQ, PNODES, SC, EVO, ATO, FAC, ITM_, AGM_, DGM_,
       ITm, AGm, DGm, RBLK };
static uint32_t blk[NB][36];
static uint32_t cspb[48], tgv;	/* tgv: target model override of the case */
static char log_[1 << 15], out[1 << 16];
static int nlog;
static void addlog(const char *s) { if (nlog++) strcat(log_, ","); strcat(log_, s); }
#define VA(p) ((uint32_t)(uintptr_t)(p))
static void pname(char *t, uint32_t x)
{
	int i;

	for (i = 0; i < NB; i++)
		if (x >= VA(blk[i]) && x < VA(blk[i]) + 4u * bn[i]) {
			sprintf(t + strlen(t), "%s+%u", bname[i], x - VA(blk[i]));
			return;
		}
	sprintf(t + strlen(t), "%u", x);
}
/* models (tests/t23_ae0_tune2_cases.py) */
static uint32_t mult2(uint32_t q, uint32_t x, uint32_t y)
{
	uint32_t sh = q & 31, mask = 0xffffffffu >> (-q & 31), xi = x >> sh, yi = y >> sh, xf = x & mask, yf = y & mask;
	return ((yi * xi) << sh) + yf * xi + xf * yi + ((yf * xf) >> sh);
}
static uint64_t LA_fix_point_mult2_32(uint32_t q, uint32_t x, uint32_t y, uint32_t a3, uint32_t csp)
{ (void)a3; (void)csp; return mult2(q, x, y); }
static uint64_t LA_fix_point_mult3_32(uint32_t q, uint32_t a, uint32_t b, uint32_t c, uint32_t csp)
{ (void)csp; return mult2(q, mult2(q, a, b), c); }
static uint64_t LA_fix_point_div_32(uint32_t q, uint32_t a, uint32_t b, uint32_t a3, uint32_t csp)
{ (void)a3; (void)csp; return b ? (uint32_t)(((uint64_t)a << (q & 31)) / b) : 0; }
static uint64_t m2_64(uint32_t q, uint64_t x, uint64_t y) { return (uint64_t)(((unsigned __int128)x * y) >> (q & 63)); }
static uint64_t arg64(uint32_t csp, int k) { const uint32_t *s = (const uint32_t *)(uintptr_t)csp; return s[k] | (uint64_t)s[k + 1] << 32; }
static uint64_t LA_fix_point_mult2_64(uint32_t q, uint32_t a1, uint32_t xl, uint32_t xh, uint32_t csp)
{ (void)a1; return m2_64(q, xl | (uint64_t)xh << 32, arg64(csp, 4)); }
static uint64_t LA_fix_point_mult3_64(uint32_t q, uint32_t a1, uint32_t xl, uint32_t xh, uint32_t csp)
{ (void)a1; return m2_64(q, m2_64(q, xl | (uint64_t)xh << 32, arg64(csp, 4)), arg64(csp, 6)); }
static uint64_t LA_fix_point_div_64(uint32_t q, uint32_t a1, uint32_t xl, uint32_t xh, uint32_t csp)
{
	uint64_t y = arg64(csp, 4);

	(void)a1;
	return y ? (uint64_t)(((unsigned __int128)(xl | (uint64_t)xh << 32) << (q & 63)) / y) : 0;
}
static uint64_t LA_tisp_ae_target(uint32_t ev, uint32_t evl_, uint32_t atl_, uint32_t q, uint32_t csp)
{
	const uint32_t *evl = (const uint32_t *)(uintptr_t)evl_, *atl = (const uint32_t *)(uintptr_t)atl_;
	char t[512];
	int k;

	(void)csp;
	sprintf(t, "tg:%u:%u", ev, q);
	for (k = 0; k < 10; k++) sprintf(t + strlen(t), ":%u", evl[k]);
	for (k = 0; k < 10; k++) sprintf(t + strlen(t), ":%u", atl[k]);
	addlog(t);
	return tgv ? tgv : atl[(ev >> 3) % 10] * 3u + evl[ev % 10] + (ev >> 12) + q;
}
/* the stock tisp_ae_tune call site (ae_speed 0 = vendor: one plain call) */
static uint64_t t23_ae_speed_tune(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp, uint32_t sel)
{
	uint32_t *fall = (uint32_t *)(uintptr_t)a1, *rise = (uint32_t *)(uintptr_t)a2;
	const uint32_t *s = (const uint32_t *)(uintptr_t)csp, *r = (const uint32_t *)(uintptr_t)a0;
	char t[256];

	(void)sel;
	strcpy(t, "tn:");
	pname(t, a0);
	sprintf(t + strlen(t), ":%u:%u:%u:%u:%u:%u:%u:%u:%u", *fall, *rise, a3, s[4], s[5], r[0], r[1], r[2], r[3]);
	addlog(t);
	*fall = (*fall * 3 + a3) & 0xffff;
	*rise = (*rise + a3 * 5) & 0xffff;
	return 0;
}
static void t23_ae_speed_floor(uint32_t qm, uint32_t *hi, uint32_t *lo) { (void)qm; (void)hi; (void)lo; }
#include <stdbool.h>
#define max(a, b) ((a) > (b) ? (a) : (b))
#include "t23_ae0_tune2.inc"	/* t23_ae_start stays disarmed here: the stock law (openimp #2593) */
static ucontext_t uc_main, uc_fn;
static uint64_t ret;
static void tramp(void)
{
	ret = LA_ae0_tune2(VA(blk[EXP]), 0x5eed0001u, VA(blk[EVL]), 0x5eed0003u, VA(cspb));
}
static int rd(uint32_t *w, int n) { int i; for (i = 0; i < n; i++) if (scanf("%u", &w[i]) != 1) return 0; return 1; }
static void words(const uint32_t *w, int n)
{
	int i;

	for (i = 0; i < n; i++) { if (i) strcat(out, ","); sprintf(out + strlen(out), "%u", w[i]); }
	strcat(out, "|");
}
static void word(uint32_t w) { words(&w, 1); }
int main(int argc, char **argv)
{
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	uint32_t *flag = (uint32_t *)(void *)oem_IspAeFlag, *ctrls = (uint32_t *)(void *)oem_tisp_ae_ctrls;
	uint32_t q, lim[6], wmean, tl[6], v[3];
	int i, w;

	(void)argv;
	while (rd(&q, 1)) {
		blk[PQ][0] = q;
		rd(blk[EXP], 11); rd(blk[EVL], 10); rd(blk[ATL], 10); rd(blk[RES], 3); rd(blk[STAT], 5); rd(blk[WMQ], 15);
		rd(blk[LUT], 32); rd(blk[DFK], 3); rd(blk[STEP], 5); rd(blk[TH], 4); rd(blk[TOL], 4); rd(blk[PNODES], 1);
		rd(blk[SC], 3); rd(blk[FAC], 10); rd(lim, 6); rd(&wmean, 1); rd(blk[RBLK], 4); rd(tl, 6);
		for (i = 0; i < 6; i++) blk[ITM_ + i][0] = lim[i];
		for (i = 0; i < 3; i++) blk[REG][i] = 0xdead0000u + i;
		for (i = 0; i < 10; i++) { blk[EVO][i] = 0xdeee0000u + i; blk[ATO][i] = 0xdeef0000u + i; }
		rd(flag, 11); rd(v, 3);
		((uint32_t *)(void *)oem_ftune_wmeans_36425)[0] = v[0]; ((uint32_t *)(void *)oem_ae_ev_init_en)[0] = v[1];
		((uint32_t *)(void *)oem_ae_ev_init_strict)[0] = v[2];
		rd((uint32_t *)(void *)oem__ae_ev, 2); rd(ctrls, 18); rd(&tgv, 1);
		for (w = 4; w < 47; w++) {	/* stack words (oracle WORDS) */
			static const int8_t map[47] = { [4] = ATL, [5] = RES, [6] = REG, [7] = STAT, [8] = WMQ, [9] = LUT,
				[10] = DFK, [11] = STEP, [13] = TH, [14] = TOL, [15] = PQ, [17] = PNODES, [18] = SC, [19] = EVO,
				[20] = ATO, [21] = FAC, [23] = ITM_, [24] = AGM_, [26] = DGM_, [27] = ITm, [28] = AGm,
				[30] = DGm, [40] = RBLK };
			if (map[w]) cspb[w] = VA(blk[map[w]]);
			else if (w == 39) cspb[w] = wmean;
			else if (w >= 41) cspb[w] = tl[w - 41];
			else cspb[w] = 0x5eed0000u + w;
		}
		log_[0] = 0; nlog = 0;
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		out[0] = 0;
		pname(out, (uint32_t)ret); sprintf(out + strlen(out), ",%u|", (uint32_t)(ret >> 32));
		for (i = 0; i < NB; i++)
			words(blk[i], bn[i]);
		word(((uint32_t *)(void *)oem_ftune_wmeans_36425)[0]); word(((uint32_t *)(void *)oem_ae_ev_init_en)[0]);
		word(((uint32_t *)(void *)oem_ae_ev_init_strict)[0]);
		words(flag, 11); words((uint32_t *)(void *)oem__ae_ev, 2); words(ctrls, 18);
		strcat(out, log_);
		if (argc > 1) puts(out);
		else printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
