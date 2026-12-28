/* openimp #539 (worker Z3): host harness for the rewritten T21 ae_tune2 (L_ae_tune2 and its t21_fp_* wrappers, cut
 * out of driver/t21/tx_isp_t21_adr_oem.inc by t21_ae_tune2_check.sh into t21_ae_tune2.inc).  Reads the cases of
 * t21_ae_tune2_cases.py, runs the function with the trapped callees and models of tools/ko_emu/oracle_t21_ae_tune2.py
 * and prints the crc32 of the canonical result text (oracle txt(); any argument prints the text).  The OEM layer
 * passes addresses as 32-bit words: built -no-pie and the function runs on a stack mapped below 4 GiB. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#define T21_WORDS(obj) ((uint32_t *)(void *)(obj))
#define T21_VA(obj) ((uint32_t)(uintptr_t)(obj))
#define noinline __attribute__((noinline))
/* statics of the driver at their real sizes */
static unsigned char tisp_ae_ctrls[64], ae_switch_night_mode[16], _flicker_t[24], tiziano_gib_config_line[24], _ae_parameter[152];
static unsigned char min_it[4], min_ag[4], trig_cal[4] __attribute__((aligned(4)));
static uint8_t oem_min_dg[4] __attribute__((aligned(4))), oem_ftune_wmeans_30316[4] __attribute__((aligned(4)));
static uint8_t oem_ae_ev_init_strict[4] __attribute__((aligned(4)));
static uintptr_t ae_ev_init_en, trig_deflick, _ae_ev, ftune;
static uint32_t force_trig;
/* argument blocks (oracle ARGS order) */
#define NB 18
static const char *const bname[NB] = { "exp", "evl", "lum", "atl", "res", "reg", "stat", "wmq", "lut", "dfk", "step", "th",
				      "tol", "pp", "hist", "nodes", "comp", "rblk" };
