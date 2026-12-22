/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "wdrpa": WDR parameter ids 0x3ff..0x431 (driver/t31/tx_isp_t31_wdr_runtime.inc, extracted,
 * with the id table driver/t31/tx_isp_t31_wdr_params.inc) vs the vendor tisp_wdr_param_array_get / _set (openimp #1796).
 * The lists are defined here (stock sizes); tiziano_wdr_params_init is stubbed (CALLS). */
#include <stdint.h>
#include <string.h>
#define EINVAL 22
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define mutex_lock(m) do { } while (0)
#define mutex_unlock(m) do { } while (0)
typedef uint32_t u32;
int isp_printf(int level, const char *fmt, ...);
#define pr_err(...) isp_printf(2, __VA_ARGS__)
int wdr_control_lock;
int wdr_ready = 1;
struct { int changed; } wdr_ev;
int tiziano_wdr_params_init(void);
struct t31_wdr_param { u32 *data; u32 bytes; u32 offset; };
u32 param_wdr_para_array[10];
u32 param_wdr_weightLUT20_array[32];
u32 param_wdr_weightLUT02_array[32];
u32 param_wdr_weightLUT12_array[32];
u32 param_wdr_weightLUT22_array[32];
u32 param_wdr_weightLUT21_array[32];
u32 param_wdr_gam_y_array[33];
u32 param_wdr_w_point_weight_x_array[4];
u32 param_wdr_w_point_weight_y_array[4];
u32 param_wdr_w_point_weight_pow_array[3];
u32 param_fusion1_cure_y_array[33];
u32 param_wdr_detail_th_w_array[7];
u32 param_wdr_contrast_t_y_mux_array[5];
u32 param_wdr_ct_cl_para_array[4];
u32 param_centre5x5_w_distance_array[31];
u32 param_wdr_stat_para_array[7];
u32 param_wdr_degost_para_array[13];
u32 param_wdr_darkLable_array[5];
u32 param_wdr_darkLableN_array[4];
u32 param_wdr_darkWeight_array[5];
u32 param_wdr_thrLable_array[27];
u32 param_computerModle_software_in_array[4];
u32 param_deviationPara_software_in_array[5];
u32 param_ratioPara_software_in_array[7];
u32 param_x_thr_software_in_array[4];
u32 param_y_thr_software_in_array[4];
u32 param_thrPara_software_in_array[20];
u32 param_xy_pix_low_software_in_array[22];
u32 param_motionThrPara_software_in_array[17];
u32 param_d_thr_normal_software_in_array[26];
u32 param_d_thr_normal1_software_in_array[26];
u32 param_d_thr_normal2_software_in_array[26];
u32 param_d_thr_normal_min_software_in_array[26];
u32 param_multiValueLow_software_in_array[26];
u32 param_multiValueHigh_software_in_array[26];
u32 param_d_thr_2_software_in_array[26];
u32 param_wdr_detial_para_software_in_array[8];
u32 wdr_thrAll_software_out[27];
u32 param_wdr_dbg_out_array[2];
u32 wdr_ev_list[9];
u32 wdr_weight_b_in_list[9];
u32 wdr_weight_p_in_list[9];
u32 wdr_ev_list_deghost[9];
u32 wdr_weight_in_list_deghost[9];
u32 wdr_detail_w_in0_list[9];
u32 wdr_detail_w_in1_list[9];
u32 wdr_detail_w_in2_list[9];
u32 wdr_detail_w_in3_list[9];
u32 wdr_detail_w_in4_list[9];
u32 param_wdr_priv_array[16];
u32 param_wdr_tool_control_array[14];
#define WDR_PARAM(array, offset) { array, sizeof(array), offset }
static const struct t31_wdr_param wdr_parameters[] = {
#include "../../driver/t31/tx_isp_t31_wdr_params.inc"
};
#include "t31_extract.h"
int bo_get(int id, void *out, int *sz) { return t31_wdr_param_get(id, out, sz); }
int bo_set(int id, void *in, int *sz) { return t31_wdr_param_set(id, in, sz); }
