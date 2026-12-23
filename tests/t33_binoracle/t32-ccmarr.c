/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, blocks "t32-ccmarr" / "t32-ccmset": tisp_ccm_param_array_get (0x8d128), tisp_ccm_init (0x8ce04)
 * and tisp_ccm_param_array_set (0x8d218) of the vendor tx-isp-t32.ko vs t32_ccm_param_array_get, t32_ccm_start /
 * t32_ccm_init and t32_ccm_param_array_set (driver/t32/tx_isp_t32_ccm.h) with the vendor calling convention
 * (openimp #539).  The vendor runs its own interpolations, parameter refresh and register writer.
 * Vendor state: ccm_para[ch] = context { +0 section, +4 state { ev lo, ev hi, ct, ct code }, +8 parameter
 * block (104 B), +12 the matrix handed out (36 B), +16 API block (40 B) }; stLutInfo[ch] { +6 bytes of the last
 * payload copy (u16), +24 knot payload }; lutMaxSize[ch * 28 + 8] payload capacity; st_tisp_com_par +238 a second
 * copy of the payload bytes.  Ours keeps all of it in one struct t32_ccm: the wrapper loads and stores it.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_ccm.h"

extern void tisp_reg_write(u32 ch, u32 reg, u32 val);
extern void system_reg_write(u32 reg, u32 val);
extern void *private_vmalloc(u32 size);
extern void private_vfree(void *p);

u32 ccm_para[4], stLutInfo[4], lutMaxSize[28], tparamsP[4];
u8 st_tisp_com_par[0x540];
u8 cfgMode;

static struct t32_ccm bo_st;
static struct t32_front_write bo_w[T32_CCM_MAX_WRITES + 8], bo_w2[T32_CCM_MAX_WRITES + 8];

static u32 *ctx_of(u32 ch)
{
	return (u32 *)(uintptr_t)ccm_para[ch];
}

static u8 *lutinfo_of(u32 ch)
{
	return (u8 *)(uintptr_t)stLutInfo[ch];
}

static void load(u32 ch)
{
	u32 *ctx = ctx_of(ch), *state = (u32 *)(uintptr_t)ctx[1];
	u8 *li = lutinfo_of(ch);

	memset(&bo_st, 0, sizeof(bo_st));
	bo_st.sec = (u8 *)(uintptr_t)ctx[0];
	memcpy(bo_st.cp, (void *)(uintptr_t)ctx[2], sizeof(bo_st.cp));
	memcpy(bo_st.mat_out, (void *)(uintptr_t)ctx[3], 36);
	memcpy(t32_ccm_api_blob(&bo_st), (void *)(uintptr_t)ctx[4], 40);
	bo_st.ev_lo = state[0];
	bo_st.ev_hi = state[1];
	bo_st.ct = state[2];
	bo_st.ct_code = state[3];
	memcpy(&bo_st.lut, li + 24, 4);
	memcpy(&bo_st.lut_size, li + 6, 2);
	bo_st.lutbytes = lutMaxSize[ch * 7 + 2];
}

static void store(u32 ch)
{
	u32 *ctx = ctx_of(ch), *state = (u32 *)(uintptr_t)ctx[1];

	memcpy((void *)(uintptr_t)ctx[2], bo_st.cp, sizeof(bo_st.cp));
	memcpy((void *)(uintptr_t)ctx[3], bo_st.mat_out, 36);
	memcpy((void *)(uintptr_t)ctx[4], t32_ccm_api_blob(&bo_st), 40);
	state[0] = bo_st.ev_lo;
	state[1] = bo_st.ev_hi;
	state[2] = bo_st.ct;
	state[3] = bo_st.ct_code;
}

int bo_tisp_ccm_param_array_get(u32 ch, u8 *buf, u32 *len)
{
	load(ch);
	return t32_ccm_param_array_get(&bo_st, buf, len);
}

/* the vendor keeps the payload size twice (stLutInfo +6, st_tisp_com_par +238): ours has one lut_size */
int bo_tisp_ccm_param_array_set(u32 ch, const u8 *buf)
{
	u8 *li = lutinfo_of(ch);
	int n, i;

	load(ch);
	bo_st.lut_alloc = private_vmalloc;
	bo_st.lut_free = private_vfree;
	n = t32_ccm_param_array_set(&bo_st, buf, bo_w);
	store(ch);
	memcpy(li + 24, &bo_st.lut, 4);
	memcpy(li + 6, &bo_st.lut_size, 2);
	memcpy(st_tisp_com_par + 238, &bo_st.lut_size, 2);
	lutMaxSize[ch * 7 + 2] = bo_st.lutbytes;
	for (i = 0; i < n; i++)
		tisp_reg_write(ch, bo_w[i].reg, bo_w[i].val);
	return 0;
}

/*
 * tisp_ccm_init: the vendor allocates the context and its four blocks (20, 104, 36, 16, 40 bytes) and points
 * the section at tparamsP[ch] + 32320; ours gets the section and the payload from its caller and has no
 * allocation, so the wrapper does the five allocations in the vendor's order.  The identification word goes
 * through system_reg_write (no channel) on the vendor side; it is the last entry of our list.
 * t32_ccm_init (the form without a kept state) must give the same list as t32_ccm_start: a difference is
 * reported as an extra write of register 0xdead0000.
 */
int bo_tisp_ccm_init(u32 ch)
{
	u8 *sec = (u8 *)(uintptr_t)tparamsP[ch] + 32320;
	u8 *li = lutinfo_of(ch);
	const u8 *lut;
	u32 *ctx;
	int n, n2, i, bad;

	memset(&bo_st, 0, sizeof(bo_st));	/* the two pad bytes of the API block are 0 in the vendor's ccm_ap */
	ctx = private_vmalloc(20);
	ccm_para[ch] = (u32)(uintptr_t)ctx;
	ctx[2] = (u32)(uintptr_t)private_vmalloc(104);
	ctx[3] = (u32)(uintptr_t)private_vmalloc(36);
	ctx[1] = (u32)(uintptr_t)private_vmalloc(16);
	ctx[4] = (u32)(uintptr_t)private_vmalloc(40);
	ctx[0] = (u32)(uintptr_t)sec;
	memcpy(&lut, li + 24, 4);
	n = t32_ccm_start(&bo_st, sec, lut, lutMaxSize[ch * 7 + 2], bo_w);
	if (n < 0)
		return 0;
	store(ch);
	n2 = t32_ccm_init(sec, lut, lutMaxSize[ch * 7 + 2], bo_w2);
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
