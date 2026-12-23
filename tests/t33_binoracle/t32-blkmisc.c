/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-blkmisc": tisp_awb_deinit (0x3b89c), tisp_vic_mdma_enable (0xacde0) and
 * tisp_ae_algo_init (0x3597c) of the vendor tx-isp-t32.ko vs t32_awb_deinit / t32_vic_mdma_enable /
 * t32_ae_algo_init (driver/t32/tx_isp_t32_blkrest.h) with the vendor calling convention (openimp #539).
 * Vendor state: pst_awb_ct_detect[ch] (zone buffer), awb_info[ch] (work block), awb_buf_info[ch] (state block);
 * stVicInitPar[vic] (16 B: width, height) and pSaveInfo (output format); ae_info[ch] (AE context: +0 parameter
 * block, +4 tuning block, +2008 completion), ta_custom_en[ch], tisp_ae_hist_last (1052 B per channel), cfgMode.
 */
#include <stdint.h>
#include <string.h>
#ifndef T32_HOST_U64
#define T32_HOST_U64
typedef uint64_t u64;	/* the header takes u64 from the kernel / its includer */
#endif
#include "tx_isp_t32_blkrest.h"

extern void private_kfree(void *p);
extern void private_vfree(void *p);
extern void system_reg_write(u32 reg, u32 val);
extern void private_init_completion(void *c);
extern u32 tisp_reg_read(u32 ch, u32 reg);

u8 cfgMode;
u32 pst_awb_ct_detect[4], awb_info[4], awb_buf_info[4];
u8 stVicInitPar[32], pSaveInfo[12];
u32 ae_info[4], ta_custom_en[4];
u8 tisp_ae_hist_last[4 * 1052];

int bo_tisp_awb_deinit(u32 ch)
{
	struct t32_awbd_ops o;
	struct t32_awbd a;

	o.kfree = private_kfree;		/* filled at run time (no data relocations) */
	o.vfree = private_vfree;
	a.ops = &o;
	a.zone = pst_awb_ct_detect;
	a.work = awb_info;
	a.state = awb_buf_info;
	return t32_awb_deinit(&a, ch);
}

u32 bo_tisp_vic_mdma_enable(u8 *sen, u32 stride, u32 n, u32 base)
{
	return t32_vic_mdma_enable((const struct t32_vmd_sensor *)sen, stride, n, base,
				   (const struct t32_vmd_dim *)stVicInitPar, (const struct t32_vmd_fmt *)pSaveInfo,
				   system_reg_write);
}

void bo_tisp_ae_algo_init(u32 ch, u32 enable, u8 *info)
{
	struct t32_aea_ops o;
	struct t32_aea a;

	o.init_completion = private_init_completion;
	o.reg_read = tisp_reg_read;
	a.ops = &o;
	a.enable = ta_custom_en;
	a.ctx = ae_info;
	a.shadow = &cfgMode;
	a.zone = tisp_ae_hist_last;
	t32_ae_algo_init(&a, ch, enable, (struct t32_aea_info *)info);
}
