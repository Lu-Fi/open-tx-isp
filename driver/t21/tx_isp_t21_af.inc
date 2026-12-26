/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T21 auto-focus statistics (openimp #1972), stock tx-isp-t21.ko:
 * af_interrupt_static 0x2e1a4 -> tisp_af_get_statistics 0x2dbf0 (unpack) and
 * tisp_af_process_impl 0x2e0a0 -> Tiziano_af_fpga 0x2dd7c (focus value).
 * Parameter block, zone record and arithmetic are those of the T31 chain
 * (driver/t31/tx_isp_t31_af.h), word for word in the T21 code.
 *
 * Not vendor: the page index, the grid and the weight sum are checked
 * (stock: index as read, rows / cols from the bank, divide by zero).
 */
#include "../t31/tx_isp_t31_af.h"

#define T21_AF_STAT_BANK_REG 0x9bc
#define T21_AF_STAT_PAGES 4U
#define T21_AF_STAT_PAGE_BYTES 0x1000U

static struct t31_af_params t21_af_par;		/* snapshot of one run */
static struct t31_af_stats t21_af_stats;
static struct t31_af_result t21_af_res;
static uint32_t t21_af_fv_alt;			/* stock AFParam_Fv_Alt */

/* core interrupt status bit 19: one page of AF statistics is complete */
int32_t af_interrupt_static(void)
{
	const struct t21_tispinfo_view *ti = (const void *)tispinfo;
	struct t31_af_params *p = &t21_af_par;
	uint32_t page = system_reg_read(T21_AF_STAT_BANK_REG);
	void *stat;

	BUILD_BUG_ON(sizeof(p->zone) != sizeof(stAFParam_Zone));
	BUILD_BUG_ON(sizeof(p->tilt) != sizeof(AFParam_Tilt));
	BUILD_BUG_ON(sizeof(p->fv_wmean) != sizeof(AFParam_FvWmean));
	BUILD_BUG_ON(sizeof(p->fv) != sizeof(AFParam_Fv));
	BUILD_BUG_ON(sizeof(p->weight) != sizeof(AFWeight_Param));
	if (page >= T21_AF_STAT_PAGES || !ti->area[5].vaddr)
		return 1;
	stat = (void *)(uintptr_t)(ti->area[5].vaddr + page * T21_AF_STAT_PAGE_BYTES);
	private_dma_cache_sync(NULL, stat, T21_AF_STAT_PAGE_BYTES, DMA_FROM_DEVICE);

	memcpy(p->zone, stAFParam_Zone, sizeof(p->zone));
	memcpy(p->tilt, AFParam_Tilt, sizeof(p->tilt));
	memcpy(p->fv_wmean, AFParam_FvWmean, sizeof(p->fv_wmean));
	memcpy(p->weight, AFWeight_Param, sizeof(p->weight));
	t31_af_unpack(stat, t31_af_rows(p), t31_af_cols(p), &t21_af_stats);
	t31_af_fv_run(p, &t21_af_stats, &t21_af_res);
	memcpy(AFParam_FvWmean, p->fv_wmean, sizeof(p->fv_wmean));
	memcpy(AFParam_Fv, p->fv, sizeof(p->fv));
	t21_af_fv_alt = t21_af_res.fv_alt;
	return 1;
}
