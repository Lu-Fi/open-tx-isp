/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-deinit": tisp_af_deinit (0x39ef0), tisp_clm_deinit (0x8aac0), tisp_ccm_deinit
 * (0x8d068) and tisp_lce_deinit (0x59530) of the vendor tx-isp-t32.ko vs t32_af_deinit (driver/t32/tx_isp_t32_af.h),
 * t32_clm_deinit (tx_isp_t32_clm.h), t32_ccm_deinit (tx_isp_t32_ccm.h) and t32_lce_deinit (tx_isp_t32_lcem.h)
 * with the vendor calling convention (openimp #539).
 * Vendor state: af_info[ch] (context: +0 statistics block, +4 register block, +12 parameter block) and
 * af_buf_info[ch] (DMA record, buffer +4); clm_info[ch]; ccm_para[ch] (context: +4 state, +8 parameter block,
 * +12 matrix, +16 API block); lceBuffInfo (36 B per channel: three buffers +12 .. +20, their second words
 * +24 .. +32), lce_info[ch], stat_flag, the four size bytes (bit_num_shift2 ..) and the four LCE tables.
 * Our CCM state is one struct with the vendor's owned pointers as members: the wrapper fills it from the
 * vendor context and hands the context's address to vfree where ours frees its state.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_front.h"
#include "tx_isp_t32_af.h"
#include "tx_isp_t32_clm.h"
#include "tx_isp_t32_ccm.h"
#include "tx_isp_t32_lcem.h"

extern void private_kfree(void *p);
extern void private_vfree(void *p);

u32 af_info[4], af_buf_info[4];
u32 clm_info[4];
u32 ccm_para[4];
u8 lceBuffInfo[4 * 36];
u32 lce_info[4];
u8 stat_flag;
u8 bit_num_shift2[4];		/* bit_num_shift2, bit_num_shift1, bit_num1, bit_num */
u8 lce_block_thres[24], sign_curve[20], diff_curve[20], real_wgt[20];

int bo_tisp_af_deinit(u32 ch)
{
	struct t32_af_ops o;
	struct t32_af_state st;
	u32 i;
	int r;

	memset(&o, 0, sizeof(o));		/* filled at run time (no data relocations) */
	o.kfree = private_kfree;
	o.vfree = private_vfree;
	st.ops = &o;
	for (i = 0; i < 4; i++) {
		st.ctx[i] = (struct t32_af_ctx *)(uintptr_t)af_info[i];
		st.dma[i] = (struct t32_af_dma *)(uintptr_t)af_buf_info[i];
	}
	r = t32_af_deinit(&st, ch);
	for (i = 0; i < 4; i++) {
		af_info[i] = (u32)(uintptr_t)st.ctx[i];
		af_buf_info[i] = (u32)(uintptr_t)st.dma[i];
	}
	return r;
}

int bo_tisp_clm_deinit(u32 ch)
{
	return t32_clm_deinit(private_vfree, (struct t32_clm_ctx **)&clm_info[ch]);
}

static struct t32_ccm ccm_ours;		/* our state */
static void *ccm_vendor;		/* the vendor context it stands for */

static void ccm_vfree(void *p)
{
	private_vfree(p == (void *)&ccm_ours ? ccm_vendor : p);
}

int bo_tisp_ccm_deinit(u32 ch)
{
	struct t32_ccm *slot = NULL;
	const u32 *v = (const u32 *)(uintptr_t)ccm_para[ch];
	int r;

	if (v) {
		ccm_ours.state_owned = (void *)(uintptr_t)v[1];
		ccm_ours.cp_owned = (void *)(uintptr_t)v[2];
		ccm_ours.mat_owned = (void *)(uintptr_t)v[3];
		ccm_ours.api_owned = (void *)(uintptr_t)v[4];
		slot = &ccm_ours;
		ccm_vendor = (void *)(uintptr_t)ccm_para[ch];
	}
	r = t32_ccm_deinit(ccm_vfree, &slot);
	if (!slot)
		ccm_para[ch] = 0;
	return r;
}

u32 bo_tisp_lce_deinit(u32 ch)
{
	struct t32_lcem_ops o;
	struct t32_lcem l;
	u32 i, r;

	memset(&o, 0, sizeof(o));
	memset(&l, 0, sizeof(l));
	o.kfree = private_kfree;
	o.vfree = private_vfree;
	l.ops = &o;
	for (i = 0; i < 4; i++)
		l.st[i] = (u8 *)(uintptr_t)lce_info[i];
	l.wdr_flag = &stat_flag;
	l.bufs = lceBuffInfo;
	l.size_par = bit_num_shift2;
	l.tabs[0] = lce_block_thres;
	l.tabs[1] = sign_curve;
	l.tabs[2] = diff_curve;
	l.tabs[3] = real_wgt;
	r = t32_lce_deinit(&l, ch);
	for (i = 0; i < 4; i++)
		lce_info[i] = (u32)(uintptr_t)l.st[i];
	return r;
}
