/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "awbpa": tisp_awb_param_array_get / _set
 * (driver/t31, extracted) vs the vendor tx-isp-t31.ko (openimp #2039). */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
typedef uint32_t u32;
#define pr_err(...) do { } while (0)
#define pr_warn(...) do { } while (0)
uint8_t _awb_parameter[0xb4] __attribute__((aligned(4)));
uint32_t _pixel_cnt_th;
uint8_t _awb_lowlight_rg_th[8] __attribute__((aligned(4)));
uint8_t _AwbPointPos[8] __attribute__((aligned(4)));
uint8_t _awb_cof[8] __attribute__((aligned(4)));
uint8_t _awb_mf_para[0x18] __attribute__((aligned(4)));
uint8_t _awb_mode[0xc] __attribute__((aligned(4)));
uint32_t _awb_ct;
uint32_t _awb_ct_last;
uint8_t _wb_static[8] __attribute__((aligned(4)));
uint8_t _light_src[0x50] __attribute__((aligned(4)));
uint32_t _light_src_num;
uint8_t _rg_pos[0x3c] __attribute__((aligned(4)));
uint8_t _bg_pos[0x3c] __attribute__((aligned(4)));
uint8_t _awb_ct_th_ot_luxhigh[0x10] __attribute__((aligned(4)));
uint8_t _awb_ct_th_ot_luxlow[0x10] __attribute__((aligned(4)));
uint8_t _awb_ct_th_in[0x10] __attribute__((aligned(4)));
uint8_t _awb_ct_para_ot[8] __attribute__((aligned(4)));
uint8_t _awb_ct_para_in[8] __attribute__((aligned(4)));
uint8_t _awb_dis_tw[0xc] __attribute__((aligned(4)));
uint8_t _rgbg_weight[0x384] __attribute__((aligned(4)));
uint8_t _color_temp_mesh[0x384] __attribute__((aligned(4)));
uint8_t _awb_wght[0x384] __attribute__((aligned(4)));
uint8_t _rgbg_weight_ot[0x384] __attribute__((aligned(4)));
uint8_t _ls_w_lut[0x808] __attribute__((aligned(4)));
extern int tiziano_awb_set_hardware_param(void);
/* ours only: refreshes the shadow words tiziano_awb_set_hardware_param writes */
static void tiziano_awb_refresh_hw_shadow_from_params(const char *why) { (void)why; }
#include "t31_extract.h"
int bo_get(int id, void *out, int *size) { return tisp_awb_param_array_get(id, out, size); }
int bo_set(int id, void *in, int *size) { return tisp_awb_param_array_set(id, in, size); }
