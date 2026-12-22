/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "getw": BCSH getters and thin AWB / BCSH wrappers (driver/t31/tx_isp_tuning.c,
 * extracted) vs the vendor module.  The wrapped callees are undefined here and recorded as CALLS on both sides. */
#include <stdint.h>
#include <string.h>
#define EINVAL 22
uint8_t bcsh_hue_user, bcsh_brightness_user, bcsh_contrast_user, bcsh_saturation_user;
uint8_t bcsh_attr_blob[0x28];
extern int tisp_awb_get_ct(void *out_buf);
extern int tisp_awb_set_ct(void *in_buf);
extern int tisp_awb_get_ct_trend(void *out_buf);
extern int tisp_bcsh_g_rgb_coefft(int16_t *out);
extern int tisp_bcsh_s_rgb_coefft(const int16_t *coeff);
extern int tiziano_g_awb_start(uint32_t *gains);
extern int tisp_awb_deinit(void);
extern int tisp_g_dpc_str_internal(uint32_t *value);
#include "t31_extract.h"
int bo_g_wb_ct(void *p) { return tisp_g_wb_ct(p); }
int bo_s_wb_ct(void *p) { return tisp_s_wb_ct(p); }
int bo_g_awb_ct_trend(void *p) { return tisp_g_awb_ct_trend(p); }
int bo_g_rgb_coefft(int16_t *p) { return tisp_g_rgb_coefft(p); }
int bo_s_rgb_coefft(const int16_t *p) { return tisp_s_rgb_coefft(p); }
int bo_g_awb_start(uint32_t *p) { return tisp_g_awb_start(p); }
int bo_awb_algo_deinit(void) { return tisp_awb_algo_deinit(); }
int bo_g_brightness(void) { return tisp_bcsh_g_brightness(); }
int bo_g_contrast(void) { return tisp_bcsh_g_contrast(); }
int bo_g_saturation(void) { return tisp_bcsh_g_saturation(); }
int bo_g_hue(uint8_t *p) { return tisp_bcsh_g_hue(p); }
int bo_get_attr(void *p) { return tisp_bcsh_get_attr(p); }
int bo_g_dpc_strength(uint32_t *p) { return tisp_g_dpc_strength(p); }
