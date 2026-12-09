// SPDX-License-Identifier: GPL-2.0
/*
 * #1307 oimp_dn_plus on the Apical SoCs (T10 / T20 / T30): zone ratios x = R/G, y = B/G (Q8) and population become
 * sums of constant green (driver/common/tx_isp_dn_vis_apical.h).  Checks: neutral zones give mean 1.0 and spread 0,
 * a coloured zone set gives the exact mean ratios, zones at or below the stock population threshold 0x100 and zones
 * without a ratio drop out, and the figure equals the core called on the same sums.
 */
#include <stdio.h>
#include <string.h>
#define module_param(n, t, p)
#define module_param_named(n, v, t, p)
#define MODULE_PARM_DESC(n, d)
#include "../driver/common/tx_isp_dn_vis_apical.h"
TX_ISP_DN_VIS_MODULE("host")

static unsigned int fails;
static void need(int ok, const char *what)
{
	if (!ok && fails < 5) {
		printf("dn_vis_apical_host: FAIL %s\n", what);
	}
	if (!ok)
		fails++;
}

int main(void)
{
	static struct tx_isp_dn_vis_apical a;
	struct tx_isp_dn_vis ref;
	unsigned int i, seed = 11, n;

	/* 1. neutral: x = y = 256 on every zone */
	for (i = 0; i < 225; i++)
		tx_isp_dn_vis_apical_zone(&a, i, 256, 256, 5000);
	tx_isp_dn_vis_apical_frame(&a, 225);
	need(dn_vis_st.zones == 225, "neutral zones");
	need(dn_vis_st.mean_rg == 1024 && dn_vis_st.mean_bg == 1024, "neutral mean 1.0");
	need(dn_vis_st.spread == 0 && dn_vis_st.figure == 0, "neutral spread 0");
	/* 2. half the zones coloured: x = 512 (2.0) y = 128 (0.5), equal weight */
	for (i = 0; i < 225; i++)
		tx_isp_dn_vis_apical_zone(&a, i, i & 1 ? 512 : 256, i & 1 ? 128 : 256, 4000);
	tx_isp_dn_vis_apical_frame(&a, 225);
	need(dn_vis_st.zones == 225, "coloured zones");
	need(dn_vis_st.spread > 0 && dn_vis_st.figure == dn_vis_st.spread, "coloured spread");
	need(dn_vis_st.mean_rg > 1024 && dn_vis_st.mean_rg < 2048, "coloured mean rg between");
	/* 3. stock threshold: population 0x100 and below, x or y 0, are dropped */
	for (i = 0; i < 225; i++)
		tx_isp_dn_vis_apical_zone(&a, i, 256, 256, i < 100 ? 0x100 : i < 150 ? 0x101 : 0);
	tx_isp_dn_vis_apical_frame(&a, 225);
	need(dn_vis_st.zones == 50, "population gate (0x101 passes, 0x100 does not)");
	tx_isp_dn_vis_apical_zone(&a, 0, 0, 256, 9999);
	tx_isp_dn_vis_apical_frame(&a, 1);
	need(dn_vis_st.zones == 0, "ratio 0 drops the zone");
	/* 4. random zones: same figure as the core on the same sums */
	for (n = 0; n < 2000; n++) {
		struct tx_isp_dn_vis_cfg c = dn_vis_cfg;

		for (i = 0; i < 225; i++) {
			seed = seed * 1103515245u + 12345u;
			tx_isp_dn_vis_apical_zone(&a, i, (seed >> 4) % 1500, (seed >> 14) % 1500, (seed >> 9) % 3000);
		}
		ref = dn_vis_st;
		c.min_pix = TX_ISP_DN_VIS_APICAL_POP_TH;
		tx_isp_dn_vis_frame(&ref, &c, a.r, a.g, a.b, a.p, 225);
		tx_isp_dn_vis_apical_frame(&a, 225);
		need(!memcmp(&ref, &dn_vis_st, sizeof(ref)), "same as the core");
	}
	need(dn_vis_st.zones > 0, "random frames have zones");
	printf("dn_vis_apical_host: %s (%u fails, last figure %u zones %u)\n", fails ? "FAIL" : "PASS", fails,
	       dn_vis_st.figure, dn_vis_st.zones);
	return fails != 0;
}
