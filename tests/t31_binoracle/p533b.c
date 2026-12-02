/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p533b": the BCSH user setters (hue, brightness, contrast, saturation, MJPEG contrast, RGB offset)
 * and tisp_s_ev_start of driver/t31/tx_isp_tuning.c (extracted) vs the vendor tx-isp-t31.ko (openimp #533).
 * tiziano_bcsh_update is a recorded callee (block bcshup proves it); ourISPdev is NULL (the vendor has no such mirror). */
#include <stdint.h>
#include <stddef.h>
#define EINVAL 22
#define pr_info(...) do { } while (0)
struct t31_fake_tuning { uint8_t bcsh_hue, bcsh_brightness, bcsh_contrast, bcsh_saturation, saturation; };
struct t31_fake_dev { struct t31_fake_tuning *tuning_data; };
struct t31_fake_dev *ourISPdev;
uint8_t bcsh_hue_scaled, bcsh_hue_user, bcsh_brightness_user, bcsh_contrast_user, bcsh_saturation_user;
uint8_t s_bcsh_mjpeg_mode, s_bcsh_mjpeg_y_range_low, s_bcsh_fixed_contrast;
uint32_t *bcsh_OffsetRGB_now;
uint32_t ae_ev_init_strict, ae_ev_init_en;
extern int tiziano_bcsh_update(void *);
#include "t31_extract.h"
int bo_tisp_bcsh_s_rgb_coefft(const int16_t *c) { return tisp_bcsh_s_rgb_coefft(c); }
int bo_tisp_bcsh_s_hue(uint32_t v) { return tisp_bcsh_s_hue(v); }
int bo_tisp_bcsh_brightness(uint32_t v) { return tisp_bcsh_brightness(v); }
int bo_tisp_bcsh_contrast(uint32_t v) { return tisp_bcsh_contrast(v); }
int bo_tisp_bcsh_saturation(uint32_t v) { return tisp_bcsh_saturation(v); }
int bo_tisp_bcsh_set_mjpeg_contrast(uint32_t m, uint32_t l, uint32_t h) { return tisp_bcsh_set_mjpeg_contrast(m, l, h); }
void bo_tisp_s_ev_start(uint32_t v) { tisp_s_ev_start(v); }
