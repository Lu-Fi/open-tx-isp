// SPDX-License-Identifier: MIT
/*
 * oimp_awb_plus on the Apical SoCs (T10 / T20 / T30, openimp #1133): driver/common/tx_isp_awb_apical.h.
 *  1. awb_sat_weight 0 returns the vendor weight; 1 / 2: a grey zone (m = 0x100) keeps it, a saturated zone loses
 *     weight, a counted zone never drops to 0, the factor equals the T32 leaf tx_isp_awb_satw_zone.
 *  2. awb_gw_fallback: bit 0 off = no point; the gray-world point equals the shared T41 gray-world leaf
 *     (tx_isp_awb_gw_mean, first pass, in-window zones 4x) on the same zones within 1 LSB; no zone = failed.
 */
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_awb_apical.h"
#include "../driver/common/tx_isp_awb_grayworld.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static unsigned int rnd(void)
{
	static unsigned int s = 0x1133;
	s = s * 1103515245u + 12345u;
	return s >> 1;
}

int main(void)
{
	static const unsigned int unit[2] = { 0x100, 0x100 };
	static unsigned int lut[514];
	struct tx_isp_awb_apical_gw g;
	unsigned int i, it, mode;

	/* 1. saturation weight */
	for (it = 0; it < 200000; it++) {
		unsigned int w = rnd() & 0xfffff, mr = 0x20 + (rnd() & 0x7ff), mb = 0x20 + (rnd() & 0x7ff);

		CHECK(tx_isp_awb_apical_satw(0, w, mr, mb) == w, "mode 0 changed the weight");
		for (mode = 1; mode <= 2; mode++) {
			unsigned int s = tx_isp_awb_apical_satw(mode, w, mr, mb);
			unsigned int f = tx_isp_awb_satw_zone(mode, 8, 0, (0xffffU + mr / 2) / mr, (0xffffU + mb / 2) / mb, 0x100, 1, unit);
			unsigned int e;

			if (f > 0x100)
				f = 0x100;
			e = (w * f + 0x80) >> 8;
			if (!e && w)
				e = 1;
			CHECK(s == e, "mode %u: %u != leaf %u", mode, s, e);
			CHECK(s <= w || w == 0, "mode %u: weight grew", mode);
		}
	}
	CHECK(tx_isp_awb_apical_satw(1, 1000, 0x100, 0x100) == 1000, "grey zone lost weight");
	CHECK(tx_isp_awb_apical_satw(1, 1000, 0x40, 0x400) < 300, "saturated zone kept weight (%u)",
	      tx_isp_awb_apical_satw(1, 1000, 0x40, 0x400));
	CHECK(tx_isp_awb_apical_satw(2, 60, 0x20, 0xffff) >= 1, "counted zone dropped");

	/* 2. gray world */
	for (i = 0; i < 514; i++)
		lut[i] = 256;
	for (it = 0; it < 20000; it++) {
		struct tx_isp_awb_gw_cfg c;
		unsigned int red[225], blue[225], spat[225], scr[225], out[2], failed = 1, rg = 7, bg = 7;
		unsigned int lo_r = 0x80 + (rnd() & 0x7f), hi_r = lo_r + 0x80 + (rnd() & 0x1ff);
		unsigned int lo_b = 0x80 + (rnd() & 0x7f), hi_b = lo_b + 0x80 + (rnd() & 0x1ff);
		int r;

		tx_isp_awb_apical_gw_begin(&g);
		for (i = 0; i < 225; i++) {
			unsigned int mr = rnd() % 5 ? 0x40 + (rnd() & 0x3ff) : 0, mb = mr ? 0x40 + (rnd() & 0x3ff) : 0;
			int in = mr >= lo_r && mr <= hi_r && mb >= lo_b && mb <= hi_b;

			tx_isp_awb_apical_gw_zone(&g, mr, mb, in);
			red[i] = mr << 4;
			blue[i] = mb << 4;
			spat[i] = mr ? 1 : 0;
		}
		memset(&c, 0, sizeof(c));
		c.rows = c.cols = 15;
		c.precision = 8;
		c.fraction = 4;
		c.win_r[0] = lo_r; c.win_r[1] = hi_r;
		c.win_b[0] = lo_b; c.win_b[1] = hi_b;
		c.lut = lut;
		r = tx_isp_awb_gw_mean(&c, red, blue, spat, scr, out, &failed);
		CHECK(!tx_isp_awb_apical_gw_point(2, &g, &rg, &bg) && rg == 7, "bit 0 off produced a point");
		if (r == 0 && !failed) {
			CHECK(tx_isp_awb_apical_gw_point(1, &g, &rg, &bg) == 1, "no gray-world point");
			CHECK((rg > out[0] >> 4 ? rg - (out[0] >> 4) : (out[0] >> 4) - rg) <= 1 &&
			      (bg > out[1] >> 4 ? bg - (out[1] >> 4) : (out[1] >> 4) - bg) <= 1,
			      "gray world %u/%u vs leaf %u/%u", rg, bg, out[0] >> 4, out[1] >> 4);
		}
	}
	tx_isp_awb_apical_gw_begin(&g);
	{
		unsigned int rg = 7, bg = 7, f0 = g.failed;

		CHECK(!tx_isp_awb_apical_gw_point(3, &g, &rg, &bg) && rg == 7 && g.failed == f0 + 1, "empty frame");
	}
	if (fails) {
		printf("awb_apical_host: %d FAIL\n", fails);
		return 1;
	}
	printf("awb_apical_host: OK\n");
	return 0;
}
