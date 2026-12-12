/* openimp #539 (worker Z): host harness for the rewritten T21 JZ_Isp_Awb (L_JZ_Isp_Awb, cut out of
 * driver/t21/tx_isp_t21_adr_oem.inc by t21_awb_check.sh into t21_awb.inc).  Reads the cases of t21_awb_cases.py,
 * runs the function with the same trapped callees as tools/ko_emu/oracle_t21_awb.py and prints the crc32 of the
 * result line (Python repr, pointers by object name + offset) the vendor Unicorn run produced.  The OEM layer passes
 * addresses as 32-bit words: built -no-pie and the function runs on a stack mapped below 4 GiB. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#include <stdlib.h>
#define noinline __attribute__((noinline))
#define OBJ(n, sz) static unsigned char n[sz] __attribute__((aligned(4)));
OBJ(IspAwbCtDetectParam, 60) OBJ(IspAwbFpgaParam, 40) OBJ(_awb_mode, 12) OBJ(_awb_parameter, 180) OBJ(_awb_ct, 4)
OBJ(_awb_ct_last, 4) OBJ(_awb_lowlight_rg_th, 8) OBJ(oem_ModeFlag_18824, 4) OBJ(_pixel_cnt_th, 4)
OBJ(_light_src, 4) OBJ(_rgbg_weight_ot, 4) OBJ(_awb_ct_th_ot_luxhigh, 4) OBJ(_awb_ct_th_ot_luxlow, 4) OBJ(_awb_ct_para_ot, 4)
OBJ(_awb_ct_th_in, 4) OBJ(_rgbg_weight, 4) OBJ(_awb_ct_para_in, 4) OBJ(_rg_pos, 4) OBJ(_bg_pos, 4) OBJ(_color_temp_mesh, 4)
OBJ(_awb_wght, 4) OBJ(_awb_dis_tw, 4) OBJ(_ls_w_lut, 4) OBJ(awb_array_r, 4) OBJ(awb_array_g, 4) OBJ(awb_array_b, 4)
OBJ(awb_array_p, 4) OBJ(_awb_cof, 4) OBJ(_awb_mf_para, 4) OBJ(_wb_static, 4) OBJ(_AwbPointPos, 4)
static uint32_t awb_ev;
static int32_t _light_src_num;
static uintptr_t awb_frz;
#define N(x) { #x, x, sizeof(x) }
static const struct { const char *name; const unsigned char *p; uint32_t sz; } objs[] = {
	N(IspAwbCtDetectParam), N(IspAwbFpgaParam), N(_awb_mode), N(_awb_parameter), N(_awb_ct), N(_awb_ct_last),
	N(_awb_lowlight_rg_th), N(_pixel_cnt_th), N(_light_src), N(_rgbg_weight_ot), N(_awb_ct_th_ot_luxhigh),
	N(_awb_ct_th_ot_luxlow), N(_awb_ct_para_ot), N(_awb_ct_th_in), N(_rgbg_weight), N(_awb_ct_para_in), N(_rg_pos),
	N(_bg_pos), N(_color_temp_mesh), N(_awb_wght), N(_awb_dis_tw), N(_ls_w_lut), N(awb_array_r), N(awb_array_g),
	N(awb_array_b), N(awb_array_p), N(_awb_cof), N(_awb_mf_para), N(_wb_static), N(_AwbPointPos),
};
static char out[1 << 15];
static void sym(uint32_t x)
{
	unsigned i;
	for (i = 0; i < sizeof(objs) / sizeof(objs[0]); i++)
		if (x >= (uint32_t)(uintptr_t)objs[i].p && x < (uint32_t)(uintptr_t)objs[i].p + objs[i].sz) {
			sprintf(out + strlen(out), "'%s+%u'", objs[i].name, x - (uint32_t)(uintptr_t)objs[i].p);
			return;
		}
	sprintf(out + strlen(out), "%u", x);
}
static void syms(const uint32_t *w, int n) { int i; for (i = 0; i < n; i++) { if (i) strcat(out, ", "); sym(w[i]); } }
static char log_[8192];
static int nlog;
static void addlog(const char *s) { strcat(log_, nlog++ ? ", " : ""); strcat(log_, s); }
static uint64_t L_Tiziano_awb_fpga(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	uint32_t w[25] = { a0, a1, a2, a3 };
	char *save = strdup(out);
	memcpy(&w[4], (const uint32_t *)(uintptr_t)csp + 4, 21 * 4);
	strcpy(out, "('awbf', "); syms(w, 25); strcat(out, ")");
	addlog(out); strcpy(out, save); free(save);
	return 0;
}
static int32_t system_reg_write(uint32_t a, uint32_t v) { char t[64]; snprintf(t, sizeof t, "('reg', %u, %u)", a, v); addlog(t); return 0; }
static int32_t tisp_event_push(void *e)
{
	const uint32_t *w = e; char t[96];
	snprintf(t, sizeof t, "('event', %u, %u, %u)", w[2], w[4], w[5]); addlog(t); return 0;
}
#include "t21_awb.inc"
static ucontext_t uc_main, uc_fn;
static uint64_t ret;
static void trampoline(void) { ret = L_JZ_Isp_Awb(0, 0, 0, 0, 0); }
static void rd(void *p, int n) { uint32_t *w = p; int i; for (i = 0; i < n; i++) if (scanf("%u", &w[i]) != 1) w[i] = 0; }
int main(void)
{
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	uint32_t ev, frz;
	while (scanf("%u", &ev) == 1) {
		awb_ev = ev;
		rd(_awb_mode, 3); rd(_awb_parameter, 45); rd(_awb_ct, 1); rd(_awb_ct_last, 1); rd(&_light_src_num, 1);
		rd(_pixel_cnt_th, 1); rd(_awb_lowlight_rg_th, 2); rd(oem_ModeFlag_18824, 1); rd(&frz, 1); awb_frz = frz;
		rd(IspAwbCtDetectParam, 15); rd(IspAwbFpgaParam, 10);
		log_[0] = 0; nlog = 0;
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, trampoline, 0); swapcontext(&uc_main, &uc_fn);
		sprintf(out, "(%u, (", (uint32_t)ret); syms((uint32_t *)(void *)IspAwbCtDetectParam, 15); strcat(out, "), (");
		syms((uint32_t *)(void *)IspAwbFpgaParam, 10);
		sprintf(out + strlen(out), "), %u, %u, (%s))", *(uint32_t *)(void *)_awb_ct_last, *(uint32_t *)(void *)oem_ModeFlag_18824, log_);
		printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
