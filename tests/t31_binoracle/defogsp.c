/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T31 binary oracle, block "defogsp": tisp_defog_soft_process (driver/t31/tx_isp_t31_defog_soft.h, with
 * tisp_defog_max_filter3 / tisp_defog_img_filter5 of tx_isp_tuning.c) vs the vendor tx-isp-t31.ko instructions
 * (spec: defogsp.conf; openimp #2003).  The vendor takes 24 arguments (4 + the 20 pointers of TizianoDefogStructMe)
 * and seven kmalloc blocks; ours copies its work memory into the same blocks, so the intermediate values are
 * compared as well.
 */
#include <stdint.h>
#include <string.h>
typedef uint32_t u32;
#include "t31_extract.h"
#include "tx_isp_t31_defog_soft.h"

extern void *kmem_cache_alloc(void);
extern void kfree(void *p);

void bo_tisp_defog_soft_process(const u32 *hist, const u32 *sum_r, const u32 *sum_g, const u32 *sum_b,
				u32 *mean_y_last, const u32 *t_x, u32 *t_y, const u32 *area_div,
				const u32 *area_index, const u32 *fpga, u32 *transmit_t, u32 *air_r, u32 *air_g,
				u32 *air_b, const u32 *ev_list, const u32 *trsy0, const u32 *trsy1,
				const u32 *trsy2, const u32 *trsy3, const u32 *trsy4, const u32 *tpar1,
				const u32 *tpar2, u32 *manual_ctrl, const u32 *update)
{
	/* stock .rodata 0x6d000 (memcpy at 0x42a74) */
	int32_t kernel[9] = { 0x38, 0x48, 0x38, 0x48, 0x5d, 0x48, 0x38, 0x48, 0x38 };
	const u32 *const trsy[5] = { trsy0, trsy1, trsy2, trsy3, trsy4 };
	static struct t31_defog_work wk;
	void *blk[7];
	int i;

	for (i = 0; i < 7; i++)
		blk[i] = kmem_cache_alloc();
	t31_defog_soft_process(hist, sum_r, sum_g, sum_b, mean_y_last, t_x, t_y, area_div, area_index, fpga,
			       transmit_t, air_r, air_g, air_b, ev_list, trsy, tpar1, tpar2, manual_ctrl, update,
			       kernel, &wk);
	/* the vendor's work blocks are compared too: mean Y, Y step, the two statistics, the window sums, the map */
	memcpy(blk[0], wk.mean_y, sizeof(wk.mean_y));
	memcpy(blk[1], wk.step_y, sizeof(wk.step_y));
	memcpy(blk[2], wk.stat_a, sizeof(wk.stat_a));
	memcpy(blk[3], wk.stat_b, sizeof(wk.stat_b));
	memcpy(blk[4], wk.win_a, sizeof(wk.win_a));
	memcpy(blk[5], wk.win_b, sizeof(wk.win_b));
	memcpy(blk[6], wk.map, sizeof(wk.map));
	for (i = 0; i < 7; i++)
		kfree(blk[i]);
}
