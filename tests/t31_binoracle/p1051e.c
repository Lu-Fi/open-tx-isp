/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p1051e": seven one-store tuning getters/setters (driver/t31/tx_isp_tuning.c, extracted) vs the vendor
 * module (openimp #1051).  The vendor functions are void (stale $v0: not compared).  State = the same-named globals; the vendor
 * keeps ae_comp_x as a word (ours a byte: the wrapper declares a word, the extracted code only reads `(uint8_t)ae_comp_x`). */
#include <stdint.h>
#define EINVAL 22
uint32_t awb_ct_manual, tawb_custom_en, ae_ev_init_strict, ae_ev_init_en, ta_custom_en, ae_comp_x, adr_ratio, defog_strength_attr;
#include "t31_extract.h"
void bo_tisp_awb_set_ct(uint32_t *in) { tisp_awb_set_ct(in); }
void bo_tisp_awb_algo_init(int en) { tisp_awb_algo_init(en); }
void bo_tiziano_ae_s_ev_start(uint32_t s) { tiziano_ae_s_ev_start(s); }
void bo_tisp_ae_deinit(void) { tisp_ae_deinit(); }
void bo_tisp_ae_g_comp(uint32_t *out) { tisp_ae_g_comp(out); }
void bo_tisp_g_adr_str_internal(uint32_t *out) { tisp_g_adr_str_internal(out); }
void bo_tisp_g_defog_str_internal(uint32_t *out) { tisp_g_defog_str_internal(out); }
