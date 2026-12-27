/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "aepa": AE parameter ids 0x1..0x22 (driver/t31/tx_isp_tuning.c, extracted) vs the vendor
 * module: tisp_ae_param_array_get / _set (stock 0x557dc, openimp #1795).  The lists are defined here (stock sizes);
 * tiziano_ae_set_hardware_param is stubbed (CALLS). */
#include <stdint.h>
#include <string.h>
#define EINVAL 22
int isp_printf(int level, const char *fmt, ...);
#define pr_err(...) isp_printf(2, __VA_ARGS__)
#define pr_debug(...) do { } while (0)
typedef uint32_t u32;
uint32_t data_a0df0, data_a0df4, data_a0dfc;
int tiziano_ae_set_hardware_param(int ae_index, uint32_t *param, int shortcut);
struct { uint32_t data[42]; } _ae_parameter;
struct { uint32_t data[20]; } ae_exp_th;
struct { uint32_t data[2]; } _AePointPos;
struct { uint32_t data[11]; } _exp_parameter;
struct { uint32_t data[5]; } ae_ev_step;
struct { uint32_t data[4]; } ae_stable_tol;
struct { uint32_t data[10]; } ae0_ev_list;
struct { uint32_t data[10]; } _lum_list;
struct { uint32_t data[10]; } ae_at_list;
struct { uint32_t data[3]; } _deflicker_para;
struct { uint32_t data[6]; } _flicker_t;
struct { uint32_t data[11]; } _scene_para;
struct { uint32_t data[4]; } ae_scene_mode_th;
struct { uint32_t data[20]; } _log2_lut;
struct { uint32_t data[20]; } _weight_lut;
struct { uint32_t data[225]; } _ae_zone_weight;
struct { uint32_t data[225]; } _scene_roui_weight;
struct { uint32_t data[225]; } _scene_roi_weight;
struct { uint32_t data[6]; } _ae_result;
struct { uint32_t data[5]; } _ae_stat;
struct { uint32_t data[15]; } _ae_wm_q;
struct { uint32_t data[6]; } ae_comp_param;
struct { uint32_t data[10]; } ae_comp_ev_list;
struct { uint32_t data[10]; } ae_comp_at_list;
struct { uint32_t data[10]; } ae_extra_at_list;
struct { uint32_t data[10]; } ae1_ev_list;
struct { uint32_t data[10]; } ae0_ev_list_wdr;
struct { uint32_t data[10]; } _lum_list_wdr;
struct { uint32_t data[10]; } ae_at_list_wdr;
struct { uint32_t data[11]; } _scene_para_wdr;
struct { uint32_t data[4]; } ae_scene_mode_th_wdr;
struct { uint32_t data[6]; } ae_comp_param_wdr;
struct { uint32_t data[10]; } ae_extra_at_list_wdr;
struct { uint32_t data[10]; } ae1_comp_ev_list;
extern int tiziano_deflicker_expt(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t *, uint32_t *);
struct { uint32_t data[120]; } _deflick_lut;
struct { uint32_t data[1]; } _nodes_num;
#include "t31_extract.h"
int bo_get(int id, void *out, int *sz) { return tisp_ae_param_array_get(id, out, sz); }
int bo_set(int id, void *in, int *sz) { return tisp_ae_param_array_set(id, in, sz); }
