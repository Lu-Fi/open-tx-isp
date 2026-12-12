/* openimp #539 (worker Z5): host harness for the rewritten T23 tiziano_ae_params_refresh (LA_tiziano_ae_params_refresh,
 * cut out of driver/t23/tx_isp_t23_ae_oem.inc by t23_ae_refresh_check.sh into t23_ae_refresh.inc).  Generates the
 * states of t23_ae_refresh_cases.py (same xorshift32 streams), runs the function and prints the crc32 of the canonical
 * result text per state (cases txt(); any second argument prints the text).  argv[1] = number of states. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#define noinline __attribute__((noinline))
#define T23_AE_WORDS(obj) ((uint32_t *)(void *)(obj))
#define SEC 0x13180
#define SECW 996
static unsigned char tparams[SEC + 4 * SECW] __attribute__((aligned(4)));
static uint8_t oem_IspAeFlag[44] __attribute__((aligned(4))), oem_sensor_info[156] __attribute__((aligned(4)));
static uint8_t oem__ae_parameter[168] __attribute__((aligned(4)));
static uint8_t oem_ae_exp_th[80] __attribute__((aligned(4)));
static uint8_t oem__AePointPos[8] __attribute__((aligned(4)));
static uint8_t oem__exp_parameter[44] __attribute__((aligned(4)));
static uint8_t oem_ae_ev_step[20] __attribute__((aligned(4)));
static uint8_t oem_ae_stable_tol[16] __attribute__((aligned(4)));
static uint8_t oem_ae0_ev_list[40] __attribute__((aligned(4)));
static uint8_t oem__lum_list[40] __attribute__((aligned(4)));
static uint8_t oem__at_list[40] __attribute__((aligned(4)));
static uint8_t oem__deflicker_para[12] __attribute__((aligned(4)));
static uint8_t oem__flicker_t[24] __attribute__((aligned(4)));
static uint8_t oem__scene_para[44] __attribute__((aligned(4)));
static uint8_t oem_ae_scene_mode_th[16] __attribute__((aligned(4)));
static uint8_t oem__log2_lut[80] __attribute__((aligned(4)));
static uint8_t oem__weight_lut[80] __attribute__((aligned(4)));
static uint8_t oem__ae_zone_weight[900] __attribute__((aligned(4)));
static uint8_t oem__scene_roui_weight[900] __attribute__((aligned(4)));
static uint8_t oem__scene_roi_weight[900] __attribute__((aligned(4)));
static uint8_t oem_ae_comp_param[24] __attribute__((aligned(4)));
static uint8_t oem_ae_comp_ev_list[40] __attribute__((aligned(4)));
static uint8_t oem_ae_comp_at_list[40] __attribute__((aligned(4)));
static uint8_t oem_ae_extra_at_list[40] __attribute__((aligned(4)));
static uint8_t oem__ae_result[24] __attribute__((aligned(4)));
static uint8_t oem__ae_stat[20] __attribute__((aligned(4)));
static uint8_t oem__ae_wm_q[60] __attribute__((aligned(4)));
static uint8_t oem_ae1_ev_list[40] __attribute__((aligned(4)));
static uint8_t oem_ae1_comp_ev_list[40] __attribute__((aligned(4)));
static uint8_t oem_ae0_ev_list_wdr[40] __attribute__((aligned(4)));
static uint8_t oem__lum_list_wdr[40] __attribute__((aligned(4)));
static uint8_t oem__at_list_wdr[40] __attribute__((aligned(4)));
static uint8_t oem__scene_para_wdr[44] __attribute__((aligned(4)));
static uint8_t oem_ae_scene_mode_th_wdr[16] __attribute__((aligned(4)));
static uint8_t oem_ae_comp_param_wdr[24] __attribute__((aligned(4)));
static uint8_t oem_ae_extra_at_list_wdr[40] __attribute__((aligned(4)));
static const struct { uint8_t *p; int len; } blk[] = {
	{ oem__ae_parameter, 168 },
	{ oem_ae_exp_th, 80 },
	{ oem__AePointPos, 8 },
	{ oem__exp_parameter, 44 },
	{ oem_ae_ev_step, 20 },
	{ oem_ae_stable_tol, 16 },
	{ oem_ae0_ev_list, 40 },
	{ oem__lum_list, 40 },
	{ oem__at_list, 40 },
	{ oem__deflicker_para, 12 },
	{ oem__flicker_t, 24 },
	{ oem__scene_para, 44 },
	{ oem_ae_scene_mode_th, 16 },
	{ oem__log2_lut, 80 },
	{ oem__weight_lut, 80 },
	{ oem__ae_zone_weight, 900 },
	{ oem__scene_roui_weight, 900 },
	{ oem__scene_roi_weight, 900 },
	{ oem_ae_comp_param, 24 },
	{ oem_ae_comp_ev_list, 40 },
	{ oem_ae_comp_at_list, 40 },
	{ oem_ae_extra_at_list, 40 },
	{ oem__ae_result, 24 },
	{ oem__ae_stat, 20 },
	{ oem__ae_wm_q, 60 },
	{ oem_ae1_ev_list, 40 },
	{ oem_ae1_comp_ev_list, 40 },
	{ oem_ae0_ev_list_wdr, 40 },
	{ oem__lum_list_wdr, 40 },
	{ oem__at_list_wdr, 40 },
	{ oem__scene_para_wdr, 44 },
	{ oem_ae_scene_mode_th_wdr, 16 },
	{ oem_ae_comp_param_wdr, 24 },
	{ oem_ae_extra_at_list_wdr, 40 }
};
#define NB ((int)(sizeof(blk) / sizeof(blk[0])))
#include "t23_ae_refresh.inc"
static uint32_t xs;
static uint32_t r(void) { uint32_t x = xs; x ^= x << 13; x ^= x >> 17; x ^= x << 5; xs = x; return x; }
static uint32_t pick(const uint32_t *o, int n)	/* last option = a fresh random word (drawn first) */
{
	uint32_t v = r(), i = r() % (uint32_t)n;

	return i == (uint32_t)n - 1 && o[n - 1] == 0xdeadbeefu ? v : o[i];
}
static char out[1 << 16];
int main(int argc, char **argv)
{
	static const uint32_t c3[] = { 0, 1, 15, 15, 15, 38, 0xdeadbeefu }, c1[] = { 0, 1, 15, 15, 15, 23, 0xdeadbeefu };
	static const uint32_t fl[] = { 0, 0, 1, 5, 0xffffffffu };
	static const uint32_t w0[] = { 1920, 2560, 1280, 0, 1, 0x80000001u, 0xdeadbeefu };
	static const uint32_t h0[] = { 1080, 1440, 720, 0, 1, 0xffffffffu, 0xdeadbeefu };
	uint32_t *src = (uint32_t *)(void *)(tparams + SEC), *fw = T23_AE_WORDS(oem_IspAeFlag), *si = T23_AE_WORDS(oem_sensor_info);
	int n = argc > 1 ? atoi(argv[1]) : 2000, i, k, w;
	uint32_t v0;

	xs = (uint32_t)(539u * 2654435761u + 1u);
	if (!xs) xs = 1;
	for (i = 0; i < n; i++) {
		for (k = 0; k < SECW; k++) src[k] = r();
		src[3] = pick(c3, 7) % 39;
		src[1] = pick(c1, 7) % 24;
		for (k = 0; k < NB; k++)
			for (w = 0; w < blk[k].len / 4; w++) ((uint32_t *)(void *)blk[k].p)[w] = r();
		for (k = 0; k < 11; k++) fw[k] = r();
		fw[2] = pick(fl, 5);
		si[0] = pick(w0, 7);
		si[1] = pick(h0, 7);
		v0 = (uint32_t)LA_tiziano_ae_params_refresh(0, 0, 0, 0, 0);
		out[0] = 0;
		for (k = 0; k < NB; k++)
			for (w = 0; w < blk[k].len / 4; w++)
				sprintf(out + strlen(out), "%s%x", k || w ? "," : "", ((uint32_t *)(void *)blk[k].p)[w]);
		strcat(out, "|");
		for (k = 0; k < 11; k++) sprintf(out + strlen(out), "%s%x", k ? "," : "", fw[k]);
		sprintf(out + strlen(out), "|%x", v0);
		if (argc > 2) puts(out);
		else printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
