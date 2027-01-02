/*
 * openimp #1161: one flicker period held while flicker is seen (driver/common/tx_isp_flicker_hold.h), closed loop with a
 * small AE and detector model against the two fixed stock behaviours (gain mode 0 = short exposure, 1 = always one
 * period).  One period = 450 lines (sc4336p, 25 fps, 50 Hz).  The detector flag comes 45 runs after bands appear (assumed)
 * and goes when they are gone (camera 2027-01-02: flag at 2 ms in 45 of 45, at 10 ms in 0 of 20 readings).
 */
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_flicker_hold.h"

enum { MODE0, MODE1, HOLD };
#define FIRST 450.
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
struct res { double bands, over; struct tx_isp_flicker_hold h; };
struct seg { int n; double need; int lamp; };	/* runs, lines the scene needs, lamp flickers */

static struct res sim(int mode, const struct seg *s, int ns)
{
	struct res r; double it = s[0].need; int i, k, see = 0, n = 0;

	memset(&r, 0, sizeof(r));
	for (i = 0; i < ns; i++) for (k = 0; k < s[i].n; k++, n++) {
		double luma = 50 * it / s[i].need, want = it * (1 + .3 * (50 / luma - 1)), x = it / FIRST; int band;

		if (luma > 200) luma = 200;	/* clipped */
		band = s[i].lamp && (x - (int)(x + .5) > .05 || (int)(x + .5) - x > .05);
		see = band ? see + 1 > 45 ? 45 : see + 1 : 0;
		if (mode == HOLD)
			tx_isp_flicker_hold_step(&r.h, 1, see >= 45, tx_isp_flicker_excess(450, (unsigned)(it + .5), (unsigned)(luma + .5), 50), TX_ISP_FLK_HOLD_ENTER, TX_ISP_FLK_HOLD_WAIT);
		if (want >= FIRST) it = FIRST * (int)(want / FIRST);	/* whole periods, the rest is gain */
		else it = mode == MODE1 || (mode == HOLD && r.h.on) ? FIRST : want;
		r.bands += band; r.over += it > s[i].need ? it / s[i].need - 1 : 0;
	}
	r.bands = r.bands * 100 / n; r.over = r.over * 100 / n;
	return r;
}

int main(void)
{
	static const struct { const char *name; struct seg s[3]; int n; double bmax, omax; int as0; } c[] = {
		{ "needs 8.9 ms, lamp", { { 30000, 400, 1 } }, 1, 2, 14, 0 }, { "needs 7.3 ms, lamp", { { 30000, 330, 1 } }, 1, 2, 38, 0 },
		{ "needs 2.5 ms, lamp", { { 30000, 114, 1 } }, 1, 100, 1, 1 }, { "needs 8.9 ms, no lamp", { { 30000, 400, 0 } }, 1, 0, 1, 1 },
		{ "needs 2.5 ms, daylight", { { 30000, 114, 0 } }, 1, 0, 1, 1 },
		{ "lamp, then daylight", { { 10000, 400, 1 }, { 20000, 400, 0 } }, 2, 2, 8, 0 },
		{ "lamp, scene gets brighter", { { 10000, 400, 1 }, { 20000, 114, 1 } }, 2, 68, 6, 0 },
		{ "lamp, needs 20 ms, then 8.9 ms", { { 3000, 900, 1 }, { 10000, 400, 1 } }, 2, 3, 12, 0 } };
	unsigned i, e;

	for (i = 0; i < sizeof(c) / sizeof(c[0]); i++) {
		struct res a = sim(MODE0, c[i].s, c[i].n), b = sim(MODE1, c[i].s, c[i].n), h = sim(HOLD, c[i].s, c[i].n);

		printf("%-32s bands %% of time / mean overexposure %%: mode 0 %3.0f /%4.0f  mode 1 %3.0f /%4.0f  hold %3.0f /%4.0f  (holds %u looks %u)\n", c[i].name, a.bands, a.over, b.bands, b.over, h.bands, h.over, h.h.holds, h.h.looks);
		CHECK(h.bands <= c[i].bmax && h.over <= c[i].omax, "%s: bands %.1f over %.1f", c[i].name, h.bands, h.over);
		CHECK(!c[i].as0 || (h.bands == a.bands && h.over == a.over), "%s: must equal stock mode 0", c[i].name);
		CHECK(h.bands <= a.bands && h.over <= b.over + 1, "%s: worse than a stock mode", c[i].name);
	}
	for (e = 1; e < 2000000; e += 997) CHECK(tx_isp_flicker_excess(450, e, 50, 50) <= 450 * 256, "excess at %u", e);
	CHECK(tx_isp_flicker_excess(450, 300, 50, 50) == 384 && !tx_isp_flicker_excess(450, 300, 0, 50), "excess value");
	{ struct tx_isp_flicker_hold h; memset(&h, 0, sizeof(h)); h.on = 1; CHECK(tx_isp_flicker_hold_step(&h, 0, 1, 300, 384, 1500) && !h.on, "off must open the hold"); }
	printf("t31_flicker_hold_1161: %s\n", fails ? "FAIL" : "PASS"); return fails != 0;
}
