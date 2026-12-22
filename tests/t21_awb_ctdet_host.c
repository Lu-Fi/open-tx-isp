/* openimp #539: host harness for the readable T21 Tiziano_Awb_Ct_Detect (L_Tiziano_Awb_Ct_Detect with its helpers,
 * the lifted func_zone_ct_weight, ISPAWBInterpolation1/2, fix_point_div_32 and fix_point_mult2/3_32, cut out of
 * driver/t21/tx_isp_t21_adr_oem.inc by t21_awb_ctdet_check.sh into t21_awb_ctdet.inc).  Reads the cases of
 * t21_awb_ctdet_cases.py (stdin) and the frozen vendor results (argv[1], tools/ko_emu/oracle_t21_awb_ctdet.py
 * --freeze) and prints the crc32 of the outputs per case; "skip" states (the vendor divides by zero) are not run.
 * The OEM layer passes addresses as 32-bit words: built -no-pie, the arrays and the stack the function runs on are
 * mapped below 4 GiB. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#define __always_inline inline __attribute__((always_inline))
#define noinline __attribute__((noinline))
#define __aligned(x) __attribute__((aligned(x)))
typedef uint64_t (*lift_fn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static void __ashldi3(void) { }	/* only the addresses of these two are taken by the lifted helpers */
static void __lshrdi3(void) { }
static uint64_t L_fix_point_div_32(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t L_fix_point_mult2_32(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t L_fix_point_mult3_32(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t L_ISPAWBInterpolation1(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t L_ISPAWBInterpolation2(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t L_func_zone_ct_weight(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
/* func_zone_ct_weight calls the stock fix_point_mult2_32 by its text address (0xc2fc, lift VA 0x2000000 + address) */
#define LIFT_XLATE(va) ((uint32_t)(va) == 0x200c2fcu ? (uint32_t)(uintptr_t)&L_fix_point_mult2_32 : (uint32_t)(va))
static uint64_t L_dispatch(uint32_t fn, uint32_t p0, uint32_t p1, uint32_t p2, uint32_t p3, uint32_t frame)
{
	return ((lift_fn)(uintptr_t)fn)(p0, p1, p2, p3, frame);
}
#define L_dispatch_fx L_dispatch
static uint8_t oem_zone_pix_wgh[900] __aligned(4), oem_rgbg_wght[900] __aligned(4), oem_rgbg_dis[900] __aligned(4),
	       oem_rgbg_d_wght[900] __aligned(4);
#include "t21_awb_ctdet.inc"
/* FIELDS of t21_awb_ctdet_cases.py (words); outputs: zone, ct_out, out, status + the four module arrays */
enum { ZONE, PIX, LIGHT, CT_THR, CT_WGT, WMESH, RG_POS, BG_POS, CTMESH, ZONE_W, DIS, CT_OUT, LUT, POINT, OUT, STATUS, SCAL, GLOB, NF };
static const int words[NF] = { 450, 225, 20, 4, 2, 240, 16, 16, 240, 225, 3, 1, 514, 2, 2, 1, 3, 900 };
static const int outs[4] = { ZONE, CT_OUT, OUT, STATUS };
static uint32_t *fld[NF], *arg;
static ucontext_t uc_main, uc_fn;
#define A32(p) ((uint32_t)(uintptr_t)(p))
static void tramp(void)
{
	L_Tiziano_Awb_Ct_Detect(A32(fld[ZONE]), A32(fld[PIX]), A32(fld[LIGHT]), fld[SCAL][0], A32(arg));
}
static char text[1 << 17];
static int put(int k, const uint32_t *w, int n, int last)
{
	int j;

	for (j = 0; j < n; j++)
		k += sprintf(text + k, j ? ",%u" : "%u", w[j]);
	if (!last)
		k += sprintf(text + k, "|");
	return k;
}
int main(int argc, char **argv)
{
	uint32_t *mem = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	FILE *exp = argc > 1 ? fopen(argv[1], "r") : NULL;
	uint8_t *glob[4] = { oem_zone_pix_wgh, oem_rgbg_wght, oem_rgbg_dis, oem_rgbg_d_wght };
	char e[32];
	int i, j, k;

	if (!exp || mem == MAP_FAILED || stack == MAP_FAILED)
		return 2;
	for (i = 0, k = 0; i < NF; k += words[i++] + 4)
		fld[i] = mem + k;
	arg = mem + k;
	for (;;) {
		for (i = 0; i < NF; i++)
			for (j = 0; j < words[i]; j++)
				if (scanf("%u", &fld[i][j]) != 1)
					return i || j;
		if (!fgets(e, sizeof e, exp))
			return 3;
		if (!strncmp(e, "skip", 4)) {
			puts("skip");
			continue;
		}
		for (i = 0; i < 4; i++)
			memcpy(glob[i], fld[GLOB] + 225 * i, 900);
		memset(arg, 0, 96);
		arg[4] = A32(fld[CT_THR]); arg[5] = A32(fld[CT_WGT]); arg[6] = A32(fld[WMESH]);
		arg[7] = fld[SCAL][1]; arg[8] = fld[SCAL][2];
		arg[9] = A32(fld[RG_POS]); arg[10] = A32(fld[BG_POS]); arg[11] = A32(fld[CTMESH]); arg[12] = A32(fld[ZONE_W]);
		arg[13] = A32(fld[DIS]); arg[14] = A32(fld[CT_OUT]); arg[15] = A32(fld[LUT]); arg[16] = A32(fld[POINT]);
		arg[17] = A32(fld[OUT]); arg[18] = A32(fld[STATUS]);
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		text[0] = 0;
		for (i = 0, k = 0; i < 4; i++)
			k = put(k, fld[outs[i]], words[outs[i]], 0);
		for (i = 0; i < 4; i++)
			k = put(k, (const uint32_t *)(const void *)glob[i], 225, i == 3);
		printf("%08lx\n", crc32(0, (const unsigned char *)text, strlen(text)));
	}
}
