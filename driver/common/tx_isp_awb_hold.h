/* SPDX-License-Identifier: MIT */
/*
 * Shared AWB "hold the last good point" leaf (openimp AWB study 2026-12-02, item A', #1133).
 *
 * Apical AWB (T10 / T20 / T30, one object: awb_mesh_NBP_func.c.o md5 0a6f8d3bfd5a4557dff52cd7eaba43a4 in
 * both libt20-firmware-3.12.0-472-31014.a and libt30-firmware-1.0.5-472-31014.a), function
 * awb_calc_avg_weighted_gr_gb_mesh (object offset 0x1064): when no zone carries mesh weight
 * (weight sum 0, test at +0x10ec = 0x2150 `bnezl v1`), it takes the mean zone R/G (0x2164..0x218c) and,
 * if that is above the calibrated point table 224[table216[0]] (0x2194..0x21b8), that point with table
 * 228 (0x21c4..0x220c), else 256 / 256 (0x21c0, 0x228c), and pushes it into the point FIFO (fifo_push at
 * 0x2350) like a measured point: the WB walks to the calibration point whatever the light is.  The good
 * path stores its weighted point at fsm+0x38 / +0x3c (0x227c / 0x2288), the fallback path does not.
 *
 * The newer vendors keep the last result instead: T41 tisp_awb_long_alogrithm sets no new ramp target
 * while the detection failed (port t41_awb_long_history, driver/t41/tx_isp_t41_awb_long.h, `failed != 1`),
 * T32 the same (tx_isp_t32_awblong.h phase 6, valid[0] != 1).  tx_isp_awb_hold_point() applies that to a
 * one-point-per-frame estimator: a good frame records its point, a fallback frame gets the recorded one.
 * tests/awb_ext_host.c checks the held targets against t41_awb_long_history on the same frame sequence.
 * enable == 0: the leaf only records and counts (no output word changes; byte-identity test).
 */
#ifndef TX_ISP_AWB_HOLD_H
#define TX_ISP_AWB_HOLD_H

/*
 * Hold point hygiene (#1133 M5, beyond vendor inside the approved switch): the held point is the mean of the last
 * TX_ISP_AWB_HOLD_N good points (1 = the last one, the T41 / T32 rule the host test proves; drivers use 4, so a
 * transitional point while a coloured object slides in does not get frozen alone), and a driver drops it with
 * tx_isp_awb_hold_invalidate() when the AWB state is re-initialised (awb_init: stream start, calibration reload).
 */
#ifndef TX_ISP_AWB_HOLD_N
#define TX_ISP_AWB_HOLD_N 4
#endif

struct tx_isp_awb_hold {
	unsigned int r, b;		/* hold point: mean of the last good points (estimator units) */
	unsigned int valid;		/* a good point was recorded */
	unsigned int fallback;		/* frames that took the vendor fallback (counter) */
	unsigned int held;		/* fallback frames answered by the held point (counter) */
	unsigned int hist[TX_ISP_AWB_HOLD_N][2], hist_n, hist_i;	/* ring of the last good points */
};

static inline void tx_isp_awb_hold_invalidate(struct tx_isp_awb_hold *h)
{
	if (h) {
		h->valid = 0;
		h->hist_n = 0;
		h->hist_i = 0;
	}
}

/*
 * fallback: 1 = this frame took the vendor fallback point (r / b hold it), 0 = r / b are a measured point.
 * Returns 1 when r / b were replaced by the held point, else 0.  A measured point with a zero component is
 * not recorded (the Apical estimators treat 0 as "no value").
 */
static inline int tx_isp_awb_hold_point(unsigned int enable, int fallback, unsigned int *r, unsigned int *b,
					struct tx_isp_awb_hold *h)
{
	if (!r || !b || !h)
		return 0;
	if (!fallback) {
		if (*r && *b) {
			unsigned int i, sr = 0, sb = 0;

			h->hist[h->hist_i][0] = *r;
			h->hist[h->hist_i][1] = *b;
			h->hist_i = (h->hist_i + 1) % TX_ISP_AWB_HOLD_N;
			if (h->hist_n < TX_ISP_AWB_HOLD_N)
				h->hist_n++;
			for (i = 0; i < h->hist_n; i++) {
				sr += h->hist[i][0];
				sb += h->hist[i][1];
			}
			h->r = (sr + h->hist_n / 2) / h->hist_n;
			h->b = (sb + h->hist_n / 2) / h->hist_n;
			h->valid = 1;
		}
		return 0;
	}
	h->fallback++;
	if (enable != 1 || !h->valid)
		return 0;
	*r = h->r;
	*b = h->b;
	h->held++;
	return 1;
}

#endif /* TX_ISP_AWB_HOLD_H */
