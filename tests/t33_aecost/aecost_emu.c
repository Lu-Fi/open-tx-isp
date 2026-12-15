/* SPDX-License-Identifier: GPL-2.0 */
/*
 * The T33 per-frame AE (driver/t32/tx_isp_t33_aealg.h: t33_ae_frame + t33_ae_calc, driven as tests/tx_isp_t33_ae_test.c
 * drives them) built for mipsel with the flags of the kernel build, for tools/ko_emu/prof_t33_ae.py: Unicorn runs
 * a closed AE loop on it and counts the instructions per frame (openimp #1322).  emu_alloc stays undefined (hooked).
 * Build: tests/t33_aecost/build_emu.sh <cc> <out.o> [header-dir]
 */
#define TX_ISP_T33
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
typedef uint64_t u64;
#include "tx_isp_t32_rcfg33.h"
#include "tx_isp_t32_iq.h"
#include "tx_isp_t33_aealg.h"
extern void *emu_alloc(u32 size);
static u32 it_set, ag_set;
static u32 h_rd(u32 ch, u32 reg) { (void)ch; (void)reg; return 0; }
static u32 h_sys(u32 reg) { (void)reg; return 0; }
static u32 h_sensor(u32 off, u32 arg, u8 *info)
{
	if (off == T32_SNS_ALLOC_AGAIN) { t32_wr16(info, 4, arg >> 12); return arg; }
	if (off == T32_SNS_SET_AGAIN) ag_set = arg;
	if (off == T32_AEC_SNS_SET_IT) it_set = arg;
	return 0;
}
static void h_event(u32 ch, const u32 *ev) { (void)ch; (void)ev; }
static void h_warn(u32 line) { (void)line; }
static void h_done(void *d) { (void)d; }
static const struct t32_aec_ops hops = { h_rd, h_sys, h_sensor, h_event, h_warn, h_done, NULL };
static u32 i_div32(u32 sh, u32 a, u32 b) { return t32_aem_div32(sh, a, b); }
static u32 i_mult2_32(u32 sh, u32 a, u32 b) { return t32_aem_mult2_32(sh, a, b); }
static u32 i_mult3_32(u32 sh, u32 a, u32 b, u32 c) { return t32_aem_mult3_32(sh, a, b, c); }
static t32_u64 i_mult2(u32 sh, t32_u64 a, t32_u64 b) { return t32_fixp_mult2(sh, a, b); }
static t32_u64 i_mult3_64(u32 sh, t32_u64 a, t32_u64 b, t32_u64 c) { return t32_aem_mult3_64(sh, a, b, c); }
static u32 i_exp2(u32 v, u32 iq, u32 oq) { return t32_aem_exp2(v, iq, oq); }
static const struct t32_ae_init_ops iops = { i_div32, i_mult2_32, i_mult3_32, i_mult2, i_mult3_64, i_exp2, h_warn };
static struct t32_aec a;
static struct t33_ae_front f;
static u8 S[232], info[64];
u32 emu_out[8];
u32 emu_snap[3];	/* the snapshots t32_aea_long_process copies for the API getters: hist, lum (1052 B), comp (1028 B) */
static void *z(u32 n) { void *p = emu_alloc(n); memset(p, 0, n); return p; }
u32 emu_init(const u8 *sec)
{
	struct t32_stats_write w[8];
	a.b.T = z(T32_AEI_T_BYTES); a.b.ctx = z(T32_AEI_CTX_BYTES); a.b.B = z(T32_AEI_B_BYTES); a.b.R = z(T32_AEI_R_BYTES);
	a.b.D = z(T32_AEI_D_BYTES); a.b.C = z(T32_AEI_C_BYTES);
	a.hist = z(T32_AEC_HIST_BYTES); a.comp = z(T32_AEC_COMP_BYTES); a.lum = z(T32_AEC_HIST_BYTES);
	memcpy(a.b.T, sec, T32_AEI_T_BYTES);
	t32_wr16(S, 0, 1106); t32_wr16(S, 2, 1320); t32_wr32(S, 36, 5 << 16);
	t32_wr32(S, 56, 0x1e0001); t32_wr32(S, 60, 0x10001); t32_wr32(S, 64, 0x1e0001); t32_wr32(S, 68, 1); t32_wr32(S, 72, 1310);
	S[116] = 2; S[117] = 2; S[123] = 1;
	t32_ae_state_tmpl(a.b.R);
	t32_wr32(info, 0, 1920); t32_wr32(info, 4, 1080); t32_wr32(info, 12, 25 << 16 | 1);
	if (t32_ae_ctx_init(0, &a.b, S, info, 1, &iops, w) < 0) return 1;
	a.S = S; a.dcw = 1; a.ops = &hops;
	t32_aec_bind(&a);
	t33_ae_set_start_param(&a, T33_AE_FST_IT, T33_AE_FST_AG, T33_AE_FST_DG, T33_AE_FST_EV);
	t33_ae_zone_sizes(&a);
	emu_snap[0] = (u32)(uintptr_t)a.hist; emu_snap[1] = (u32)(uintptr_t)a.lum; emu_snap[2] = (u32)(uintptr_t)a.comp;
	return 0;
}
u32 emu_frame(const u8 *zb, const u8 *hb, u32 k)
{
	f.zidx = f.hidx = k & 3;
	t33_ae_frame(&a, &f, zb, hb);
	t33_ae_calc(&a, &f, f.zbad, f.hbad);
	emu_out[0] = t32_ld32(a.b.R, 576); emu_out[1] = t32_ld32(a.b.R, 580); emu_out[2] = t32_ld32(a.b.R, 588);
	emu_out[3] = t32_st16(a.b.B, 12366); emu_out[4] = t32_st16(a.b.B, 8570);
	emu_out[5] = t32_ld32(a.b.B, 7616); emu_out[6] = t32_ld32(a.b.B, 7620);
	return f.zbad | f.hbad << 8;
}
