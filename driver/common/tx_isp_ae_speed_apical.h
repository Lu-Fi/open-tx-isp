/* SPDX-License-Identifier: MIT */
/*
 * oimp_ae_plus on the Apical SoCs (T10 / T20 / T30; openimp #1188, OIMP Plus, beyond vendor, default 0 = vendor).
 *
 * The Apical AE (libt20-firmware 3.12.0 / libt30-firmware 1.0.5 ae_balanced_func.c.o; lifted in
 * driver/t20/tx_isp_t20_firmware.c and driver/t30/tx_isp_t30_recovered.c, ae_calculate_target /
 * ae_calculate_exposure) is a PI law in the log2 domain, not the tiziano step law of tx_isp_ae_speed.h:
 *   step = log2(target level) - log2(weighted histogram mean) + compensation (Q16 log2, signed),
 *   acc  = min(acc + step, k x exposure limit),   exposure = (step + acc) / k,
 * k = word 0 of the AE control table (calibration 146 / 0x92 per WDR mode).  A clipped picture saturates the
 * histogram mean, so the error (and with it the fall per frame, about 2 x step / k at the onset, step / k after)
 * stays small for many frames: the slow fall after a brightness rise that ae_speed fixes on the other SoCs.
 *
 * tx_isp_ae_apical_step() scales a NEGATIVE step (the fall) before it enters the accumulator:
 *   step' = step x (base + boost x over^2) / 256,   over = share of the pixels in the top 8 histogram bins (Q8),
 * and limits the result so that one AE run lowers the exposure by at most half (one stop: |step'| <= k x 2^15),
 * the #1126 rule of the other SoCs; a vendor step that is already larger than that is never reduced.  The rise
 * (step >= 0) is never touched (fall-only boost, #1126).  Sets: 0 = vendor (the function returns the step
 * unchanged and writes nothing but the run counter), 1 = base 1.0, boost 2.0 (only a clipped picture falls
 * faster), 2 = base 2.0, boost 6.0, 3 = custom (ae_speed_dn = base, ae_speed_boost = boost, both Q8,
 * 0 = the set-1 value; clamped to base 256..2048, boost <= 4096).
 * Switching back to 0 at run time is immediate: the law keeps no state of its own (acc is the vendor's).
 */
#ifndef TX_ISP_AE_SPEED_APICAL_H
#define TX_ISP_AE_SPEED_APICAL_H

#ifdef __KERNEL__
#include <linux/types.h>
#else
#include <stdint.h>
#endif

struct tx_isp_ae_apical {
	unsigned int runs;	/* AE runs seen with ae_speed != 0 */
	unsigned int boosted;	/* runs whose fall step was scaled */
	unsigned int clamped;	/* runs limited to one stop */
	unsigned int over_q8;	/* last top-bin share (Q8) */
	int k;			/* last AE control word 0 (diagnostics) */
};

#define TX_ISP_AE_APICAL_TOP_BINS 8

static inline int32_t tx_isp_ae_apical_step(int mode, unsigned int dn_q8, unsigned int boost_q8, int32_t step,
					    const uint32_t *hist, uint32_t total, int32_t k,
					    struct tx_isp_ae_apical *st)
{
	uint64_t top = 0;
	uint32_t over, base, boost, i;
	int64_t s, floor;

	if (mode <= 0 || mode > 3)
		return step;
	st->runs++;
	st->k = k;
	if (step >= 0 || k <= 0 || !hist || !total)
		return step;
	for (i = 256 - TX_ISP_AE_APICAL_TOP_BINS; i < 256; i++)
		top += hist[i];
	if (top > total)
		top = total;
	/* 32-bit division only (no __udivdi3 in the kernel module) */
	while (total >= (1u << 23)) {
		total >>= 1;
		top >>= 1;
	}
	if (!total)
		return step;
	over = ((uint32_t)top * 256 + total / 2) / total;
	st->over_q8 = over;
	switch (mode) {
	case 1:
		base = 256;
		boost = 512;
		break;
	case 2:
		base = 512;
		boost = 1536;
		break;
	default:
		base = dn_q8 ? dn_q8 : 256;
		boost = boost_q8 ? boost_q8 : 512;
		if (base < 256)
			base = 256;
		if (base > 2048)
			base = 2048;
		if (boost > 4096)
			boost = 4096;
		break;
	}
	base += (uint32_t)(((uint64_t)boost * over * over) >> 16);
	s = (int64_t)step * base;
	s = s < 0 ? -(int64_t)((uint64_t)-s >> 8) : (int64_t)((uint64_t)s >> 8);
	floor = -((int64_t)k << 15);
	if (s < floor) {
		/* never weaker than the vendor step */
		s = (int64_t)step < floor ? (int64_t)step : floor;
		st->clamped++;
	}
	if (s != step)
		st->boosted++;
	return (int32_t)s;
}

#endif
