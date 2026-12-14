// SPDX-License-Identifier: GPL-2.0
/*
 * T33 tgain / EV gates across a stream restart (Lu-Fi/openimp#1454).
 * Model: the gain blocks are rebuilt at T33_INIT_GAIN at every stream-on and take the AE total gain only when
 * the gate lets event 4 through.  After every stream the blocks must hold the gain of the last AE event.
 * -DOLD_GATE models the vendor gate (tgain_old kept across streams = module parameter tgain_keep=1): must fail
 * with the blocks left at 0x10000, the first stream after the module load included (the make target checks that).
 */
#include <stdint.h>
#include <stdio.h>
typedef uint32_t u32;
typedef uint8_t u8;
#include "tx_isp_t33_evlast.h"

#define INIT_GAIN 0x10000U
#define INIT_EV   0x3e8U

static struct t33_evlast evl = T33_EVLAST_VENDOR_INIT;
static u32 blk_gain, blk_ev[2];
static int fails;

static void stream_on(void)
{
	blk_gain = INIT_GAIN;	/* lib_tisp_init: every block at the first-frame gain / EV */
	blk_ev[0] = INIT_EV;
	blk_ev[1] = 0;
#ifndef OLD_GATE
	t33_evlast_reset(&evl);
#endif
}

static void ev4(u32 gain)
{
	if (t33_evlast_tgain(&evl, gain, 0))
		blk_gain = gain;
}

static void ev6(u32 lo, u32 hi)
{
	if (t33_evlast_ev(&evl, lo, hi)) {
		blk_ev[0] = lo;
		blk_ev[1] = hi;
	}
}

static void expect(const char *what, u32 got, u32 want)
{
	if (got != want) {
		printf("t33_evlast_host: %s: blocks at %#x, AE at %#x\n", what, got, want);
		fails++;
	}
}

int main(void)
{
	int i;

	/* first stream after module load, bright scene: the AE never leaves 1x (tgain 0) */
	stream_on();
	for (i = 0; i < 50; i++)
		ev4(0);
	expect("first stream at 1x", blk_gain, 0);
	/* restart, the previous stream ended on 1x and this one stays there */
	stream_on();
	for (i = 0; i < 50; i++)
		ev4(0);
	expect("restart at the previous stream's gain", blk_gain, 0);
	/* a stream that ends above 1x, then two restarts back at 1x */
	stream_on();
	ev4(0);
	ev4(0xc0f);
	expect("gain step inside a stream", blk_gain, 0xc0f);
	stream_on();
	ev4(0xc0f);
	expect("restart at 0xc0f", blk_gain, 0xc0f);
	stream_on();
	ev4(0);
	expect("restart back at 1x", blk_gain, 0);
	stream_on();
	ev4(0);
	expect("second restart at 1x", blk_gain, 0);
	/* the EV gate likewise */
	stream_on();
	ev6(0x63000, 0);
	stream_on();
	ev6(0x63000, 0);
	expect("restart at the previous stream's EV", blk_ev[0], 0x63000);
	/* inside one stream a repeated value stays a no-op, force passes */
	stream_on();
	ev4(0x400);
	if (t33_evlast_tgain(&evl, 0x400, 0) || !t33_evlast_tgain(&evl, 0x400, 1) || t33_evlast_ev(&evl, 0x63000, 0) != 1 ||
	    t33_evlast_ev(&evl, 0x63000, 0) || !t33_evlast_ev(&evl, 0x63000, 1)) {
		printf("t33_evlast_host: gate inside a stream wrong\n");
		fails++;
	}
	if (!fails)
		printf("t33_evlast_host: ok\n");
	return fails != 0;
}
