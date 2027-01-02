/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_gamma_plus (openimp #1163, OIMP Plus, beyond vendor, default = vendor LUT): EV-driven gamma strength for the
 * old SoCs (T31 / T23 / T21), from the T40 / T41 vendor gamma.
 *
 * T41 vendor (H20250310a, driver/t41/tx_isp_t41_gamma.h, 10 000-case OEM oracle tools/build_t41_gamma_oracle.sh):
 * tisp_gamma_interp_by_ev (0x43490) picks a strength 0..255 from ten EV knots and ten byte strengths (linear
 * interpolation, 32-bit wrap of the numerator kept); tisp_gamma_strength_transform (0x433ac) blends the calibration
 * curve with a linear 32-step ramp: out[i] = (curve[i] * s' + i * 32 * (256 - s') + 128) >> 8, s' = strength +
 * (strength >> 7), out[128] = 4095.  Strength 255 is the calibration curve itself, 0 the linear ramp (less contrast
 * boost in the shadows, so less visible noise at high gain).
 *
 * The old SoCs have a static gamma LUT (bin, day / night refresh, SetGammaAttr) and no EV law.  This core gives
 * them the T41 law: tx_isp_gamma_plus_ev() runs on the EV event (EV in the T41 unit = integration lines x linear
 * gain, i.e. the Q10 event EV >> 10, high word in bits 22+ as the vendor ADR / defog do) and asks for a LUT rewrite
 * when the strength changed; tx_isp_gamma_plus_lut() hands the LUT writer the transformed curve while the strength
 * is below 255.  Default: all strengths 255 -> the writer gets the vendor LUT pointer back untouched (byte-identical
 * registers), the EV hook never asks for a write.  As on T41, a user curve (SetGammaAttr -> tisp_s_Gamma) fixes the
 * gamma: the law stands down (fixed = 1) until the user writes 0 to the fixed parameter.
 * Invalid parameters (knots not strictly increasing, a strength > 255) fail like the T41 function: no change.
 */
#ifndef TX_ISP_GAMMA_PLUS_H
#define TX_ISP_GAMMA_PLUS_H

#define TX_ISP_GAMMA_PLUS_KNOTS		10
#define TX_ISP_GAMMA_PLUS_POINTS	129

/* T41 knots of the stock bins' linear gamma block (sc5336 / sc4336p night bank); unused while all strengths are 255 */
#define TX_ISP_GAMMA_PLUS_KNOT_INIT \
	{ 50, 300, 800, 1600, 3200, 6400, 12800, 25600, 51200, 81940 }
#define TX_ISP_GAMMA_PLUS_STR_INIT \
	{ 255, 255, 255, 255, 255, 255, 255, 255, 255, 255 }

struct tx_isp_gamma_plus {
	unsigned int cur;	/* strength of the LUT in the registers (255 = vendor LUT), valid when set */
	unsigned int set;	/* cur valid (an EV event asked for a strength) */
	unsigned int ev;	/* last EV seen (T41 unit) */
	unsigned int updates;	/* LUT rewrites asked for by the EV law */
	unsigned int bad;	/* events with invalid knots / strengths (no change) */
	unsigned int fixed;	/* 1 = user curve set, law stands down (write 0 to resume) */
	unsigned int stops;	/* times a user curve stopped a running law (review 2 G4: visible, not silent) */
};

/* tisp_gamma_interp_by_ev (T41 0x43490) on separate knot / strength arrays; high_ev forces the last strength. */
static inline int tx_isp_gamma_plus_strength(const unsigned int *knot, const unsigned int *str,
		unsigned int ev, unsigned int high_ev, unsigned int *out)
{
	unsigned int i, value;

	if (!knot || !str || !out)
		return -1;
	for (i = 1; i < TX_ISP_GAMMA_PLUS_KNOTS; ++i)
		if (knot[i] <= knot[i - 1])
			return -1;
	for (i = 0; i < TX_ISP_GAMMA_PLUS_KNOTS; ++i)
		if (str[i] > 255)
			return -1;
	value = str[9];
	for (i = 0; !high_ev && i < TX_ISP_GAMMA_PLUS_KNOTS; ++i) {
		unsigned int high = knot[i];

		if (ev < high) {
			value = str[0];
			if (i) {
				unsigned int low = knot[i - 1];

				value = (str[i - 1] * (high - ev) + str[i] * (ev - low) +
					((high - low) >> 1)) / (high - low);
			}
			break;
		}
	}
	*out = value;
	return 0;
}

/* tisp_gamma_strength_transform (T41 0x433ac): in[0..127] (12-bit) -> out[0..128], out[128] = 4095.
 * in32 != 0: in points to 32-bit LUT words (T21), else to 16-bit points. */
