/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_flicker_plus (openimp #1161, OIMP Plus, beyond vendor, default off): mains-flicker detection on the AE zone
 * means and an antiflicker AUTO gate for the old SoCs (T31 / T23 / T21), from the T41 vendor AE.
 *
 * Detector = the T41 vendor function tisp_ae_fliker_detect (tx-isp-t41.ko .text+0x29380, 366 insns; generated
 * translation driver/t41/tx_isp_t41_vae_gen.inc vae_tisp_ae_fliker_detect), ported from the T41 body: it copies the
 * whole 900-byte zone sample per call (memcpy 900 into the previous and the current sample).  The T32 port
 * (driver/t32/tx_isp_t32_aefu.h) refreshes only word 0 of the sample and is NOT the model here.
 * Input per AE run: the 15 x 15 zone means (R + G + B) / area, x 16 (T41 tisp_ae_weight_mean, .text+0x29938, stores
 * them into y_arr << 4 before the call).  Every 10th call clears the block; calls 1..9 keep the frame-to-frame
 * difference grid (clamped to +-2000); call 9 sorts each zone row by magnitude, averages the n largest (signed,
 * x 16, rounded), squares and averages the 9 row values over time, drops the smallest and the largest row and scales
 * the rest to one figure; a history of hist values with tolerance tol smooths it, the figure against thr gives the
 * raw flag and a two-cycle debounce the flag (block byte 10808, published to ae_cache[ch] + 1660 in phase 9).
 * Parameters (T41 tisp_ae_init: fliker_para = { 20, 30, 14, 5 }): thr, tol, n (values summed per row), hist.
 * tx_isp_flicker_frame clamps n to 1..15 and hist to 2..10 (outside that the vendor reads its own stack or divides
 * by zero).
 *
 * State block: the T41 fliker_info layout (10864 bytes), so the host oracle compares it byte for byte with the vendor
 * translation (tests/flicker_plus_oracle.sh).
 *
 * AUTO gate (antiflicker_auto): with antiflicker on, the vendor deflicker split holds the integration time at the
 * first node (one flicker period) whenever less exposure is needed (bin gain mode 1) - a bright scene clips.  AUTO
 * lets the split take whole lines below the first node (the gain mode 0 path of the same vendor split) only while no
 * flicker is known: a raised flag latches "flicker present" for auto_hold AE runs (restarted by every raised flag),
 * so the integration time goes back to the flicker grid, where the banding (and with it the flag) vanishes.
 * Off (both switches 0): nothing runs, the AE is the vendor code path.
 */
#ifndef TX_ISP_FLICKER_H
#define TX_ISP_FLICKER_H

#define TX_ISP_FLK_ZONES	225
#define TX_ISP_FLK_WORDS	2716	/* T41 fliker_info, 10864 bytes */
#define TX_ISP_FLK_CNT		0	/* call counter */
#define TX_ISP_FLK_PREV		1	/* previous sample, 225 words (byte 4) */
#define TX_ISP_FLK_CUR		226	/* current sample, 225 words (byte 904) */
#define TX_ISP_FLK_DIFF		676	/* 9 difference sets x 225 words (byte 2704) */
#define TX_ISP_FLK_VALUE	2701	/* stored figure (byte 10804) */
#define TX_ISP_FLK_FLAG		2702	/* flicker decision (byte 10808) */
#define TX_ISP_FLK_HIST		2703	/* figure history, 10 words (byte 10812) */
#define TX_ISP_FLK_DEC		2713	/* decision history: current, previous, stable (byte 10852) */

/* T41 tisp_ae_init fliker_para: thr, tol, n, hist */
#define TX_ISP_FLK_PARA_INIT	{ 20, 30, 14, 5 }
#define TX_ISP_FLK_AUTO_HOLD	1500	/* AE runs a raised flag keeps AUTO on the flicker grid (~60 s at 25 fps) */

struct tx_isp_flicker {
	uint32_t info[TX_ISP_FLK_WORDS];
	uint32_t smp[TX_ISP_FLK_ZONES];
	int32_t m[15][9];
	uint32_t flag;		/* published decision: vendor ae_cache[ch] + 1660, written in phase 9 only */
	uint32_t figure;	/* last figure of phase 9 (history word 0) */
	uint32_t on;		/* detector ran last AE run (off -> on clears the block, as the vendor's fresh block) */
	uint32_t latch;		/* AUTO: AE runs left on the flicker grid */
	uint32_t runs;		/* detector calls since enable */
	uint32_t skips;		/* AE runs without a 15 x 15 grid */
	uint32_t raised;	/* times the flag went 0 -> 1 */
	uint32_t last_flag;
};

/* T41 tisp_ae_sort_H2L (.text+0x292f0): |val| in place, then bubble sort descending, idx follows */
static inline void tx_isp_flk_sort(uint32_t *val, uint32_t *idx)
{
	int i, j;

	for (i = 0; i < 15; i++)
		if ((int32_t)val[i] < 0)
			val[i] = 0U - val[i];
	for (j = 14; j != -1; j--)
		for (i = 0; i < j; i++)
			if ((int32_t)val[i] < (int32_t)val[i + 1]) {
				uint32_t t = val[i];

				val[i] = val[i + 1];
				val[i + 1] = t;
				t = idx[i];
				idx[i] = idx[i + 1];
				idx[i + 1] = t;
			}
}

/* phase 9 (vendor .text+0x29380 + 0x268 .. + 0x5b0): figure, history, decision; ev = 10 history + 3 decision words */
static inline void tx_isp_flk_decide(struct tx_isp_flicker *f, const uint32_t *q, uint32_t *ev)
{
	uint32_t *P = f->info;
	int32_t n = (int32_t)q[2], tq = (int32_t)q[1], n2 = (int32_t)q[3], ntq = (int32_t)(0U - (uint32_t)tq);
	int32_t v[15], mx, mn, thr, d, half = n / 2;
	uint32_t val[15], idx[15], sum, steady, c, i, j, k, flag;

	for (k = 0; k < 9; k++) {
		for (j = 0; j < 15; j++) {
			const uint32_t *row = P + TX_ISP_FLK_DIFF + k * 225 + j * 15;
			uint32_t sm = 0, x;

			for (i = 0; i < 15; i++) {
				idx[i] = i;
				val[i] = row[i];
			}
			tx_isp_flk_sort(val, idx);
			for (i = 0; (int32_t)i < n; i = (i + 1) & 0xff)
				sm += row[idx[i]];
			x = (int32_t)sm >= 0 ? (sm << 4) + (uint32_t)half : (sm << 4) - (uint32_t)half;
			f->m[j][k] = (int32_t)x / n;
		}
	}
	for (j = 0; j < 15; j++) {
		uint32_t sq = 0;

		for (k = 0; k < 9; k++)
			sq += (uint32_t)f->m[j][k] * (uint32_t)f->m[j][k];
		v[j] = (int32_t)(sq + 4) / 9;
	}
	mx = mn = v[0];
	sum = 0;
	for (j = 0; j < 15; j++) {
		if (mx < v[j])
			mx = v[j];
		if (v[j] < mn)
			mn = v[j];
		sum += (uint32_t)v[j];
	}
	thr = (int32_t)((uint32_t)((int32_t)(sum - (uint32_t)mn - (uint32_t)mx) / 256) + 6) / 13;
	/* history entries within tol of their neighbour, and ev[0] of the new figure */
	steady = 0;
	for (c = 0; (int32_t)c < n2 - 2; c = (c + 1) & 0xff) {
		d = (int32_t)(ev[c + 1] - ev[c]);
		if (!(tq < d) && !(d < ntq))
			steady++;
	}
	d = (int32_t)(ev[0] - (uint32_t)thr);
	if (!(tq < d) && !(d < ntq))
		steady++;
	if ((uint32_t)(n2 - 1) != steady) {
		for (c = (uint32_t)(n2 - 2) & 0xff; c; c--)
			ev[c] = ev[c - 1];
		ev[0] = (uint32_t)thr;
	} else {
		for (c = 0; (int32_t)c < n2; c = (c + 1) & 0xff)
			ev[c] = (uint32_t)thr;
		P[TX_ISP_FLK_VALUE] = (uint32_t)thr;
	}
	for (c = 0; c < 10; c++)
		P[TX_ISP_FLK_HIST + c] = ev[c];
	flag = !((int32_t)P[TX_ISP_FLK_VALUE] < (int32_t)q[0]);
	if (P[TX_ISP_FLK_DEC] == flag && P[TX_ISP_FLK_DEC + 1] == flag) {
		P[TX_ISP_FLK_DEC + 2] = flag;
		P[TX_ISP_FLK_FLAG] = flag;
	} else {
		P[TX_ISP_FLK_FLAG] = P[TX_ISP_FLK_DEC + 2];
		P[TX_ISP_FLK_DEC + 1] = P[TX_ISP_FLK_DEC];
		P[TX_ISP_FLK_DEC] = flag;
	}
}

/*
 * tisp_ae_fliker_detect: one call per AE run with the 225 zone samples (x 16) in smp.  q = { thr, tol, n, hist },
 * n 1..15, hist 2..10 (tx_isp_flicker_frame clamps).  Returns the published flag: the vendor stores the
 * decision into ae_cache[ch] + 1660 in phase 9 only (the block word itself is cleared every 10th call).
 */
static inline uint32_t tx_isp_flicker_detect(struct tx_isp_flicker *f, const uint32_t *q, const uint32_t *smp)
{
	uint32_t *P = f->info, ev[13], i;
	int32_t rem = (int32_t)P[TX_ISP_FLK_CNT] % 10;

	for (i = 0; i < 10; i++)
		ev[i] = P[TX_ISP_FLK_HIST + i];
	for (i = 0; i < 3; i++)
		ev[10 + i] = P[TX_ISP_FLK_DEC + i];
	if (rem == 0) {
		/* a new 10-call cycle: the block is cleared, the figure history and the decisions survive */
		uint32_t keep = ev[q[3] - 1];

		for (i = 0; i < TX_ISP_FLK_WORDS; i++)
			P[i] = 0;
		P[TX_ISP_FLK_VALUE] = keep;
		for (i = 0; i < 10; i++)
			P[TX_ISP_FLK_HIST + i] = ev[i];
		for (i = 0; i < 3; i++)
			P[TX_ISP_FLK_DEC + i] = ev[10 + i];
		for (i = 0; i < TX_ISP_FLK_ZONES; i++)
			P[TX_ISP_FLK_PREV + i] = P[TX_ISP_FLK_CUR + i] = smp[i];
	} else {
		for (i = 0; i < TX_ISP_FLK_ZONES; i++) {
			P[TX_ISP_FLK_PREV + i] = P[TX_ISP_FLK_CUR + i];
			P[TX_ISP_FLK_CUR + i] = smp[i];
		}
		if (rem > 0) {
			uint32_t *dd = P + TX_ISP_FLK_DIFF + 225 * (uint32_t)(rem - 1);

			for (i = 0; i < TX_ISP_FLK_ZONES; i++) {
				int32_t df = (int32_t)(P[TX_ISP_FLK_CUR + i] - P[TX_ISP_FLK_PREV + i]);

				if (df < -2000)
					df = -2000;
				if (!(df < 2001))
					df = 2000;
				dd[i] = (uint32_t)df;
			}
			if (rem == 9) {
				tx_isp_flk_decide(f, q, ev);
				f->flag = P[TX_ISP_FLK_FLAG];
				f->figure = P[TX_ISP_FLK_HIST];
			}
		}
	}
	P[TX_ISP_FLK_CNT]++;
	return f->flag;
}

/*
 * Adapter entry, once per AE run after the zone means are known.  zones: nzones means (R + G + B) / area (T31 / T23 /
 * T21 ae0_weight_mean2 out_zones); para_in: the module parameters { thr, tol, n, hist }; enabled: detector switch or
 * AUTO switch.  Off: the state is left alone, the next enable starts from a cleared block.
 */
static inline void tx_isp_flicker_frame(struct tx_isp_flicker *f, const uint32_t *para_in, const uint32_t *zones,
					uint32_t nzones, int enabled, uint32_t auto_hold)
{
	uint32_t q[4], i, flag;

	if (!enabled) {
		f->on = 0;
		f->latch = 0;
		return;
	}
	if (!f->on) {
		for (i = 0; i < TX_ISP_FLK_WORDS; i++)
			f->info[i] = 0;
		f->on = 1;
		f->latch = 0;
		f->runs = 0;
		f->last_flag = 0;
		f->flag = 0;
		f->figure = 0;
	}
	if (nzones != TX_ISP_FLK_ZONES) {
		f->skips++;
		return;
	}
	q[0] = para_in[0];
	q[1] = para_in[1];
	q[2] = para_in[2] < 1 ? 1 : para_in[2] > 15 ? 15 : para_in[2];
	q[3] = para_in[3] < 2 ? 2 : para_in[3] > 10 ? 10 : para_in[3];
	for (i = 0; i < TX_ISP_FLK_ZONES; i++)
		f->smp[i] = zones[i] << 4;
	flag = tx_isp_flicker_detect(f, q, f->smp);
	f->runs++;
	if (flag && !f->last_flag)
		f->raised++;
	f->last_flag = flag;
	if (flag)
		f->latch = auto_hold;
	else if (f->latch)
		f->latch--;
}

/*
 * Review 2 F1 / F2 (#1161): known limits of AUTO.
 * - Probe banding: a raised flag holds the grid for auto_hold runs; then the split goes short again and the banding
 *   comes back until the detector raises again (one decision per 10 runs, repeated over three cycles, figure history
 *   settled: 30-50 runs).  Under bright mains-powered light that is a band burst of 1-3 s about once per auto_hold
 *   (~1 min at 25 fps), with a brightness change each way.  Use AUTO where mains light is the exception.
 * - Blind frame rates: the detector works on frame-to-frame zone differences.  When the frame rate divides the
 *   flicker rate (2 x mains: 25 / 20 / 10 fps at 50 Hz, 30 / 24 / 20 / 15 fps at 60 Hz) the bands stand still and
 *   it sees nothing, so AUTO would stay short with standing bands.  tx_isp_flicker_blind() names those rates (the
 *   band phase moves less than 1/16 period per frame); the drivers keep the vendor grid there (no AUTO).
 */
static inline int tx_isp_flicker_blind(uint32_t mains_hz, uint32_t fps_num, uint32_t fps_den)
{
	uint32_t f2 = 2U * mains_hz, rem;

	if (!mains_hz || mains_hz > 1000U || !fps_num || !fps_den || fps_den > 0xffffU || fps_num > 0x0fffffffU)
		return 0;
	rem = (f2 * fps_den) % fps_num;		/* fractional flicker periods per frame x fps_num (< 2^27, 32-bit) */
	return rem * 16U < fps_num || rem * 16U > 15U * fps_num;
}

/* AUTO gate: 1 = the deflicker split may go below the first node this AE run */
static inline int tx_isp_flicker_auto_short(const struct tx_isp_flicker *f, int auto_mode)
{
	return auto_mode && f->on && !f->latch && !f->flag;
}

/*
 * Lifted vendor AE (T21 / T23): AUTO as the input word of the vendor deflicker split, _deflicker_para word 1 (gain
 * mode; T31 split: 0 = whole lines below the first node, 1 = hold the first node, else target-scaled node).  pre: when
 * AUTO may go short this run and the bin gain mode is not 0, the word is set to 0 and the bin value kept in *saved
 * (returns 1); post: the bin value goes back unless a reload wrote a new value during the run.
 */
static inline int tx_isp_flicker_auto_pre(const struct tx_isp_flicker *f, int auto_mode, uint32_t *para, uint32_t *saved)
{
	if (!tx_isp_flicker_auto_short(f, auto_mode) || para[1] == 0)
		return 0;
	*saved = para[1];
	para[1] = 0;
	return 1;
}

static inline void tx_isp_flicker_auto_post(int active, uint32_t *para, uint32_t saved)
{
	if (active && para[1] == 0)
		para[1] = saved;
}

#endif /* TX_ISP_FLICKER_H */
