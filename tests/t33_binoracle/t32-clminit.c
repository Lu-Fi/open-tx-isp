/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-clminit": tisp_clm_init (0x8a954) of the vendor tx-isp-t32.ko (T32_OEM_KO)
 * called directly, vs t32_clm_init of driver/t32/tx_isp_t32_clm.h (openimp #539).  The vendor runs its whole
 * init chain (tisp_csc_api_get, tisp_clm_write_csc_para, tisp_clm_ct_interp at 5000 K, tisp_clm_write_lut,
 * tisp_clm_calc_para_refresh, tisp_clm_write_reg); compared are the register writes (tisp_reg_write and, for
 * the LUT ports and the id, system_reg_write: address, value, order) and the inputs, which must stay as
 * they are.  The vendor's block state (clm_info[ch]) is its own allocation and not compared.
 * Inputs: section 20 = tparamsP[ch] + 0xd608, the zone knots / tables = the pointers at stLutInfo[ch] + 0x24
 * / + 0x28 (ours: one payload, knots first), the colour space = section 9 at *csc_para[ch] (byte +0x62 = 1:
 * tisp_csc_api_get reads the section; it holds one of the six mode tables).
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_front.h"
#include "tx_isp_t32_clm.h"

#define BO_SEC_OFF	0xd608u		/* section 20 in the vendor's tuning-parameter block */
#define BO_ZONES	4

u8 *tparamsP[4];
u8 *stLutInfo[4];
u8 *csc_para[4];
u8 cfgMode;
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);
extern void system_reg_write(u32 reg, u32 val);

static u8 *bo_ptr(const u8 *p)
{
	return (u8 *)(uintptr_t)((u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24);
}

u32 bo_tisp_clm_init(u32 ch)
{
	static struct t32_front_write w[T32_CLM_MAX_WRITES + 8];
	static u8 lut[BO_ZONES * (T32_CLM_ZONE_BYTES + T32_CLM_TABLE)];
	const u8 *sec = tparamsP[ch] + BO_SEC_OFF, *csc = bo_ptr(csc_para[ch]);
	u32 zones = sec[0x23], mode = csc[0x5b];
	int n, i, tail = 0;

	memcpy(lut, bo_ptr(stLutInfo[ch] + 0x24), zones * T32_CLM_ZONE_BYTES);
	memcpy(lut + zones * T32_CLM_ZONE_BYTES, bo_ptr(stLutInfo[ch] + 0x28), zones * T32_CLM_TABLE);
	n = t32_clm_init(sec, lut, zones * (T32_CLM_ZONE_BYTES + T32_CLM_TABLE), mode, t32_csc_modes[mode].m, w);
	for (i = 0; i < n; i++) {
		/* tisp_clm_write_lut (the ports, then 0x10040 and the 0x10010 trigger) and the id go out unqueued */
		if (w[i].reg >= 0x32000) {
			system_reg_write(w[i].reg, w[i].val);
			tail = 2;
		} else if (tail || w[i].reg == 0x10000) {
			system_reg_write(w[i].reg, w[i].val);
			tail -= !!tail;
		} else {
			tisp_reg_write(ch, w[i].reg, w[i].val);
		}
	}
	return 0;
}
