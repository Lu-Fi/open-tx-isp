/* Host test for check_t33_aelist_2181.sh (openimp #2181): minimum EV and SetAeExpList of the T32 / T33 build. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "tx_isp_t32_awb.h"
#include "tx_isp_t32_stats.h"
#include "tx_isp_t32_aemath.h"
#include "tx_isp_t32_aev.h"
static int fails;
#define CHECK(c, m) do { if (!(c)) { fails++; printf("FAIL: %s\n", m); } } while (0)
static t32_u64 div64(u32 sh, t32_u64 a, t32_u64 b) { return (a << sh) / b; }
static void warn(void *p) { *(int *)p += 1; }
#ifdef TX_ISP_T33
#define T33 1
#else
#define T33 0
#endif
int main(void)
{
	static const struct t32_aev_ops ops = { .div32 = t32_aem_div32, .mult2_32 = t32_aem_mult2_32, .div64 = div64,
		.mult2_64 = t32_aem_mult2_64, .mult3_64 = t32_aem_mult3_64 };
	static u8 st[8192], tune[8192], in[320], want[256]; u32 it, c, b, i, j; int warned = 0;
	struct t32_aea_ctx x = { .tune = tune, .st = st };

	/* minimum: 2 lines, gains 1.0 (Q10); a target below it -> the minimum values, "limited" only on the T32 */
	t32_wr32(st, 608, 2); t32_wr32(st, 612, 1024); t32_wr32(st, 620, 1024);
	it = 1000 << 10; c = b = 2048;
	i = t32_aev_core(st, 10, 0, 0, 0, 0, 0, 1024, 0, 1024, &it, &c, &b, &ops);
	CHECK(it == 2 << 10 && c == 1024 && b == 1024, "minimum values");
	CHECK(i == !T33, "minimum EV: limited flag");
	/* a target in the range is not limited on either; one above every gain is */
	it = 1000 << 10; c = b = 16384;
	CHECK(!t32_aev_core(st, 10, 0, 0, 0, 0, 0, 500 << 10, 0, 1024, &it, &c, &b, &ops), "target in range");
	it = 1000 << 10; c = b = 1024;
	CHECK(t32_aev_core(st, 10, 0, 0, 0, 0, 0, 5000 << 10, 0, 1024, &it, &c, &b, &ops) == 1, "target above the maximum");
	/* the exposure list: 16 rows of 20 bytes in, 16 of 16 bytes kept */
	for (i = 0; i < 320; i++) in[i] = (u8)(i * 7 + 1);
	for (i = 0; i < 16; i++) for (j = 0; j < 16; j++) want[16 * i + j] = in[20 * i + j];
	t32_aea_set_exp_list(&x, 0, 0, in, warn, &warned);
	CHECK(t32_ld32(tune, T32_AEA_T_EXPEN) == 0 && st[1285] == T33 && !memcmp(tune + T32_AEA_T_EXPL, want, 256) == T33, "list off");
	st[1285] = 0; t32_aea_set_exp_list(&x, 0, 1, in, warn, &warned);
	CHECK(t32_ld32(tune, T32_AEA_T_EXPEN) == 1 && st[1285] == 1 && !memcmp(tune + T32_AEA_T_EXPL, want, 256), "list on");
	st[1285] = 0; t32_aea_set_exp_list(&x, 2, 1, in, warn, &warned);
	CHECK(warned == 1 && !st[1285], "WDR input refused");
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return !!fails;
}
