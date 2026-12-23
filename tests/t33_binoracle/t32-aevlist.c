/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-aevlist": tisp_ae_ev_list_alloc_calc of the vendor tx-isp-t32.ko (T32_OEM_KO) vs
 * t32_aev_list_alloc_calc (driver/t32/tx_isp_t32_aev.h, openimp #539).  The vendor takes the channel state from
 * ae_cache[ch] and the tuning / buffer blocks from ae_info[ch] (+0, +4) and runs its own fix_point_* functions;
 * ours gets the driver's fixed point routines (tx_isp_t32_aemath.h, tx_isp_t32_awblong.h).  The two frame rate
 * callees are recorded on both sides (order, arguments) and return the same values.  Compared: the three
 * outputs, the state, tuning and buffer blocks and the call list.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_aev.h"
typedef unsigned long long u64;
#include "tx_isp_t32_aemath.h"
#include "tx_isp_t32_awblong.h"

u8 *ae_cache[4];
u8 **ae_info[4];
extern void tisp_set_ae_sensor_fps(u32 ch);
extern u32 tisp_ae_max_exp_calc_fps(u32 ch, u32 ev);

static u32 bo_div32(u32 sh, u32 a, u32 b) { return t32_aem_div32(sh, a, b); }
static u32 bo_mult2_32(u32 sh, u32 a, u32 b) { return t32_aem_mult2_32(sh, a, b); }
static t32_u64 bo_div64(u32 sh, t32_u64 a, t32_u64 b) { return t32_awb_fixdiv64(sh, a, b); }
static void bo_set_fps(u32 ch) { tisp_set_ae_sensor_fps(ch); }
static u32 bo_max_exp_fps(u32 ch, u32 ev) { return tisp_ae_max_exp_calc_fps(ch, ev); }

static const struct t32_aev_ops bo_ops = { bo_div32, bo_mult2_32, bo_div64, 0, 0, bo_set_fps, bo_max_exp_fps };

void bo_tisp_ae_ev_list_alloc_calc(u32 ch, u32 unused, u32 x_lo, u32 x_hi, u32 *o_a, u32 *o_b, u32 *o_c, u32 k)
{
	(void)unused;
	t32_aev_list_alloc_calc(ae_info[ch][0], ae_info[ch][1], ae_cache[ch], ch, x_lo, x_hi, o_a, o_b, o_c, k, &bo_ops);
}