static const int bn[NB] = { 11, 10, 10, 10, 4, 4, 5, 15, 32, 3, 5, 4, 4, 1, 256, 1, 1, 4 };
static uint32_t blk[NB][260];
static uint32_t cspb[32], tgv;	/* tgv: target model override of the case */
static char log_[1 << 15], out[1 << 17];
static int nlog;
static void addlog(const char *s) { if (nlog++) strcat(log_, ","); strcat(log_, s); }
static void pname(char *t, uint32_t x)
{
	int i;

	for (i = 0; i < NB; i++)
		if (x >= T21_VA(blk[i]) && x < T21_VA(blk[i]) + 4u * bn[i]) {
			sprintf(t + strlen(t), "%s+%u", bname[i], x - T21_VA(blk[i]));
			return;
		}
	sprintf(t + strlen(t), "%u", x);
}
/* models (tests/t21_ae_tune2_cases.py) */
static uint32_t mult2(uint32_t q, uint32_t x, uint32_t y)
{
	uint32_t sh = q & 31, mask = 0xffffffffu >> (-q & 31), xi = x >> sh, yi = y >> sh, xf = x & mask, yf = y & mask;
	return ((yi * xi) << sh) + yf * xi + xf * yi + ((yf * xf) >> sh);
}
static uint64_t L_fix_point_mult2_32(uint32_t q, uint32_t x, uint32_t y, uint32_t a3, uint32_t csp)
{ (void)a3; (void)csp; return mult2(q, x, y); }
static uint64_t L_fix_point_mult3_32(uint32_t q, uint32_t a, uint32_t b, uint32_t c, uint32_t csp)
{ (void)csp; return mult2(q, mult2(q, a, b), c); }
static uint64_t L_fix_point_div_32(uint32_t q, uint32_t a, uint32_t b, uint32_t a3, uint32_t csp)
{ (void)a3; (void)csp; return b ? (uint32_t)(((uint64_t)a << (q & 31)) / b) : 0; }
static uint64_t m2_64(uint32_t q, uint64_t x, uint64_t y) { return (uint64_t)(((unsigned __int128)x * y) >> (q & 63)); }
static uint64_t arg64(uint32_t csp, int k) { const uint32_t *s = (const uint32_t *)(uintptr_t)csp; return s[k] | (uint64_t)s[k + 1] << 32; }
static uint64_t L_fix_point_mult2_64(uint32_t q, uint32_t a1, uint32_t xl, uint32_t xh, uint32_t csp)
{ (void)a1; return m2_64(q, xl | (uint64_t)xh << 32, arg64(csp, 4)); }
static uint64_t L_fix_point_mult3_64(uint32_t q, uint32_t a1, uint32_t xl, uint32_t xh, uint32_t csp)
{ (void)a1; return m2_64(q, m2_64(q, xl | (uint64_t)xh << 32, arg64(csp, 4)), arg64(csp, 6)); }
static uint64_t L_fix_point_div_64(uint32_t q, uint32_t a1, uint32_t xl, uint32_t xh, uint32_t csp)
{
	uint64_t y = arg64(csp, 4);

	(void)a1;
	return y ? (uint64_t)(((unsigned __int128)(xl | (uint64_t)xh << 32) << (q & 63)) / y) : 0;
}
static uint64_t L_tisp_ae_target(uint32_t ev, uint32_t evl_, uint32_t atl_, uint32_t q, uint32_t csp)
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
static uint64_t t21_ae_speed_tune(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	uint32_t *fall = (uint32_t *)(uintptr_t)a1, *rise = (uint32_t *)(uintptr_t)a2;
	const uint32_t *s = (const uint32_t *)(uintptr_t)csp, *r = (const uint32_t *)(uintptr_t)a0;
	char t[256];

	strcpy(t, "tn:");
	pname(t, a0);
	sprintf(t + strlen(t), ":%u:%u:%u:%u:%u:%u:%u:%u:%u", *fall, *rise, a3, s[4], s[5], r[0], r[1], r[2], r[3]);
	addlog(t);
	*fall = (*fall * 3 + a3) & 0xffff;
	*rise = (*rise + a3 * 5) & 0xffff;
	return 0;
}
static void t21_ae_speed_floor(uint32_t qm, uint32_t *hi, uint32_t *lo) { (void)qm; (void)hi; (void)lo; }
static int32_t tisp_event_push(void *p) { const uint32_t *w = p; char t[64]; snprintf(t, sizeof t, "ev:%u:%u:%u", w[2], w[4], w[5]); addlog(t); return 0; }
#include <stdbool.h>
#include "t21_ae_tune2.inc"	/* t21_ae_start stays disarmed here: the stock law (openimp #2591) */
static ucontext_t uc_main, uc_fn;
static uint32_t ret;
static void tramp(void)
{
	ret = (uint32_t)L_ae_tune2(T21_VA(blk[0]), T21_VA(blk[1]), T21_VA(blk[2]), T21_VA(blk[3]), T21_VA(cspb));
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
	uint32_t q, v[32], wmean, tl[6], s[11];
	int i;

	(void)argv;
	while (rd(&q, 1)) {
		blk[13][0] = q;
		rd(blk[0], 11); rd(blk[1], 10); rd(blk[3], 10); rd(blk[4], 4); rd(blk[6], 5); rd(blk[7], 15); rd(blk[8], 32);
		rd(blk[9], 3); rd(blk[10], 5); rd(blk[11], 4); rd(blk[12], 4); rd(blk[14], 256); rd(blk[15], 1); rd(blk[16], 1);
		rd(&wmean, 1); rd(blk[17], 4); rd(tl, 6);
		for (i = 0; i < 10; i++) blk[2][i] = 0x55aa0000u + i;
		for (i = 0; i < 4; i++) blk[5][i] = 0xdead0000u + i;
		/* statics: min_it min_ag flk5 night ftune ftw init_en init_strict trig_cal force_trig trig_deflick */
		rd(s, 11);
		T21_WORDS(min_it)[0] = s[0]; T21_WORDS(min_ag)[0] = s[1]; T21_WORDS(_flicker_t)[5] = s[2];
		T21_WORDS(ae_switch_night_mode)[0] = s[3]; ftune = s[4]; T21_WORDS(oem_ftune_wmeans_30316)[0] = s[5];
		ae_ev_init_en = s[6]; T21_WORDS(oem_ae_ev_init_strict)[0] = s[7]; T21_WORDS(trig_cal)[0] = s[8];
		force_trig = s[9]; trig_deflick = s[10];
		rd(T21_WORDS(tisp_ae_ctrls), 16); rd(v, 1); T21_WORDS(tiziano_gib_config_line)[3] = v[0];
		rd(T21_WORDS(_ae_parameter), 20); rd(v, 2); _ae_ev = v[0]; T21_WORDS(oem_min_dg)[0] = v[1]; rd(&tgv, 1);
		{	/* stack words 4..25 */
			uint32_t st[22] = { T21_VA(blk[4]), T21_VA(blk[5]), T21_VA(blk[6]), T21_VA(blk[7]), T21_VA(blk[8]),
					    T21_VA(blk[9]), T21_VA(blk[10]), T21_VA(blk[11]), T21_VA(blk[12]), T21_VA(blk[13]),
					    T21_VA(blk[14]), T21_VA(blk[15]), T21_VA(blk[16]), wmean, T21_VA(blk[17]), tl[0],
					    tl[1], tl[2], tl[3], tl[4], tl[5], 0x5eed0000u };
			memcpy(&cspb[4], st, sizeof(st));
		}
		log_[0] = 0; nlog = 0;
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		out[0] = 0;
		pname(out, ret); strcat(out, "|");
		for (i = 0; i < NB; i++)
			if (i == 14) word((uint32_t)crc32(0, (const unsigned char *)blk[14], 1024));
			else words(blk[i], bn[i]);
		word(T21_WORDS(min_it)[0]); word(T21_WORDS(min_ag)[0]); word((uint32_t)ftune); word((uint32_t)ae_ev_init_en);
		word(T21_WORDS(trig_cal)[0]); word(force_trig); word((uint32_t)trig_deflick); word((uint32_t)_ae_ev);
		word(T21_WORDS(oem_min_dg)[0]); word(T21_WORDS(oem_ftune_wmeans_30316)[0]); word(T21_WORDS(oem_ae_ev_init_strict)[0]);
		word(T21_WORDS(ae_switch_night_mode)[0]); words(T21_WORDS(tisp_ae_ctrls), 16);
		strcat(out, log_);
		if (argc > 1) puts(out);
		else printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
