/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "bv1203" (openimp #1203): the functions that went back to the stock behaviour,
 * driver/t31/tx_isp_tuning.c (extracted) vs the vendor tx-isp-t31.ko. */
#include <stdint.h>
#include <stddef.h>
#define pr_info(...) do { } while (0)
static void dbg(const char *f, ...) { (void)f; }
#define pr_debug(...) dbg(__VA_ARGS__)
#define pr_err(...) do { } while (0)
#define EINVAL 22
extern int tisp_lsc_param_array_set(int id, void *in, int *size);
extern int tisp_dpc_param_array_set(int id, void *in, int *size);
extern int tisp_s_sdns_ratio(int ratio);
static void tisp_sdns_select_now_wdr(void) { }
static void tisp_sdns_select_now_linear(void) { }
int gamma_wdr_en, lsc_wdr_en, lsc_force_update;
uint32_t sdns_wdr_en, data_9a9c0 = 0x80;
uint32_t tiziano_gamma_lut_wdr[1], tiziano_gamma_lut_linear[1], lsc_mesh_str[1], lsc_mesh_str_wdr[1];
uint32_t *tiziano_gamma_lut_now, *data_9a420;
#include "t31_extract.h"