static inline int tx_isp_gamma_plus_curve(const void *in, int in32, unsigned int strength,
		unsigned short *out)
{
	unsigned int i, scale = strength + (strength >> 7), acc = 0;

	if (!in || !out || strength > 255)
		return -1;
	for (i = 0; i < 128; ++i) {
		unsigned int v = in32 ? ((const unsigned int *)in)[i] : ((const unsigned short *)in)[i];

		if (v > 4095)
			return -1;
	}
	for (i = 0; i < 128; ++i) {
		unsigned int v = in32 ? ((const unsigned int *)in)[i] : ((const unsigned short *)in)[i];

		out[i] = (unsigned short)((v * scale + acc + 128U) >> 8);
		acc += 8192U - (scale << 5);
	}
	out[128] = 4095;
	return 0;
}

/* EV event: ev / aux = the Q10 event pair.  Returns 1 when the LUT must be rewritten (strength changed). */
static inline int tx_isp_gamma_plus_ev(struct tx_isp_gamma_plus *st, const unsigned int *knot,
		const unsigned int *str, unsigned int ev, unsigned int aux)
{
	unsigned int k[TX_ISP_GAMMA_PLUS_KNOTS], s[TX_ISP_GAMMA_PLUS_KNOTS], i, v, all = 1, want;

	for (i = 0; i < TX_ISP_GAMMA_PLUS_KNOTS; ++i) {
		k[i] = knot[i];		/* one snapshot: the arrays are writable module parameters */
		s[i] = str[i];
		all &= s[i] == 255;
	}
	if (all && (!st->set || st->cur == 255))
		return 0;		/* default: nothing to do, the registers hold the vendor LUT */
	st->ev = (aux << 22) | (ev >> 10);
	if (st->fixed) {
		want = 255;
	} else if (tx_isp_gamma_plus_strength(k, s, st->ev, 0, &v)) {
		st->bad++;
		return 0;
	} else {
		want = v;
	}
	if (st->set ? want == st->cur : want == 255)
		return 0;
	st->cur = want;
	st->set = 1;
	st->updates++;
	return 1;
}

/* User curve (tisp_s_Gamma): the law stands down, the registers get the user curve untouched (T41 fixed curve). */
static inline void tx_isp_gamma_plus_fix(struct tx_isp_gamma_plus *st)
{
	if (!st->fixed)
		st->stops++;
	st->fixed = 1;
	st->cur = 255;
	st->set = 1;
}

/* SetGamma mode 0 (openimp #2185): the registers hold the tuned curve again, the law resumes with the next EV event. */
static inline void tx_isp_gamma_plus_resume(struct tx_isp_gamma_plus *st)
{
	st->fixed = 0;		/* tx_isp_gamma_plus_fix left strength 255 */
}

/* LUT writer: NULL = program the vendor LUT unchanged (default, fixed curve, WDR LUT, strength 255); else buf
 * (129 points) holding the transformed curve.  linear = 0 (WDR LUT): always the vendor LUT. */
static inline const unsigned short *tx_isp_gamma_plus_lut(const struct tx_isp_gamma_plus *st, const void *lut,
		int in32, int linear, unsigned short *buf)
{
	unsigned int s = st->cur;

	if (!st->set || s >= 255 || st->fixed || !linear)
		return 0;
	if (tx_isp_gamma_plus_curve(lut, in32, s, buf))
		return 0;
	return buf;
}

/*
 * Toe form (openimp #1163, T31 gamma_ev_toe): the T41 law mixes the whole curve with a straight line, so a lower strength
 * darkens the whole picture (mean luma 88 -> 47 at strength 0).  A tone curve cannot change the ratio of signal to
 * noise of a tone; what it can do is to keep the tones that carry the picture and take amplification from the toe,
 * where the noise sits.  Strength rises from s at point 0 to the vendor curve at point toe; from there on the curve is
 * the vendor's.  toe 0 = the T41 law.  A result that is not rising is refused (vendor curve).
 */
static inline const unsigned short *tx_isp_gamma_plus_lut_toe(const struct tx_isp_gamma_plus *st, const void *lut,
		int in32, int linear, unsigned int toe, unsigned short *buf)
{
	unsigned int i, s = st->cur + (st->cur >> 7);

	if (!toe)
		return tx_isp_gamma_plus_lut(st, lut, in32, linear, buf);
	if (!st->set || st->cur >= 255 || st->fixed || !linear || toe > 128)
		return 0;
	for (i = 0; i < 129; ++i) {
		unsigned int v = in32 ? ((const unsigned int *)lut)[i] : ((const unsigned short *)lut)[i];
		unsigned int w = i < toe ? s + (256 - s) * i / toe : 256;

		if (v > 4095)
			return 0;
		buf[i] = (unsigned short)((v * w + i * 32 * (256 - w) + 128) >> 8);
		if (i && buf[i] < buf[i - 1])
			return 0;
	}
	return buf;
}
#endif
