/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "sdnspa": SDNS parameter ids 0x105..0x17f (driver/t31/tx_isp_tuning.c, extracted) vs
 * the vendor module: tisp_sdns_param_array_get / _set, tisp_sdns_get_par_cfg / _set_par_cfg (openimp #1784).
 * The lists (our sizes; the vendor's are the compared parts) are defined here; tisp_sdns_refresh_gain is the
 * stubbed stand-in of the stock tisp_sdns_all_reg_refresh(gain). */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#define EINVAL 22
#define pr_debug(...) do { } while (0)
#define pr_err(...) do { } while (0)
typedef uint32_t u32;
uint32_t sdns_aa_mv_det_opt[7];
uint32_t sdns_grad_zx_thres_array[16];
uint32_t sdns_grad_zy_thres_array[16];
uint32_t sdns_std_thr1_array[16];
uint32_t sdns_std_thr2_array[16];
uint32_t sdns_h_mv_wei[16];
uint32_t sdns_mv_num_thr_5x5_array[9];
uint32_t sdns_mv_num_thr_7x7_array[9];
uint32_t sdns_mv_num_thr_9x9_array[9];
uint32_t sdns_mv_num_thr_11x11_array[9];
uint32_t sdns_r_s[15];
uint32_t sdns_r_mv[15];
uint32_t sdns_h_s_1_array[16];
uint32_t sdns_h_s_2_array[9];
uint32_t sdns_h_s_3_array[9];
uint32_t sdns_h_s_4_array[9];
uint32_t sdns_h_s_5_array[9];
uint32_t sdns_h_s_6_array[9];
uint32_t sdns_h_s_7_array[9];
uint32_t sdns_h_s_8_array[9];
uint32_t sdns_h_s_9_array[9];
uint32_t sdns_h_s_10_array[9];
uint32_t sdns_h_s_11_array[9];
uint32_t sdns_h_s_12_array[9];
uint32_t sdns_h_s_13_array[9];
uint32_t sdns_h_s_14_array[9];
uint32_t sdns_h_s_15_array[9];
uint32_t sdns_h_s_16_array[9];
uint32_t sdns_h_mv_1_array[9];
uint32_t sdns_h_mv_2_array[9];
uint32_t sdns_h_mv_3_array[9];
uint32_t sdns_h_mv_4_array[9];
uint32_t sdns_h_mv_5_array[9];
uint32_t sdns_h_mv_6_array[9];
uint32_t sdns_h_mv_7_array[9];
uint32_t sdns_h_mv_8_array[9];
uint32_t sdns_h_mv_9_array[9];
uint32_t sdns_h_mv_10_array[9];
uint32_t sdns_h_mv_11_array[9];
uint32_t sdns_h_mv_12_array[9];
uint32_t sdns_h_mv_13_array[9];
uint32_t sdns_h_mv_14_array[9];
uint32_t sdns_h_mv_15_array[9];
uint32_t sdns_h_mv_16_array[9];
uint32_t sdns_dark_thres_array[9];
uint32_t sdns_light_thres_array[9];
uint32_t sdns_h_val_max;
uint32_t sdns_sharpen_tt_opt_array[16];
uint32_t sdns_d_s1_thr[15];
uint32_t sdns_w_thr[16];
uint32_t sdns_ave_fliter[16];
uint32_t sdns_y[3];
uint32_t sdns_x_1xg_1x4[64];
uint32_t sdns_k_1xg_1x4[16];
uint32_t sdns_h_val[16];
uint32_t sdns_sharpen_g_std[2];
uint32_t sdns_sp_uu_par[3];
uint32_t sdns_sp_uu_thres_array[16];
uint32_t sdns_sp_uu_stren_array[16];
uint32_t sdns_sp_mv_uu_thres_array[16];
uint32_t sdns_sp_mv_uu_stren_array[16];
uint32_t sdns_sp_mv_wei_uu_value[4];
uint32_t sdns_sp_d_v2_sigma_win5_slope[2];
uint32_t sdns_sp_d_v2_win5_thres_array[9];
uint32_t sdns_sp_d_wbhl_flat[9];
uint32_t sdns_sp_d_w_sp_stren_0_array[9];
uint32_t sdns_sp_d_w_sp_stren_1_array[9];
uint32_t sdns_sp_d_w_sp_stren_2_array[9];
uint32_t sdns_sp_d_w_sp_stren_3_array[9];
uint32_t sdns_sp_d_b_sp_stren_0_array[9];
uint32_t sdns_sp_d_b_sp_stren_1_array[9];
uint32_t sdns_sp_d_b_sp_stren_2_array[9];
uint32_t sdns_sp_d_b_sp_stren_3_array[9];
uint32_t sdns_sp_d_flat_thres_array[9];
uint32_t sdns_sp_d_flat_stren_array[9];
uint32_t sdns_sp_ud_v2_1_coef[8];
uint32_t sdns_sp_ud_w_sp_stren_0_array[9];
uint32_t sdns_sp_ud_w_sp_stren_1_array[9];
uint32_t sdns_sp_ud_w_sp_stren_2_array[9];
uint32_t sdns_sp_ud_w_sp_stren_3_array[9];
uint32_t sdns_sp_ud_b_sp_stren_0_array[9];
uint32_t sdns_sp_ud_b_sp_stren_1_array[9];
uint32_t sdns_sp_ud_b_sp_stren_2_array[9];
uint32_t sdns_sp_ud_b_sp_stren_3_array[9];
uint32_t sdns_sp_ud_std_thres_array[9];
uint32_t sdns_sp_ud_std_stren_array[9];
uint32_t sdns_sp_ud_flat_thres_array[9];
uint32_t sdns_sp_ud_flat_stren_array[9];
uint32_t sdns_sp_ud_wbhl_flat[11];
uint32_t sdns_sp_uu_np_array[16];
uint32_t sdns_sp_d_w_wei_np_array[22];
uint32_t sdns_sp_d_b_wei_np_array[22];
uint32_t sdns_sp_ud_w_wei_np_array[22];
uint32_t sdns_ave_thres_array[16];
uint32_t sdns_grad_zx_thres_wdr_array[16];
uint32_t sdns_grad_zy_thres_wdr_array[16];
uint32_t sdns_std_thr1_wdr_array[16];
uint32_t sdns_std_thr2_wdr_array[16];
uint32_t sdns_h_mv_wei_wdr[16];
uint32_t sdns_h_s_1_wdr_array[16];
uint32_t sdns_h_s_2_wdr_array[9];
uint32_t sdns_h_s_3_wdr_array[9];
uint32_t sdns_h_s_4_wdr_array[9];
uint32_t sdns_h_s_5_wdr_array[9];
uint32_t sdns_h_s_6_wdr_array[9];
uint32_t sdns_h_s_7_wdr_array[9];
uint32_t sdns_h_s_8_wdr_array[9];
uint32_t sdns_h_s_9_wdr_array[9];
uint32_t sdns_h_s_10_wdr_array[9];
uint32_t sdns_h_s_11_wdr_array[9];
uint32_t sdns_h_s_12_wdr_array[9];
uint32_t sdns_h_s_13_wdr_array[9];
uint32_t sdns_h_s_14_wdr_array[9];
uint32_t sdns_h_s_15_wdr_array[9];
uint32_t sdns_h_s_16_wdr_array[9];
uint32_t sdns_sharpen_tt_opt_wdr_array[16];
uint32_t sdns_ave_fliter_wdr[16];
uint32_t sdns_ave_thres_wdr_array[16];
uint32_t sdns_sp_uu_thres_wdr_array[16];
uint32_t sdns_sp_uu_stren_wdr_array[16];
uint32_t sdns_sp_mv_uu_thres_wdr_array[16];
uint32_t sdns_sp_mv_uu_stren_wdr_array[16];
uint32_t sdns_sp_ud_b_wei_np_array[22];
uint32_t data_9a9c4;
void tisp_sdns_refresh_gain(uint32_t gain);
#include "t31_extract.h"
int bo_get(int id, void *out, int *sz) { return tisp_sdns_param_array_get(id, out, sz); }
int bo_set(int id, void *in, int *sz) { return tisp_sdns_param_array_set(id, in, sz); }
int bo_gcfg(void *out, void *sz) { return tisp_sdns_get_par_cfg(out, sz); }
int bo_scfg(void *in) { return tisp_sdns_set_par_cfg(in); }
