/* SPDX-License-Identifier: GPL-2.0 */
/*
 * The T33 per-frame AWB (driver/t32/tx_isp_t33_awbalg.h: t33_awb_process_v = the vendor's tisp_awb_process with
 * tisp_awb_long_par_update, tisp_awb_spec_calculate, tisp_t33_awb_long_alogrithm, tisp_awb_ct_detect_simd_3 and
 * tisp_awb_set_gain) built for mipsel as a relocatable object, for tools/ko_emu/diff_t33_awbct.py: Unicorn runs it and
 * the vendor tisp_awb_process of tx-isp-t33.ko on the same blocks (parameter section, run state, history block,
 * ct_detect table, statistics buffers) and compares them after every frame.  The MXU2 instructions of both sides
 * run on tools/ko_emu/mxu2_uc.py.  emu_alloc and system_reg_read stay undefined (the script hooks them).
 * Build: tests/t33_awbct/build_emu.sh <cc> <out.o> [header-dir]
 */
#define TX_ISP_T33
#define T32_MX_USER_ASM
#include <stdint.h>
#include <string.h>
typedef uint64_t u64;
#include "tx_isp_t32_rcfg33.h"
#include "tx_isp_t32_iq.h"
#include "tx_isp_t33_awbalg.h"
#include "tx_isp_t33_awb.h"

extern void *emu_alloc(u32 size);
extern u32 system_reg_read(u32 reg);

static void *e_alloc(void *p, u32 size) { (void)p; return emu_alloc(size); }
static void e_nop(void *p, u32 ch) { (void)p; (void)ch; }
static void e_nop2(void *p, u32 ch, u32 v) { (void)p; (void)ch; (void)v; }
static void e_print(void *p, int ok) { (void)p; (void)ok; }
static const struct t32_awb_init_ops e_ops = { NULL, e_alloc, e_nop, e_nop, e_nop2, e_nop2, e_print };
static u32 e_rd(void *p, u32 reg) { (void)p; return system_reg_read(reg); }

static struct t32_awb_init ai;
static struct t32_awb_ctd ctd;
static struct t33_awbv v;
static struct t33_awb_out out;
static u16 counter;
u32 emu_blk[8];		/* par, st, hw, tbl, awbInfo block, statistics block, buffers, aux */

/* tisp_awb_init's state on the section sec (copied), the blocks the vendor keeps in awbInfo / stAwbStatBuff */
u32 emu_init(const u8 *sec, u32 tgain, u32 ev, u32 mx)
{
	struct t32_stats_write w[T32_AWB_MAX_WRITES];
	u8 *par = emu_alloc(sizeof(struct t32_awb_par));
	u32 *blk, *sb;
	u8 *aux, *bufs;

	memcpy(par, sec, sizeof(struct t32_awb_par));
	if (t32_awb_init(&ai, 0, par, 1920, 1080, 0, &e_ops, w) < 0)
		return 1;
	ai.a.st->hist[0] = ai.a.hw->inv_r;
	ai.a.st->hist[1] = ai.a.hw->inv_b;
	t33_awb_tbl_set(ai.tbl, ai.a.st);
	t33_awb_tgain_update(&ai.a, tgain);
	t33_awb_ev_update(&ai.a, ev);
	blk = emu_alloc(24);
	aux = emu_alloc(0x9c);
	sb = emu_alloc(12);
	bufs = emu_alloc(4 * T33_AWB_STAT_ONE);
	memset(aux, 0, 0x9c);
	t33_awb_aux_fill(par, aux);
	blk[0] = (u32)(uintptr_t)par;
	blk[1] = (u32)(uintptr_t)ai.a.st;
	blk[2] = (u32)(uintptr_t)aux;
	blk[3] = (u32)(uintptr_t)ai.mode;
	blk[4] = (u32)(uintptr_t)ai.a.hw;
	blk[5] = 0;
	sb[0] = 0x06000000;
	sb[1] = (u32)(uintptr_t)bufs;
	sb[2] = 4;
	emu_blk[0] = blk[0]; emu_blk[1] = blk[1]; emu_blk[2] = blk[4]; emu_blk[3] = (u32)(uintptr_t)ai.tbl;
	emu_blk[4] = (u32)(uintptr_t)blk; emu_blk[5] = (u32)(uintptr_t)sb; emu_blk[6] = sb[1]; emu_blk[7] = blk[2];
	memset(&ctd, 0, sizeof(ctd));
	ctd.mx = mx ? T32_AWB_MX_ON : 0;
	v.a = &ai.a;
	v.ctd = &ctd;
	v.rd = e_rd;
	v.rdp = NULL;
	v.ctd_bad = 0;
	counter = 0;
	return 0;
}

/* tisp_awb_process on the statistics buffer num; returns rc | ctd_bad << 8 */
u32 emu_frame(u32 num)
{
	u32 *blk = (u32 *)(uintptr_t)emu_blk[4];
	int r = t33_awb_process_v(&v, ai.tbl, (const u8 *)(uintptr_t)emu_blk[6], num, (u8 *)&blk[5], &counter, &out);

	return (u32)(r & 0xff) | v.ctd_bad << 8;
}

/* #1469: the AWBG words of the last frame (0: 0x6040 R, 1: 0x6044 B, 2: gain_set) */
u32 emu_gain(u32 i)
{
	return i == 0 ? out.gain_r : i == 1 ? out.gain_b : out.gain_set;
}
