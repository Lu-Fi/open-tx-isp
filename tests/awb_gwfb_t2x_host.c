// SPDX-License-Identifier: GPL-2.0
/*
 * #1133 A on T23 (and the shared T31 adapter used by T21): host check of the T23 call-site macros.
 *  - awb_gw_fallback 0: the no-zone result stays 0 / 0 / 5000 (vendor static point), only detect_fail counts;
 *  - 1: the result is the T31 adapter's gray-world point on the same inputs (bit-equal);
 *  - 2: the result is the mean of the last good detections recorded by T23_AWB_GWFB_OK; invalidate drops it;
 *  - 3: gray world, and hold when no zone has weight.
 * The T21 hook (tx_isp_t21_awb_x.c) feeds the same adapter from the lifted Ct_Detect stack arguments; the offsets
 * are pinned by check_awb_gwfb_t21_t23.sh.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ACCESS_ONCE(x) (*(volatile __typeof__(x) *)&(x))
#include "../driver/t23/tx_isp_t23_awb_x.h"

unsigned int awb_gw_fallback, awb_ev_blend, awb_sat_weight;
struct t31_awb_gwfb_stat t23_awb_gwfb_stats;
struct t31_awb_gwfb_ws t23_awb_gwfb_ws;
struct res { unsigned int rg, bg, ct; };

static int fails;
#define CHECK(c, ...) do { if (!(c)) { if (fails < 10) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } fails++; } } while (0)

int main(void)
{
	static unsigned int ratio[450], pixw[225], rgp[15], bgp[15], ctm[225], wght[225], lut[514];
	const unsigned int q = 10;
	unsigned int i, n, seed = 1, used = 0, held = 0;
	struct res r;

	for (i = 0; i < 15; i++) {
		rgp[i] = 100 + 20 * i;
		bgp[i] = 90 + 22 * i;
	}
	for (i = 0; i < 225; i++) {
		ctm[i] = 150 + (i % 15) * 10 + (i / 15) * 3;
		wght[i] = 1 + i % 8;
	}
	for (i = 0; i < 514; i++)
		lut[i] = i < 100 ? 8 : 6;
	for (n = 0; n < 2000; n++) {
		struct t31_awb_gwfb_ws ref_ws;
		struct t31_awb_gwfb_stat st;
		unsigned int o[2] = { 0, 0 }, ct = 5000, s = 1, mode = n % 4;
		const struct t31_awb_gwfb_in in = { ratio, pixw, rgp, bgp, ctm, wght, lut, q, 1 };
		int ret;

		for (i = 0; i < 225; i++) {
			seed = seed * 1103515245u + 12345u;
			pixw[i] = (seed >> 9) % 5 ? 1 + (seed >> 12) % 1024 : 0;
			ratio[i] = pixw[i] ? (rgp[0] + (seed >> 16) % 300) << q : 0;
			ratio[225 + i] = pixw[i] ? (bgp[0] + (seed >> 3) % 330) << q : 0;
			if (n % 50 == 7)
				pixw[i] = 0;	/* no zone at all */
		}
		/* a good detection first (modes 2 / 3 hold it) */
		r.rg = 200 + n % 50;
		r.bg = 210 + n % 40;
		r.ct = 4000 + n;
		if (n % 25 == 3)
			t31_awb_gwfb_invalidate(&t23_awb_gwfb_ws);
		else
			T23_AWB_GWFB_OK(&r);
		ref_ws = t23_awb_gwfb_ws;
		memset(&st, 0, sizeof(st));
		ret = t31_awb_gwfb_apply(mode, &in, &s, o, &ct, &st, &ref_ws);
		awb_gw_fallback = mode;
		r.rg = r.bg = 0;
		r.ct = 5000;
		memset(&t23_awb_gwfb_stats, 0, sizeof(t23_awb_gwfb_stats));
		T23_AWB_GWFB_FAIL(&r, ratio, pixw, rgp, bgp, ctm, wght, lut, q);
		used += t23_awb_gwfb_stats.used;
		held += t23_awb_gwfb_stats.held;
		CHECK(t23_awb_gwfb_stats.detect_fail == 1, "n=%u detect_fail %u", n, t23_awb_gwfb_stats.detect_fail);
		if (mode == 0 || ret != 1)
			CHECK(r.rg == 0 && r.bg == 0 && r.ct == 5000, "n=%u mode %u: result changed %u %u %u", n, mode, r.rg, r.bg, r.ct);
		else
			CHECK(r.rg == o[0] && r.bg == o[1] && r.ct == ct && !s, "n=%u mode %u: %u/%u/%u vs %u/%u/%u", n, mode,
			      r.rg, r.bg, r.ct, o[0], o[1], ct);
		if (mode == 2 && n % 25 != 3)
			CHECK(ret == 1 && r.rg && r.ct, "n=%u hold missing", n);
		if (mode == 2 && n % 25 == 3)
			CHECK(r.rg == 0 && r.ct == 5000, "n=%u hold after invalidate", n);
		if (n % 50 == 7 && mode == 1)
			CHECK(r.rg == 0 && t23_awb_gwfb_stats.gw_fail == 1, "n=%u no-zone gray world must fail", n);
	}
	CHECK(used > 500 && held > 400, "coverage: gray world %u, hold %u", used, held);
	printf("awb_gwfb_t2x_host: %s (%d fails, 2000 frames, gray world %u, hold %u)\n", fails ? "FAIL" : "PASS", fails, used, held);
	return fails != 0;
}
