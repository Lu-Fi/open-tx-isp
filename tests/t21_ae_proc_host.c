/* openimp #539 (worker Z2): host harness for the rewritten T21 tisp_ae_process_impl (L_tisp_ae_process_impl, cut
 * out of driver/t21/tx_isp_t21_adr_oem.inc by t21_ae_proc_check.sh into t21_ae_proc.inc).  Reads the cases of
 * t21_ae_proc_cases.py, runs the function with the trapped callees and models of tools/ko_emu/oracle_t21_ae_proc.py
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
#define OBJ(n, sz) static unsigned char n[sz] __attribute__((aligned(4)));
OBJ(ae_array_d, 128) OBJ(ae_array_m, 128) OBJ(ae_array_s, 128) OBJ(ae_array_ir, 128) OBJ(ae_array_dc, 128) OBJ(ae_array_sc, 128) OBJ(_ae_parameter, 128) OBJ(_ae_zone_weight, 128) OBJ(_exp_parameter, 128) OBJ(_ae_stat, 128) OBJ(_scene_roui_weight, 128) OBJ(_scene_roi_weight, 128) OBJ(_log2_lut, 128) OBJ(_weight_lut, 128) OBJ(_AePointPos, 128) OBJ(_ev_list, 128) OBJ(_lum_list, 128) OBJ(_at_list, 128) OBJ(_ae_result, 128) OBJ(_ae_reg, 128) OBJ(_ae_wm_q, 128) OBJ(_deflick_lut, 128) OBJ(_deflicker_para, 128) OBJ(ae_ev_step, 128) OBJ(ae_scene_mode_th, 128) OBJ(ae_stable_tol, 128) OBJ(ae_hist_ir_array, 128) OBJ(ae_hist_array, 128) OBJ(_scene_para, 128) OBJ(IspAeWmeanParam, 128) OBJ(IspAeTuneParam, 128) OBJ(tisp_ae_ctrls, 128) OBJ(oem_EffectFrame, 128) OBJ(oem_EffectCount, 128) OBJ(oem_expt_first_frame, 128) 
/* the four exposure caches at their real sizes (10 / 10 / 9 / 9 words) between canary words: --oob reports
 * stores past their ends (openimp #1386) */
#define CAN 8
static struct { uint32_t c0[CAN]; unsigned char ev[40]; uint32_t c1[CAN]; unsigned char ad[40]; uint32_t c2[CAN];
	unsigned char ag[36]; uint32_t c3[CAN]; unsigned char dg[36]; uint32_t c4[CAN]; } G __attribute__((aligned(4)));
#define oem_ev_cache G.ev
#define oem_ad_cache G.ad
#define oem_ag_cache G.ag
#define oem_dg_cache G.dg
static uint32_t *const canary[] = { G.c0, G.c1, G.c2, G.c3, G.c4 };
static int32_t _nodes_num;
static uintptr_t ae_compensation, total_gain_old, total_gain_new, again_old, again_new;
#define N(x) { #x, x, sizeof(x) }
static const struct { const char *name; const unsigned char *p; uint32_t sz; } objs[] = { N(ae_array_d), N(ae_array_m), N(ae_array_s), N(ae_array_ir), N(ae_array_dc), N(ae_array_sc), N(_ae_parameter), N(_ae_zone_weight), N(_exp_parameter), N(_ae_stat), N(_scene_roui_weight), N(_scene_roi_weight), N(_log2_lut), N(_weight_lut), N(_AePointPos), N(_ev_list), N(_lum_list), N(_at_list), N(_ae_result), N(_ae_reg), N(_ae_wm_q), N(_deflick_lut), N(_deflicker_para), N(ae_ev_step), N(ae_scene_mode_th), N(ae_stable_tol), N(ae_hist_ir_array), N(ae_hist_array), N(_scene_para), N(IspAeWmeanParam), N(IspAeTuneParam), N(tisp_ae_ctrls), N(oem_ev_cache), N(oem_ad_cache), N(oem_ag_cache), N(oem_dg_cache), N(oem_EffectFrame), N(oem_EffectCount), N(oem_expt_first_frame),
	{ "_nodes_num", (const unsigned char *)&_nodes_num, 4 }, { "ae_compensation", (const unsigned char *)&ae_compensation, 4 } };
