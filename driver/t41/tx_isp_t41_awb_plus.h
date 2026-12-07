/* SPDX-License-Identifier: MIT */
/*
 * OIMP Plus on T41 (openimp #1164 oimp_mix_plus, #1133 oimp_awb_plus): switchable choices between AWB
 * paths the T41 vendor estimator already has, selected per frame instead of by the tuning bin.
 * Default 0 = the bin word = vendor behaviour (the frame is not touched at all).
 *
 * awb_mix (oimp_mix_plus): detector mode 2 "ranked illuminants" (tisp_awb_long_alogrithm callee, our port
 *   t41_awb_cluster_select, vendor-checked for modes 0/1/2, policies 0-3 and pair 0/1 in
 *   tests/t41_awb_detect_oracle_check.c).  No stock T41 bin enables it (estimator word +0x120 is 0 or 1 in
 *   all 56 SDK bins); every bin carries the calibrated curves it needs (CT knots +0x11d4 / weights +0x11dc,
 *   count knots +0x11ec / weights +0x11f0, cluster radii +0x124..+0x12c).
 *     1 = mode 2 with the bin's policy (+0x138) and pair flag (+0x13c)
 *     2 = mode 2, pair blend: the two largest illuminants mixed by their zone counts (policy 2, pair 1)
 *     3 = mode 2, the coldest illuminant with a real share wins (policy 0, pair 0: daylight over lamp)
 *     4 = mode 2, the illuminant with the largest count weight wins (policy 1, pair 0)
 * awb_sat_weight (oimp_awb_plus item C): saturation weighting mode (+0xd56) of the zone weights:
 *     1 = min / max, 2 = min / mean of R, G, B (vendor tisp_awb_sat_weight); most bins (sc5336, gc5603) have 0.
 * The words are patched in the private candidate copy for the frame only and restored before the caller
 * publishes it, so GetAwbAttr / the bin copy never see them.  The vendor detector itself is skipped on
 * unchanged statistics, so a runtime change shows after the next scene change (or set it at insmod).
 * gray world / hold on a failed detection (awb_gw_fallback / awb_hold_last) and the EV-blended CT prior
 * (awb_ev_blend) are the T41 vendor path already (t41_awb_detect_fallback, t41_awb_long_history,
 * t41_awb_prior_prepare): no switch on T41.
 */
#ifndef TX_ISP_T41_AWB_PLUS_H
#define TX_ISP_T41_AWB_PLUS_H
#include "tx_isp_t41_awb_frame.h"

#define T41_AWB_MIX_MAX 4U

struct t41_awb_plus_save {
	unsigned int mode, policy, pair;
	unsigned short sat;
	unsigned char active;
};

/* Patch the estimator words for one frame; returns 1 when anything was changed. */
static inline int t41_awb_plus_enter(unsigned char *p, unsigned int mix, unsigned int sat,
		struct t41_awb_plus_save *save)
{
	save->active = 0;
	if (mix > T41_AWB_MIX_MAX) mix = 0;
	if (sat > 2) sat = 0;
	if (!mix && !sat) return 0;
	save->mode = t41_tmo_le32(p + 0x120);
	save->policy = t41_tmo_le32(p + 0x138);
	save->pair = t41_tmo_le32(p + 0x13c);
	save->sat = t41_tmo_le16(p + 0xd56);
	save->active = 1;
	if (mix) {
		t41_ae_put32(p + 0x120, 2);
		if (mix == 2) { t41_ae_put32(p + 0x138, 2); t41_ae_put32(p + 0x13c, 1); }
		else if (mix >= 3) { t41_ae_put32(p + 0x138, mix - 3); t41_ae_put32(p + 0x13c, 0); }
	}
	if (sat) t41_awb_gain_put16(p + 0xd56, sat);
	return 1;
}

static inline void t41_awb_plus_leave(unsigned char *p, const struct t41_awb_plus_save *save)
{
	if (!save->active) return;
	t41_ae_put32(p + 0x120, save->mode);
	t41_ae_put32(p + 0x138, save->policy);
	t41_ae_put32(p + 0x13c, save->pair);
	t41_awb_gain_put16(p + 0xd56, save->sat);
}

/* t41_awb_frame with the OIMP Plus words; mix = sat = 0 is exactly t41_awb_frame. */
static inline int t41_awb_frame_plus(struct t41_awb_frame_buffers *b,
		unsigned short red[6], unsigned short blue[6],
		const unsigned char *dma, unsigned int bytes, const unsigned int rgb[3],
		struct t41_awb_register words[T41_AWB_FRAME_WORDS], unsigned int *count,
		unsigned int mix, unsigned int sat)
{
	struct t41_awb_plus_save save;
	int ret;
	if (!b || !b->p) return -1;
	t41_awb_plus_enter(b->p, mix, sat, &save);
	ret = t41_awb_frame(b, red, blue, dma, bytes, rgb, words, count);
	t41_awb_plus_leave(b->p, &save);
	return ret;
}
#endif
