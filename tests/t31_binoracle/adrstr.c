/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, blocks "adrstr" / "adrstrw": tisp_s_adr_str_internal and tiziano_adr_params_refresh
 * (driver/t31/tx_isp_tuning.c, extracted) vs the vendor tx-isp-t31.ko (openimp #2023).  The strength scales the
 * mapb lists of the active bank into the live lists adr_mapbN_list(_wdr); they are compared globals. */
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
typedef uint32_t u32;
#define pr_err(...) do { } while (0)
#define __aligned(n) __attribute__((aligned(n)))
#include "../../driver/t31/tx_isp_t31_adr.h"
#include "../../driver/t31/tx_isp_t31_adr.c"
void *tparams_active, *tparams_day;
int tuning_bin_loaded;
static const uint8_t oem_adr_refresh_blob[4] __aligned(4);
uint32_t adr_wdr_en, ev_changed, adr_ratio, histSub_4096_diff[8];
uint32_t param_adr_centre_w_dis_array_tmp[31];
uint32_t param_adr_weight_20_lut_array_tmp[32];
uint32_t param_adr_weight_02_lut_array_tmp[32];
uint32_t param_adr_weight_12_lut_array_tmp[32];
uint32_t param_adr_weight_22_lut_array_tmp[32];
uint32_t param_adr_weight_21_lut_array_tmp[32];
uint32_t param_adr_centre_w_dis_array[31];
uint32_t param_adr_weight_20_lut_array[32];
uint32_t param_adr_weight_02_lut_array[32];
uint32_t param_adr_weight_12_lut_array[32];
uint32_t param_adr_weight_22_lut_array[32];
uint32_t param_adr_weight_21_lut_array[32];
uint32_t param_adr_para_array[0x20/4];
uint32_t param_adr_ctc_kneepoint_array[0x44/4];
uint32_t param_adr_min_kneepoint_array[0x5c/4];
uint32_t param_adr_map_kneepoint_array[0x5c/4];
uint32_t param_adr_coc_kneepoint_y1_array[0x30/4];
uint32_t param_adr_coc_kneepoint_y2_array[0x30/4];
uint32_t param_adr_coc_kneepoint_y3_array[0x30/4];
uint32_t param_adr_coc_kneepoint_y4_array[0x30/4];
uint32_t param_adr_coc_kneepoint_y5_array[0x30/4];
uint32_t param_adr_coc_adjust_array[0x38/4];
uint32_t param_adr_stat_block_hist_diff_array[0x10/4];
uint32_t adr_tm_base_lut[0x24/4];
uint8_t param_adr_gam_x_array[0x102];
uint8_t param_adr_gam_y_array[0x102];
uint32_t adr_ctc_map2cut_y[0x24/4];
uint32_t adr_light_end[0x74/4];
uint32_t adr_block_light[0x3c/4];
uint32_t adr_map_mode[0x2c/4];
uint32_t adr_ev_list[0x24/4];
uint32_t adr_ligb_list[0x24/4];
uint32_t adr_mapb1_list[0x24/4];
uint32_t adr_mapb2_list[0x24/4];
uint32_t adr_mapb3_list[0x24/4];
uint32_t adr_mapb4_list[0x24/4];
uint32_t adr_ctc_map2cut_y_wdr[0x24/4];
uint32_t adr_light_end_wdr[0x74/4];
uint32_t adr_block_light_wdr[0x3c/4];
uint32_t adr_map_mode_wdr[0x2c/4];
uint32_t adr_ev_list_wdr[0x24/4];
uint32_t adr_ligb_list_wdr[0x24/4];
uint32_t adr_mapb1_list_wdr[0x24/4];
uint32_t adr_mapb2_list_wdr[0x24/4];
uint32_t adr_mapb3_list_wdr[0x24/4];
uint32_t adr_mapb4_list_wdr[0x24/4];
uint32_t adr_blp2_list_wdr[0x24/4];
uint32_t adr_blp2_list[0x24/4];
uint32_t param_adr_tool_control_array[0x38/4];
extern void tiziano_adr_params_init(void), tiziano_adr_gamma_refresh(void);
int tisp_s_adr_str_internal(int strength);
#include "t31_extract.h"
int bo_str(int strength) { return tisp_s_adr_str_internal(strength); }
int bo_refresh(void) { return tiziano_adr_params_refresh(); }
