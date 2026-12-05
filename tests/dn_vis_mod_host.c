// SPDX-License-Identifier: GPL-2.0
/*
 * #1162 oimp_dn_plus on T21 / T23: the shared parameter block (driver/common/tx_isp_dn_vis_mod.h) gives the same
 * figure as the core called the T31 way (min_pix raised to the stock pixel threshold), and its defaults are the T31
 * ones (min_g 4, sat_g 250, no IR point).  Hooks and names: check_dn_vis_t2x.sh.
 */
#include <stdio.h>
#include <string.h>
#define module_param(n, t, p)
#define module_param_named(n, v, t, p)
#define MODULE_PARM_DESC(n, d)
#include "../driver/common/tx_isp_dn_vis_mod.h"
TX_ISP_DN_VIS_MODULE("host")

int main(void)
{
	static unsigned int r[225], g[225], b[225], p[225];
	struct tx_isp_dn_vis ref;
	unsigned int n, i, seed = 7, fails = 0, th;

	memset(&ref, 0, sizeof(ref));
	if (dn_vis || dn_vis_cfg.min_pix || dn_vis_cfg.min_g != 4 || dn_vis_cfg.sat_g != 250 || dn_vis_cfg.ir_rg || dn_vis_cfg.ir_bg)
		fails++;
	for (n = 0; n < 3000; n++) {
		struct tx_isp_dn_vis_cfg c;

		th = n % 3 ? 20 : 0;
		for (i = 0; i < 225; i++) {
			seed = seed * 1103515245u + 12345u;
			p[i] = (seed >> 8) % 600;
			g[i] = p[i] * ((seed >> 4) % 256);
			r[i] = p[i] * ((seed >> 12) % 256);
			b[i] = p[i] * ((seed >> 20) % 256);
		}
		if (n == 1500) {
			dn_vis_cfg.ir_rg = 900;
			dn_vis_cfg.ir_bg = 1100;
		}
		c = dn_vis_cfg;
		if (c.min_pix < th)
			c.min_pix = th;
		tx_isp_dn_vis_frame(&ref, &c, r, g, b, p, 225);
		tx_isp_dn_vis_mod_frame(r, g, b, p, th, 225);
		if (memcmp(&ref, &dn_vis_st, sizeof(ref)))
			fails++;
	}
	if (!dn_vis_st.zones || !dn_vis_st.figure)
		fails++;
	printf("dn_vis_mod_host: %s (%u fails, 3000 frames, last figure %u zones %u)\n", fails ? "FAIL" : "PASS", fails,
	       dn_vis_st.figure, dn_vis_st.zones);
	return fails != 0;
}
