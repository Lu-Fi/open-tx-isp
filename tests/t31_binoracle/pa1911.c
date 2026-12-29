/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "pa1911" (openimp #1911): the tuning parameter ids of BCSH (0x3c0..0x3e5), sharpen
 * (0xb5..0xe5) and YDNS (0x3e6..0x3f4) and tisp_s_wb_mode, driver/t31/tx_isp_tuning.c (extracted) vs tx-isp-t31.ko.
 * The lists are defined here (stock sizes); the refresh functions are recorded calls. */
#include <stdint.h>
#include <string.h>
#define EINVAL 22
#define pr_warn(...) do { } while (0)
#define pr_err(...) do { } while (0)
typedef uint32_t u32;
uint32_t bcsh_CCM_d[9];
uint32_t bcsh_CCM_t[9];
uint32_t bcsh_CCM_a[9];
uint32_t bcsh_HDP[3];
uint32_t bcsh_HBP[3];
uint32_t bcsh_HLSP[3];
uint32_t bcsh_Sthres[3];
uint32_t bcsh_EvList[9];
uint32_t bcsh_SminListS[9];
uint32_t bcsh_SmaxListS[9];
uint32_t bcsh_SminListM[9];
uint32_t bcsh_SmaxListM[9];
uint32_t bcsh_C[5];
uint32_t bcsh_Cxl[9];
uint32_t bcsh_Cxh[9];
uint32_t bcsh_Cyl[9];
uint32_t bcsh_Cyh[9];
uint32_t bcsh_B[1];
uint32_t bcsh_OffsetRGB[3];
uint32_t bcsh_OffsetYUVy[2];
uint32_t bcsh_clip0[4];
uint32_t bcsh_clip1[4];
uint32_t bcsh_CCM_d_wdr[9];
uint32_t bcsh_CCM_t_wdr[9];
uint32_t bcsh_CCM_a_wdr[9];
uint32_t bcsh_HDP_wdr[3];
uint32_t bcsh_HBP_wdr[3];
uint32_t bcsh_HLSP_wdr[3];
uint32_t bcsh_Sthres_wdr[3];
uint32_t bcsh_EvList_wdr[9];
uint32_t bcsh_SminListS_wdr[9];
uint32_t bcsh_SmaxListS_wdr[9];
uint32_t bcsh_SminListM_wdr[9];
uint32_t bcsh_SmaxListM_wdr[9];
uint32_t bcsh_OffsetRGB_wdr[3];
uint32_t tiziano_MMatrix[9];
uint32_t tiziano_MinvMatrix[9];
uint32_t bcsh_clip2[4];
uint32_t y_sp_out_opt_array[1];
uint32_t y_sp_sl_exp_thres_array[9];
uint32_t y_sp_sl_exp_num_array[9];
uint32_t y_sp_std_cfg_array[2];
uint32_t y_sp_uu_min_stren_array[9];
uint32_t y_sp_uu_min_thres_array[9];
uint32_t y_sp_uu_thres_array[9];
uint32_t y_sp_mv_uu_thres_array[9];
uint32_t y_sp_mv_uu_stren_array[9];
uint32_t y_sp_uu_stren_array[9];
uint32_t y_sp_uu_par_cfg_array[4];
uint32_t y_sp_fl_std_thres_array[9];
uint32_t y_sp_mv_fl_std_thres_array[9];
uint32_t y_sp_fl_thres_array[9];
uint32_t y_sp_fl_min_thres_array[9];
uint32_t y_sp_mv_fl_thres_array[9];
uint32_t y_sp_mv_fl_min_thres_array[9];
uint32_t y_sp_fl_par_cfg_array[2];
uint32_t y_sp_v2_win5_thres_array[9];
uint32_t y_sp_v1_v2_coef_par_cfg_array[12];
uint32_t y_sp_w_b_ll_par_cfg_array[9];
uint32_t y_sp_uu_np_array[16];
uint32_t y_sp_w_wei_np_array[16];
uint32_t y_sp_b_wei_np_array[16];
uint32_t y_sp_w_sl_stren_0_array[9];
uint32_t y_sp_w_sl_stren_1_array[9];
uint32_t y_sp_w_sl_stren_2_array[9];
uint32_t y_sp_w_sl_stren_3_array[9];
uint32_t y_sp_b_sl_stren_0_array[9];
uint32_t y_sp_b_sl_stren_1_array[9];
uint32_t y_sp_b_sl_stren_2_array[9];
uint32_t y_sp_b_sl_stren_3_array[9];
uint32_t y_sp_uu_sl_0_array[9];
uint32_t y_sp_uu_sl_1_array[9];
uint32_t y_sp_uu_sl_2_array[9];
uint32_t y_sp_uu_sl_3_array[9];
uint32_t y_sp_fl_sl_0_array[9];
uint32_t y_sp_fl_sl_1_array[9];
uint32_t y_sp_fl_sl_2_array[9];
uint32_t y_sp_uu_thres_wdr_array[9];
uint32_t y_sp_w_sl_stren_0_wdr_array[9];
uint32_t y_sp_w_sl_stren_1_wdr_array[9];
uint32_t y_sp_w_sl_stren_2_wdr_array[9];
uint32_t y_sp_w_sl_stren_3_wdr_array[9];
uint32_t y_sp_b_sl_stren_0_wdr_array[9];
uint32_t y_sp_b_sl_stren_1_wdr_array[9];
uint32_t y_sp_b_sl_stren_2_wdr_array[9];
uint32_t y_sp_b_sl_stren_3_wdr_array[9];
uint32_t y_sp_fl_sl_3_array[9];
uint32_t ydns_edge_out_array[1];
uint32_t ydns_mv_thres0_array[9];
uint32_t ydns_mv_thres1_array[9];
uint32_t ydns_mv_thres2_array[9];
uint32_t ydns_fus_level_array[9];
uint32_t ydns_fus_min_thres_array[9];
uint32_t ydns_fus_max_thres_array[9];
uint32_t ydns_fus_sswei_array[9];
uint32_t ydns_fus_sewei_array[9];
uint32_t ydns_fus_mswei_array[9];
uint32_t ydns_fus_mewei_array[9];
uint32_t ydns_fus_uvwei_array[9];
uint32_t ydns_edge_wei_array[9];
uint32_t ydns_edge_div_array[9];
uint32_t ydns_edge_thres_array[9];
uint32_t BCSH_real, awb_moa, data_9a920, ydns_gain_old, tisp_wb_attr[7];
#define wb_mode_gain_gr     (tisp_wb_attr[1])
#define wb_mode_gain_gb     (tisp_wb_attr[2])
#define wb_live_gain_gr_inv (tisp_wb_attr[5])
#define wb_live_gain_gb_inv (tisp_wb_attr[6])
/* scalars in the driver, one-word lists here: "&x" is the same address */
extern int tiziano_bcsh_update(void *unused);
extern int tisp_sharpen_all_reg_refresh(uint32_t gain);
extern int tisp_ydns_all_reg_refresh(uint32_t gain);
#include "t31_extract.h"
#define GET(n) int bo_##n##_get(int id, void *b, int *s) { return tisp_##n##_param_array_get(id, b, s); }
#define SET(n) int bo_##n##_set(int id, void *b, int *s) { return tisp_##n##_param_array_set(id, b, s); }
GET(bcsh) SET(bcsh) GET(sharpen) SET(sharpen) GET(ydns) SET(ydns)
int bo_wb(u32 mode, u32 gr, u32 gb) { return tisp_s_wb_mode(mode, gr, gb); }
