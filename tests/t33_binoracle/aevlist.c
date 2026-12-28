/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 binary oracle, blocks "aevlist" and "aevcalc" (openimp #2181): tisp_ae_ev_list_alloc_calc and tisp_ae_ev_alloc_calc of
 * tx-isp-t33.ko vs t32_aev_list_alloc_calc (driver/t32/tx_isp_t32_aev.h, T33 build) and t33_aev_ev_alloc_calc.  The vendor keeps the running values in stAeInfo[ch]
 * (T32 buffer offset - 5720) and the flicker table there as u16; the wrapper maps them to the driver's T32 layout and back.
 */
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#define TX_ISP_T33
typedef unsigned long long u64;
#include "tx_isp_t33_aealg.h"

u8 *ae_cache[4], *stAeInfo[4];
extern void tisp_set_ae_sensor_fps(u32 ch);
extern u32 tisp_ae_max_exp_calc_fps(u32 ch, u32 ev);

#define B_DELTA	5720U
#define ST_WORDS ((T33_AER_PARK + 484U) / 4)
static u32 st[ST_WORDS], buf[T32_AEI_B_BYTES / 4];

static u32 bo_div32(u32 sh, u32 a, u32 b) { return t32_aem_div32(sh, a, b); }
static u32 bo_mult2_32(u32 sh, u32 a, u32 b) { return t32_aem_mult2_32(sh, a, b); }
static t32_u64 bo_div64(u32 sh, t32_u64 a, t32_u64 b) { return t32_awb_fixdiv64(sh, a, b); }
static t32_u64 bo_mult2_64(u32 sh, t32_u64 a, t32_u64 b) { return t32_aem_mult2_64(sh, a, b); }
static t32_u64 bo_mult3_64(u32 sh, t32_u64 a, t32_u64 b, t32_u64 c) { return t32_aem_mult3_64(sh, a, b, c); }
static void bo_set_fps(u32 ch) { tisp_set_ae_sensor_fps(ch); }
static u32 bo_max_exp_fps(u32 ch, u32 ev) { return tisp_ae_max_exp_calc_fps(ch, ev); }

static const struct t32_aev_ops bo_ops = { bo_div32, bo_mult2_32, bo_div64, bo_mult2_64, bo_mult3_64, bo_set_fps, bo_max_exp_fps };

/* the T32 layout of channel ch: st / buf from ae_cache / stAeInfo; returns the tune block */
static u8 *bo_in(u32 ch)
{
	u8 *info = stAeInfo[ch];
	u32 i;

	memcpy(st, ae_cache[ch], 1744);
	for (i = 0; i < 120; i++)
		t32_wr32((u8 *)st, T32_AER_HI(1700) + 4 * i, t32_st16(info, 7672 + 2 * i));
	memcpy((u8 *)buf + 8560, info + 8560 - B_DELTA, 144);
	((u8 *)buf)[T32_AEA_BUF_AFSTEP] = info[8146];
	return *(u8 **)(info + 1744);
}

static void bo_out(u32 ch)
{
	memcpy(stAeInfo[ch] + 8560 - B_DELTA, (u8 *)buf + 8560, 144);
	memcpy(ae_cache[ch], st, 1744);
}

void bo_tisp_ae_ev_list_alloc_calc(u32 ch, u32 unused, u32 x_lo, u32 x_hi, u32 *o_a, u32 *o_b, u32 *o_c, u32 k)
{
	u8 *tune = bo_in(ch), *s = (u8 *)st;

	(void)unused;
	t32_aev_list_alloc_calc(tune, (u8 *)buf, s, ch, x_lo, x_hi, o_a, o_b, o_c, k, &bo_ops);
	/*
	 * Vendor defect, not in the driver (BEYOND_VENDOR.md, #2181): with only the second gain given the module works the
	 * first gain out and drops it, both outputs get the second gain (0x2c9a8 .. 0x2c9cc, 0x2cbb4).
	 */
	if (s[1284] != 1 && s[1279] && !s[1276] && !s[1277])
		*o_b = *o_c;
	bo_out(ch);
}

void bo_tisp_ae_ev_alloc_calc(u32 ch, u32 unused, u32 x_lo, u32 x_hi, u32 *o_a, u32 *o_b, u32 *o_c, u32 k)
{
	u8 *tune = bo_in(ch);

	(void)unused;
	t33_aev_ev_alloc_calc(tune, (u8 *)buf, (u8 *)st, x_lo, x_hi, o_a, o_b, o_c, k, &bo_ops);
	bo_out(ch);
}
