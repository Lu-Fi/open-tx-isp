/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-clmcsc": the CLM side of tisp_set_csc_attr in the vendor tx-isp-t32.ko
 * (T32_OEM_KO) vs driver/t32/tx_isp_t32_clm.h (openimp #1808): tisp_clm_write_csc_para 0x890a8,
 * tisp_clm_write_reg 0x89e6c and tisp_clm_refresh_by_csc 0x8aec4 (tisp_csc_api_get on csc_para, then
 * write_csc_para, calc_para_refresh, write_reg), modes 0..7 incl. mode 6 (the user matrix: limits by signed
 * division, c == 1.0 excluded: beyond vendor, tests/t32_clm_mode6_1808.c).
 * clm_info[ch] in the vendor layout: +0 section 20 pointer, +4 mode word, +8 RGB -> YCbCr matrix (nine s32),
 * +52 YCbCr -> RGB matrix, +3252 / +3254 ratio 0 / 1, +3256 / +3258 shift 0 / 1 (u16).  Register stores go
 * through tisp_reg_write (recorded as calls, in order).  The _img wrappers:
 * tisp_csc_api_get of the stock of the camera (71bfc866, t32_csc_api_image_get; block t32-clmcsc71).
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_front.h"
#include "tx_isp_t32_clm.h"

u8 *clm_info[4];
u8 *csc_para[4];
u8 cfgMode;
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);

static struct t32_front_write bo_w[64];
static struct t32_clm_ctx bo_ctx;
static int bo_m1[9];

static u8 *bo_ptr(const u8 *p)
{
	return (u8 *)(uintptr_t)t32_front_le32(p);
}

static void bo_flush(u32 ch, unsigned int n)
{
	unsigned int i;

	for (i = 0; i < n; i++)
		tisp_reg_write(ch, bo_w[i].reg, bo_w[i].val);
}

/* the vendor state -> ours */
static void bo_load(const u8 *v)
{
	unsigned int i;

	bo_ctx.sec = bo_ptr(v);
	bo_ctx.mode = t32_front_le32(v + 4);
	for (i = 0; i < 9; i++) {
		bo_m1[i] = (int)t32_front_le32(v + 8 + 4 * i);
		bo_ctx.csc[i] = (int)t32_front_le32(v + 52 + 4 * i);
	}
	bo_ctx.ratio[0] = t32_tp_le16(v + 3252);
	bo_ctx.ratio[1] = t32_tp_le16(v + 3254);
	bo_ctx.shift[0] = t32_tp_le16(v + 3256);
	bo_ctx.shift[1] = t32_tp_le16(v + 3258);
}

static void bo_p16(u8 *p, u32 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
}

void bo_tisp_clm_write_csc_para(u32 ch)
{
	unsigned int n = 0;

	bo_load(clm_info[ch & 0xff]);
	t32_clm_csc_para(&bo_ctx, bo_m1, bo_w, &n);
	bo_flush(ch, n);
}

void bo_tisp_clm_write_reg(u32 ch)
{
	unsigned int n = 0;

	bo_load(clm_info[ch & 0xff]);
	t32_clm_regs(&bo_ctx, bo_m1, bo_w, &n);
	bo_flush(ch, n);
}

/* ratio / shift back into the vendor layout, then the register writes */
static int bo_store(u32 ch, u8 *v, unsigned int n)
{
	bo_p16(v + 3252, bo_ctx.ratio[0]);
	bo_p16(v + 3254, bo_ctx.ratio[1]);
	bo_p16(v + 3256, bo_ctx.shift[0]);
	bo_p16(v + 3258, bo_ctx.shift[1]);
	bo_flush(ch, n);
	return 0;
}

/* this module: tisp_csc_api_get answers from the section until the first api_set (t32_csc_api_get) */
int bo_tisp_clm_refresh_by_csc(u32 ch)
{
	u8 *v = clm_info[ch & 0xff];
	unsigned int n = 0;

	t32_csc_api_get((const struct t32_csc_ctx *)csc_para[ch & 0xff], v + 4);
	bo_load(v);
	t32_clm_refresh_by_csc(&bo_ctx, v + 4, bo_m1, bo_w, &n);
	return bo_store(ch, v, n);
}

/* the stock of the camera (block t32-clmcsc71): tisp_csc_api_get = the API image (t32_csc_api_image_get) */
int bo_tisp_clm_refresh_by_csc_img(u32 ch)
{
	u8 *v = clm_info[ch & 0xff];
	unsigned int n = 0;

	t32_csc_api_image_get((const struct t32_csc_ctx *)csc_para[ch & 0xff], v + 4);
	bo_load(v);
	t32_clm_refresh_by_csc(&bo_ctx, v + 4, bo_m1, bo_w, &n);
	return bo_store(ch, v, n);
}

int bo_tisp_csc_api_get_img(u32 ch, u8 *out)
{
	return t32_csc_api_image_get((const struct t32_csc_ctx *)csc_para[ch & 0xff], out);
}
