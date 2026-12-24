/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p2015": tisp_dpc_wdr_en and tisp_rdns_wdr_en (driver/t31/tx_isp_tuning.c, extracted)
 * vs the vendor tx-isp-t31.ko 0x40f20 / 0x591bc (openimp #2015). */
#include <stdint.h>
#include <stddef.h>
typedef uint32_t u32;
#define pr_info(...) do { } while (0)
uint32_t dpc_d_m1_dthres_array[16], dpc_d_m1_fthres_array[16], dpc_d_m3_dthres_array[16], dpc_d_m3_fthres_array[16];
uint32_t dpc_d_m1_dthres_wdr_array[16], dpc_d_m1_fthres_wdr_array[16], dpc_d_m3_dthres_wdr_array[16], dpc_d_m3_fthres_wdr_array[16];
uint32_t *dpc_d_m1_dthres_array_now, *dpc_d_m1_fthres_array_now, *dpc_d_m3_dthres_array_now, *dpc_d_m3_fthres_array_now;
int dpc_wdr_en;
uint8_t rdns_text_base_thres_array[0x24], rdns_text_base_thres_wdr_array[0x24];
uint8_t *rdns_text_base_thres_array_now;
int rdns_wdr_en;
#include "t31_extract.h"