static char log_[1 << 14], out[1 << 16];
static int nlog;
static void sym(char *t, uint32_t x)
{
	unsigned i;
	for (i = 0; i < sizeof(objs) / sizeof(objs[0]); i++)
		if (x >= T21_VA(objs[i].p) && x < T21_VA(objs[i].p) + objs[i].sz) {
			const char *n = objs[i].name;
			sprintf(t + strlen(t), "%s+%u", strncmp(n, "oem_", 4) ? n : n + 4, x - T21_VA(objs[i].p));
			return;
		}
	sprintf(t + strlen(t), "%u", x);
}
static void addlog(const char *s) { if (nlog++) strcat(log_, ","); strcat(log_, s); }
static uint32_t mult2(uint32_t q, uint32_t x, uint32_t y)
{
	uint32_t sh = q & 31, mask = 0xffffffffu >> (-q & 31), xi = x >> sh, yi = y >> sh, xf = x & mask, yf = y & mask;
	return ((yi * xi) << sh) + yf * xi + xf * yi + ((yf * xf) >> sh);
}
static void logargs(const char *tag, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp, int n)
{
	const uint32_t *st = (const uint32_t *)(uintptr_t)csp;
	uint32_t w[4] = { a0, a1, a2, a3 };
	char t[2048];
	int k;

	strcpy(t, tag);
	for (k = 0; k < n; k++) { strcat(t, ":"); sym(t, k < 4 ? w[k] : st[k]); }
	addlog(t);
}
static uint64_t L_Tiziano_ae_fpga(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp) { logargs("fpga", a0, a1, a2, a3, csp, 35); return 0; }
static uint64_t L_tisp_set_ag_func(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp) { logargs("agf", a0, a1, a2, a3, csp, 17); return 0; }
static uint64_t L_tisp_set_sensor_integration_time(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{ char t[32]; (void)a1; (void)a2; (void)a3; (void)csp; snprintf(t, sizeof t, "it:%u", a0); addlog(t); return 0; }
static uint64_t L_system_reg_write_ae(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{ char t[48]; (void)a3; (void)csp; snprintf(t, sizeof t, "srw:%u:%u:%u", a0, a1, a2); addlog(t); return 0; }
static int32_t tisp_event_push(void *p) { const uint32_t *w = p; char t[64]; snprintf(t, sizeof t, "ev:%u:%u:%u", w[2], w[4], w[5]); addlog(t); return 0; }
static int32_t isp_printf(uint32_t level, const char *fmt, ...) { char t[128]; snprintf(t, sizeof t, "pf:%u:%s", level, fmt); addlog(t); return 0; }
static uint64_t L_fix_point_mult2_32(uint32_t q, uint32_t x, uint32_t y, uint32_t a3, uint32_t csp)
{ char t[64]; (void)a3; (void)csp; snprintf(t, sizeof t, "m2:%u:%u:%u", q, x, y); addlog(t); return mult2(q, x, y); }
static uint64_t L_fix_point_mult3_32(uint32_t q, uint32_t a, uint32_t b, uint32_t c, uint32_t csp)
{ char t[64]; (void)csp; snprintf(t, sizeof t, "m3:%u:%u:%u:%u", q, a, b, c); addlog(t); return a * 31u + b * 7u + c * 3u + q; }
static uint64_t L_tisp_log2_fixed_to_fixed(uint32_t x, uint32_t a, uint32_t b, uint32_t a3, uint32_t csp)
{ char t[64]; (void)a3; (void)csp; snprintf(t, sizeof t, "lg:%u:%u:%u", x, a, b); addlog(t); return ((uint32_t)(((uint64_t)x * 2654435761u) >> 7) ^ a ^ b << 3) & 0xfffff; }
static uint64_t L_JZ_Isp_Ae_Dg2reg(uint32_t q, uint32_t out_, uint32_t dg, uint32_t unity, uint32_t csp)
{
	uint32_t *o = (uint32_t *)(uintptr_t)out_; const uint32_t *u = (const uint32_t *)(uintptr_t)unity; char t[64];
	(void)csp; snprintf(t, sizeof t, "dg:%u:%u:%u:%u", q, dg, u[0], u[1]); addlog(t);
	o[0] = dg * 5u + q; o[1] = dg ^ u[0] ^ u[1] << 1; return 0;
}
#include "t21_ae_proc.inc"
static ucontext_t uc_main, uc_fn;
static uint32_t ret;
static void tramp(void) { ret = (uint32_t)L_tisp_ae_process_impl(0, 0, 0, 0, 0); }
static int rd(void *p, int n) { uint32_t *w = p; int i; for (i = 0; i < n; i++) if (scanf("%u", &w[i]) != 1) return 0; return 1; }
static void words(const void *p, int n, int symb)
{
	const uint32_t *w = p; int i;
	for (i = 0; i < n; i++) { if (i) strcat(out, ","); if (symb) sym(out, w[i]); else sprintf(out + strlen(out), "%u", w[i]); }
	strcat(out, "|");
}
int main(int argc, char **argv)
{
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	uint32_t q, v[4], x;

	int oob = argc > 1 && !strcmp(argv[1], "--oob");
	unsigned c, i;

	while (rd(&q, 1)) {
		for (c = 0; c < 5; c++)
			for (i = 0; i < CAN; i++)
				canary[c][i] = 0xa5a5a500u + c * CAN + i;
		T21_WORDS(_AePointPos)[0] = q;
		rd(&T21_WORDS(_exp_parameter)[10], 1); rd(oem_expt_first_frame, 1); rd(&x, 1); rd(_ae_reg, 4);
		rd(oem_ev_cache, 10); rd(oem_ad_cache, 10); rd(oem_ag_cache, 9); rd(oem_dg_cache, 9);
		rd(v, 4); total_gain_old = v[0]; again_old = v[1]; total_gain_new = v[2]; again_new = v[3];
		rd(oem_EffectCount, 1); *T21_WORDS(oem_EffectFrame) = *T21_WORDS(oem_EffectCount) ^ 1;
		rd(_ae_result, 4); rd(tisp_ae_ctrls, 12);
		memset(IspAeWmeanParam, 0, 60); memset(IspAeTuneParam, 0, 68);
		log_[0] = 0; nlog = 0;
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		out[0] = 0;
		words(&ret, 1, 0); words(IspAeWmeanParam, 15, 1); words(IspAeTuneParam, 17, 1); words(oem_ev_cache, 10, 0);
		words(oem_ad_cache, 10, 0); words(oem_ag_cache, 9, 0); words(oem_dg_cache, 9, 0); words(oem_EffectFrame, 1, 0);
		words(oem_EffectCount, 1, 0); words(oem_expt_first_frame, 1, 0); words(_ae_result, 4, 0); words(tisp_ae_ctrls, 12, 0);
		v[0] = total_gain_old; v[1] = total_gain_new; v[2] = again_old; v[3] = again_new;
		words(&v[0], 1, 0); words(&v[1], 1, 0); words(&v[2], 1, 0); words(&v[3], 1, 0);
		strcat(out, log_);
		for (c = 0; c < 5; c++)
			for (i = 0; i < CAN; i++)
				if (canary[c][i] != 0xa5a5a500u + c * CAN + i) {
					printf("OOB: store past a cache end (canary %u word %u, d %d)\n", c, i, (int)T21_WORDS(_exp_parameter)[10]);
					return 1;
				}
		if (argc > 1 && !oob) puts(out);
		else printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
