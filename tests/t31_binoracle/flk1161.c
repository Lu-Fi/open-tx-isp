/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T31 self oracle, block "flk1161" (copy of "aesp1126", openimp #1161; origin: block "ae0tune"): ae0_tune2 (driver/t31/tx_isp_tuning.c, extracted at build time by selfrun.sh)
 * of the tree before the phase split (SELF_BASE) against the current tree, both built from this wrapper
 * (spec: ae0tune.conf; openimp #539).  The globals ae0_tune2 reads and writes are defined here, so the oracle
 * can give both sides the same random state and compare it after the call.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <linux/types.h>
#include "include/tx_isp_fixpt.h"
#include "tx_isp_t31_ae_step.h"
/* openimp #1104 / #1126: the ae_speed hook in ae0_tune2 (its state lives outside the extracted region) */
#define ACCESS_ONCE(x) (*(volatile __typeof__(x) *)&(x))
#include "../common/tx_isp_ae_speed.h"
int ae_speed, ae_speed_run;
int ae_flicker_auto_run;	/* openimp #1161: antiflicker AUTO gate of the deflicker split (0 = vendor) */
unsigned int ae_speed_custom[5];
struct tx_isp_ae_speed_state ae_speed_st;
struct tx_isp_ae_speed_guard ae_speed_guard;	/* openimp #1156 */
uint32_t ae_speed_raw_luma, ev0_cache[16], EffectFrame;	/* openimp #1158 */

#define KERN_INFO ""
int printk(const char *fmt, ...);
#define pr_info(...) printk(__VA_ARGS__)
int tisp_event_push(void *event);

#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"

struct tisp_event_record { uint32_t link[2]; uint32_t event_id; uint32_t reserved; uint32_t args[8]; };
struct ae_point_pos { uint32_t data[2]; } _AePointPos;
struct ae_stat { uint32_t data[5]; } _ae_stat;
struct ae_reg { uint32_t data[32]; } _ae_reg;
struct ae_exp_th { uint32_t data[20]; } ae_exp_th;
struct ae_ev_step { uint32_t data[5]; } ae_ev_step;
struct ae_stable_tol { uint32_t data[4]; } ae_stable_tol;
struct exp_parameter { uint32_t data[11]; } _exp_parameter;
struct deflicker_para { uint32_t data[3]; } _deflicker_para;
struct ae_scene_mode_th { uint32_t data[4]; } ae_scene_mode_th;
struct ae_ev_list { uint32_t data[10]; } ae0_ev_list, ae0_ev_list_wdr, ae_extra_at_list;
struct ae_at_list { uint32_t data[10]; } ae_at_list, ae_at_list_wdr;
struct ae_parameter { uint32_t data[42]; } _ae_parameter;
struct ae_comp_param { uint32_t data[6]; } ae_comp_param;
struct deflick_lut { uint32_t data[120]; } _deflick_lut;
struct nodes_num { uint32_t data[8]; } _nodes_num;
uint32_t tisp_ae_ctrls[38], tiziano_gib_config_line[12];
#define GIB_CFG_DEIR_EN tiziano_gib_config_line[3]
uint32_t ae0_req_ag, ae0_req_dg, data_c46d0;
uint32_t ae_wdr_mode, ae_hist_scale_enable, ae_hist_bins[256], ae0_scaled_ev[10], ae0_scaled_at[10];
uint32_t ae0_ev_fifo[16], IspAeFlag, ftune_wmeans_state, ae_ev_init_en, ae_ev_init_strict;
uint32_t data_a0df4, data_a0df8, data_a0dfc, _ae_ev, s4_2_flag;
uint32_t ae0_wm2_b_ratio, ae0_wm2_r_ratio, ae_hist_bright_sum, ae_hist_dark_sum;
struct scene_para { uint32_t data[11]; } _scene_para;
static const uint32_t *tiziano_ae0_scene_config(void) { return _scene_para.data; }
unsigned int ae_fifo_depth_override;
int32_t ae0_wm2_ratios[2];
int isp_ae_log;

/* review 2 S3 (#1160): ae0_tune2 turns interrupts off around the ae_speed apply (single-threaded oracle: no-ops) */
#define local_irq_save(f) ((f) = 0)
#define local_irq_restore(f) ((void)(f))

#include "t31_extract.h"

int bo_ae0_tune2(uint32_t wmean, uint32_t q, uint32_t fifo_target, uint32_t *it, uint32_t *ag, uint32_t *dg)
{
	return ae0_tune2(wmean, q, fifo_target, it, ag, dg);
}
