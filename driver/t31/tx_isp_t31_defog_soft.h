/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T31 defog soft process (openimp #2003): the per-frame fog estimate of the
 * stock tx-isp-t31.ko, tisp_defog_soft_process (.text 0x42984, md5 86b9235f),
 * with the arguments tiziano_defog_algorithm (0x43b08) passes.
 *
 *  1. per block (10 x 18): mean R / G / B from the block sums, luminance,
 *     air light, luminance step against the last frame, the two histogram
 *     statistics; fog score part 1 = four threshold lookups (R, G, B, Y in
 *     tpar1) per block;
 *  2. fog score part 2: 15 windows of 4 x 4 blocks (columns 0 / 4 / 7 / 10 /
 *     14, rows 0 / 3 / 6), each classed by its two statistics (tpar2);
 *     the scores are stored in manual_ctrl[1..6];
 *  3. the five transmission nodes t_y for the score (ev_list -> trsy0..4);
 *  4. with update[0] == 1: a motion map from the luminance steps (5 x 5
 *     neighbourhood), max filter, weighted filter;
 *  5. per block transmission from the t_x / t_y curve, blended with the map.
 *
 * Pure code, proven against the stock instructions by
 * tests/t31_binoracle/defogsp.conf.
 */
#ifndef TX_ISP_T31_DEFOG_SOFT_H
#define TX_ISP_T31_DEFOG_SOFT_H

#define T31_DEFOG_ROWS 10
#define T31_DEFOG_COLS 18
#define T31_DEFOG_BLOCKS (T31_DEFOG_ROWS * T31_DEFOG_COLS)

/* work memory (stock: seven kmalloc blocks per frame) */
struct t31_defog_work {
	uint8_t mean_y[T31_DEFOG_BLOCKS];
	int16_t step_y[T31_DEFOG_BLOCKS];
	uint32_t stat_a[T31_DEFOG_BLOCKS];
	uint32_t stat_b[T31_DEFOG_BLOCKS];
	int32_t win_a[15];
	int32_t win_b[15];
	uint8_t map[T31_DEFOG_BLOCKS];
};

/* stock tiziano_defog_algorithm 0x43b10-0x43b8c: update[0..5] from the frame
 * count and defog_rgbra_list[6..8] */
static inline void t31_defog_update_paras(uint32_t *update, uint32_t frm_num,
					  const uint32_t *rgbra)
{
	update[0] = frm_num >= 2 && rgbra[8] != 0;
	update[1] = 1320;
	update[2] = 300;
	update[3] = 4000;
	update[4] = rgbra[6] != 0;
	update[5] = rgbra[7] != 0;
}

static inline uint32_t t31_defog_tpar1(const uint32_t *p, uint32_t v)
{
	unsigned int i;

	for (i = 0; i < 5; i++)
		if (v < p[i])
			break;
	return p[5 + i];
}

/* class of one statistic: 0 above p[3] ... 4 at or below p[0] */
static inline unsigned int t31_defog_tpar2_class(const uint32_t *p, uint32_t v)
{
	if (p[3] < v)
		return 0;
	if (p[2] < v)
		return 1;
	if (p[1] < v)
		return 2;
	if (p[0] < v)
		return 3;
	return 4;
}

static inline uint32_t t31_defog_stat(uint32_t div, uint32_t v, uint32_t den)
{
	uint64_t p = (uint64_t)div * v;

	return ((uint32_t)(p >> 16) + ((uint32_t)(p >> 15) & 1)) / den;
}

static inline int32_t t31_defog_clamp8(int32_t v)
{
	return v < 0 ? 0 : v > 0xff ? 0xff : v;
}

static inline void t31_defog_soft_process(
	const uint32_t *hist_info, const uint32_t *sum_r, const uint32_t *sum_g,
	const uint32_t *sum_b, uint32_t *mean_y_last, const uint32_t *t_x,
	uint32_t *t_y, const uint32_t *area_div, const uint32_t *area_index,
	const uint32_t *fpga, uint32_t *transmit_t, uint32_t *air_r,
	uint32_t *air_g, uint32_t *air_b, const uint32_t *ev_list,
	const uint32_t *const trsy[5], const uint32_t *tpar1,
	const uint32_t *tpar2, uint32_t *manual_ctrl, const uint32_t *update,
	int32_t *kernel, struct t31_defog_work *wk)
{
	static const unsigned char win_col[5] = { 0, 4, 7, 10, 14 };
	const int32_t map_on = update[0], map_div = update[1];
	const int32_t map_lo = update[2], map_hi = update[3];
	const int32_t map_range = map_lo < map_hi ? map_hi - map_lo : 1;
	const int32_t off_r = fpga[3], off_g = fpga[4], off_b = fpga[5];
	int32_t t_hi = (int32_t)fpga[7] < 0x100 ? (int32_t)fpga[7] : 0xff;
	int32_t t_lo = t_hi < (int32_t)fpga[6] ? t_hi : (int32_t)fpga[6];
	int32_t den_a = fpga[1] + 1, den_b = 0x100 - fpga[2], t_range;
	uint32_t score_r = 0, score_g = 0, score_b = 0, score_y = 0, score;
	unsigned int row, col, i, k, n = 0;

	if (den_a < 2)
		den_a = 2;
	if (den_b < 2)
		den_b = 2;
	if (t_lo < 0)
		t_lo = 0;
	t_range = t_hi - t_lo;
	memset(wk->stat_a, 0, sizeof(wk->stat_a));
	memset(wk->stat_b, 0, sizeof(wk->stat_b));
	memset(wk->win_a, 0, sizeof(wk->win_a));
	memset(wk->win_b, 0, sizeof(wk->win_b));
	memset(wk->map, 0, sizeof(wk->map));

	for (row = 0; row < T31_DEFOG_ROWS; row++) {
		for (col = 0; col < T31_DEFOG_COLS; col++) {
			unsigned int blk = row * T31_DEFOG_COLS + col;
			uint32_t div = area_div[(row < area_index[0] ? 0 : 2) +
						(col < area_index[1] ? 0 : 1)];
			uint32_t r = (uint32_t)(((uint64_t)div * sum_r[blk]) >> 36);
			uint32_t g = (uint32_t)(((uint64_t)div * sum_g[blk]) >> 36);
			uint32_t b = (uint32_t)(((uint64_t)div * sum_b[blk]) >> 36);
			int32_t y = t31_defog_clamp8((int32_t)(g * 0x26 + r * 0x13 + b * 7) >> 6);

			if (update[4] == 1) {
				air_r[blk] = air_g[blk] = air_b[blk] =
					((t_range * y) >> 8) + t_lo;
			} else {
				air_r[blk] = t_lo + ((t31_defog_clamp8(off_r + (int32_t)r - 0x40) * t_range) >> 8);
				air_g[blk] = t_lo + ((t31_defog_clamp8(off_g + (int32_t)g - 0x40) * t_range) >> 8);
				air_b[blk] = t_lo + ((t31_defog_clamp8(off_b + (int32_t)b - 0x40) * t_range) >> 8);
			}
			wk->mean_y[blk] = (uint8_t)y;
			wk->step_y[blk] = (int16_t)(y - (int32_t)mean_y_last[blk]);
			mean_y_last[blk] = y;
			if (manual_ctrl[0] != 0)
				continue;
			score_r += t31_defog_tpar1(tpar1, r);
			score_g += t31_defog_tpar1(tpar1, g);
			score_b += t31_defog_tpar1(tpar1, b);
			score_y += t31_defog_tpar1(tpar1, y);
			wk->stat_a[blk] = t31_defog_stat(div, hist_info[n], den_a);
			wk->stat_b[blk] = t31_defog_stat(div, hist_info[n + 2], den_b);
			n += 3;
		}
	}

	if (manual_ctrl[0] == 0) {
		uint32_t win_score = 0;

		for (i = 0; i < 15; i++) {
			unsigned int base = (i / 5) * 3 * T31_DEFOG_COLS + win_col[i % 5];

			for (row = 0; row < 4; row++) {
				for (col = 0; col < 4; col++) {
					wk->win_a[i] += wk->stat_a[base + row * T31_DEFOG_COLS + col];
					wk->win_b[i] += wk->stat_b[base + row * T31_DEFOG_COLS + col];
				}
			}
		}
		for (i = 0; i < 15; i++) {
			uint32_t a = (uint32_t)((wk->win_a[i] >> 6) + 1) / 3;
			uint32_t b = (uint32_t)((wk->win_b[i] >> 6) + 1) / 3;

			win_score += tpar2[4 + t31_defog_tpar2_class(tpar2, a) * 5 +
					   t31_defog_tpar2_class(tpar2, b)];
		}
		score = score_r + score_g + score_b + score_y + win_score;
		manual_ctrl[6] = win_score;
		manual_ctrl[2] = score_r;
		manual_ctrl[1] = score;
		manual_ctrl[3] = score_g;
		manual_ctrl[4] = score_b;
		manual_ctrl[5] = score_y;
	} else {
		score = manual_ctrl[1];
	}

	for (i = 0; i < 9; i++)
		if (score < ev_list[i])
			break;
	if (i == 0 || i == 9) {
		for (k = 0; k < 5; k++)
			t_y[k] = trsy[k][i ? 8 : 0];
	} else {
		uint32_t d0 = score - ev_list[i - 1], d1 = ev_list[i] - score;
		uint32_t d = d0 + d1;

		for (k = 0; k < 5; k++)
			t_y[k] = (d0 * trsy[k][i] + d1 * trsy[k][i - 1] +
				  (uint32_t)((int32_t)d >> 1)) / d;
	}

	if (map_on == 1) {
		for (row = 0; row < T31_DEFOG_ROWS; row++) {
			int r0 = row < 3 ? 0 : (int)row - 2;
			int r1 = row < 7 ? (int)row + 2 : 9;

			for (col = 0; col < T31_DEFOG_COLS; col++) {
				int c0 = col < 3 ? 0 : (int)col - 2;
				int c1 = col < 15 ? (int)col + 2 : 17;
				int32_t cnt = (c1 - c0 + 1) * (r1 - r0 + 1);
				int32_t sum = 0, mag = 0, var = 0, v;
				int rr, cc;

				for (rr = r0; rr <= r1; rr++) {
					for (cc = c0; cc <= c1; cc++) {
						int32_t s = wk->step_y[rr * T31_DEFOG_COLS + cc];

						sum += s;
						mag += s > 0 ? s : -s;
					}
				}
				/* stock keeps the square of the last block only */
				for (rr = r0; rr <= r1; rr++) {
					for (cc = c0; cc <= c1; cc++) {
						var = wk->step_y[rr * T31_DEFOG_COLS + cc] - sum / cnt;
						var *= var;
					}
				}
				v = ((var / cnt + map_div) * ((mag << 6) / cnt)) / map_div;
				if (map_hi < v)
					wk->map[row * T31_DEFOG_COLS + col] = 0xff;
				else if (map_lo <= v)
					wk->map[row * T31_DEFOG_COLS + col] =
						(uint8_t)(((v - map_lo) * 0x100) / map_range);
				else
					wk->map[row * T31_DEFOG_COLS + col] = 0;
			}
		}
		tisp_defog_max_filter3(wk->map, wk->map);
		tisp_defog_img_filter5(wk->map, wk->map, kernel);
	}

	for (i = 0; i < T31_DEFOG_BLOCKS; i++) {
		uint32_t y = wk->mean_y[i], t;
		int32_t s;

		if (y < t_x[0]) {
			t = t_y[0];
		} else if (t_x[4] <= y && !(y < t_x[1]) && !(y < t_x[2]) && !(y < t_x[3])) {
			t = t_y[4];
		} else {
			k = y < t_x[1] ? 0 : y < t_x[2] ? 1 : y < t_x[3] ? 2 : 3;
			t = t_y[k] + (int32_t)((t_y[k + 1] - t_y[k]) * (y - t_x[k])) /
				     (int32_t)(t_x[k + 1] - t_x[k]);
		}
		s = t31_defog_clamp8((int32_t)(t * 0x28f) >> 8);
		transmit_t[i] = map_on == 1 ? (((0xff - s) * (int32_t)wk->map[i]) >> 8) + s : s;
	}
}

#endif /* TX_ISP_T31_DEFOG_SOFT_H */
