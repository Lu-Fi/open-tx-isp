/* openimp #1341: oimp_awb_plus awb_sat_weight on T32 / T33 (driver/t32/tx_isp_t32_awb_plus.h): default 0 touches
 * nothing, 1 / 2 patch par->sat_mode for one frame and restore it; the vendor sat_weight (t32_awb_sat_weight) gives
 * the min/max (1) and the min/mean (2) weights for the patched word. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
#include "../driver/t32/tx_isp_t32_awb_plus.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)

int main(void)
{
	static struct t32_awb_par par;
	u32 a[1024], b[1024], lim[1024], ref[1024], w1[1024], w2[1024], gain[2] = { 1024, 1024 };
	u16 save = 0xffff;
	int on, i;

	memset(&par, 0, sizeof(par));
	par.sat_mode = 7;
	par.fp_shift = 10;
	par.zones_h = par.zones_w = 1;
	par.sat_thr = 10;
	for (i = 0; i < 1024; i++)
		a[i] = b[i] = lim[i] = ref[i] = 0;
	a[0] = 600; b[0] = 400; lim[0] = 500; ref[0] = 100;

	on = t32_awb_plus_enter(&par, 0, &save);
	CHECK(!on && par.sat_mode == 7 && save == 0xffff, "sel 0: vendor, nothing touched");
	t32_awb_plus_leave(&par, on, save);
	CHECK(par.sat_mode == 7, "sel 0: leave keeps the bin word");
	on = t32_awb_plus_enter(&par, 3, &save);
	CHECK(!on && par.sat_mode == 7, "sel above 2: ignored");
	on = t32_awb_plus_enter(&par, 1, &save);
	CHECK(on && par.sat_mode == 1 && save == 7, "sel 1: patched, bin word saved");
	t32_awb_sat_weight(&par, a, lim, b, ref, w1, gain);
	t32_awb_plus_leave(&par, on, save);
	CHECK(par.sat_mode == 7, "sel 1: bin word restored");
	on = t32_awb_plus_enter(&par, 2, &save);
	CHECK(on && par.sat_mode == 2, "sel 2: patched");
	t32_awb_sat_weight(&par, a, lim, b, ref, w2, gain);
	t32_awb_plus_leave(&par, on, save);
	CHECK(par.sat_mode == 7, "sel 2: bin word restored");
	/* p = 600, q = 400, lim 500 -> s = 400; max 600 -> 400 * 1024 / 600 = 682; mean (600 + 400 + 500) / 3 = 500 -> 819 */
	CHECK(w1[0] == 682, "min/max weight 682");
	CHECK(w2[0] == 819, "min/mean weight 819");
	if (!fails)
		printf("t32_awb_plus_1341_host: ok\n");
	return fails ? 1 : 0;
}
