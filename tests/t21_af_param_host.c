/* openimp #539 (worker Z): host harness for the rewritten T21 tisp_af_param_array_get / _set (cut out of
 * driver/t21/tx_isp_t21_adr_oem.inc by t21_af_param_check.sh into t21_af_param.inc).  Reads the cases of
 * t21_af_param_cases.py and prints the crc32 of the canonical result line of tools/ko_emu/oracle_t21_af_param.py.
 * Built -no-pie, buffers below 4 GiB: the OEM layer passes addresses as 32-bit words. */
#define _GNU_SOURCE
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <zlib.h>
#define __always_inline inline __attribute__((always_inline))
#define noinline __attribute__((noinline))
#define B(n, l) static unsigned char n[l] __attribute__((aligned(4)));
B(stAFParam_Zone, 144) B(stAFParam_ThresEnable, 52) B(stAFParam_FIR0_V, 20) B(stAFParam_FIR0_Ldg, 32)
B(stAFParam_FIR0_Coring, 16) B(stAFParam_FIR1_V, 20) B(stAFParam_FIR1_Ldg, 32) B(stAFParam_FIR1_Coring, 16)
B(stAFParam_IIR0_H, 40) B(stAFParam_IIR0_Ldg, 32) B(stAFParam_IIR0_Coring, 16) B(stAFParam_IIR1_H, 40)
B(stAFParam_IIR1_Ldg, 32) B(stAFParam_IIR1_Coring, 16) B(AFParam_PointPos, 8) B(AFParam_Tilt, 20)
B(AFParam_FvWmean, 60) B(AFParam_Fv, 12) B(AFWeight_Param, 900)
#define NB 19
static unsigned char *blk[NB] = { stAFParam_Zone, stAFParam_ThresEnable, stAFParam_FIR0_V, stAFParam_FIR0_Ldg,
	stAFParam_FIR0_Coring, stAFParam_FIR1_V, stAFParam_FIR1_Ldg, stAFParam_FIR1_Coring, stAFParam_IIR0_H,
	stAFParam_IIR0_Ldg, stAFParam_IIR0_Coring, stAFParam_IIR1_H, stAFParam_IIR1_Ldg, stAFParam_IIR1_Coring,
	AFParam_PointPos, AFParam_Tilt, AFParam_FvWmean, AFParam_Fv, AFWeight_Param };
static const int blen[NB] = { 144, 52, 20, 32, 16, 20, 32, 16, 40, 32, 16, 40, 32, 16, 8, 20, 60, 12, 900 };
static uint32_t trig, force_trig;
static char log_[8192];
static int nlog;
static void add(const char *s) { strcat(log_, nlog++ ? ";" : ""); strcat(log_, s); }
static int32_t isp_printf(uint32_t level, const char *fmt, ...)
{
	char t[512]; va_list ap; const char *f = fmt; int n = 0, i;
	while ((f = strstr(f, "%d"))) { n++; f += 2; }
	va_start(ap, fmt);
	snprintf(t, sizeof t, "printf:%u:%s:%s", level, fmt, va_arg(ap, const char *));
	for (i = 0; i < n; i++) sprintf(t + strlen(t), ":%u", (uint32_t)va_arg(ap, int));
	va_end(ap);
	add(t); return 0;
}
typedef uint64_t (*lfn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t L_tiziano_af_set_regs(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return 0; }
static uint32_t t21_lift_call5(lfn fn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4) { add("hw"); return 0; }
#include "t21_af_param.inc"
static void hexin(const char *h, unsigned char *p, int n) { int i; unsigned v; for (i = 0; i < n; i++) { sscanf(h + 2 * i, "%2x", &v); p[i] = v; } }
static void hexout(char *o, const unsigned char *p, int n) { int i; o += strlen(o); for (i = 0; i < n; i++) o += sprintf(o, "%02x", p[i]); }
int main(void)
{
	static char line[1 << 16], out[1 << 16], tok[4096];
	unsigned char *buf = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	uint32_t *lp = (uint32_t *)(buf + 2048);
	while (fgets(line, sizeof line, stdin)) {
		char op[8], *p = line; int k, n; unsigned long id, len, trig0; uint64_t r;
		sscanf(p, "%7s %lu %lu %lu %n", op, &id, &len, &trig0, &n); p += n;
		sscanf(p, "%4095s%n", tok, &n); hexin(tok, buf, 1024); p += n;
		for (k = 0; k < NB; k++) { sscanf(p, " %4095s%n", tok, &n); hexin(tok, blk[k], blen[k]); p += n; }
		*lp = len; trig = force_trig = 0; (void)trig0; log_[0] = 0; nlog = 0;
		if (!strcmp(op, "get"))
			r = L_tisp_af_param_array_get(id, (uint32_t)(uintptr_t)buf, (uint32_t)(uintptr_t)lp, 0, 0);
		else
			r = L_tisp_af_param_array_set(id, (uint32_t)(uintptr_t)buf, (uint32_t)(uintptr_t)lp, 0, 0);
		sprintf(out, "%u|", (uint32_t)r); hexout(out, buf, 1024); sprintf(out + strlen(out), "|%u|", *lp);
		for (k = 0; k < NB; k++) { if (k) strcat(out, ","); hexout(out, blk[k], blen[k]); }
		sprintf(out + strlen(out), "|%u|%u|%s", trig, force_trig, log_);
		printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
