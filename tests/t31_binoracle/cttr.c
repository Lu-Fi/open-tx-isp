/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "cttr": AWB CT-trend setters (driver/t31/tx_isp_tuning.c, extracted) vs the vendor module.
 * The stock setters take the 0x18-byte trend block by value (a0..a3 + stack); the wrappers rebuild it for ours. */
#include <stdint.h>
#include <string.h>
#define EINVAL 22
uint32_t awb_ct_trend[6];
int awb_moa;
#include "t31_extract.h"
#define W6 uint32_t w0, uint32_t w1, uint32_t w2, uint32_t w3, uint32_t w4, uint32_t w5
#define B6 uint32_t b[6] = { w0, w1, w2, w3, w4, w5 }
int bo_set_ct_trend(W6) { B6; return tisp_awb_set_ct_trend(b); }
int bo_s_awb_ct_trend(W6) { B6; return tisp_s_awb_ct_trend(b); }
