/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_awb_plus "hold and follow" (openimp #1133, beyond vendor, default off): an answer to frames in which the colour
 * temperature detection has no usable evidence.
 *
 * Two faults of the stock flow: (1) no zone with weight -> the gains jump to the calibration point; (2) hardly any
 * weight (a saturated colour fills the frame, a few zones touch the rim of the weight mesh) -> those few zones decide.
 * Here both count as "weak".  Evidence = spatially weighted mean of the weight mesh over the zones with pixels
 * (0..256).  While weak, the median light point of the last 4 s with good evidence is held, and it follows the light: a lamp
 * change multiplies the R/G and B/G of every zone by the same factor, a moving object does not.  So each weak frame is
 * compared with a reference frame of the same scene; when most zones moved by one common factor, the held point moves
 * by it too.  A factor that leads to a point without weight in the mesh is no light (one colour card replaced by
 * another): the hold is given up and the stock answer stands, so the result is never worse than stock there.
 */
#ifndef TX_ISP_AWB_FOLLOW_H
#define TX_ISP_AWB_FOLLOW_H

#define TX_ISP_AWB_FOLLOW_ZONES	225U
#define TX_ISP_AWB_FOLLOW_RING	16U	/* good points, one every FOLLOW_STEP good frames: about 4 s at 25 fps */
#define TX_ISP_AWB_FOLLOW_STEP	6U
#define TX_ISP_AWB_FOLLOW_MIN	12U	/* zones needed for a common factor */
#define TX_ISP_AWB_FOLLOW_REKEY	8U	/* frames without a common factor: the scene is another one */
#define TX_ISP_AWB_FOLLOW_ENTER	8U	/* evidence below this is weak (256 = every zone on the white locus) */
#define TX_ISP_AWB_FOLLOW_LEAVE	16U	/* and is good again from here */

struct tx_isp_awb_follow_in {
	const unsigned int *rg, *bg;	/* 225 each, axis units << q, NOT clamped to the axes */
	const unsigned int *pix;	/* 0 = zone cleared */
	const unsigned int *spatial;
	const unsigned int *axis_r, *axis_b;	/* 15 rising knots */
	const unsigned int *mesh;	/* 15 x 15 weights, row = B/G */
	unsigned int q;
};

struct tx_isp_awb_follow {
	unsigned int ring[TX_ISP_AWB_FOLLOW_RING][2];	/* R/G, B/G (axis units) */
	unsigned int ring_n, ring_i, tick;
	unsigned int weak;		/* 1 = holding */
	unsigned int base[2], held[2];	/* axis units << 4 */
	unsigned int ref_ok, odd;
	unsigned int ref_r[TX_ISP_AWB_FOLLOW_ZONES], ref_b[TX_ISP_AWB_FOLLOW_ZONES];
	unsigned char hist[256];
	/* read-only figures */
	unsigned int evidence, frames, moved, given_up;
};

static inline unsigned int tx_isp_awb_follow_near(const unsigned int *axis, unsigned int v)
{
	unsigned int i;

	for (i = 0; i < 14 && v > (axis[i] + axis[i + 1]) / 2; ++i)
		;
	return i;
}

/* weight of a point (axis units): nearest mesh node, clamped to the axes as the stock detector does */
static inline unsigned int tx_isp_awb_follow_weight(const struct tx_isp_awb_follow_in *in, unsigned int rg,
		unsigned int bg)
{
	return in->mesh[tx_isp_awb_follow_near(in->axis_b, bg) * 15 + tx_isp_awb_follow_near(in->axis_r, rg)];
}

static inline unsigned int tx_isp_awb_follow_evidence(const struct tx_isp_awb_follow_in *in)
{
	unsigned int i, sum = 0, all = 0;

	for (i = 0; i < TX_ISP_AWB_FOLLOW_ZONES; ++i) {
		unsigned int s = in->spatial[i] > 255 ? 255 : in->spatial[i], w;

		if (!in->pix[i] || !s)
			continue;
		w = tx_isp_awb_follow_weight(in, in->rg[i] >> in->q, in->bg[i] >> in->q);
		sum += s * (w > 256 ? 256 : w);
		all += s;
	}
	return all ? sum / all : 0;
}

/* now / ref as Q6, clamped to 0..255 (0 = not comparable) */
static inline unsigned int tx_isp_awb_follow_q6(unsigned int now, unsigned int ref)
{
	unsigned int v;

	while (now >= (1U << 25)) {
		now >>= 1;
		ref >>= 1;
	}
	if (!ref)
		return 0;
	v = ((now << 6) + ref / 2) / ref;
	return v > 255 ? 255 : v;
}

/* common factor (Q10) of one channel: most frequent Q6 ratio +-2 bins, then the sum ratio of those zones.
 * Returns the number of zones behind it, *n = comparable zones. */
static inline unsigned int tx_isp_awb_follow_factor(const struct tx_isp_awb_follow_in *in, const unsigned int *now,
		const unsigned int *ref, unsigned char *hist, unsigned int *n, unsigned int *f)
{
	unsigned int i, v, best = 0, at = 0, cnt = 0, sn = 0, sr = 0;

	for (i = 0; i < 256; ++i)
		hist[i] = 0;
	*n = 0;
	for (i = 0; i < TX_ISP_AWB_FOLLOW_ZONES; ++i) {
		if (!in->pix[i] || !in->spatial[i] || !ref[i])
			continue;
		v = tx_isp_awb_follow_q6(now[i], ref[i]);
		hist[v]++;
		(*n)++;
	}
	for (i = 2; i < 254; ++i) {
		v = (unsigned int)hist[i - 2] + hist[i - 1] + hist[i] + hist[i + 1] + hist[i + 2];
		if (v > best) {
			best = v;
			at = i;
		}
	}
	for (i = 0; best && i < TX_ISP_AWB_FOLLOW_ZONES; ++i) {
		if (!in->pix[i] || !in->spatial[i] || !ref[i])
			continue;
		v = tx_isp_awb_follow_q6(now[i], ref[i]);
		if (v + 3 < at || v > at + 3)
			continue;
		sn += now[i] >> in->q;
		sr += ref[i] >> in->q;
		cnt++;
	}
	*f = sr ? ((sn << 10) + sr / 2) / sr : 1024;
	return cnt;
}

static inline void tx_isp_awb_follow_key(struct tx_isp_awb_follow *st, const struct tx_isp_awb_follow_in *in)
{
	unsigned int i, n = 0;

	for (i = 0; i < TX_ISP_AWB_FOLLOW_ZONES; ++i) {
		unsigned int ok = in->pix[i] && in->spatial[i];

		st->ref_r[i] = ok ? in->rg[i] : 0;
		st->ref_b[i] = ok ? in->bg[i] : 0;
		n += ok;
	}
	st->base[0] = st->held[0];
	st->base[1] = st->held[1];
	st->ref_ok = n >= TX_ISP_AWB_FOLLOW_MIN;
	st->odd = 0;
}

static inline void tx_isp_awb_follow_reset(struct tx_isp_awb_follow *st)
{
	st->ring_n = 0;
	st->ring_i = 0;
	st->tick = 0;
	st->weak = 0;
	st->ref_ok = 0;
}

static inline unsigned int tx_isp_awb_follow_median(const struct tx_isp_awb_follow *st, unsigned int c)
{
	unsigned int i, k, below, same;

	for (i = 0; i < st->ring_n; ++i) {
		for (below = same = k = 0; k < st->ring_n; ++k) {
			below += st->ring[k][c] < st->ring[i][c];
			same += st->ring[k][c] == st->ring[i][c];
		}
		if (below <= st->ring_n / 2 && below + same > st->ring_n / 2)
			return st->ring[i][c];
	}
	return st->ring[0][c];
}

/*
 * One detector result: failed = the stock status (1 = no weight), out = its R/G, B/G (axis units).
 * Returns 1 when out was replaced by the held point, 0 when the stock result stands.
 */
static inline int tx_isp_awb_follow_frame(struct tx_isp_awb_follow *st, const struct tx_isp_awb_follow_in *in,
		unsigned int failed, unsigned int out[2])
{
	unsigned int e, n, m, at, f[2], r, b;

	e = st->evidence = tx_isp_awb_follow_evidence(in);
	if (!failed && e >= (st->weak ? TX_ISP_AWB_FOLLOW_LEAVE : TX_ISP_AWB_FOLLOW_ENTER)) {
		st->weak = 0;
		if (st->tick++ % TX_ISP_AWB_FOLLOW_STEP == 0) {
			at = st->ring_i % TX_ISP_AWB_FOLLOW_RING;
			st->ring[at][0] = out[0];
			st->ring[at][1] = out[1];
			st->ring_i = (at + 1) % TX_ISP_AWB_FOLLOW_RING;
			if (st->ring_n < TX_ISP_AWB_FOLLOW_RING)
				st->ring_n++;
		}
		return 0;
	}
	if (!st->weak) {
		if (!st->ring_n)
			return 0;	/* nothing good seen since the start: stock */
		/* median of the last good points: an object that slid in has bent only the newest of them */
		st->held[0] = tx_isp_awb_follow_median(st, 0) << 4;
		st->held[1] = tx_isp_awb_follow_median(st, 1) << 4;
		st->weak = 1;
		tx_isp_awb_follow_key(st, in);
	} else if (!st->ref_ok) {
		tx_isp_awb_follow_key(st, in);
	} else {
		r = tx_isp_awb_follow_factor(in, in->rg, st->ref_r, st->hist, &n, &f[0]);
		b = tx_isp_awb_follow_factor(in, in->bg, st->ref_b, st->hist, &m, &f[1]);
		if (n < TX_ISP_AWB_FOLLOW_MIN) {
			st->ref_ok = 0;		/* dark or all zones cleared: plain hold */
		} else if (r * 4 >= n * 3 && b * 4 >= m * 3) {
			unsigned int h0 = (st->base[0] * f[0] + 512) >> 10, h1 = (st->base[1] * f[1] + 512) >> 10;

			st->odd = 0;
			if (f[0] > 1008 && f[0] < 1040 && f[1] > 1008 && f[1] < 1040) {
				h0 = st->base[0];	/* statistics noise: no gain movement */
				h1 = st->base[1];
			} else if (!tx_isp_awb_follow_weight(in, h0 >> 4, h1 >> 4)) {
				tx_isp_awb_follow_reset(st);
				st->given_up++;
				return 0;
			} else {
				st->moved++;
			}
			st->held[0] = h0;
			st->held[1] = h1;
		} else if (++st->odd >= TX_ISP_AWB_FOLLOW_REKEY) {
			tx_isp_awb_follow_key(st, in);
		}
	}
	out[0] = (st->held[0] + 8) >> 4;
	out[1] = (st->held[1] + 8) >> 4;
	st->frames++;
	return 1;
}
#endif
