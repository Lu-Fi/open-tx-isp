/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "wbalgo": tiziano_s_wb_algo / tisp_s_awb_algo (driver/t31/tx_isp_tuning.c, extracted)
 * vs the vendor module.  Stock keeps the mode in _light_src word 19 (+76). */
#include <stdint.h>
#define pr_err(...) ((void)0)
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
uint32_t awb_algo_mode;
extern int tiziano_awb_set_hardware_param(void);
#include "t31_extract.h"
int bo_s_wb_algo(uint32_t m) { return tiziano_s_wb_algo(m); }
int bo_s_awb_algo(uint32_t m) { return tisp_s_awb_algo(m); }
