/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #1104 (P1, beyond vendor, default off): faster AE fall after a large brightness rise.
 *
 * The stock AE step (ae0_tune2, T21/T23/T31 and T40/T41 alike) lowers the exposure by
 *   1 - dn x e                       (e >= dn_knee)
 *   1 - dn x e^2 / (1 - e)           (e <  dn_knee)
 * per AE run, e = |luma - target| / luma, dn raised by boost x (over-exposed share)^2 / 128 (_exp_parameter[7] with
 * antiflicker off, [8] with antiflicker on), and every move is at least min_step.  The stock bins of sc2336p-t23,
 * sc1a4t-t23, sc2336-t31, sc4336p-t31 and sc830ai-t40 carry the same set: dn 0x9a (0.15), min 4, dn_knee 0x200
 * (0.5), boost 1..2 (Q10, _AePointPos 10).  A clipped picture therefore falls by ~0.2 stop per frame on every SoC;
 * the light-box gap (T40 1.7 s, T23 4.7 s) is frame rate (15 vs 20 fps), EV distance (8.7 vs 6.3 stops) and the
 * min-step tail, not a different law (openimp #1104).
 *
 * ae_speed: 0 = the bin values (vendor), 1 = T40-equal set, 2 = fast set, 3 = custom (ae_speed_dn / _dnk / _min /
 * _boost / _hist, 0 = keep the bin value).  dn / dnk / min are given in Q10 and scaled to the bank's Q.  The stock params
 * refresh (day/night switch) reloads the bin words: a change behind our back is taken as the new bin snapshot and
 * the set is applied again; ae_speed back to 0 restores the snapshot.
 */
#ifndef TX_ISP_AE_SPEED_H
#define TX_ISP_AE_SPEED_H

/* word order: ae_ev_step[0] (dn), ae_ev_step[4] (dn_knee), ae_ev_step[2] (min step), _exp_parameter[7], [8], [2] */
#define TX_ISP_AE_SPEED_N 6

struct tx_isp_ae_speed_state {
	uint32_t bin[TX_ISP_AE_SPEED_N];	/* stock words while a set is active */
	uint32_t set[TX_ISP_AE_SPEED_N];	/* words we wrote */
	int active;
};

/*
 * presets (dn, dn_knee, min step in Q10, boost, luma history length); host closed-loop simulation + stock-module
 * replay, openimp #1104.  Both sets also take the luma history of the sc830ai-t40 / sc2336p-t23 bins (1 frame):
 * with the 15-frame weighted history of sc1a4t-t23 / sc2336-t31 / sc4336p-t31 the larger steps act on a lagging
 * luma and the loop oscillates (T23 sc1a4t device, AE comp step 255 -> 20: EV swings ~60x with a 1.8 s period).
 */
static const uint32_t tx_isp_ae_speed_presets[3][5] = {
	{ 0, 0, 0, 0, 0 },		/* 0: vendor */
	{ 0x133, 0x100, 8, 0, 1 },	/* 1: T40-equal: dn 0.30, knee 0.25, min 0.8 %, history 1 */
	{ 0x100, 0x100, 8, 128, 1 },	/* 2: fast: dn 0.25 + clip boost 128, knee 0.25, min 0.8 %, history 1 */
};

static inline uint32_t tx_isp_ae_speed_q(uint32_t v_q10, uint32_t q)
{
	if (q >= 10U)
		return q - 10U < 16U ? v_q10 << (q - 10U) : v_q10;
	return v_q10 >> (10U - q);
}

/*
 * step = ae_ev_step (5 words), expp = _exp_parameter (11 words), q = _AePointPos[0].  custom = the five ae_speed_*
 * values for mode 3 (dn, dnk, min, boost, hist).  Returns 1 when words were written.
 */
static inline int tx_isp_ae_speed_apply(uint32_t *step, uint32_t *expp, uint32_t q, int mode, const uint32_t *custom,
				     struct tx_isp_ae_speed_state *s)
{
	uint32_t *w[TX_ISP_AE_SPEED_N] = { &step[0], &step[4], &step[2], &expp[7], &expp[8], &expp[2] };
	uint32_t want[TX_ISP_AE_SPEED_N];
	const uint32_t *p;
	int i, changed = 0;

	if (s->active) {
		for (i = 0; i < TX_ISP_AE_SPEED_N; i++)
			if (*w[i] != s->set[i])
				break;
		if (i < TX_ISP_AE_SPEED_N) {	/* stock refresh reloaded the bank: new snapshot */
			for (i = 0; i < TX_ISP_AE_SPEED_N; i++)
				s->bin[i] = *w[i];
		}
	} else {
		for (i = 0; i < TX_ISP_AE_SPEED_N; i++)
			s->bin[i] = *w[i];
	}
	if (mode <= 0 || mode > 3) {
		if (s->active) {
			for (i = 0; i < TX_ISP_AE_SPEED_N; i++)
				*w[i] = s->bin[i];
			s->active = 0;
			return 1;
		}
		return 0;
	}
	p = mode == 3 ? custom : tx_isp_ae_speed_presets[mode];
	want[0] = p[0] ? tx_isp_ae_speed_q(p[0], q) : s->bin[0];
	want[1] = p[1] ? tx_isp_ae_speed_q(p[1], q) : s->bin[1];
	want[2] = p[2] ? tx_isp_ae_speed_q(p[2], q) : s->bin[2];
	want[3] = p[3] ? p[3] : s->bin[3];
	want[4] = p[3] ? p[3] : s->bin[4];
	want[5] = p[4] ? p[4] : s->bin[5];
	for (i = 0; i < TX_ISP_AE_SPEED_N; i++) {
		if (*w[i] != want[i]) {
			*w[i] = want[i];
			changed = 1;
		}
		s->set[i] = want[i];
	}
	s->active = 1;
	return changed;
}

#endif /* TX_ISP_AE_SPEED_H */
