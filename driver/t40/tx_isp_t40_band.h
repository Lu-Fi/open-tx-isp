/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_flicker_plus on the T40 (openimp #1161, OIMP Plus, beyond vendor, default off): mains bands and what to do about them.
 *
 * The stock detector (tisp_ae_fliker_detect, common/tx_isp_flicker.h) looks at the difference of two pictures.  When the
 * frame rate divides twice the mains frequency (20 or 25 fps at 50 Hz, 20 fps at 60 Hz) the bands stand still and it sees
 * nothing, and the Eufy runs 20 fps.  This one compares the rows with a reference picture:
 *   d(row) = row now / row of the reference, relative to the mean; a band is a sine over the rows with the period
 *   lines per second / (2 x mains), the same in the left, middle and right third, that explains most of d.
 * It sees bands that drift (camera clock against mains) and bands that come with a short integration time, because the
 * reference is from before.  Movement, shadows, blinds and steps of the light have no such sine or no change at all.
 *
 * Use (t40_band.pick / .open): the grid follows the mains whose bands are seen while the exposure sits on the other grid; the
 * integration time may go below one mains period only against a band-free reference, and goes back when a band appears
 * or the reference is lost.  Without evidence nothing changes.
 */
#ifndef TX_ISP_T40_BAND_H
#define TX_ISP_T40_BAND_H

#define T40_BAND_ROWS	15U
#define T40_BAND_COLS	3U
#define T40_BAND_LEVEL	41U	/* 1 % of the brightness, Q12 */
#define T40_BAND_SURE	24U	/* hits (leaky count) that make a band */
#define T40_BAND_CALM	40U	/* runs with a good reference before the short integration time is tried */
#define T40_BAND_LOST	12U	/* runs in a row that do not fit the reference */
#define T40_BAND_REF	600U	/* runs a reference is kept */

struct t40_band {
	uint32_t ref[T40_BAND_COLS][T40_BAND_ROWS];	/* row brightness of the reference */
	uint32_t have, age, lost;
	uint32_t ref_grid;	/* the reference is band-free at this mains (integration on its grid), 0 = no */
	uint32_t hits[2];	/* 50, 60 Hz */
	uint32_t hz;		/* mains of the bands seen, 0 = none */
	uint32_t level;		/* last band amplitude, Q12 */
	uint32_t pick;		/* mains chosen for the grid, 0 = the application's */
	uint32_t hold;		/* runs without another decision */
	uint32_t open;		/* the integration time may go below one period */
	uint32_t back;		/* bands met below one period: each time the next try waits twice as long */
	uint32_t found, lostn;	/* diagnostic */
};

/* sine of n / 1024 turns, Q12 */
static inline int32_t t40_band_sin(uint32_t n)
{
	static const uint16_t s[17] = { 0, 401, 799, 1189, 1567, 1931, 2276, 2598, 2896, 3166, 3406, 3612, 3784, 3920, 4017, 4076, 4096 };
	uint32_t q = n & 511U, i;
	int32_t v;

	if (q > 256U)
		q = 512U - q;
	i = q >> 4;
	v = i > 15U ? 4096 : s[i] + (int32_t)((s[i + 1U] - s[i]) * (q & 15U)) / 16;
	return n & 512U ? -v : v;
}

/*
 * The band in cur against ref: 0 / 1 = 50 / 60 Hz, -1 = the rows are as in the reference, -2 = something else changed,
 * -3 = too dark or clipped.  *level = amplitude of the best sine (Q12).
 */
static inline int t40_band_look(const uint32_t ref[T40_BAND_COLS][T40_BAND_ROWS], const uint32_t cur[T40_BAND_COLS][T40_BAND_ROWS],
				uint32_t lps, uint32_t zone_lines, uint32_t *level)
{
	int32_t d[T40_BAND_COLS][T40_BAND_ROWS], z[T40_BAND_COLS + 1U][2], all[T40_BAND_ROWS];
	uint32_t c, r, f, q, sum, best = 0, var = 0, amp;
	int win = -1, ok;

	*level = 0;
	if (!lps || !zone_lines)
		return -3;
	for (r = 0; r < T40_BAND_ROWS; r++)
		all[r] = 0;
	for (c = 0; c < T40_BAND_COLS; c++) {
		sum = 0;
		for (r = 0; r < T40_BAND_ROWS; r++) {
			if (ref[c][r] < 4U << 8 || cur[c][r] < 4U << 8 || ref[c][r] > 225U << 8 || cur[c][r] > 225U << 8)
				return -3;
			q = (cur[c][r] << 14) / ref[c][r];
			d[c][r] = (int32_t)q;
			sum += q;
		}
		sum /= T40_BAND_ROWS;
		if (!sum)
			return -3;
		for (r = 0; r < T40_BAND_ROWS; r++) {
			int32_t e = d[c][r] - (int32_t)sum;

			e = e > 0x3ffff ? 0x3ffff : e;	/* sum <= 57 << 14 */
			d[c][r] = e * 4096 / (int32_t)sum;
			d[c][r] = d[c][r] > 4096 ? 4096 : d[c][r];
			all[r] += d[c][r];
		}
	}
	for (r = 0; r < T40_BAND_ROWS; r++) {
		all[r] /= (int32_t)T40_BAND_COLS;
		var += (uint32_t)(all[r] * all[r]) / T40_BAND_ROWS;
	}
	if (var < T40_BAND_LEVEL * T40_BAND_LEVEL / 2U)
		return -1;
	for (f = 0; f < 2U; f++) {
		uint32_t step = zone_lines * (f ? 120U : 100U) * 64U / (lps / 16U ? lps / 16U : 1U);	/* turns / 1024 per zone */

		for (c = 0; c <= T40_BAND_COLS; c++) {
			const int32_t *v = c < T40_BAND_COLS ? d[c] : all;
			int32_t a = 0, b = 0;

			for (r = 0; r < T40_BAND_ROWS; r++) {
				a += v[r] * t40_band_sin(step * r) / 4096;
				b += v[r] * t40_band_sin(step * r + 256U) / 4096;
			}
			z[c][0] = a * 2 / (int32_t)T40_BAND_ROWS;
			z[c][1] = b * 2 / (int32_t)T40_BAND_ROWS;
		}
		amp = (uint32_t)(z[T40_BAND_COLS][0] * z[T40_BAND_COLS][0] + z[T40_BAND_COLS][1] * z[T40_BAND_COLS][1]);
		if (amp <= best)
			continue;
		best = amp;
		win = (int)f;
		ok = amp >= T40_BAND_LEVEL * T40_BAND_LEVEL && amp / 2U > var / 10U * 7U;
		for (c = 0; c < T40_BAND_COLS && ok; c++) {
			/* each third: at least half the amplitude, within 37 degrees of the whole */
			int64_t dot = (int64_t)z[c][0] * z[T40_BAND_COLS][0] + (int64_t)z[c][1] * z[T40_BAND_COLS][1];
			int64_t own = (int64_t)z[c][0] * z[c][0] + (int64_t)z[c][1] * z[c][1];

			ok = own * 4 > amp && dot > 0 && (dot >> 4) * (dot >> 4) > ((own * (int64_t)amp) >> 8) / 25 * 16;
		}
		if (!ok)
			win = -2;
	}
	for (r = 0; r * r < best && r < 4096U; r += r < 64U ? 1U : r / 32U)
		;
	*level = r;
	return win < 0 ? -2 : win;
}

/*
 * One AE run.  cur = brightness (Q8) of the 15 zone rows in three thirds of the picture; it = integration time of that
 * picture and step = lines of one mains period of the grid in use (mains, 0 = antiflicker off); mode bit 0: short
 * integration time without bands, bit 1: choose 50 / 60 Hz; steady = the exposure did not change; hold = runs after a decision.
 */
static inline void t40_band_run(struct t40_band *b, const uint32_t cur[T40_BAND_COLS][T40_BAND_ROWS], uint32_t lps,
				uint32_t zone_lines, uint32_t it, uint32_t mains, uint32_t step, uint32_t mode, uint32_t steady,
				uint32_t hold)
{
	uint32_t c, r, k, off = mains && step ? it % step : 0U;
	/* the top of the grid is the longest integration time, a few lines below its multiple */
	uint32_t grid = mains && step && it >= step - step / 32U && (off <= step / 32U || step - off <= step / 32U) ? mains : 0U;
	uint32_t is_short = mains && step && it < step, renew = 0;
	int v = -1;

	if (b->hold)
		b->hold--;
	if (b->have) {
		v = t40_band_look(b->ref, cur, lps, zone_lines, &b->level);
		b->age++;
		for (k = 0; k < 2U; k++) {
			if (v == (int)k)
				b->hits[k] += b->hits[k] < 2U * T40_BAND_SURE ? 1U : 0U;
			else if (b->hits[k])
				b->hits[k]--;
		}
		b->lost = v < -1 ? b->lost + 1U : 0U;
		if (b->lost >= T40_BAND_LOST) {
			b->lostn++;
			renew = 1;
		}
		if (b->age >= T40_BAND_REF && !b->hits[0] && !b->hits[1] && !b->open)
			renew = 1;
	} else {
		renew = 1;
	}
	k = b->hits[0] >= T40_BAND_SURE ? 1U : b->hits[1] >= T40_BAND_SURE ? 2U : 0U;
	if (k) {
		if (!b->hz)
			b->found++;
		b->hz = k == 1U ? 50U : 60U;
		if ((mode & 2U) && mains && b->hz != mains && !is_short && !b->hold) {
			b->pick = b->hz;	/* bands while the exposure sits on the other grid */
			b->hold = hold;
			b->open = 0;
			renew = 1;
		}
	} else if (!b->hits[0] && !b->hits[1]) {
		b->hz = 0;
	}
	/* below one period: a band there needs no long proof, every run of it is visible */
	if (b->open && (renew || !(mode & 1U) || !mains || (is_short && b->hits[0] + b->hits[1] >= 4U))) {
		b->open = 0;
		if (b->hits[0] + b->hits[1] >= 4U) {
			b->hold = (hold & 0xffffffU) << b->back;
			b->back += b->back < 6U ? 1U : 0U;
		} else if (b->hold < 10U * T40_BAND_CALM) {
			b->hold = 10U * T40_BAND_CALM;
		}
	} else if (b->open && is_short && b->age > hold) {
		b->back = 0;	/* daylight */
	}
	if (renew && steady && !is_short) {
		for (c = 0; c < T40_BAND_COLS; c++)
			for (r = 0; r < T40_BAND_ROWS; r++)
				b->ref[c][r] = cur[c][r];
		b->have = 1;
		b->age = 0;
		b->lost = 0;
		b->hits[0] = b->hits[1] = 0;
		b->ref_grid = grid;
	}
	if ((mode & 1U) && !b->open && !b->hold && b->have && b->ref_grid == mains && mains && b->age >= T40_BAND_CALM && v == -1)
		b->open = 1;
}

#endif /* TX_ISP_T40_BAND_H */
