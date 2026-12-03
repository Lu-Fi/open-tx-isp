/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_flicker_plus adapter logic (openimp #1161, driver/common/tx_isp_flicker.h): off leaves no trace, parameter
 * clamps, the published flag, the AUTO latch and the lifted-AE gain-mode word (T21 / T23).  The detector itself is
 * proven against the T41 vendor translation by flicker_plus_oracle.sh.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_flicker.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static struct tx_isp_flicker f;
static uint32_t zones[225];

/* rolling 100 Hz bands at 15 fps (moving), 5 % depth: zone means 0..765 */
static void band_frame(int fr)
{
	int r, c;

	for (r = 0; r < 15; r++)
		for (c = 0; c < 15; c++) {
			/* phase advance 2/3 cycle per frame, 0.4 cycle per zone row */
			int ph = (fr * 240 + r * 144) % 360;
			int s = ph < 90 ? 10 : ph < 180 ? 0 : ph < 270 ? -10 : 0;

			zones[r * 15 + c] = (uint32_t)(300 + s + c);
		}
}

int main(void)
{
	uint32_t para[4] = TX_ISP_FLK_PARA_INIT, d[3] = { 1, 1, 20 }, saved = 0;
	int i, ovr, ever = 0;

	/* off: nothing runs, the gate is closed */
	memset(&f, 0x5a, sizeof(f));
	f.on = 0;
	tx_isp_flicker_frame(&f, para, zones, 225, 0, 100);
	CHECK(f.info[0] == 0x5a5a5a5aU && f.on == 0 && f.latch == 0, "off touched the block");
	CHECK(!tx_isp_flicker_auto_short(&f, 1), "AUTO open while the detector is off");
	CHECK(!tx_isp_flicker_auto_pre(&f, 1, d, &saved) && d[1] == 1, "gain word changed while off");

	/* on: a fresh block, wrong grid is skipped */
	tx_isp_flicker_frame(&f, para, zones, 224, 1, 100);
	CHECK(f.on == 1 && f.info[0] == 0 && f.skips == 0x5a5a5a5aU + 1, "enable did not clear / skip");
	CHECK(tx_isp_flicker_auto_short(&f, 1) && !tx_isp_flicker_auto_short(&f, 0), "gate on a clean scene");

	/* clamps: n 0 -> 1, hist 99 -> 10 (no division by zero, no stack read) */
	{
		uint32_t bad[4] = { 20, 30, 0, 99 };

		for (i = 0; i < 30; i++)
			tx_isp_flicker_frame(&f, bad, zones, 225, 1, 100);
		CHECK(f.runs == 30, "clamped runs %u", f.runs);
	}

	/* flicker: the flag rises, AUTO closes and stays closed for the hold */
	memset(&f, 0, sizeof(f));
	for (i = 0; i < 200; i++) {
		band_frame(i);
		tx_isp_flicker_frame(&f, para, zones, 225, 1, 100);
		ever |= f.flag != 0;
		if (f.flag)
			CHECK(f.latch == 100 && !tx_isp_flicker_auto_short(&f, 1), "flag without latch");
	}
	CHECK(ever && f.raised >= 1, "moving bands never flagged (figure %u)", f.figure);
	/* the flag is published in phase 9 only and survives the cycle clear (the counter itself restarts at 1 there) */
	band_frame(200);
	tx_isp_flicker_frame(&f, para, zones, 225, 1, 100);
	CHECK(f.flag && f.info[TX_ISP_FLK_FLAG] == 0, "published flag vs cleared block word (cnt %u)", f.info[0]);
	/* steady scene: the flag falls after the debounce, the latch counts down, then AUTO opens again */
	for (i = 0; i < 300; i++) {
		int c;

		for (c = 0; c < 225; c++)
			zones[c] = 300 + c % 15;
		tx_isp_flicker_frame(&f, para, zones, 225, 1, 100);
	}
	CHECK(!f.flag && !f.latch && tx_isp_flicker_auto_short(&f, 1), "AUTO did not reopen (flag %u latch %u)", f.flag,
	      f.latch);

	/* lifted AE word: gain mode 1 -> 0 for the run, back afterwards; a reload during the run wins */
	ovr = tx_isp_flicker_auto_pre(&f, 1, d, &saved);
	CHECK(ovr && d[1] == 0 && saved == 1, "pre");
	tx_isp_flicker_auto_post(ovr, d, saved);
	CHECK(d[1] == 1, "post restore");
	ovr = tx_isp_flicker_auto_pre(&f, 1, d, &saved);
	d[1] = 2;	/* bin reload inside the run */
	tx_isp_flicker_auto_post(ovr, d, saved);
	CHECK(d[1] == 2, "post overwrote a reload");
	d[1] = 0;
	CHECK(!tx_isp_flicker_auto_pre(&f, 1, d, &saved), "bin gain mode 0 needs no override");
	d[1] = 1;
	CHECK(!tx_isp_flicker_auto_pre(&f, 0, d, &saved) && d[1] == 1, "AUTO off changed the word");
	f.flag = 1;
	CHECK(!tx_isp_flicker_auto_pre(&f, 1, d, &saved) && d[1] == 1, "flicker flagged but word changed");

	/* review 2 F2: blind frame rates (frame rate divides 2 x mains) */
	{
		static const unsigned int bl[][3] = { { 50, 25, 1 }, { 50, 20, 1 }, { 50, 10, 1 }, { 60, 30, 1 }, { 60, 15, 1 },
						      { 60, 24, 1 }, { 60, 20, 1 }, { 60, 30000, 1001 } };
		static const unsigned int ok[][3] = { { 50, 15, 1 }, { 50, 30, 1 }, { 50, 24, 1 }, { 60, 25, 1 }, { 50, 12, 1 },
						      { 0, 25, 1 }, { 50, 0, 1 }, { 50, 25, 0 } };
		unsigned int k;

		for (k = 0; k < sizeof(bl) / sizeof(bl[0]); k++)
			CHECK(tx_isp_flicker_blind(bl[k][0], bl[k][1], bl[k][2]) == 1, "blind %u Hz %u/%u", bl[k][0], bl[k][1], bl[k][2]);
		for (k = 0; k < sizeof(ok) / sizeof(ok[0]); k++)
			CHECK(tx_isp_flicker_blind(ok[k][0], ok[k][1], ok[k][2]) == 0, "not blind %u Hz %u/%u", ok[k][0], ok[k][1], ok[k][2]);
	}
	printf("flicker_plus_host: %s\n", fails ? "FAIL" : "PASS");
	return fails != 0;
}
