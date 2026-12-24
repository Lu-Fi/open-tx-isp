// SPDX-License-Identifier: GPL-2.0
/*
 * openimp #1322 B10-01: the MXU bracket of the LCE soft paths (driver/t32/tx_isp_t32_blkirq.h).  tisp_lce_par
 * (t32_lce_par, the vendor order) calls the ops bracket around both paths; the driver glue takes the real
 * kernel_mxu_begin_partial / kernel_mxu_end only around t32_lce_v4 when its groups run in MXU2 (t32_blk.mx), so the
 * scalar t41 path stays preemptible.  Checked on the glue ops t32_lce_par calls (bracket and both soft paths), mx on / off,
 * ops without MXU hooks: bracket count, depth while each soft path runs, balance.  Exit 0 = ok.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "t32_oracle_env.h"
#include "tx_isp_t32_blkirq.h"

static int depth, begins, ends, fails;
static u32 h_rd(u32 r) { (void)r; return 0; }
static void h_wr(u32 ch, u32 r, u32 v) { (void)ch; (void)r; (void)v; }
static void h_sync(void *p, u32 l) { (void)p; (void)l; }
static u32 h_lock(void) { return 0; }
static void h_unlock(u32 f) { (void)f; }
static void h_ev(u32 ch, const struct t32_event *e) { (void)ch; (void)e; }
static void h_mb(void) { depth++; begins++; }
static void h_me(void) { depth--; ends++; }
static const struct t32_blk_ops ops_mx = { h_rd, h_wr, h_sync, h_lock, h_unlock, h_ev, h_mb, h_me };
static const struct t32_blk_ops ops_nomx = { h_rd, h_wr, h_sync, h_lock, h_unlock, h_ev, NULL, NULL };

int main(void)
{
	static u8 st[0x30000] __attribute__((aligned(16)));
	int sel, mx, o;

	for (o = 0; o < 2; o++)
		for (sel = 0; sel < 2; sel++)
			for (mx = 0; mx < 2; mx++) {
				memset(st, 0, sizeof(st));
				st[T32_LCP_SEL] = (u8)sel;
				t32_blk.ops = o ? &ops_nomx : &ops_mx;
				t32_blk.mx = (u32)mx;
				t32_blk.lce_st[0] = T32O_PTR(st);
				depth = begins = ends = 0;
				/* the bracket ops tisp_lce_par calls are the glue's; they must not reach the kernel bracket */
				t32_blk_lcep_ops.mxu_begin(0);
				if (begins) { printf("FAIL: ops bracket reaches the kernel\n"); fails++; }
				t32_blk_lcep_ops.mxu_end();
				depth = begins = ends = 0;
				if (sel)
					t32_blk_lcep_ops.soft_t41(0, st + T32_LCP_PARAMS, st + T32_LCP_WORK, 0);
				else
					t32_blk_lcep_ops.soft_v4(0, st + T32_LCP_PARAMS, st + T32_LCP_WORK, 0);
				int want = !o && !sel && mx;
				if (begins != want || ends != want || depth) {
					printf("FAIL: ops %d sel %d mx %d: begins %d ends %d depth %d\n", o, sel, mx, begins, ends, depth);
					fails++;
				}
			}
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return fails != 0;
}
