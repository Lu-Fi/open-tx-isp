// SPDX-License-Identifier: GPL-2.0
/*
 * T33 host guard (openimp #1499): tisp_awb_get_global_statis of the T33 vendor (0x3b5b4) stores the raw halfwords
 * (struct +1104 / +1106 / +1092 / +1094 of the AWB state) as words 0..3, no reciprocal (that is the T32 code);
 * tisp_g_awb_attr word 1 / 2 is the same halfword pair at mode 0, so the proc print "AWBGlobal" equals
 * "AWBWeightedRgain / Bgain" as on the vendor.  Frozen values: the box record 114 / 131 / 129 / 132.
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "t32_oracle/t32_oracle_env.h"
#include "tx_isp_t32_stats.h"

u64 t32o_call(t32o_fn fn, u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) { (void)fn; (void)a0; (void)a1; (void)a2; (void)a3; (void)a4; return 0; }

int main(void)
{
	static u8 sec[0x20000], tune[4096];
	struct t32_awb_ctx c = { .tune = tune, .sec = sec };
	u32 out[4], a[19];
	int bad = 0;

	sec[T32_AWB_SEC_B0] = 114; sec[T32_AWB_SEC_B1] = 131 & 0xff;
	sec[T32_AWB_SEC_B0 + 1] = 0; sec[T32_AWB_SEC_B1 + 1] = 0;
	sec[T32_AWB_SEC_A0] = 129; sec[T32_AWB_SEC_A1] = 132;
	sec[T32_AWB_SEC_MODE] = 0;
	t32_awb_get_global_statis(&c, out);
	t32_awb_get_attr(&c, a);
	if (out[0] != 114 || out[1] != 131 || out[2] != 129 || out[3] != 132) { printf("global %u %u %u %u\n", out[0], out[1], out[2], out[3]); bad = 1; }
	if (out[0] != a[1] || out[1] != a[2]) { printf("global != attr gains\n"); bad = 1; }
	printf("t33_awb_proc_1499: %s\n", bad ? "FAIL" : "OK");
	return bad;
}
