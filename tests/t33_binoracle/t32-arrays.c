/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-arrays": the tuning array readers tisp_af_param_array_get (0x3a000),
 * tisp_bcsh_param_array_get (0x7ea78), tisp_lce_param_array_get (0x59004, with the vendor's own
 * tisp_lce_get_show_data and lce_compress_data) and the writer tisp_lce_param_array_set (0x590dc) of the vendor
 * tx-isp-t32.ko vs t32_af_param_array_get (driver/t32/tx_isp_t32_af.h), t32_bcsh_param_array_get
 * (tx_isp_t32_bcsh.h), t32_lce_param_array_get / t32_lce_param_array_set (tx_isp_t32_lcem.h, the two compress
 * helpers from tx_isp_t32_lcehist.h) with the vendor calling convention (openimp #539).
 * Vendor state: af_info[ch] = { +0 block (6432 B), +12 parameters (800 B) }; bcsh_para[ch] = { +0 section
 * (1204 B, knot count +1199) }, knots at stLutInfo[ch] +28; lce_info[ch] = LCE state (word 0 -> parameter
 * section, 712 B), stat_flag = the WDR mode the LCE tables were built for.
 */
#include <stdint.h>
#include <string.h>
#ifndef T32_HOST_U64
#define T32_HOST_U64
typedef uint64_t u64;
#endif
#include "tx_isp_t32_front.h"
#include "tx_isp_t32_af.h"
#include "tx_isp_t32_bcsh.h"
#include "tx_isp_t32_lcehist.h"
#include "tx_isp_t32_lcem.h"

extern void tisp_lce_par_to_used(u32 ch);
extern u32 tisp_lce_curve_init_default(u32 ch);
extern void tisp_lce_gauss_wgt(u32 ch, const u8 *src, u8 *dst, u32 n);
extern void tisp_lce_write_ctrl_reg(u32 ch);

u32 af_info[4], bcsh_para[4], stLutInfo[4];
u8 *lce_info[4];
u8 stat_flag;

int bo_tisp_af_param_array_get(u32 ch, u8 *buf, u32 *len)
{
	struct t32_af_state st;
	u32 i;

	memset(&st, 0, sizeof(st));
	for (i = 0; i < 4; i++)
		st.ctx[i] = (struct t32_af_ctx *)(uintptr_t)af_info[i];
	return t32_af_param_array_get(&st, ch, buf, len);
}

int bo_tisp_bcsh_param_array_get(u32 ch, u8 *buf, u32 *len)
{
	static struct t32_bcsh st;
	const u32 *ctx = (const u32 *)(uintptr_t)bcsh_para[ch];

	st.sec = (u8 *)(uintptr_t)ctx[0];
	memcpy(&st.lut, (const u8 *)(uintptr_t)stLutInfo[ch] + 28, 4);
	return t32_bcsh_param_array_get(&st, buf, len);
}

static void op_part1(const u8 *src, u8 *dst)
{
	t32_lce_compress_data_part_1((const u32 *)(const void *)src, (unsigned short *)(void *)dst);
}

static void op_compress(u32 n, const u8 *src, u8 *dst)
{
	t32_lce_compress_data(n, src, dst);
}

/* filled at run time (no data relocations); only the ops these functions use */
static struct t32_lcem *setup(struct t32_lcem *l, struct t32_lcem_ops *o)
{
	u32 i;

	memset(o, 0, sizeof(*o));
	memset(l, 0, sizeof(*l));
	o->par_to_used = tisp_lce_par_to_used;
	o->curve_init_default = tisp_lce_curve_init_default;
	o->gauss_wgt = tisp_lce_gauss_wgt;
	o->write_ctrl_reg = tisp_lce_write_ctrl_reg;
	o->compress_part1 = op_part1;
	o->compress = op_compress;
	l->ops = o;
	l->wdr_flag = &stat_flag;
	for (i = 0; i < 4; i++)
		l->st[i] = lce_info[i];
	return l;
}

u32 bo_tisp_lce_param_array_get(u32 ch, u8 *out, u32 *len)
{
	struct t32_lcem_ops o;
	struct t32_lcem l;

	return t32_lce_param_array_get(setup(&l, &o), ch, out, len);
}

u32 bo_tisp_lce_param_array_set(u32 ch, const u8 *in)
{
	struct t32_lcem_ops o;
	struct t32_lcem l;

	return t32_lce_param_array_set(setup(&l, &o), ch, in);
}
