/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "getv": AWB CT / CT-trend / zone accessors (driver/t31/tx_isp_tuning.c, extracted) vs the
 * vendor module.  Stock _awb_trend is a 7-word block: word 0 = trend flag, words 1..6 = our awb_ct_trend. */
#include <stdint.h>
#include <string.h>
#define EINVAL 22
uint32_t _awb_ct, awb_ct_manual;
uint32_t awb_ct_trend[6];
uint8_t tisp_wb_zone_attr[0x2a3];
#include "t31_extract.h"
int bo_get_ct(void *p) { return tisp_awb_get_ct(p); }
int bo_set_ct(void *p) { return tisp_awb_set_ct(p); }
int bo_get_ct_trend(void *p) { return tisp_awb_get_ct_trend(p); }
int bo_get_zone(void *p) { return tisp_awb_get_zone(p); }
