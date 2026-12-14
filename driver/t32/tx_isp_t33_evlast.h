/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33: the "last value" gates of tisp_long_tgain_update / tisp_long_ev_update (vendor tgain_old / ev_last).
 *
 * The vendor keeps tgain_old across streams (tx-isp-t33.ko 3028d4ac: tisp_long_tgain_update 0x25558 returns when
 * tgain_old[ch] == gain and force is 0; its only store is 0x25700, lib_tisp_init does not touch it) while
 * lib_tisp_init rebuilds every gain block at the first-frame gain (fstframe_defaultp word 2 = 0x10000, the 2x
 * parameters).  A stream that starts and stays on the total gain the previous stream ended on (bright scene:
 * 0 = 1x) then never refreshes its blocks: DPC / BLC / DMSC / MDNS / YSP / CDNS / YDNS / SDNS / RDNS / AWB keep
 * the 2x parameters, a stream whose previous one ended elsewhere gets the 1x ones (two pictures of one scene,
 * openimp #1454).  Beyond vendor: the gates are invalidated when the blocks are rebuilt, so the first AE event of
 * a stream always reaches the blocks.  Module parameter tgain_keep=1 keeps the vendor gate (no reset).
 */
#ifndef TX_ISP_T33_EVLAST_H
#define TX_ISP_T33_EVLAST_H

struct t33_evlast {
	u32 tgain, ev[2];
	u8 tgain_seen, ev_seen;	/* 0 after the blocks were rebuilt: nothing they hold came from an AE event */
};

/* the vendor .bss start: tgain_old = 0 and ev_last = 0 count as seen */
#define T33_EVLAST_VENDOR_INIT	{ 0, { 0, 0 }, 1, 1 }

/* the blocks were rebuilt at their init values (stream-on) */
static inline void t33_evlast_reset(struct t33_evlast *s)
{
	s->tgain_seen = 0;
	s->ev_seen = 0;
}

/* event 4: true when the blocks must take this total gain; records it */
static inline int t33_evlast_tgain(struct t33_evlast *s, u32 gain, u32 force)
{
	if (s->tgain_seen && s->tgain == gain && !force)
		return 0;
	s->tgain = gain;
	s->tgain_seen = 1;
	return 1;
}

/* event 6: true when the blocks must take this EV; records it */
static inline int t33_evlast_ev(struct t33_evlast *s, u32 lo, u32 hi)
{
	if (s->ev_seen && s->ev[0] == lo && s->ev[1] == hi)
		return 0;
	s->ev[0] = lo;
	s->ev[1] = hi;
	s->ev_seen = 1;
	return 1;
}

#endif /* TX_ISP_T33_EVLAST_H */
