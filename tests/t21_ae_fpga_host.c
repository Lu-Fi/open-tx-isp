/* openimp #539 (worker Z2): host harness for the rewritten T21 ae_weight_mean2 / Tiziano_ae_fpga (L_ae_weight_mean2,
 * L_Tiziano_ae_fpga, cut out of driver/t21/tx_isp_t21_adr_oem.inc by t21_ae_fpga_check.sh into t21_ae_fpga.inc).
 * Reads the cases of t21_ae_fpga_cases.py, runs both functions with the callees of tools/ko_emu/oracle_t21_ae_fpga.py
 * (fix_point_mult2_32 / fix_point_div_32 as C models of the vendor code, the trapped AePweightCalculate and ae_tune2)
 * and prints the crc32 of the canonical result text (oracle txt(); argv[1] = "txt" prints the text).  The OEM layer
 * passes addresses as 32-bit words: built -no-pie and the functions run on a stack mapped below 4 GiB. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#define T21_WORDS(obj) ((uint32_t *)(void *)(obj))
#define T21_VA(obj) ((uint32_t)(uintptr_t)(obj))
#define spin_lock_irqsave(l, f) ((void)(l), (f) = 0)
#define spin_unlock_irqrestore(l, f) ((void)(l), (void)(f))
#define NZ 225
static int lift_lock;
static unsigned char y_zone[900] __attribute__((aligned(4))), y_zone_last[900] __attribute__((aligned(4)));
static uint32_t lo_[NZ], mid_[NZ], hi_[NZ], clo[NZ], chi[NZ], zw[NZ], r0w[NZ], r1w[NZ], geom[36], pwa[12], pwm[4], qw[1];
static uint32_t P[11], mode[4], hist[256], res[8], csp_w[40];
static char log_[1 << 17], out[1 << 18];	/* up to 3 x 225 AePweightCalculate entries */
static int nlog;
static void addlog(const char *s) { if (nlog++) strcat(log_, ","); strcat(log_, s); }

/* vendor fix_point_mult2_32 (0xc2fc) */
static uint64_t L_fix_point_mult2_32(uint32_t q, uint32_t x, uint32_t y, uint32_t a3, uint32_t csp)
{
	uint32_t sh = q & 31, mask = 0xffffffffu >> (-q & 31), xi = x >> sh, yi = y >> sh, xf = x & mask, yf = y & mask;
	uint32_t lo = ((yi * xi) << sh) + yf * xi + xf * yi;

	(void)a3; (void)csp;
	return lo + ((yf * xf) >> sh);
}
/* vendor fix_point_div_32 (0xc390): integer quotient << q | q fraction bits by restoring division */
static uint64_t L_fix_point_div_32(uint32_t q, uint32_t a, uint32_t b, uint32_t a3, uint32_t csp)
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
static uint64_t L_AePweightCalculate(uint32_t q, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	const uint32_t *st = (const uint32_t *)(uintptr_t)csp;
	char t[96];

	snprintf(t, sizeof t, "pw:%u:%u:%u:%u:%u:%u", q, a1, a2, a3, st[4], st[5]); addlog(t);
	return ((a1 * 2654435761u) ^ (a2 * 40503u) ^ (a3 << 7) ^ (st[4] * 97u) ^ (st[5] * 389u) ^ q) & 0x3fff;
}
static uint64_t L_ae_tune2(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	const uint32_t *st = (const uint32_t *)(uintptr_t)csp;
	char t[512];
	int k;

	snprintf(t, sizeof t, "tune:%u:%u:%u:%u", a0, a1, a2, a3);
	for (k = 4; k < 26; k++) {
		const uint32_t *r = (const uint32_t *)(uintptr_t)st[k];
		if (k == 18) sprintf(t + strlen(t), ":%u:%u", r[0], r[1]);
		else if (k == 25 && st[k] == T21_VA(P)) strcat(t, ":P");
		else sprintf(t + strlen(t), ":%u", st[k]);
	}
	addlog(t);
	return (a0 ^ a3 ^ st[17]) & 0xffff;
}
#include "t21_ae_fpga.inc"

