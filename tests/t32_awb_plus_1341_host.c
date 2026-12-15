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
#include "../driver/t32/tx_isp_t32_awblong.h"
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
	/* T32 enter_wb: 3 / 4 = 1 / 2 + white-balanced space, 5 = word 0, above 5 ignored, leave restores and clears */
	{
		unsigned int wb = 7;
		u32 r[1024], g[1024], bb[1024], c[1024], wv[1024], wr[1024];

		par.sat_mode = 2;
		on = t32_awb_plus_enter_wb(&par, 3, &save, &wb);
		CHECK(on && par.sat_mode == 1 && wb == 1 && save == 2, "wb 3: min/max in wb space");
		t32_awb_plus_leave_wb(&par, on, save, &wb);
		CHECK(par.sat_mode == 2 && wb == 0, "wb 3: restored");
		on = t32_awb_plus_enter_wb(&par, 4, &save, &wb);
		CHECK(on && par.sat_mode == 2 && wb == 1, "wb 4: min/mean in wb space");
		t32_awb_plus_leave_wb(&par, on, save, &wb);
		on = t32_awb_plus_enter_wb(&par, 5, &save, &wb);
		CHECK(on && par.sat_mode == 0 && wb == 0, "wb 5: weighting off");
		t32_awb_plus_leave_wb(&par, on, save, &wb);
		CHECK(par.sat_mode == 2, "wb 5: restored");
		on = t32_awb_plus_enter_wb(&par, 6, &save, &wb);
		CHECK(!on && par.sat_mode == 2, "wb 6: ignored");
		on = t32_awb_plus_enter_wb(&par, 1, &save, &wb);
		CHECK(on && par.sat_mode == 1 && wb == 0, "wb 1: raw as the vendor");
		t32_awb_plus_leave_wb(&par, on, save, &wb);
		/* a neutral grey at 3000 K on the gc4653 (raw R/G 0.75, B/G 0.32, gains 342 / 801 Q8) with zone sums far above
		 * 2^16: raw min/max ~0.32, white-balanced ~1.0 (no 32-bit wrap) */
		par.fp_shift = 16;
		par.sat_mode = 1;
		memset(r, 0, sizeof(r)); memset(g, 0, sizeof(g)); memset(bb, 0, sizeof(bb)); memset(c, 0, sizeof(c));
		g[0] = 4000000; r[0] = 3000000; bb[0] = 1280000; c[0] = 100;
		t32_awb_sat_weight_wb(&par, r, g, bb, c, wv, 342, 801);
		CHECK(wv[0] > 62000 && wv[0] <= 65536, "wb: grey weight ~1.0 (Q16)");
		t32_awb_sat_weight_wb(&par, r, g, bb, c, wr, 0, 0);
		CHECK(wr[0] > 20000 && wr[0] < 21500, "wb: unity gains = raw min/max 0.32 (64 bit, no wrap)");
		/* the vendor path on the same zone with unity gains wraps (stat * 65536 in 32 bit) */
		{
			u32 one[2] = { 65536, 65536 };

			t32_awb_sat_weight(&par, r, g, bb, c, wr, one);
			CHECK(wr[0] != wv[0], "vendor raw path differs from wb");
		}
	}
	/* T33 enter: 1 .. 4 as the T32 modes (3 / 4 white-balanced), 5 and above = vendor */
	{
		unsigned int wb = 7;

		par.sat_mode = 2;
		on = t33_awb_plus_enter(&par, 0, &save, &wb);
		CHECK(!on && par.sat_mode == 2 && wb == 0, "T33 sel 0: vendor");
		on = t33_awb_plus_enter(&par, 4, &save, &wb);
		CHECK(on && par.sat_mode == 2 && wb == 1, "T33 sel 4: min/mean in wb space");
		t32_awb_plus_leave_wb(&par, on, save, &wb);
		par.sat_mode = 2;
		on = t33_awb_plus_enter(&par, 3, &save, &wb);
		CHECK(on && par.sat_mode == 1 && wb == 1 && save == 2, "T33 sel 3: min/max in wb space");
		t32_awb_plus_leave_wb(&par, on, save, &wb);
		CHECK(par.sat_mode == 2 && wb == 0, "T33 sel 3: restored");
		on = t33_awb_plus_enter(&par, 5, &save, &wb);
		CHECK(!on && par.sat_mode == 2 && wb == 0, "T33 sel 5: T32 only, vendor here");
	}
	if (!fails)
		printf("t32_awb_plus_1341_host: ok\n");
	return fails ? 1 : 0;
}
