/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "genres": the ADR and defog geometry of frame sizes without a table (driver/t31/tx_isp_tuning.c,
 * extracted) vs the vendor tx-isp-t31.ko (openimp #2038). */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <errno.h>
typedef uint32_t u32;
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
static inline uint64_t div_u64(uint64_t a, uint32_t b) { return b == 1 << 18 ? a >> 18 : 0; }
extern void *vmalloc(unsigned long size);
extern void vfree(const void *p);
extern int tiziano_defog_set_reg_params(void);
uint32_t width_def, height_def, param_adr_tool_control_array[14];
uint32_t param_adr_centre_w_dis_array_tmp[31], param_adr_weight_20_lut_array_tmp[32], param_adr_weight_02_lut_array_tmp[32];
uint32_t param_adr_weight_12_lut_array_tmp[32], param_adr_weight_22_lut_array_tmp[32], param_adr_weight_21_lut_array_tmp[32];
uint8_t defog_rgbra_list[0x24], param_defog_cent3_w_dis_array_tmp[0x60], param_defog_cent5_w_dis_array_tmp[0x7c];
uint8_t param_defog_weightlut02_tmp[0x80], param_defog_weightlut12_tmp[0x80], param_defog_weightlut22_tmp[0x80];
uint8_t param_defog_weightlut21_tmp[0x80], param_defog_weightlut20_tmp[0x80];
#include "t31_extract.h"
int bo_adr(void) { return tiziano_adr_5x5_param(); }
int bo_defog(uint32_t w, uint32_t h) { return defog_3x3_5x5_params_init(w, h); }
