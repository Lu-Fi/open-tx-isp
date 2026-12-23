/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-bcshinit": tisp_bcsh_init (0x7e5c0, with the vendor's own tisp_csc_api_get,
 * tisp_bcsh_get_new_para, both interpolations, tisp_bcsh_calc_para_refresh and tisp_bcsh_write_reg) of the
 * vendor tx-isp-t32.ko vs t32_bcsh_start / t32_bcsh_init (driver/t32/tx_isp_t32_bcsh.h), openimp #539.
 * Vendor state: bcsh_para[ch] -> context { sec, state, cp, m112, ap, p5 } (24 B; state 24 B = { ev lo, ev hi,
 * ct, ct code, ctr ev, ctr ct, pend, b19, 4 unused }, cp 300 B, m112 112 B, ap 144 B, p5 48 B), the section at
 * tparamsP[ch] + 0xd154, the knots at stLutInfo[ch] + 28, the colour space module csc_para[ch] -> { section,
 * -, API image }.
 * The vendor allocates the context and its five blocks; ours has one struct and no allocation, so the wrapper
 * does the six allocations in the vendor's order and stores our state into them.  The identification word
 * goes through system_reg_write (no channel) on the vendor side; it is the last entry of our list.
 * t32_bcsh_init (the form without a kept state) runs on a copy of the untouched section and must give the same
 * list as t32_bcsh_start: a difference is reported as an extra write of register 0xdead0000.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_bcsh.h"

extern void tisp_reg_write(u32 ch, u32 reg, u32 val);
extern void system_reg_write(u32 reg, u32 val);
extern void *private_vmalloc(u32 size);

u32 bcsh_para[4], stLutInfo[4], tparamsP[4], csc_para[4];
u8 cfgMode;

static struct t32_bcsh bo_st;
static struct t32_front_write bo_w[T32_BCSH_MAX_WRITES + 8], bo_w2[T32_BCSH_MAX_WRITES + 8];
static u8 bo_sec2[T32_BCSH_SEC_BYTES];

static void bo_w32(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); }

int bo_tisp_bcsh_init(u32 ch)
{
	u8 *sec = (u8 *)(uintptr_t)tparamsP[ch] + 0xd154;
	const u8 *csc = (const u8 *)(uintptr_t)*(const u32 *)(uintptr_t)csc_para[ch];
	const u8 *lut;
	u32 *ctx;
	u8 *s;
	int n, n2, i, bad;

	ctx = private_vmalloc(24);
	bcsh_para[ch] = (u32)(uintptr_t)ctx;
	ctx[0] = (u32)(uintptr_t)sec;
	ctx[1] = (u32)(uintptr_t)private_vmalloc(24);
	ctx[2] = (u32)(uintptr_t)private_vmalloc(300);
	ctx[3] = (u32)(uintptr_t)private_vmalloc(112);
	ctx[4] = (u32)(uintptr_t)private_vmalloc(144);
	ctx[5] = (u32)(uintptr_t)private_vmalloc(48);
	memcpy(&lut, (const u8 *)(uintptr_t)stLutInfo[ch] + 28, 4);
	memcpy(bo_sec2, sec, sizeof(bo_sec2));
	n = t32_bcsh_start(&bo_st, sec, lut, 320, csc, bo_w);
	if (n < 0)
		return 0;
	memcpy((void *)(uintptr_t)ctx[2], bo_st.cp, sizeof(bo_st.cp));
	memcpy((void *)(uintptr_t)ctx[3], bo_st.m112, sizeof(bo_st.m112));
	memcpy((void *)(uintptr_t)ctx[4], bo_st.ap, sizeof(bo_st.ap));
	memcpy((void *)(uintptr_t)ctx[5], bo_st.p5, sizeof(bo_st.p5));
	s = (u8 *)(uintptr_t)ctx[1];
	bo_w32(s, bo_st.ev_lo);
	bo_w32(s + 4, bo_st.ev_hi);
	bo_w32(s + 8, bo_st.ct);
	bo_w32(s + 12, bo_st.ct_code);
	s[16] = bo_st.ctr_ev;
	s[17] = bo_st.ctr_ct;
	s[18] = bo_st.pend;
	s[19] = bo_st.b19;
	n2 = t32_bcsh_init(bo_sec2, lut, 320, csc, bo_w2);
	bad = n2 != n;
	for (i = 0; i < n && !bad; i++)
		bad = bo_w[i].reg != bo_w2[i].reg || bo_w[i].val != bo_w2[i].val;
	for (i = 0; i < n - 1; i++)
		tisp_reg_write(ch, bo_w[i].reg, bo_w[i].val);
	system_reg_write(bo_w[n - 1].reg, bo_w[n - 1].val);
	if (bad)
		tisp_reg_write(ch, 0xdead0000U, (u32)n2);
	return 0;
}
