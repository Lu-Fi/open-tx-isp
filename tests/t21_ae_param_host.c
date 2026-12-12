/* openimp #539 (worker Z): host harness for the rewritten T21 tisp_ae_param_array_get / _set (cut out of
 * driver/t21/tx_isp_t21_adr_oem.inc by t21_ae_param_check.sh into t21_ae_param.inc).  Reads the cases of
 * t21_ae_param_cases.py and prints the crc32 of the canonical result line of tools/ko_emu/oracle_t21_ae_param.py.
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
B(_ae_parameter, 152) B(ae_switch_night_mode, 16) B(_AePointPos, 8) B(_exp_parameter, 44) B(ae_ev_step, 20)
B(ae_stable_tol, 16) B(_ev_list, 40) B(_lum_list, 24) B(_at_list, 40) B(_deflicker_para, 12) B(_flicker_t, 24)
B(_scene_para, 44) B(ae_scene_mode_th, 16) B(_log2_lut, 80) B(_weight_lut, 80) B(_ae_zone_weight, 900)
B(_scene_roui_weight, 900) B(_scene_roi_weight, 900) B(_ae_result, 16) B(_ae_stat, 20) B(_ae_wm_q, 60)
B(_deflick_lut, 4)
static int32_t _nodes_num;
static uint32_t trig, force_trig;
static unsigned char *blk[21] = { _ae_parameter, ae_switch_night_mode, _AePointPos, _exp_parameter, ae_ev_step,
	ae_stable_tol, _ev_list, _lum_list, _at_list, _deflicker_para, _flicker_t, _scene_para, ae_scene_mode_th, _log2_lut,
	_weight_lut, _ae_zone_weight, _scene_roui_weight, _scene_roi_weight, _ae_result, _ae_stat, _ae_wm_q };
static const int blen[21] = { 152, 16, 8, 44, 20, 16, 40, 24, 40, 12, 24, 44, 16, 80, 80, 900, 900, 900, 16, 20, 60 };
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
static uint64_t L_tiziano_deflicker_expt(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return 0; }
static uint64_t L_tiziano_ae_set_hardware_param(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return 0; }
static const char *nm(uint32_t x)
{
	static char t[64];
	if (x == (uint32_t)(uintptr_t)_deflick_lut) return "_deflick_lut+0";
	if (x == (uint32_t)(uintptr_t)&_nodes_num) return "_nodes_num+0";
	snprintf(t, sizeof t, "%u", x); return t;
}
static uint32_t t21_lift_call5(lfn fn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4) { add("hw"); return 0; }
static uint32_t t21_lift_call6(lfn fn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5)
{
	char t[160], u[64];
	snprintf(u, sizeof u, "%s", nm(a4));
	snprintf(t, sizeof t, "dfl:%u:%u:%u:%u:%s:%s", a0, a1, a2, a3, u, nm(a5)); add(t); return 0;
}
#include "t21_ae_param.inc"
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
		for (k = 0; k < 21; k++) { sscanf(p, " %4095s%n", tok, &n); hexin(tok, blk[k], blen[k]); p += n; }
		*lp = len; trig = force_trig = trig0; log_[0] = 0; nlog = 0;
		if (!strcmp(op, "get"))
			r = L_tisp_ae_param_array_get(id, (uint32_t)(uintptr_t)buf, (uint32_t)(uintptr_t)lp, 0, 0);
		else
			r = L_tisp_ae_param_array_set(id, (uint32_t)(uintptr_t)buf, (uint32_t)(uintptr_t)lp, 0, 0);
		sprintf(out, "%u|", (uint32_t)r); hexout(out, buf, 1024); sprintf(out + strlen(out), "|%u|", *lp);
		for (k = 0; k < 21; k++) { if (k) strcat(out, ","); hexout(out, blk[k], blen[k]); }
		sprintf(out + strlen(out), "|%u|%u|%s", trig, force_trig, log_);
		printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
