/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-dnref": tisp_day_or_night_par_refresh (0xafefc) of the vendor tx-isp-t32.ko vs
 * t32_day_or_night_par_refresh (driver/t32/tx_isp_t32_blkrest.h) with the vendor calling convention
 * (openimp #539).
 * Vendor state: stIspInitPar (904 B per channel: DEFOG gets its first two words), dnRefresh[ch],
 * cust_mode[ch], tispPollValue, the wait queue dumpQueue.  Every block refresh and the wake-up are recorded
 * calls on both sides.
 */
#include <stdint.h>
#include <string.h>
#ifndef T32_HOST_U64
#define T32_HOST_U64
typedef uint64_t u64;	/* the header takes u64 from the kernel / its includer */
#endif
#include "tx_isp_t32_blkrest.h"

extern u32 __wake_up(void *wq, u32 mode, u32 nr, void *key);

extern void tisp_top_api_dn_par_refresh(u32 ch, u32 dn);
extern void tisp_dpc_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_gib_dn_params_refresh(u32 ch, u32 dn);
extern void api_ae_dn_par_refresh(u32 ch);
extern void tisp_awb_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_lsc_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_tmo_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_dmsc_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_gamma_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_ccm_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_clm_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_bcsh_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_ysp_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_mdns_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_ydns_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_sdns_dn_params_refresh(u32 ch);
extern void tisp_cdns_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_defog_dn_params_refresh(u32 ch, u32 dn, u32 w0, u32 w1);
extern void tisp_lce_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_rdns_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_decmp_dn_params_refresh(u32 ch, u32 dn);
extern void tisp_csccr_dn_params_refresh(u32 ch, u32 dn);

u32 cust_mode[4];
u8 stIspInitPar[0xe20], dnRefresh[4], tispPollValue[4], dumpQueue[8];

/* the vendor's AE and SDNS refresh take the channel only; DEFOG also gets the two channel words */
static void op_refresh(enum t32_dn_blk blk, u32 ch, u32 dn, u32 w0, u32 w1)
{
	void (*f[T32_DN_BLKS])(u32 ch, u32 dn);

	if (blk == T32_DN_AE) {
		api_ae_dn_par_refresh(ch);
		return;
	}
	if (blk == T32_DN_SDNS) {
		tisp_sdns_dn_params_refresh(ch);
		return;
	}
	if (blk == T32_DN_DEFOG) {
		tisp_defog_dn_params_refresh(ch, dn, w0, w1);
		return;
	}
	/* filled at run time (no data relocations) */
	f[T32_DN_TOP] = tisp_top_api_dn_par_refresh;
	f[T32_DN_DPC] = tisp_dpc_dn_params_refresh;
	f[T32_DN_GIB] = tisp_gib_dn_params_refresh;
	f[T32_DN_AWB] = tisp_awb_dn_params_refresh;
	f[T32_DN_LSC] = tisp_lsc_dn_params_refresh;
	f[T32_DN_TMO] = tisp_tmo_dn_params_refresh;
	f[T32_DN_DMSC] = tisp_dmsc_dn_params_refresh;
	f[T32_DN_GAMMA] = tisp_gamma_dn_params_refresh;
	f[T32_DN_CCM] = tisp_ccm_dn_params_refresh;
	f[T32_DN_CLM] = tisp_clm_dn_params_refresh;
	f[T32_DN_BCSH] = tisp_bcsh_dn_params_refresh;
	f[T32_DN_YSP] = tisp_ysp_dn_params_refresh;
	f[T32_DN_MDNS] = tisp_mdns_dn_params_refresh;
	f[T32_DN_YDNS] = tisp_ydns_dn_params_refresh;
	f[T32_DN_CDNS] = tisp_cdns_dn_params_refresh;
	f[T32_DN_LCE] = tisp_lce_dn_params_refresh;
	f[T32_DN_RDNS] = tisp_rdns_dn_params_refresh;
	f[T32_DN_DECMP] = tisp_decmp_dn_params_refresh;
	f[T32_DN_CSCCR] = tisp_csccr_dn_params_refresh;
	f[blk](ch, dn);
}

static u32 op_wake_up(void *wq)
{
	return __wake_up(wq, 1, 1, 0);
}

u32 bo_tisp_day_or_night_par_refresh(u32 ch, u32 dn)
{
	struct t32_dnr_ops o;
	struct t32_dnr d;

	o.refresh = op_refresh;
	o.wake_up = op_wake_up;
	d.ops = &o;
	d.pipe = stIspInitPar;
	d.done = dnRefresh;
	d.count = cust_mode;
	d.ev = tispPollValue;
	d.wq = dumpQueue;
	return t32_day_or_night_par_refresh(&d, ch, dn);
}