static ucontext_t uc_main, uc_fn;
static uint32_t blk[15], tune[17], wlo, whi, ret1, ret2;
static void tramp1(void)
{
	memcpy(&csp_w[4], &blk[4], 44);
	csp_w[15] = wlo; csp_w[16] = whi;
	csp_w[17] = T21_VA(&res[0]); csp_w[18] = T21_VA(&res[1]); csp_w[19] = T21_VA(&res[3]); csp_w[20] = T21_VA(&res[4]);
	csp_w[21] = T21_VA(&res[5]);
	ret1 = (uint32_t)L_ae_weight_mean2(blk[0], blk[1], blk[2], blk[3], T21_VA(csp_w));
}
static void tramp2(void)
{
	memcpy(&csp_w[4], &blk[4], 44);
	memcpy(&csp_w[15], tune, 68);
	csp_w[32] = T21_VA(mode); csp_w[33] = T21_VA(hist); csp_w[34] = T21_VA(P);
	ret2 = (uint32_t)L_Tiziano_ae_fpga(blk[0], blk[1], blk[2], blk[3], T21_VA(csp_w));
}
static int rd(void *p, int n) { uint32_t *w = p; int i; for (i = 0; i < n; i++) if (scanf("%u", &w[i]) != 1) return 0; return 1; }
static void words(const void *p, int n)
{
	const uint32_t *w = p; int i;
	for (i = 0; i < n; i++) sprintf(out + strlen(out), i ? ",%u" : "%u", w[i]);
	strcat(out, "|");
}
static void call(char *stack, void (*fn)(void))
{
	log_[0] = 0; nlog = 0;
	getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
	makecontext(&uc_fn, fn, 0); swapcontext(&uc_main, &uc_fn);
}
int main(int argc, char **argv)
{
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	uint32_t pw9, pwm1, msum0, yz0[NZ], yzl0[NZ];

	while (rd(qw, 1)) {
		rd(&geom[1], 1); rd(&geom[3], 1); rd(geom, 36); rd(&pw9, 1); rd(&pwm1, 1); rd(&blk[12], 2); rd(&wlo, 1); rd(&whi, 1);
		rd(&msum0, 1); rd(P, 11); rd(&mode[3], 1); rd(tune, 17); rd(lo_, NZ); rd(mid_, NZ); rd(hi_, NZ); rd(clo, NZ); rd(chi, NZ);
		rd(zw, NZ); rd(r0w, NZ); rd(r1w, NZ); rd(hist, 256); rd(yz0, NZ); rd(yzl0, NZ);
		memset(pwa, 0, sizeof pwa); pwa[9] = pw9; memset(pwm, 0, sizeof pwm); pwm[1] = pwm1;
		blk[0] = T21_VA(lo_); blk[1] = T21_VA(mid_); blk[2] = T21_VA(hi_); blk[3] = 0; blk[4] = T21_VA(clo); blk[5] = T21_VA(chi);
		blk[6] = T21_VA(geom); blk[7] = T21_VA(zw); blk[8] = T21_VA(pwa); blk[9] = T21_VA(pwm); blk[10] = T21_VA(r0w);
		blk[11] = T21_VA(r1w); blk[14] = T21_VA(qw);
		out[0] = 0;
		memcpy(y_zone, yz0, 900); memcpy(y_zone_last, yzl0, 900);
		memset(res, 0, sizeof res); res[3] = msum0;
		call(stack, tramp1);
		words(&ret1, 1); words(y_zone, NZ); words(y_zone_last, NZ); words(res, 6); strcat(out, log_); strcat(out, "|");
		memcpy(y_zone, yz0, 900); memcpy(y_zone_last, yzl0, 900);
		call(stack, tramp2);
		words(&ret2, 1); words(y_zone, NZ); words(y_zone_last, NZ); strcat(out, log_);
		if (argc > 1) puts(out);
		else printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
