/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-longupd": tisp_long_ev_update (0x249ec) and tisp_long_tgain_update (0x24588) of the
 * vendor tx-isp-t32.ko vs t32_long_ev_update / t32_long_tgain_update of driver/t32/tx_isp_t32_blkrest.h with the
 * vendor calling convention (ch, 64-bit value in $a2:$a3, x, y, force, keep on the stack), openimp #539.
 * The ops fan out to the vendor's block functions by the block number, with the argument words the vendor passes:
 * the 64-bit value, x as the fifth and y as the sixth word.  Outside the forced path the vendor leaves a stale
 * stack word as y (the driver passes 0): the conf compares the first five words only.
 */
#include <stdint.h>
#include <string.h>
#ifndef T32_HOST_U64
#define T32_HOST_U64
typedef uint64_t u64;	/* the header takes u64 from the kernel / its includer */
#endif
#include "tx_isp_t32_blkrest.h"

extern u32 tisp_reg_read(u32 ch, u32 reg);
extern void tisp_awb_ev_update(u32 ch, u64 ev);
extern void tisp_gamma_ev_update(u32 ch, u64 ev);
extern void tisp_ccm_ev_update(u32 ch, u64 ev);
extern void tisp_defog_ev_update(u32 ch, u64 ev, u32 x, u32 y);
extern void tisp_bcsh_ev_update(u32 ch, u64 ev, u32 x, u32 y);
extern void tisp_tmo_ev_update(u32 ch, u64 ev, u32 x, u32 y);
extern void tisp_wdr_long_ev_update(u32 ch, u64 ev);
extern void tisp_dpc_l_gain_update(u32 ch, u64 gain);
extern void tisp_lsc_tgain_update(u32 ch, u64 gain);
extern void tisp_lce_tgain_update(u32 ch, u64 gain, u32 x, u32 y);
extern void tisp_tmo_tgain_update(u32 ch, u64 gain);
extern void tisp_awb_tgain_update(u32 ch, u64 gain);
extern void tisp_gib_again_update(u32 ch, u32 gain);
extern void tisp_dmsc_refresh(u32 ch, u32 gain);
extern void tisp_mdns_refresh(u32 ch, u32 gain);
extern void tisp_ysp_refresh(u32 ch, u32 gain);
extern void tisp_cdns_refresh(u32 ch, u32 gain);
extern void tisp_ydns_refresh(u32 ch, u32 gain);
extern void tisp_sdns_refresh(u32 ch, u32 gain);
extern void tisp_rdns_refresh(u32 ch, u32 gain);
extern void tisp_af_tgain_update(u32 ch, u32 gain);

u8 cfgMode;
u8 stIspInitPar[4 * 904];
u64 ev_last[4];
u32 tgain_old[4];

static void op_ev(enum t32_lev_blk blk, u32 ch, u64 ev, u32 x, u32 y)
{
	switch (blk) {
	case T32_LEV_AWB: tisp_awb_ev_update(ch, ev); break;
	case T32_LEV_GAMMA: tisp_gamma_ev_update(ch, ev); break;
	case T32_LEV_CCM: tisp_ccm_ev_update(ch, ev); break;
	case T32_LEV_DEFOG: tisp_defog_ev_update(ch, ev, x, y); break;
	case T32_LEV_BCSH: tisp_bcsh_ev_update(ch, ev, x, y); break;
	case T32_LEV_TMO: tisp_tmo_ev_update(ch, ev, x, y); break;
	case T32_LEV_WDR: tisp_wdr_long_ev_update(ch, ev); break;
	}
}

static void op_gain(enum t32_ltg_gain blk, u32 ch, u64 gain, u32 x, u32 y)
{
	switch (blk) {
	case T32_LTG_DPC: tisp_dpc_l_gain_update(ch, gain); break;
	case T32_LTG_LSC: tisp_lsc_tgain_update(ch, gain); break;
	case T32_LTG_LCE: tisp_lce_tgain_update(ch, gain, x, y); break;
	case T32_LTG_TMO: tisp_tmo_tgain_update(ch, gain); break;
	case T32_LTG_AWB: tisp_awb_tgain_update(ch, gain); break;
	}
}

static void op_ref(enum t32_ltg_ref blk, u32 ch, u32 gain)
{
	switch (blk) {
	case T32_LTG_GIB: tisp_gib_again_update(ch, gain); break;
	case T32_LTG_DMSC: tisp_dmsc_refresh(ch, gain); break;
	case T32_LTG_MDNS: tisp_mdns_refresh(ch, gain); break;
	case T32_LTG_YSP: tisp_ysp_refresh(ch, gain); break;
	case T32_LTG_CDNS: tisp_cdns_refresh(ch, gain); break;
	case T32_LTG_YDNS: tisp_ydns_refresh(ch, gain); break;
	case T32_LTG_SDNS: tisp_sdns_refresh(ch, gain); break;
	case T32_LTG_RDNS: tisp_rdns_refresh(ch, gain); break;
	case T32_LTG_AF: tisp_af_tgain_update(ch, gain); break;
	}
}

int bo_tisp_long_ev_update(u32 ch, u64 ev, u32 x, u32 y, u32 force, u32 keep)
{
	struct t32_lev_ops o;

	o.reg_read = tisp_reg_read;		/* filled at run time (no data relocations) */
	o.ev_update = op_ev;
	return t32_long_ev_update(&o, &cfgMode, ev_last, stIspInitPar, ch, ev, x, y, force, keep);
}

int bo_tisp_long_tgain_update(u32 ch, u64 gain, u32 x, u32 y, u32 force, u32 keep)
{
	struct t32_ltg_ops o;

	o.reg_read = tisp_reg_read;
	o.gain = op_gain;
	o.refresh = op_ref;
	return t32_long_tgain_update(&o, &cfgMode, tgain_old, ch, gain, x, y, force, keep);
}
