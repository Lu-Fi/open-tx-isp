// SPDX-License-Identifier: GPL-2.0
/*
 * openimp #1808 host guard: the live T32 CSC context (t32_csc_ctx_setup +
 * t32_csc_write_reg + the 0xb000 block id, the vendor tisp_csc_init flow)
 * gives the same register writes as the stateless t32_csc_init for every
 * mode 0..5, and the Q16 matrices / range bytes of t32_csc_modes (used by
 * CLM) equal the vendor built-in sets t32_csc_tab.  -DMUT=n breaks one step;
 * check_t32_csc_ctx_1808.sh requires every mutant to fail.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/t32/tx_isp_t32_front.h"

static unsigned int rs = 0x1808u;
static unsigned int rnd(void)
{
	rs = rs * 1103515245u + 12345u;
	return rs >> 8;
}

int main(void)
{
	struct t32_front_write a[T32_FRONT_MAX_WRITES], b[T32_FRONT_MAX_WRITES];
	u8 sec[T32_CSC_BYTES], s[T32_CSC_BYTES], full[40], api[T32_CSC_API_BYTES];
	struct t32_csc_ctx ctx = { s, full, api };
	unsigned int c, i, m, na, nb, bad = 0;

	for (m = 0; m < 6; m++) {
		for (i = 0; i < 9; i++)
			if ((u32)t32_csc_modes[m].m[i] != t32_front_le32(t32_csc_tab[m] + 4 + 4 * i))
				bad++;
		for (i = 0; i < 5; i++)
			if (t32_csc_modes[m].tail[i] != t32_csc_tab[m][41 + i])
				bad++;
	}
	if (bad)
		printf("FAIL t32_csc_modes != t32_csc_tab (%u)\n", bad);
	for (c = 0; c < 6000; c++) {
		for (i = 0; i < sizeof(sec); i++)
			sec[i] = (u8)rnd();
		sec[T32_CSC_SEC_MODE] = (u8)(c % 6);
		na = t32_csc_init(sec, a);
		t32_csc_ctx_setup(&ctx, sec);
#if MUT == 1
		ctx.full[0x1d] ^= 1;
#elif MUT == 2
		ctx.sec[4] ^= 0x40;
		t32_csc_update_para(&ctx);
#elif MUT == 3
		ctx.sec[99] = 2;
		t32_csc_update_para(&ctx);
#endif
		nb = t32_csc_write_reg(&ctx, b);
		b[nb].reg = 0xb000;
		b[nb++].val = T32_FRONT_ID;
		if (na != nb || memcmp(a, b, na * sizeof(a[0]))) {
			if (bad++ < 3)
				printf("FAIL case %u mode %u: %u vs %u writes\n", c, c % 6, na, nb);
		}
	}
	printf("t32_csc_ctx_1808: %s (%u failures)\n", bad ? "FAIL" : "PASS", bad);
	return bad != 0;
}
