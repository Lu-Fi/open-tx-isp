/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-dnctl": tisp_day_or_night_s_ctrl (0xb0144) of the vendor tx-isp-t32.ko vs
 * t32_day_or_night_s_ctrl (driver/t32/tx_isp_t32_blkrest.h) with the vendor calling convention (openimp #539).
 * Vendor state: tparams[ch * 6 + idx] (tuning bin or NULL), tparamsP[ch] (working tuning, 0xf238 B),
 * st_tisp_com_par (336 B per channel), stIspInitPar (904 B per channel), isSwitchbin, cfgMode, frameCount /
 * curFrame / curFrame2 [ch].  The LUT copy, the register writes, the block refresh
 * (tisp_day_or_night_par_refresh: its own block t32-dnref) and the report are recorded calls on both sides.
 */
#include <stdint.h>
#include <string.h>
#ifndef T32_HOST_U64
#define T32_HOST_U64
typedef uint64_t u64;	/* the header takes u64 from the kernel / its includer */
#endif
#include "tx_isp_t32_blkrest.h"

extern void tisp_lut_params_copy(u32 ch, u32 idx);
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);
extern void tisp_day_or_night_par_refresh(u32 ch, u32 dn);
extern int isp_printf(u32 level);

u32 tparams[24], tparamsP[4], frameCount[4], curFrame[4], curFrame2[4];
u8 st_tisp_com_par[0x540], stIspInitPar[0xe20];
u8 isSwitchbin, cfgMode;

static void op_no_bin(u32 idx)
{
	(void)idx;
	isp_printf(2);
}

static void op_bad_mode(void)
{
	isp_printf(2);
}

int bo_tisp_day_or_night_s_ctrl(u32 ch, u32 mode, u32 idx)
{
	struct t32_dnc_ops o;
	struct t32_dnc d;

	/* filled at run time (no data relocations) */
	o.lut_params_copy = tisp_lut_params_copy;
	o.reg_write = tisp_reg_write;
	o.par_refresh = tisp_day_or_night_par_refresh;
	o.no_bin = op_no_bin;
	o.bad_mode = op_bad_mode;
	d.ops = &o;
	d.bins = tparams;
	d.tuning = tparamsP;
	d.st = st_tisp_com_par;
	d.pipe = stIspInitPar;
	d.keep = &isSwitchbin;
	d.shadow = &cfgMode;
	d.seq = frameCount;
	d.seq1 = curFrame;
	d.seq2 = curFrame2;
	return t32_day_or_night_s_ctrl(&d, ch, mode, idx);
}
