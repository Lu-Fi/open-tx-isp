/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "awbclu": AWB cluster set/get (driver/t31/tx_isp_tuning.c, extracted) vs the vendor
 * module.  The stock set functions take the 0x28-byte block by value (10 words: a0..a3 + stack), ours too
 * (struct tisp_awb_cluster_attr, openimp #1791).  _awb_cluster (vendor, 10 words) = our head[3] + tail[7]. */
#include <stdint.h>
#include <string.h>
#define EINVAL 22
uint32_t _awb_cluster_head[3];
uint32_t _awb_cluster_tail[7];
struct tisp_awb_cluster_attr {
	uint32_t w[10];
};
#include "t31_extract.h"
#define W10 uint32_t w0, uint32_t w1, uint32_t w2, uint32_t w3, uint32_t w4, uint32_t w5, uint32_t w6, uint32_t w7, uint32_t w8, uint32_t w9
#define B10 struct tisp_awb_cluster_attr b = { { w0, w1, w2, w3, w4, w5, w6, w7, w8, w9 } }
int bo_set(W10) { B10; return tisp_awb_set_cluster_awb_params(b); }
int bo_s(W10) { B10; return tisp_s_awb_cluster(b); }
int bo_get(uint32_t *out) { return tisp_awb_get_cluster_awb_params(out); }
int bo_g(uint32_t *out) { return tisp_g_awb_cluster(out); }
