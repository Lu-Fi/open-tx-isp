/* openimp #539 (worker Z2): host harness for the rewritten T21 Tiziano_awb_fpga (L_Tiziano_awb_fpga, cut out of
 * driver/t21/tx_isp_t21_adr_oem.inc by t21_awb_fpga_check.sh into t21_awb_fpga.inc).  Reads the cases of
 * t21_awb_fpga_cases.py and the frozen vendor results (argv[1]), runs the function with the callees of
 * tools/ko_emu/oracle_t21_awb_fpga.py (fix_point_mult2_32 / JZ_Isp_Awb_Awbg2reg as models of the vendor code, the
 * trapped fix_point_div, Tiziano_Awb_Ct_Detect and system_reg_write) and prints the crc32 of the canonical result
 * text (oracle txt()); 'skip' cases (a zero gain divisor, x86 would trap) are not run.  The OEM layer passes
 * addresses as 32-bit words: built -no-pie and the function runs on a stack mapped below 4 GiB. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#define __always_inline inline __attribute__((always_inline))
#define T21_WORDS(obj) ((uint32_t *)(void *)(obj))
#define T21_VA(obj) ((uint32_t)(uintptr_t)(obj))
#define NZ 225
#define OBJ(n, sz) static unsigned char n[sz] __attribute__((aligned(4)));
OBJ(zone_rgbg, 1800) OBJ(zone_pix_cnt, 900) OBJ(zone_rgbg_last, 1800) OBJ(awb_pix_cnt, 8) OBJ(tisp_wb_attr, 28)
OBJ(awb_gain_original, 8) OBJ(oem_offet_thres, 4) OBJ(_AwbPointPos, 8)
static int32_t awb_rg_global, awb_bg_global;
static uintptr_t awb_moa, awb_frz, first_frame;
static uint32_t r_[NZ], g_[NZ], b_[NZ], p_[NZ], geom[4], point[2], cof[2], mf[6], wbs[2], csp_w[32], ct[2], ctflag;
static char log_[4096];
static int nlog;
static void addlog(const char *s) { if (nlog++) strcat(log_, ","); strcat(log_, s); }

static uint64_t L_fix_point_mult2_32(uint32_t q, uint32_t x, uint32_t y, uint32_t a3, uint32_t csp)
{
	uint32_t sh = q & 31, mask = 0xffffffffu >> (-q & 31), xi = x >> sh, yi = y >> sh, xf = x & mask, yf = y & mask;
	uint32_t lo = ((yi * xi) << sh) + yf * xi + xf * yi;

	(void)a3; (void)csp;
	return lo + ((yf * xf) >> sh);
}
static uint64_t L_fix_point_div(uint32_t q, uint32_t a1, uint32_t lo, uint32_t hi, uint32_t csp)
{
	const uint32_t *st = (const uint32_t *)(uintptr_t)csp;
	uint64_t x = (uint64_t)hi << 32 | lo, y = (uint64_t)st[5] << 32 | st[4];
	char t[96];

	(void)a1;
	snprintf(t, sizeof t, "div:%u:%llu:%llu", q, (unsigned long long)x, (unsigned long long)y); addlog(t);
	return y ? (x << (q & 63)) / y : 0;
}
static const char *nm(uint32_t x) { return x == T21_VA(zone_rgbg) ? "zone_rgbg" : x == T21_VA(zone_pix_cnt) ? "zone_pix_cnt" : "?"; }
static uint64_t L_Tiziano_Awb_Ct_Detect(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	const uint32_t *st = (const uint32_t *)(uintptr_t)csp + 4;
	char t[512];
	int k;

	snprintf(t, sizeof t, "ctd:%s:%s:%u:%u", nm(a0), nm(a1), a2, a3);
	for (k = 0; k < 13; k++) sprintf(t + strlen(t), ":%u", st[k]);
	addlog(t);
	memcpy((void *)(uintptr_t)st[13], ct, 8);
	memcpy((void *)(uintptr_t)st[14], &ctflag, 4);
	return 0;
}
static uint64_t t21_awb_ctdet_post(uint64_t ret, uint32_t a0, uint32_t a1, uint32_t sp) { (void)a0; (void)a1; (void)sp; return ret; }
/* vendor JZ_Isp_Awb_Awbg2reg (0xf2f8): gain << 2 clipped to 4095, bit 26 set */
static uint64_t L_JZ_Isp_Awb_Awbg2reg(uint32_t in, uint32_t out, uint32_t a2, uint32_t a3, uint32_t csp)
{
	const uint32_t *i = (const uint32_t *)(uintptr_t)in;
	uint32_t *o = (uint32_t *)(uintptr_t)out, x = i[0] << 2, y = i[1] << 2;

	(void)a2; (void)a3; (void)csp;
	o[0] = (x < 4096 ? x : 4095) | 0x4000000u;
	o[1] = (y < 4096 ? y : 4095) | 0x4000000u;
	return 0;
}
static int system_reg_write(uint32_t a, uint32_t v) { char t[48]; snprintf(t, sizeof t, "reg:%u:%u", a, v); addlog(t); return 0; }
#include "t21_awb_fpga.inc"

