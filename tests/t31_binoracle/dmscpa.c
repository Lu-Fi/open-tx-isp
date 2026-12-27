/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "dmscpa": tisp_dmsc_param_array_get / _set (driver/t31/tx_isp_tuning.c, extracted with
 * the size and live tables) vs the vendor tx-isp-t31.ko 0x26468 / 0x268a8 (openimp #2026). */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
typedef uint32_t u32;
#define pr_err(...) do { } while (0)
#define TISP_DMSC_PARAM_FIRST 0x5f
#define TISP_DMSC_PARAM_COUNT 0x4a
#define TISP_DMSC_PARAM_MAX_SIZE 0x58
uint8_t tisp_dmsc_param_store[TISP_DMSC_PARAM_COUNT][TISP_DMSC_PARAM_MAX_SIZE];
uint32_t dmsc_gain_last;
extern int tisp_dmsc_all_reg_refresh(u32 gain);
uint32_t dmsc_out_opt_word;
uint32_t dmsc_hv_thres_1_curve[9];
uint32_t dmsc_hv_stren_curve[9];
uint32_t dmsc_aa_thres_1_curve[9];
uint32_t dmsc_aa_stren_curve[9];
uint32_t dmsc_hvaa_thres_1_curve[9];
uint32_t dmsc_hvaa_stren_curve[9];
uint32_t dmsc_uu_thres_curve[9];
uint32_t dmsc_uu_stren_curve[9];
uint32_t dmsc_alias_stren_curve[9];
uint32_t dmsc_alias_thres_1_curve[9];
uint32_t dmsc_alias_thres_2_curve[9];
uint32_t dmsc_alias_dir_thres_curve[9];
uint32_t dmsc_nor_alias_thres_curve[9];
uint32_t dmsc_sp_d_w_stren_curve[9];
uint32_t dmsc_sp_d_b_stren_curve[9];
uint32_t dmsc_sp_d_brig_thres_curve[9];
uint32_t dmsc_sp_d_dark_thres_curve[9];
uint32_t dmsc_sp_d_v2_win5_thres_curve[9];
uint32_t dmsc_sp_d_flat_stren_curve[9];
uint32_t dmsc_sp_d_flat_thres_curve[9];
uint32_t dmsc_sp_d_oe_stren_curve[9];
uint32_t dmsc_sp_ud_w_stren_curve[9];
uint32_t dmsc_sp_ud_b_stren_curve[9];
uint32_t dmsc_sp_ud_brig_thres_curve[9];
uint32_t dmsc_sp_ud_dark_thres_curve[9];
uint32_t dmsc_sp_ud_std_stren_curve[9];
uint32_t dmsc_sp_ud_std_thres_curve[9];
uint32_t dmsc_sp_ud_flat_thres_curve[9];
uint32_t dmsc_sp_ud_flat_stren_curve[9];
uint32_t dmsc_sp_ud_oe_stren_curve[9];
uint32_t dmsc_sp_alias_thres_curve[9];
uint32_t dmsc_rgb_dir_thres_curve[9];
uint32_t dmsc_rgb_alias_stren_curve[9];
uint32_t dmsc_fc_alias_stren_curve[9];
uint32_t dmsc_fc_t1_thres_curve[9];
uint32_t dmsc_fc_t1_stren_curve[9];
uint32_t dmsc_fc_t2_stren_curve[9];
uint32_t dmsc_fc_t3_stren_curve[9];
uint32_t dmsc_fc_lum_stren_curve[9];
uint32_t dmsc_fc_lum_thres_curve[9];
uint32_t dmsc_deir_fusion_thres_curve[9];
uint32_t dmsc_deir_fusion_stren_curve[9];
uint32_t dmsc_sp_d_ns_thres_curve[9];
uint32_t dmsc_sp_ud_ns_thres_curve[9];
uint32_t dmsc_uu_thres_wdr_curve[9];
uint32_t dmsc_uu_stren_wdr_curve[9];
uint32_t dmsc_sp_d_w_stren_wdr_curve[9];
uint32_t dmsc_sp_d_b_stren_wdr_curve[9];
uint32_t dmsc_sp_ud_w_stren_wdr_curve[9];
uint32_t dmsc_sp_ud_b_stren_wdr_curve[9];
#include "t31_extract.h"
int bo_get(int id, void *out, int *size) { return tisp_dmsc_param_array_get(id, out, size); }
int bo_set(int id, void *in, int *size) { return tisp_dmsc_param_array_set(id, in, size); }
