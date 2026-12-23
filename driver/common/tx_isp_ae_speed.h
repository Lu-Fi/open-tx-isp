/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #1104 (P1, beyond vendor, default off): faster AE fall after a large brightness rise.
 *
 * The stock AE step (ae0_tune2, T21/T23/T31 and T40/T41 alike) lowers the exposure by
 *   1 - dn x e                       (e >= dn_knee)
 *   1 - dn x e^2 / (1 - e)           (e <  dn_knee)
 * per AE run, e = |luma - target| / luma, dn raised by boost x (over-exposed share)^2 / 128 (_exp_parameter[7] with
 * antiflicker off, [8] with antiflicker on), and every move is at least min_step.  The stock bins of sc2336p-t23,
 * sc1a4t-t23, sc2336-t31, sc4336p-t31 and sc830ai-t40 carry the same step words: dn 0x9a (0.15), min 4, dn_knee
 * 0x200 (0.5) (Q10, _AePointPos 10).  The boost words differ: _exp_parameter[7] / [8] = 1 / 2 in sc4336p-t31, 1 / 0x1e
 * (30 with antiflicker on) in sc2336-t31 / sc2336p-t31 (file 0x198 + 4 x 7 / 8); the T31 luma history word [2] is
 * 0xd2a in all three (the law clamps it to 15) and EffectFrame [10] = 2 (openimp #1160).  A clipped picture therefore
 * falls by ~0.2 stop per frame on every SoC;
 * the light-box gap (T40 1.7 s, T23 4.7 s) is frame rate (15 vs 20 fps), EV distance (8.7 vs 6.3 stops) and the
 * min-step tail, not a different law (openimp #1104).
 *
 * ae_speed: 0 = the bin values (vendor), 1 = T40-equal set, 2 = fast set, 3 = custom (ae_speed_dn / _dnk / _min /
 * _boost / _hist, 0 = keep the bin value).  dn / dnk / min are given in Q10 and scaled to the bank's Q; mode 3 clamps
 * them to dn <= 0x3ff, dnk <= 0x200, min <= 0x100, boost <= 128, hist <= 15 (dn >= 1.0 or a larger knee / boost lets
 * the fall factor wrap below zero: one full-white run, openimp #1160).
 * Bin snapshot per word (openimp #1160): a bank word that differs from the value we wrote is taken as the new bin
 * value of that word only, so a partial writer (tuning tool: read one array, change one word, write it back; a
 * day/night reload an AE run falls into) never turns our set values into "the bin".  A driver that reloads the
 * whole bank calls tx_isp_ae_speed_bank_loaded() after it: the next run takes all words as the new bin.  ae_speed
 * back to 0 restores the snapshot.
 */
#ifndef TX_ISP_AE_SPEED_H
#define TX_ISP_AE_SPEED_H

/* word order: ae_ev_step[0] (dn), ae_ev_step[4] (dn_knee), ae_ev_step[2] (min step), _exp_parameter[7], [8], [2],
 * ae_ev_step[3] (up knee), ae_ev_step[1] (up step) (openimp #1155; T40 / T41 pass NULL for the last two: their law has
 * its own rise words) */
#define TX_ISP_AE_SPEED_N 8

struct tx_isp_ae_speed_state {
	uint32_t bin[TX_ISP_AE_SPEED_N];	/* stock words while a set is active */
	uint32_t set[TX_ISP_AE_SPEED_N];	/* words we wrote */
	int active;
	int reload;	/* the whole bank was reloaded from the bin: next run snapshots all words */
};

/* call after a full reload of the bank words from the bin (day/night params refresh, bin load), openimp #1160 */
static inline void tx_isp_ae_speed_bank_loaded(struct tx_isp_ae_speed_state *s)
{
	s->reload = 1;
}

/* mode 3 limits (Q10 for dn / dnk / min): the fall factor stays in (0, 1] whatever the boost adds */
static inline uint32_t tx_isp_ae_speed_custom_clamp(int i, uint32_t v)
{
	uint32_t max = i == 0 ? 0x3ffU : i == 1 ? 0x200U : i == 2 ? 0x100U : i == 3 ? 128U : 15U;

	return v > max ? max : v;
}

/*
 * presets (dn, dn_knee, min step in Q10, boost, luma history length); host closed-loop simulation + stock-module
 * replay, openimp #1104.  Both sets also take the luma history of the sc830ai-t40 / sc2336p-t23 bins (1 frame):
 * with the 15-frame weighted history of sc1a4t-t23 / sc2336-t31 / sc4336p-t31 the larger steps act on a lagging
 * luma and the loop oscillates (T23 sc1a4t device, AE comp step 255 -> 20: EV swings ~60x with a 1.8 s period).
 */
/* a driver whose lifted code depends on the .rodata layout (T40 / T41: section anchors, stray offsets) defines
 * TX_ISP_AE_SPEED_RO to a section of its own before the include */
#ifndef TX_ISP_AE_SPEED_RO
#define TX_ISP_AE_SPEED_RO
#endif
/*
 * openimp #1155: both sets also take the up knee 0x66 (0.1, bin 0x400): below the knee the stock rise is quadratic in
 * the error and the last stop before the target ran at the minimum step (T31 box, set 1, AE comp 20 -> 255: 4.6 s of
 * 5.31 s).  The rise coefficient becomes 0x64 (0.1): the T31 / T23 bins carry 0x33 (sc4336p-t31 0x1c4 + 4, T23 .data
 * 0xccd Q16), with which the rise after a darkening takes 1.9-2.1 s (sim audit/oimpplus1203/ae/m4_up33.txt); 0x80 /
 * 0x9a overshoot again at EffectFrame 2 (m4sweep.txt).  Together with the per-run factor clamp
 * below (tx_isp_ae_speed_fall_floor / _rise_cap) the rise is as fast as the fall without overshoot.
 */
static const uint32_t tx_isp_ae_speed_presets[5][7] TX_ISP_AE_SPEED_RO = {
	{ 0, 0, 0, 0, 0, 0, 0 },		/* 0: vendor */
	{ 0x133, 0x100, 8, 0, 1, 0x66, 0x64 },	/* 1: T40-equal: dn 0.30, knee 0.25, min 0.8 %, history 1, up knee 0.1, up 0.1 */
	{ 0x100, 0x100, 8, 128, 1, 0x66, 0x64 },	/* 2: fast: dn 0.25 + clip boost 128 (fall only where wired, #1126), knee 0.25, min 0.8 %, history 1, up knee / up 0.1 */
	{ 0, 0, 0, 0, 0, 0, 0 },		/* 3: custom (ae_speed_* parameters) */
	{ 0x133, 0x100, 8, 0, 1, 0x66, 0x64 },	/* 4: set 1 words + the latency-compensated law where wired (T31, #1158) */
};

/*
 * Set 2 on a driver that wires the two helpers below (T31, openimp #1126): the boost word of set 2 acts on the
 * over-exposed (fall) step only - the under-exposed (rise) step keeps the bin's boost, so the dark share of a dim
 * picture no longer pushes the up step to ~1.0 (a dead-beat jump that the 1-2 frame AE latency applied twice: T31 light
 * box, AE comp 20 -> 255, EV 17.8x the settled value) - and one fall run lowers the EV by at most half (T40
 * tisp_ae_long_tune2 keeps the factor in 0.5..1.5 inside the law; T31 / T23 have no limit: the boosted fall undershot
 * the target 40x and rang twice).  Sets 0 and 3 are not affected; the rise boost of sets 1 / 2 / 4 is at most 2 (below).
 * Wired on T31 (C law), T21 / T23 (lifted law: tx_isp_ae_speed_tune_split / _fall_floor_hl below, openimp #1157) and
 * T40 (rise boost only: the T40 law already keeps the fall factor >= 0.5).  T41 maps set 2 to set 1 (its law is
 * generated code; set 1 = the same words without the boost).
 */
#define TX_ISP_AE_SPEED_FAST 2
#define TX_ISP_AE_SPEED_LATCOMP 4

static inline int tx_isp_ae_speed_limited(int mode)
{
	return mode == 1 || mode == TX_ISP_AE_SPEED_FAST || mode == TX_ISP_AE_SPEED_LATCOMP;
}

/*
 * openimp #1155 (review 2 S2, 2026-12-03): the rise step of every limited set (1, 2, 4) takes at most boost 2 (the
 * sc4336p-t31 word, with which all set tables were simulated).  sc2336-t31 / sc2336p-t23 carry boost 30 with
 * antiflicker on (_exp_parameter[8]); with it the dark share pushes the up step to ~0.33 and set 1 overshot a lamp
 * step to 1/16 or 1/4 by 1.13-1.15x at EffectFrame 2 (1.65-1.73x one run later).  Sim with the real words
 * (audit/oimpplus1203b/fix/boost.txt): boost 30 kept 0.87 s / 1.13x and 0.73 s / 1.15x, rise boost <= 2 0.47 s / 1.00x
 * and 0.53 s / 1.00x; bins with boost 1 / 2 are unchanged; the fall keeps the bin boost (set 2: its own 128).
 */
#define TX_ISP_AE_SPEED_UP_BOOST_MAX 2U

/* the boost word the under-exposed step uses: min(bin word, 2) while a limited set is active, else the live word */
static inline uint32_t tx_isp_ae_speed_up_boost(const struct tx_isp_ae_speed_state *s, int mode, int word, uint32_t live)
{
	uint32_t b;

	if (!s->active || !tx_isp_ae_speed_limited(mode))
		return live;
	b = s->bin[word];
	return (int32_t)b > (int32_t)TX_ISP_AE_SPEED_UP_BOOST_MAX ? TX_ISP_AE_SPEED_UP_BOOST_MAX : b;
}

/* T40 (own law with its own rise words, not simulated with the cap): the bin word while set 2 is active (#1157) */
static inline uint32_t tx_isp_ae_speed_up_boost_set2(const struct tx_isp_ae_speed_state *s, int mode, int word,
						     uint32_t live)
{
	return mode == TX_ISP_AE_SPEED_FAST && s->active ? s->bin[word] : live;
}

/*
 * openimp #1155 (beyond vendor, user OK 2026-12-03): sets 1 and 2 keep the per-run EV factor in 0.5..1.5 like the T40
 * law (tisp_ae_long_tune2; T41 0.75..1.25).  T21 / T23 / T31 have no limit: after a darkening the unbounded rise
 * factor (1 + up x err with err = target / luma - 1) acts on a luma that is EffectFrame + 1 runs old and the EV
 * overshoots (sim, lamp to 1/16, EffectFrame 2: 1.67x the settled EV; 1.00x with the clamp).  Sets 0 and 3 unlimited.
 */
/*
 * openimp #1158 (beyond vendor, never a default): ae_speed 4 = latency-compensated step law.  The stock law scales the
 * newest EV command by a factor from a luma that is EffectFrame + 1 runs old; the vendor keeps that delay itself
 * (_exp_parameter[10] = EffectFrame, delay line ev0_cache[]).  Set 4 predicts the luma the picture will have once the
 * pending commands arrive, luma x ev0_cache[0] / ev0_cache[EffectFrame] at the start of the run (factor 1/4..4,
 * tx_isp_ae_speed_predict), and steps it with one linear law, gain 0.4, no knee (tx_isp_ae_speed_law4) whenever the
 * measured luma is below the target; an over-exposed (possibly clipped) measured luma takes the set-1 stock law on the
 * measured luma, whose clip boost the linear law lacks.  Words, #1155 clamp and #1156 guard as set 1.  Sim
 * (audit/oimpplus1203/ae/final_steps.txt, EffectFrame 2 = 3 runs): lamp to 1/4 0.53 -> 0.27 s, x0.7 0.53 -> 0.20 s,
 * AE comp rise 3.67 -> 2.00 s, falls equal, EV excursion <= 1.01x; EffectFrame one run too short (real delay 4 runs):
 * 1.35-1.40x on a rise (set 1 there 1.15-1.40x).  Drivers without the law run set 4 as set 1.
 */
#define TX_ISP_AE_SPEED_L4_GAIN 0x19a	/* Q10, 0.4 */


/* openimp #1166: a u64 "/" makes gcc call __udivdi3, which the 3.10 MIPS kernel does not export (insmod fails) */
#ifdef __KERNEL__
#include <linux/math64.h>
static inline uint64_t tx_isp_ae_speed_div_u64(uint64_t n, uint32_t d) { return div_u64(n, d); }
#else
static inline uint64_t tx_isp_ae_speed_div_u64(uint64_t n, uint32_t d) { return n / d; }
#endif

/* luma x ev_now / ev_eff, the factor kept in 1/4..4; luma unchanged without a delay-line value */
static inline uint32_t tx_isp_ae_speed_predict(uint32_t luma, uint32_t ev_now, uint32_t ev_eff)
{
	uint64_t l;

	if (!ev_now || !ev_eff || !luma)
		return luma;
	l = (uint64_t)luma * ev_now;
	l = tx_isp_ae_speed_div_u64(l, ev_eff);	/* no native u64 "/": __udivdi3 is not exported (#1166) */
	if (l > (uint64_t)luma * 4)
		l = (uint64_t)luma * 4;
	if (l < luma / 4)
		l = luma / 4;
	if (l > 0xffffffffULL)
		l = 0xffffffffULL;
	return l ? (uint32_t)l : 1;
}

/* lower limit of the step factor (same Q as one): one / 2 for sets 1 / 2, else 0 (no limit) */
static inline uint64_t tx_isp_ae_speed_fall_floor(int mode, uint64_t one)
{
	return tx_isp_ae_speed_limited(mode) ? one >> 1 : 0;
}

/* upper limit of the step factor (same Q as one): 1.5 x one for sets 1 / 2, else 0 (no limit) */
static inline uint64_t tx_isp_ae_speed_rise_cap(int mode, uint64_t one)
{
	return tx_isp_ae_speed_limited(mode) ? one + (one >> 1) : 0;
}

/*
 * Sets 1 / 2 / 4 on the lifted stock law (T21 / T23, openimp #1157): the same two rules as T31 at the two stock call
 * sites.  tune = the lifted tisp_ae_tune(ratios, &step_dn, &step_up, boost); stack_args is the address of the stock
 * caller's argument block and is only passed on (stack_args + 16 = Q, stack_args + 20 = one).  tune adds
 * boost x ratio^2 / 128 to both steps.  When the rise boost equals the live word (sets 0 / 3, or a bin boost <= 2 under
 * set 1 / 4) it is called once with the stock arguments.  Else the fall step takes the live boost and the rise step
 * min(bin boost, 2) (tx_isp_ae_speed_up_boost): two calls, each keeps one result.
 * word = 3 (boost A, antiflicker off) or 4 (boost B, on).
 */
#ifndef TX_ISP_AE_SPEED_PTR
#define TX_ISP_AE_SPEED_PTR(a) ((uint32_t *)(uintptr_t)(a))
#endif
typedef uint64_t (*tx_isp_ae_speed_tune_fn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);

static inline uint64_t tx_isp_ae_speed_tune_split(tx_isp_ae_speed_tune_fn tune, const struct tx_isp_ae_speed_state *s,
						  int mode, int word, uint32_t ratios, uint32_t step_dn,
						  uint32_t step_up, uint32_t boost, uint32_t stack_args)
{
	uint32_t up = tx_isp_ae_speed_up_boost(s, mode, word, boost);
	uint32_t *dn_p = TX_ISP_AE_SPEED_PTR(step_dn), *up_p = TX_ISP_AE_SPEED_PTR(step_up), dn0, up0, dn1;
	uint64_t r;

	if (up == boost)
		return tune(ratios, step_dn, step_up, boost, stack_args);
	dn0 = *dn_p;
	up0 = *up_p;
	r = tune(ratios, step_dn, step_up, boost, stack_args);	/* fall step: set boost */
	dn1 = *dn_p;
	*up_p = up0;
	if ((int32_t)up > 0) {			/* rise step: bin boost (stock skips the call for boost <= 0) */
		*dn_p = dn0;
		r = tune(ratios, step_dn, step_up, up, stack_args);
		*dn_p = dn1;
	}
	return r;
}

/* fall floor and rise cap (#1126 / #1155: 0.5..1.5 for sets 1 / 2) on a lifted Q(2 qm) factor held as hi:lo words
 * (after the stock minimum step, as on T31) */
static inline void tx_isp_ae_speed_fall_floor_hl(int mode, uint32_t qm, uint32_t *hi, uint32_t *lo)
{
	uint64_t f, fl, cap;

	if (!tx_isp_ae_speed_limited(mode) || qm == 0 || qm >= 31)
		return;
	fl = tx_isp_ae_speed_fall_floor(mode, (uint64_t)1 << (2 * qm));
	cap = tx_isp_ae_speed_rise_cap(mode, (uint64_t)1 << (2 * qm));
	f = ((uint64_t)*hi << 32) | *lo;
	if (f < fl)
		f = fl;
	else if (cap && f > cap)
		f = cap;
	*hi = (uint32_t)(f >> 32);
	*lo = (uint32_t)f;
}

/*
 * openimp #1156 (beyond vendor, part of sets 1 / 2): hunting guard.  The sets cut the luma history from the bin's 15
 * runs to 1; under a mains-flicker beat or noisy low light the larger steps then chase the beat (closed-loop sim
 * audit/oimpplus1203/ae/m7luma.txt: luma peak-to-peak up to 82 % vs 58 % with the vendor set).  Two parts:
 * - the hold decision of the AE (leaving the stable band ae_stable_tol) keeps the bin's history (the driver passes
 *   that mean, tx_isp_ae_speed_split), the step law and the dead band that enters the stable state keep the newest
 *   luma: steps stay fast, a held picture sees the damped luma like the vendor (review 2 S1: entering on the mean
 *   too left the law dithering by the minimum step after each step; sim, 7 lamp steps x 5 seeds, integer luma: guard
 *   trips at 2 % frame-luma noise 8/35 -> 0/35, at 5 % 28/35 -> 13/35, flicker cases unchanged,
 *   audit/oimpplus1203b/fix/trips.sh + steady2.txt);
 * - when the EV still reverses direction >= GUARD_REV times within GUARD_WIN AE runs, the vendor words come back for
 *   GUARD_HOLD runs (tx_isp_ae_speed_guard_mode returns 0).  A step (monotone, no overshoot with the #1155 clamp)
 *   has at most one reversal and does not trip it without luma noise; under strong frame-luma noise (5 %) a step
 *   can still trip it (the safe side: vendor words, no clamp).  REV 4 halves those trips but lets a 0.5 Hz beat at
 *   25 fps hunt (EV p-p 25 % vs vendor 8.5 %), counting only steps above the minimum step lets 0.5-1 Hz beats hunt
 *   (EV p-p 27-45 %): both rejected.  Read ae_speed_trips / ae_speed_guard_hold around a measurement.
 * With both, the sim's steady state equals the vendor set in all 22 flicker / noise cases (+-1 % luma p-p).
 */
#define TX_ISP_AE_SPEED_GUARD_WIN 60
#define TX_ISP_AE_SPEED_GUARD_REV 3
#define TX_ISP_AE_SPEED_GUARD_HOLD 300

struct tx_isp_ae_speed_guard {
	uint32_t run;					/* AE runs (from 1; 0 in rev[] = empty) */
	uint32_t rev[TX_ISP_AE_SPEED_GUARD_REV];	/* runs of the last reversals, newest first */
	uint32_t hold;					/* runs left with the vendor words */
	int dir;					/* last EV move: 1 up, -1 down, 0 none */
	uint32_t trips;					/* times the guard fired (diagnostic) */
};

/* the ae_speed this AE run uses: 0 (vendor words) while the guard holds a limited set, else the configured one */
static inline int tx_isp_ae_speed_guard_mode(struct tx_isp_ae_speed_guard *g, int mode)
{
	if (!g->hold)
		return mode;
	g->hold--;
	return tx_isp_ae_speed_limited(mode) ? 0 : mode;
}

/* after the AE run: ev = EV before, new_ev = EV asked for; mode = the configured ae_speed */
static inline void tx_isp_ae_speed_guard_step(struct tx_isp_ae_speed_guard *g, int mode, uint32_t ev, uint32_t new_ev)
{
	int d = !new_ev ? 0 : new_ev > ev ? 1 : new_ev < ev ? -1 : 0, i;	/* EV 0 = the stock "unknown state" hold */

	if (!tx_isp_ae_speed_limited(mode)) {
		if (g->run || g->hold || g->dir)
			for (i = 0, g->run = g->hold = 0, g->dir = 0; i < TX_ISP_AE_SPEED_GUARD_REV; i++)
				g->rev[i] = 0;
		return;
	}
	g->run++;
	if (d && g->dir && d != g->dir) {
		for (i = TX_ISP_AE_SPEED_GUARD_REV - 1; i > 0; i--)
			g->rev[i] = g->rev[i - 1];
		g->rev[0] = g->run;
		if (g->rev[TX_ISP_AE_SPEED_GUARD_REV - 1] &&
		    g->run - g->rev[TX_ISP_AE_SPEED_GUARD_REV - 1] < TX_ISP_AE_SPEED_GUARD_WIN) {
			g->hold = TX_ISP_AE_SPEED_GUARD_HOLD;
			g->trips++;
		}
	}
	if (d)
		g->dir = d;
}

/* the stock FIFO mean (T31 ae0_tune2 luma: weight i + 1 for slot i, the newest depth of n slots) with the bin depth */
static inline uint32_t tx_isp_ae_speed_split(const uint32_t *fifo, int n, uint32_t depth)
{
	uint64_t sum_wv = 0;
	uint32_t sum_w = 0;
	int i;

	if (depth == 0)
		depth = 1;
	if (depth > (uint32_t)n)
		depth = n;
	for (i = n - (int)depth; i < n; i++) {
		sum_wv += (uint64_t)(i + 1) * fifo[i];
		sum_w += i + 1;
	}
	return (uint32_t)tx_isp_ae_speed_div_u64(sum_wv, sum_w);	/* #1166 */
}

static inline uint32_t tx_isp_ae_speed_q(uint32_t v_q10, uint32_t q)
{
	if (q >= 10U)
		return q - 10U < 16U ? v_q10 << (q - 10U) : v_q10;
	return v_q10 >> (10U - q);
}

/* step factor in Q(2 qm) of the linear law: 1 + g (target - luma) / luma, g = 0.4 (no clamp here, see _rise_cap) */
static inline uint64_t tx_isp_ae_speed_law4(uint32_t luma, uint32_t target, uint32_t qm)
{
	uint64_t one, g, err, d;

	if (qm == 0 || qm > 16)
		return 0;
	one = 1ULL << qm;
	if (!luma)
		luma = 1;
	g = tx_isp_ae_speed_q(TX_ISP_AE_SPEED_L4_GAIN, qm);
	err = tx_isp_ae_speed_div_u64((uint64_t)(target > luma ? target - luma : luma - target) << qm, luma);	/* Q(qm), < 2^48; #1166 */
	d = (g * err) >> qm;
	if (d > (one << 4))
		d = one << 4;		/* the caller clamps to 1.5 anyway; keeps the shift below in 64 bits */
	if (target >= luma)
		return (one + d) << qm;
	return d >= one ? 0 : (one - d) << qm;
}

/*
 * w = the six words (dn, dn_knee, min step, boost A, boost B, luma history) of the SoC's own bank layout; boost A and
 * B may be the same word (T21).  q = _AePointPos[0].  custom = the five ae_speed_* values for mode 3 (dn, dnk, min,
 * boost, hist).  Returns 1 when words were written.
 */
static inline int tx_isp_ae_speed_apply_words(uint32_t *const *w, uint32_t q, int mode, const uint32_t *custom,
					   struct tx_isp_ae_speed_state *s)
{
	uint32_t want[TX_ISP_AE_SPEED_N], cust[5];
	const uint32_t *p;
	int i, changed = 0;

	if (s->active) {
		int full = s->reload;

		/* per word: only a word the bank changed behind us is a new bin value (#1160) */
		for (i = 0; i < TX_ISP_AE_SPEED_N; i++)
			if (full || *w[i] != s->set[i])
				s->bin[i] = *w[i];
	} else {
		for (i = 0; i < TX_ISP_AE_SPEED_N; i++)
			s->bin[i] = *w[i];
	}
	s->reload = 0;
	if (mode <= 0 || mode > TX_ISP_AE_SPEED_LATCOMP) {
		if (s->active) {
			for (i = 0; i < TX_ISP_AE_SPEED_N; i++)
				*w[i] = s->bin[i];
			s->active = 0;
			return 1;
		}
		return 0;
	}
	if (mode == 3) {
		for (i = 0; i < 5; i++)
			cust[i] = tx_isp_ae_speed_custom_clamp(i, custom[i]);
		p = cust;
	} else {
		p = tx_isp_ae_speed_presets[mode];
	}
	want[0] = p[0] ? tx_isp_ae_speed_q(p[0], q) : s->bin[0];
	want[1] = p[1] ? tx_isp_ae_speed_q(p[1], q) : s->bin[1];
	want[2] = p[2] ? tx_isp_ae_speed_q(p[2], q) : s->bin[2];
	want[3] = p[3] ? p[3] : s->bin[3];
	want[4] = p[3] ? p[3] : s->bin[4];
	want[5] = p[4] ? p[4] : s->bin[5];
	/* up knee and up step: presets only (the custom set has no word for them, #1155) */
	want[6] = mode != 3 && tx_isp_ae_speed_presets[mode][5] ? tx_isp_ae_speed_q(tx_isp_ae_speed_presets[mode][5], q) :
								    s->bin[6];
	want[7] = mode != 3 && tx_isp_ae_speed_presets[mode][6] ? tx_isp_ae_speed_q(tx_isp_ae_speed_presets[mode][6], q) :
								    s->bin[7];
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

/* T23 / T31 bank layout: step = ae_ev_step (5 words), expp = _exp_parameter (11 words, [7]/[8] boost, [2] history) */
static inline int tx_isp_ae_speed_apply(uint32_t *step, uint32_t *expp, uint32_t q, int mode, const uint32_t *custom,
				     struct tx_isp_ae_speed_state *s)
{
	uint32_t *const w[TX_ISP_AE_SPEED_N] = { &step[0], &step[4], &step[2], &expp[7], &expp[8], &expp[2], &step[3],
						  &step[1] };

	return tx_isp_ae_speed_apply_words(w, q, mode, custom, s);
}

/*
 * T21 bank layout (libt21-firmware 1.0.33): ae_tune2 takes the boost from _exp_parameter[8] and applies it only while
 * _exp_parameter[7] == 1 (ae_tune2 .text 0x2a38c lw v1,28(s5) / 0x2a390 lw s4,32(s5) -> tisp_ae_tune a3; the jxf23
 * and gc2053 bins carry [7] = 1), the luma history length is ae_switch_night_mode[0] (0x2a5ec, 0 -> 1, >= 16 -> 15),
 * and _exp_parameter[2] is the integration-time limit that tisp_ae_ctrls_update keeps in step with the sensor
 * (0x2b9c0 sw a0,8(v1)) - it must not be touched.  The flag word [7] is left alone.
 */
static inline int tx_isp_ae_speed_apply_t21(uint32_t *step, uint32_t *expp, uint32_t *night_mode, uint32_t q, int mode,
					 const uint32_t *custom, struct tx_isp_ae_speed_state *s)
{
	uint32_t *const w[TX_ISP_AE_SPEED_N] = { &step[0], &step[4], &step[2], &expp[8], &expp[8], &night_mode[0],
						  &step[3], &step[1] };

	return tx_isp_ae_speed_apply_words(w, q, mode, custom, s);
}

/*
 * Banks whose words are not all uint32_t (T40 parsed bank: u16; T41 tisp bank: u16 step words, u32 boost words) or
 * lack a word (T41 has no luma history): the words are read into a shadow, the core runs on the shadow and changed
 * words are written back.  ptr[i] = word address, size[i] = 2 or 4, ptr[i] == NULL = the word does not exist (the
 * shadow keeps the value the core last set, nothing is written).
 */
static inline int tx_isp_ae_speed_apply_mixed(void *const *ptr, const uint8_t *size, uint32_t q, int mode,
					   const uint32_t *custom, struct tx_isp_ae_speed_state *s)
{
	uint32_t v[TX_ISP_AE_SPEED_N], old[TX_ISP_AE_SPEED_N];
	uint32_t *w[TX_ISP_AE_SPEED_N];
	int i, ret;

	for (i = 0; i < TX_ISP_AE_SPEED_N; i++) {
		if (!ptr[i])
			v[i] = s->active ? s->set[i] : 0;
		else if (size[i] == 2)
			v[i] = *(const uint16_t *)ptr[i];
		else
			v[i] = *(const uint32_t *)ptr[i];
		old[i] = v[i];
		w[i] = &v[i];
	}
	ret = tx_isp_ae_speed_apply_words(w, q, mode, custom, s);
	for (i = 0; i < TX_ISP_AE_SPEED_N; i++) {
		if (!ptr[i] || v[i] == old[i])
			continue;
		if (size[i] == 2)
			*(uint16_t *)ptr[i] = (uint16_t)v[i];
		else
			*(uint32_t *)ptr[i] = v[i];
	}
	return ret;
}

#endif /* TX_ISP_AE_SPEED_H */
