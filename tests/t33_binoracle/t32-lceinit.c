/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-lceinit": tisp_lce_init (0x58a80) of the vendor tx-isp-t32.ko (T32_OEM_KO)
 * called directly, vs t32_lce_state_init (driver/t32/tx_isp_t32_lcetg.h) + t32_lce_init
 * (driver/t32/tx_isp_t32_lce.h) + the default curve of tx_isp_t32_hw.c's t32_lce_build (openimp #539).
 * The vendor runs its whole init chain (tisp_lce_par_to_used, tisp_lce_malloc_cfg, tisp_lce_size_para_calc
 * or the 1920 x 1080 table, tisp_lce_curve_init_default -> write_all_reg -> write_ctrl_reg / write_curve).
 * Compared: the register writes (tisp_reg_write: address, value, order), the block state lce_info[ch]
 * (0x22850 bytes), section 15 (tparamsP[ch] + 0x8494; the vendor edits it in place) and the DMA curve
 * buffer.  The buffers are those of lceBuffInfo[ch] (curve +12 / +24, statistics +16 / +28, histogram +20),
 * set before the call, so tisp_lce_malloc_cfg allocates nothing.  State word 0 is the vendor's section
 * pointer; ours passes the section separately and the wrapper stores the pointer.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_lce.h"
#include "tx_isp_t32_lcetg.h"

#define BO_SEC_OFF	0x8494u		/* section 15 in the vendor's tuning-parameter block */

u8 *tparamsP[4];
u8 *lce_info[4];
u8 lceBuffInfo[4 * 36];
u8 cfgMode;
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);
extern void private_dma_cache_sync(u32 a, void *p, u32 len, u32 d);

/* the emulator has no memcmp helper */
int memcmp(const void *a, const void *b, size_t n)
{
	const u8 *x = a, *y = b;

	for (; n; n--, x++, y++)
		if (*x != *y)
			return *x < *y ? -1 : 1;
	return 0;
}

u32 bo_tisp_lce_init(u32 ch, const u32 *size)
{
	static struct t32_front_write w[T32_LCE_MAX_WRITES + 8];
	const u8 *bi = lceBuffInfo + 36 * ch;
	u8 *curve = (u8 *)(uintptr_t)t32_lcetg_rd32(bi + 12), *sec = tparamsP[ch] + BO_SEC_OFF;
	int n, i;

	t32_lce_state_init(lce_info[ch], sec, size[0], size[1]);
	t32_lcetg_wr32(lce_info[ch], (u32)(uintptr_t)sec);
	t32_lce_curve(curve);
	t32_lce_curve(curve + 0x2d00);
	n = t32_lce_init(sec, size[0], size[1], t32_lcetg_rd32(bi + 28), t32_lcetg_rd32(bi + 24), w);
	for (i = 0; i < n; i++) {
		if (w[i].reg == 0xc0a4)		/* tisp_lce_write_all_reg syncs the curve first */
			private_dma_cache_sync(0, curve, 0x2d00, 0);
		tisp_reg_write(ch, w[i].reg, w[i].val);
	}
	return 0;
}