static ucontext_t uc_main, uc_fn;
static void trampoline(void) { L_Tiziano_awb_fpga(T21_VA(r_), T21_VA(g_), T21_VA(b_), T21_VA(p_), T21_VA(csp_w)); }
static int rd(void *p, int n) { uint32_t *w = p; int i; for (i = 0; i < n; i++) if (scanf("%u", &w[i]) != 1) return 0; return 1; }
static char out[1 << 16];
static void words(const void *p, int n)
{
	const uint32_t *w = p; int i;
	for (i = 0; i < n; i++) sprintf(out + strlen(out), i ? ",%u" : "%u", w[i]);
	strcat(out, "|");
}
int main(int argc, char **argv)
{
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	FILE *exp = argc > 1 ? fopen(argv[1], "r") : NULL;
	uint32_t q, pt1, pix_th, first, moa, frz, thres0, glob0[2], ctd[15], x;
	char want[32];

	if (!exp) return 2;
	while (rd(&q, 1)) {
		rd(&pt1, 1); rd(&geom[1], 1); rd(&geom[3], 1); rd(&pix_th, 1); rd(&first, 1); rd(&moa, 1); rd(&frz, 1);
		rd(tisp_wb_attr, 7); rd(awb_gain_original, 2); rd(mf, 6); rd(cof, 2); rd(wbs, 2); rd(ct, 2); rd(&ctflag, 1);
		rd(ctd, 15); rd(&thres0, 1); rd(glob0, 2); rd(awb_pix_cnt, 2); rd(r_, NZ); rd(g_, NZ); rd(b_, NZ); rd(p_, NZ);
		rd(zone_rgbg, 2 * NZ); rd(zone_pix_cnt, NZ); rd(zone_rgbg_last, 2 * NZ);
		if (fscanf(exp, "%31s", want) != 1) return 2;
		if (!strcmp(want, "skip")) { puts("skip"); continue; }
		point[0] = q; point[1] = pt1 ^ 0x5a5a5;
		T21_WORDS(_AwbPointPos)[0] = q ^ 0xa5; T21_WORDS(_AwbPointPos)[1] = pt1;
		x = 0; memcpy(&csp_w[4], (uint32_t[]){ T21_VA(cof), T21_VA(mf), T21_VA(geom), pix_th, T21_VA(wbs), T21_VA(point) }, 24);
		memcpy(&csp_w[10], ctd, 60); (void)x;
		awb_rg_global = (int32_t)glob0[0]; awb_bg_global = (int32_t)glob0[1];
		awb_moa = moa; awb_frz = frz; first_frame = first; *T21_WORDS(oem_offet_thres) = thres0;
		log_[0] = 0; nlog = 0;
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, trampoline, 0); swapcontext(&uc_main, &uc_fn);
		out[0] = 0;
		words(zone_rgbg, 2 * NZ); words(zone_pix_cnt, NZ); words(zone_rgbg_last, 2 * NZ); words(tisp_wb_attr, 7);
		words(awb_pix_cnt, 2); words(&awb_rg_global, 1); words(&awb_bg_global, 1); words(awb_gain_original, 2);
		x = (uint32_t)first_frame; words(&x, 1); words(oem_offet_thres, 1); x = (uint32_t)awb_moa; words(&x, 1); words(mf, 6);
		strcat(out, log_);
		if (argc > 2) puts(out);	/* debug: the canonical text (oracle --dump) */
		else printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
