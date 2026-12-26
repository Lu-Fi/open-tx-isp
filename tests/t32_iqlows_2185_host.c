/* Host test for check_t32_iqlows_2185.sh (openimp #2185): failed allocations, LSC grid fallback, gamma mode 0. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint32_t u32;
#include "t32/tx_isp_t32_lsc.h"
#include "t32/tx_isp_t32_defogcw.h"
#include "t32/tx_isp_t32_api_stat.h"
#include "common/tx_isp_gamma_plus.h"
static int fails, no_mem;
#define CHECK(c, m) do { if (!(c)) { fails++; printf("FAIL: %s\n", m); } } while (0)
static void *vm(u32 n) { return no_mem ? NULL : calloc(1, n); }
static void vf(void *p) { free(p); }
static int h2(u32 ch, const u8 *b) { return 0; }
int main(void)
{
	static const struct t32_defog_cw_ops cw = { .vmalloc = vm, .vfree = vf };
	static const struct t32_api_stat_ops st = { .vmalloc = vm, .vfree = vf, .ae_set_hist_bin = h2, .gsm_api_set = h2,
		.awb_set_statis_location = h2, .af_api_set_attr = h2 };
	static u8 o[5][4096], attr[4096], cfg[72], sec[T32_LSC_BLOCK_BYTES], want[4096];
	u8 *const out[5] = { o[0], o[1], o[2], o[3], o[4] }, *vbuf[1] = { NULL };
	u16 t24[24], t31[31]; u32 vsize[1] = { 0 }; struct t32_lsc s; struct tx_isp_gamma_plus g;
	unsigned int knot[TX_ISP_GAMMA_PLUS_KNOTS], str[TX_ISP_GAMMA_PLUS_KNOTS]; int i;

	/* defog weights: no memory -> -1 every time; with memory the result is that of a first call */
	no_mem = 1;
	CHECK(t32_defog_count_weight35abc(0, 80, 135, 128, t24, t31, out, vbuf, vsize, &cw) == -1, "defog, no memory");
	CHECK(!vbuf[0] && !vsize[0], "defog: size of a buffer that does not exist");
	if (!vsize[0])
		CHECK(t32_defog_count_weight35abc(0, 80, 135, 128, t24, t31, out, vbuf, vsize, &cw) == -1, "defog, no memory twice");
	no_mem = 0;
	if (!vsize[0])
		CHECK(!t32_defog_count_weight35abc(0, 80, 135, 128, t24, t31, out, vbuf, vsize, &cw) && vbuf[0], "defog, memory back");
	/* statistics configuration without memory: -1, attributes untouched */
	cfg[0] = 1; memset(attr, 0x5a, sizeof(attr)); memcpy(want, attr, sizeof(attr));
	no_mem = 1;
	CHECK(t32_s_statis_config_attr(&st, attr, 0, cfg) == -1 && !memcmp(attr, want, sizeof(attr)), "statistics config, no memory");
	no_mem = 0;
	CHECK(!t32_s_statis_config_attr(&st, attr, 0, cfg), "statistics config");
	/* LSC: 32 x 32 cells on 2560 x 1440 do not fit -> 80 x 80, as the vendor; a fitting grid stays; 0 is refused */
	sec[66] = sec[67] = 32;
	CHECK(!t32_lsc_grid(sec, &s, 2560, 1440) && sec[66] == 80 && sec[67] == 80 && s.rows == 10 && s.cols == 17, "LSC fallback");
	if (fails) printf("  %u x %u cells %u\n", s.rows, s.cols, s.cells);
	sec[66] = 64; sec[67] = 72;
	CHECK(!t32_lsc_grid(sec, &s, 2560, 1440) && sec[66] == 64 && sec[67] == 72, "LSC grid that fits");
	sec[66] = 0;
	CHECK(t32_lsc_grid(sec, &s, 2560, 1440) && !sec[66], "LSC zero cells");
	/* gamma: a user curve stops the law, mode 0 lets it run again */
	memset(&g, 0, sizeof(g));
	for (i = 0; i < TX_ISP_GAMMA_PLUS_KNOTS; i++) { knot[i] = 100 * (i + 1); str[i] = 100; }
	CHECK(tx_isp_gamma_plus_ev(&g, knot, str, 400 << 10, 0) == 1 && g.cur == 100, "gamma law");
	tx_isp_gamma_plus_fix(&g);
	CHECK(!tx_isp_gamma_plus_ev(&g, knot, str, 500 << 10, 0) && g.cur == 255, "user curve");
	tx_isp_gamma_plus_resume(&g);
	CHECK(g.cur == 255 && tx_isp_gamma_plus_ev(&g, knot, str, 500 << 10, 0) == 1 && g.cur == 100, "mode 0: the law runs again");
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return !!fails;
}
