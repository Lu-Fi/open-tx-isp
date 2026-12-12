/* openimp #539 (worker Z4): host harness for the rewritten T23 ae0_weight_mean2 (LA_ae0_weight_mean2, cut out of
 * driver/t23/tx_isp_t23_ae_oem.inc by t23_ae0_wm2_check.sh into t23_ae0_wm2.inc).  Reads the cases of
 * t23_ae0_wm2_cases.py, runs the function with the trapped callees and models of tools/ko_emu/oracle_t23_ae0_wm2.py and
 * prints the crc32 of the canonical result text (oracle txt(); any argument prints the text).  The OEM layer passes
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
#define NZ 225
#define NB 19
static const char *const bname[NB] = { "lo", "mid", "hi", "clo", "chi", "yz", "yzl", "geom", "zw", "pwa", "pwm", "roia",
				      "roib", "pq", "wmean", "ratio", "msum", "roiB", "roiA" };
static const int bn[NB] = { NZ, NZ, NZ, NZ, NZ, NZ, NZ, 36, NZ, 10, 2, NZ, NZ, 1, 1, 2, 1, 1, 1 };
enum { LO, MID, HI, CLO, CHI, YZ, YZL, GEOM, ZW, PWA, PWM, ROIA, ROIB, PQ, WMEAN, RATIO, MSUM, ROIB_, ROIA_ };
static uint32_t blk[NB][NZ + 4];
static uint32_t cspb[32];
static char log_[1 << 17], out[1 << 18];
static int nlog;
static void addlog(const char *s) { if (nlog++) strcat(log_, ","); strcat(log_, s); }
static void pname(char *t, uint32_t x)
{
	int i;

	for (i = 0; i < NB; i++)
		if (x >= T23_AE_VA(blk[i]) && x < T23_AE_VA(blk[i]) + 4u * bn[i]) {
			sprintf(t + strlen(t), "%s+%u", bname[i], x - T23_AE_VA(blk[i]));
			return;
		}
	sprintf(t + strlen(t), "%u", x);
}
/* models (tests/t23_ae0_wm2_cases.py) */
static uint32_t mult2(uint32_t q, uint32_t x, uint32_t y)
{
	uint32_t sh = q & 31, mask = 0xffffffffu >> (-q & 31), xi = x >> sh, yi = y >> sh, xf = x & mask, yf = y & mask;
	return ((yi * xi) << sh) + yf * xi + xf * yi + ((yf * xf) >> sh);
}
static uint64_t LA_fix_point_mult2_32(uint32_t q, uint32_t x, uint32_t y, uint32_t a3, uint32_t csp)
{ (void)a3; (void)csp; return mult2(q, x, y); }
static uint64_t LA_fix_point_div_32(uint32_t q, uint32_t a, uint32_t b, uint32_t a3, uint32_t csp)
{ (void)a3; (void)csp; return b ? (uint32_t)(((uint64_t)a << (q & 31)) / b) : 0; }
static uint64_t LA_AePweightCalculate(uint32_t q, uint32_t x, uint32_t n, uint32_t w, uint32_t csp)
{
	const uint32_t *s = (const uint32_t *)(uintptr_t)csp;
	char t[128];

	snprintf(t, sizeof t, "pw:%u:%u:%u:%u:%u:%u", q, x, n, w, s[4], s[5]);
	addlog(t);
	return (x * 7 + n + w * 3 + s[4] + s[5] * 5 + q) & 0xffff;
}
#include "t23_ae0_wm2.inc"
static ucontext_t uc_main, uc_fn;
static uint32_t ret;
static void tramp(void)
{
	ret = (uint32_t)LA_ae0_weight_mean2(T23_AE_VA(blk[LO]), T23_AE_VA(blk[MID]), T23_AE_VA(blk[HI]), 0x5eed0003u, T23_AE_VA(cspb));
}
static int rd(uint32_t *w, int n) { int i; for (i = 0; i < n; i++) if (scanf("%u", &w[i]) != 1) return 0; return 1; }
static void words(const uint32_t *w, int n)
{
	int i;

	for (i = 0; i < n; i++) { if (i) strcat(out, ","); sprintf(out + strlen(out), "%u", w[i]); }
	strcat(out, "|");
}
int main(int argc, char **argv)
{
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	static const int8_t map[25] = { [4] = CLO, [5] = CHI, [7] = YZ, [8] = YZL, [9] = GEOM, [10] = ZW, [11] = PWA,
		[12] = PWM, [13] = ROIA, [14] = ROIB, [17] = PQ, [20] = WMEAN, [21] = RATIO, [22] = MSUM, [23] = ROIB_,
		[24] = ROIA_ };
	uint32_t s[4];
	int i, w;

	(void)argv;
	while (rd(blk[PQ], 1)) {
		rd(blk[LO], NZ); rd(blk[MID], NZ); rd(blk[HI], NZ); rd(blk[CLO], NZ); rd(blk[CHI], NZ); rd(blk[GEOM], 36);
		rd(blk[ZW], NZ); rd(blk[PWA], 10); rd(blk[PWM], 2); rd(blk[ROIA], NZ); rd(blk[ROIB], NZ); rd(s, 4);
		rd(blk[MSUM], 1);
		for (i = 0; i < NZ; i++) { blk[YZ][i] = 0xdead0000u + i; blk[YZL][i] = 0xdeee0000u + i; }
		blk[WMEAN][0] = 0x5a5a0001u; blk[RATIO][0] = 0x5a5a0002u; blk[RATIO][1] = 0x5a5a0003u;
		blk[ROIB_][0] = 0x5a5a0004u; blk[ROIA_][0] = 0x5a5a0005u;
		for (w = 4; w < 25; w++)
			cspb[w] = map[w] ? T23_AE_VA(blk[map[w]]) : w == 15 ? s[0] : w == 16 ? s[1] : w == 18 ? s[2] :
				  w == 19 ? s[3] : 0x5eed0000u + w;
		log_[0] = 0; nlog = 0;
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		out[0] = 0;
		pname(out, ret); strcat(out, "|");
		for (i = 0; i < NB; i++)
			words(blk[i], bn[i]);
		strcat(out, log_);
		if (argc > 1) puts(out);
		else printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
