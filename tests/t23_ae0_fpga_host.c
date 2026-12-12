/* openimp #539 (worker Z5): host harness for the rewritten T23 Tiziano_ae0_fpga (LA_Tiziano_ae0_fpga, cut out of
 * driver/t23/tx_isp_t23_ae_oem.inc by t23_ae0_fpga_check.sh into t23_ae0_fpga.inc).  Reads the cases of
 * t23_ae0_fpga_cases.py, runs the function with the callees of tools/ko_emu/oracle_t23_ae0_fpga.py (the trapped
 * ae0_weight_mean2 / ae0_tune2 with their logs, fix_point_mult2_32 / fix_point_div_32 as C models of the vendor code)
 * and prints the crc32 of the canonical result text (oracle txt(); any argument prints the text).  The OEM layer passes
 * addresses as 32-bit words: built -no-pie and the function runs on a stack mapped below 4 GiB. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#define noinline __attribute__((noinline))
#define T23_AE_VA(obj) ((uint32_t)(uintptr_t)(obj))
static uint32_t regs[4], argw[57], hist[256], geom[36], mode[4], P[11], wm[8];
static uint32_t loc[5];		/* fpga-local result words named by the weight-mean trap */
static const char *const locn[5] = { "wmean", "ratio", "msum", "roiB", "roiA" };
static char log_[1 << 16], out[1 << 17];
static int nlog;
static void name(char *t, uint32_t x)
{
	int i;

	if (x == T23_AE_VA(hist)) { strcat(t, "hist"); return; }
	if (x == T23_AE_VA(geom)) { strcat(t, "geom"); return; }
	if (x == T23_AE_VA(mode)) { strcat(t, "mode"); return; }
	if (x == T23_AE_VA(P)) { strcat(t, "p"); return; }
	for (i = 0; i < 5; i++)
		if (loc[i] && x == loc[i]) { strcat(t, locn[i]); return; }
	if (x) sprintf(t + strlen(t), "?%x", x);
	else strcat(t, "0");
}
static void entry(const char *tag, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, const uint32_t *st, int lo, int hi,
		  const int *ptr)
{
	char *t;
	int k;

	if (nlog++) strcat(log_, ",");
	t = log_ + strlen(log_);
	sprintf(t, "%s:%u:%u:%u:%u", tag, a0, a1, a2, a3);
	for (k = lo; k < hi; k++) {
		strcat(t, ":");
		if (ptr[k]) name(t, st[k]);
		else sprintf(t + strlen(t), "%u", st[k]);
	}
}
/* vendor fix_point_mult2_32 */
static noinline uint64_t LA_fix_point_mult2_32(uint32_t q, uint32_t x, uint32_t y, uint32_t a3, uint32_t csp)
{
	uint32_t sh = q & 31, mask = 0xffffffffu >> (-q & 31), xi = x >> sh, yi = y >> sh, xf = x & mask, yf = y & mask;

	(void)a3; (void)csp;
	return ((yi * xi) << sh) + yf * xi + xf * yi + ((yf * xf) >> sh);
}
/* vendor fix_point_div_32: integer quotient << q | q fraction bits by restoring division */
static noinline uint64_t LA_fix_point_div_32(uint32_t q, uint32_t a, uint32_t b, uint32_t a3, uint32_t csp)
{
	uint32_t quot = a / b, rem = a - quot * b, s = 0, i = 0;

	(void)a3; (void)csp;
	while (i != q) {
		rem <<= 1;
		if (b < rem) {
			s = s << 1 | 1;
			rem -= b;
			i++;
		} else {
			s <<= 1;
			if (rem != b) {
				i++;
			} else {
				s |= 1;
				s <<= (q - 1 - i) & 31;
				break;
			}
		}
	}
	return (uint32_t)((uint64_t)quot << (q & 63)) | s;
}
/* trapped ae0_weight_mean2: log, then the case results */
static noinline uint64_t LA_ae0_weight_mean2(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	static const int ptr[25] = { [6] = 1, [9] = 1, [20] = 1, [21] = 1, [22] = 1, [23] = 1, [24] = 1 };
	uint32_t *st = (uint32_t *)(uintptr_t)csp, *w[5], k;

	for (k = 0; k < 5; k++) { loc[k] = st[20 + k]; w[k] = (uint32_t *)(uintptr_t)st[20 + k]; }
	entry("wm", a0, a1, a2, a3, st, 4, 25, ptr);
	sprintf(log_ + strlen(log_), ":%u:%u:%u:%u", w[0][0], w[1][0], w[1][1], w[2][0]);
	w[0][0] = wm[0]; w[1][0] = wm[1]; w[1][1] = wm[2]; w[2][0] += wm[3]; w[3][0] = wm[4]; w[4][0] = wm[5];
	return (uint64_t)wm[7] << 32 | wm[6];
}
/* trapped ae0_tune2: log, model return */
static noinline uint64_t LA_ae0_tune2(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	static const int ptr[47] = { [7] = 1, [12] = 1, [40] = 1 };
	const uint32_t *st = (const uint32_t *)(uintptr_t)csp;

	entry("tn", a0, a1, a2, a3, st, 4, 47, ptr);
	return (uint64_t)(st[42] + st[44] + st[45] + st[41] * 9) << 32 | (a0 ^ st[39] * 3 ^ st[41] * 5 ^ st[43] * 7 ^ st[46]);
}
#include "t23_ae0_fpga.inc"
static uint32_t cspw[57];
static uint64_t ret;
static ucontext_t uc_main, uc_fn;
static void tramp(void)
{
	ret = LA_Tiziano_ae0_fpga(regs[0], regs[1], regs[2], regs[3], T23_AE_VA(cspw));
}
static int rd(uint32_t *w, int n) { int i; for (i = 0; i < n; i++) if (scanf("%u", &w[i]) != 1) return 0; return 1; }
int main(int argc, char **argv)
{
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);

	(void)argv;
	while (rd(regs, 4)) {
		rd(argw, 57); rd(hist, 256); rd(geom, 36); rd(mode, 4); rd(P, 11); rd(wm, 8);
		memcpy(cspw, argw, sizeof(cspw));
		cspw[6] = T23_AE_VA(hist); cspw[9] = T23_AE_VA(geom); cspw[25] = T23_AE_VA(mode); cspw[30] = T23_AE_VA(P);
		memset(loc, 0, sizeof(loc));
		log_[0] = 0; nlog = 0;
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		sprintf(out, "%u,%u|%s", (uint32_t)ret, (uint32_t)(ret >> 32), log_);
		if (argc > 1) puts(out);
		else printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
