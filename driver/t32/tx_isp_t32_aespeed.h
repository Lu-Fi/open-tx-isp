/*
 * oimp_ae_plus ae_speed for the T32 / T33 AE (openimp #1335, parity with T41 #1104 / #1127).
 *
 * Beyond vendor, default 0 = the bin words (vendor).  Same module parameters as T21 .. T41; the words are rewritten
 * by driver/common/tx_isp_ae_speed.h tx_isp_ae_speed_apply_mixed before each tisp_ae_tune pass.
 * Bank T = e15a8[ch][0] (t32_ae_tune / t33_ae_tune): the T41 tisp_ae_tune words at a shifted offset
 *   fall coefficient u16 T+2852 (T41 +0x75c), rise +2854, min step +2856 (+0x760), rise knee +2858, fall knee +2860 (+0x764),
 *   boost u16 T+1644 while T+2920 == 1 else T+1648 (T41 +0x664 / +0x668), Q (EV fixed-point shift) u16 T+1736 (T41 +0x6c0).
 * The offsets are the ones the ported t32_ae_tune / t33_ae_tune read (oracle-checked against the vendor tisp_ae_tune
 * 0x2e938, T33 0x2ea64 chain).  No luma history word (as T41); set 2 runs as set 1 and set 4 as set 1 (as T41).
 * Included by the AE units before tx_isp_t32_aechain.h / tx_isp_t33_aealg.h; without it the hook is empty (host tests).
 */
#ifndef TX_ISP_T32_AESPEED_H
#define TX_ISP_T32_AESPEED_H

#include <linux/module.h>
#include <linux/kernel.h>
/* state and presets in sections of their own: the checked object keeps its static string pool order (check-soc) */
#define T32AES __attribute__((section(".t32aes")))
#define TX_ISP_AE_SPEED_RO __attribute__((section(".t32aesro")))
#include "../common/tx_isp_ae_speed.h"

static int t32_ae_speed_mode T32AES;
module_param_named(ae_speed, t32_ae_speed_mode, int, 0644);
#ifdef TX_ISP_T33
MODULE_PARM_DESC(ae_speed, "oimp_ae_plus: AE fall speed after a brightness rise: 0 = vendor bin (default), 1 = T40-equal, 2 = runs as 1 (#1157), 3 = custom (ae_speed_dn/_dnk/_min/_boost; _hist has no word here), 4 = runs as 1 here, 5 = fast fall (floor 0.5 per run while the latency-compensated luma is >= 2x the target, fall 0.5, #1581), other values = 0");
#else
MODULE_PARM_DESC(ae_speed, "oimp_ae_plus: T32: 0 = vendor (default), 1 = bin words + latency-compensated luma while the exposure rises (ae_speed_lat, #1351), 2 / 4 = as 1, 3 = custom words (ae_speed_dn/_dnk/_min/_boost), other values = 0");
#endif
static unsigned int t32_ae_speed_custom[5] T32AES;
module_param_named(ae_speed_dn, t32_ae_speed_custom[0], uint, 0644);
MODULE_PARM_DESC(ae_speed_dn, "ae_speed=3: fall coefficient, Q10, 0 = bin");
module_param_named(ae_speed_dnk, t32_ae_speed_custom[1], uint, 0644);
MODULE_PARM_DESC(ae_speed_dnk, "ae_speed=3: linear/quadratic knee, Q10, 0 = bin");
module_param_named(ae_speed_min, t32_ae_speed_custom[2], uint, 0644);
MODULE_PARM_DESC(ae_speed_min, "ae_speed=3: minimum step, Q10, 0 = bin");
module_param_named(ae_speed_boost, t32_ae_speed_custom[3], uint, 0644);
MODULE_PARM_DESC(ae_speed_boost, "ae_speed=3: over-exposed share boost (T + 1644 / 1648), 0 = bin");
module_param_named(ae_speed_hist, t32_ae_speed_custom[4], uint, 0644);
MODULE_PARM_DESC(ae_speed_hist, "ae_speed=3: luma history length - no word here, ignored");
static struct tx_isp_ae_speed_state t32_ae_speed_st[4] T32AES;

#ifdef TX_ISP_T33
/*
 * openimp #1581 (beyond vendor, never a default): ae_speed 5 on T33 = fast fall.  The T33 law floors a fall run at
 * 0.75 (tx_isp_t33_aealg.h, d1 - q4); set 1 already sits on that floor (box r1218c: 0.749 per run, t90 0.36 s).  Set 5
 * lowers the floor to 0.5 (the T40 law's own range, tx_isp_ae_speed.h #1155) with the fall coefficient 0x200 (0.5, the
 * rest = set 1) while the latency-compensated luma is still far above the target (t33_ae_speed_predict: the dark dip
 * guard).  The #1156 hunting guard drops to floor 0.75 for 300 runs after 3 EV reversals in 60 runs.
 */
#define T33_AE_SPEED_FASTFALL 5
static const uint32_t t33_ae_speed_ff_words[5] TX_ISP_AE_SPEED_RO = { 0x200, 0x100, 8, 0, 1 };
static u8 t33_ae_speed_ff[4] T32AES;	/* per channel: this run uses floor 0.5 (set 5, guard not holding) */
#define T33_AE_FALL_FLOOR(ch, q4) (t33_ae_speed_ff[(ch) & 3] ? (q4) << 1 : (q4))
#define T33_AE_FALL_FAR(ch, W, lo) (t33_ae_speed_ff[(ch) & 3] ? (lo) : (W))	/* far above the target: the floor */
#endif

static noinline void t32_ae_speed_update(u32 ch, u8 *T)
{
	void *const p[TX_ISP_AE_SPEED_N] = { T + 2852, T + 2860, T + 2856, T + 1644, T + 1648, NULL };
	static const uint8_t sz[TX_ISP_AE_SPEED_N] TX_ISP_AE_SPEED_RO = { 2, 2, 2, 2, 2, 2 };	/* static: no anonymous $LC (check-soc numbering) */
	int mode = READ_ONCE(t32_ae_speed_mode);
	u32 q = T[1736] | (T[1737] << 8);

	/* set 2 is not wired into the ported law (its boost would also act on the rise step, #1126): as set 1 */
	if (mode == TX_ISP_AE_SPEED_FAST)
		mode = 1;
#ifndef TX_ISP_T33
	/* openimp #1351: on T32 the sets 1 / 2 / 4 keep the bin words and act through the luma predictor
	 * (t32_ae_speed_predict); the T31 words doubled the fall gain of a loop that already lags ~3 runs (17-31 %
	 * luma overshoot in the 2026-12-11 box run) */
	if (mode == 1 || mode == TX_ISP_AE_SPEED_LATCOMP)
		mode = 0;
#endif
	if (ch >= ARRAY_SIZE(t32_ae_speed_st) || (mode == 0 && !t32_ae_speed_st[ch].active) || !q || q > 16)
		return;
#ifdef TX_ISP_T33
	if (mode == T33_AE_SPEED_FASTFALL) {	/* openimp #1581: the set 1 words with fall 0.5 (custom set path) */
		tx_isp_ae_speed_apply_mixed(p, sz, q, 3, t33_ae_speed_ff_words, &t32_ae_speed_st[ch]);
		return;
	}
#endif
	tx_isp_ae_speed_apply_mixed(p, sz, q, mode, t32_ae_speed_custom, &t32_ae_speed_st[ch]);
}
#define T32_AE_SPEED_UPDATE(ch, T) t32_ae_speed_update((ch), (T))

/*
 * openimp #1351 (beyond vendor, ae_speed 1 / 2 / 4 on T32; T33 ae_speed 5, #1581): latency-compensated AE input.  The T32 AE steps on a luma
 * taken ae_speed_lat AE runs ago (sensor effect delay + statistics), so after a lamp-down step it keeps raising the
 * exposure for the runs the luma lags (vendor and OFF: EV 1.5-3.3x the final value in the box).  While the exposure
 * is RISING, the hook hands the law the luma the picture will have once the pending exposure arrives:
 * mean x X_now / X_(now - lat) (tx_isp_ae_speed_predict, factor 1/4 .. 4), X = IT x AGain x DGain of the bank
 * (B+7616 / +7620 / +7628, the product t32_ae_tune starts from).  Falls (lamp up, a possibly clipped luma) and the
 * steady state (X_now == X_old) are the stock law on the measured luma = vendor; the bin words stay.  The #1156 hunting
 * guard (tx_isp_ae_speed_guard_*) drops to the vendor input for 300 runs after 3 EV reversals within 60 runs.
 */
#ifdef TX_ISP_T33
#define AES_SOC "T33"
#define AES_SETS "5"
#else
#define AES_SOC "T32"
#define AES_SETS "1/2/4"
#endif
static unsigned int t32_ae_speed_lat T32AES = 3;
module_param_named(ae_speed_lat, t32_ae_speed_lat, uint, 0644);
MODULE_PARM_DESC(ae_speed_lat, AES_SOC " ae_speed " AES_SETS ": AE runs between an exposure write and the luma it gives (1..8, default 3)");
static unsigned int t32_ae_speed_runs T32AES;
module_param_named(ae_speed_runs, t32_ae_speed_runs, uint, 0444);
MODULE_PARM_DESC(ae_speed_runs, AES_SOC ": AE runs in which ae_speed changed the AE input (read-only)");
struct t32_ae_pred {
	u32 x[16];
	u32 n;
	struct tx_isp_ae_speed_guard g;
};
static struct t32_ae_pred t32_ae_pred_st[4] T32AES;
module_param_named(ae_speed_trips, t32_ae_pred_st[0].g.trips, uint, 0444);
MODULE_PARM_DESC(ae_speed_trips, AES_SOC ": times the ae_speed hunting guard fell back to the vendor input (channel 0, read-only)");

static inline u32 t32_ae_speed_rd32(const u8 *b)
{
	return b[0] | (b[1] << 8) | (b[2] << 16) | ((u32)b[3] << 24);
}

/* IT x AGain x DGain of the bank, saturated to 32 bit (only ratios of it are used) */
static inline u32 t32_ae_speed_x(const u8 *B, u32 sh)
{
	u64 x = ((u64)t32_ae_speed_rd32(B + 7616) * t32_ae_speed_rd32(B + 7620)) >> sh;

	x = (x * t32_ae_speed_rd32(B + 7628)) >> sh;
	return x > 0xffffffffULL ? 0xffffffffU : (u32)x;
}

#ifndef TX_ISP_T33
static noinline void t32_ae_speed_predict(u32 ch, const u8 *T, const u8 *B, u32 *mean)
{
	struct t32_ae_pred *s;
	int mode = READ_ONCE(t32_ae_speed_mode);
	u32 sh = T[1736] | (T[1737] << 8), lat, x_now, x_eff, m;

	if (mode == TX_ISP_AE_SPEED_FAST || mode == TX_ISP_AE_SPEED_LATCOMP)
		mode = 1;
	if (ch >= ARRAY_SIZE(t32_ae_pred_st) || !sh || sh > 16)
		return;
	s = &t32_ae_pred_st[ch];
	x_now = t32_ae_speed_x(B, sh);
	if (s->n)
		tx_isp_ae_speed_guard_step(&s->g, mode, s->x[(s->n - 1) & 15], x_now);
	s->x[s->n & 15] = x_now;
	s->n++;
	if (mode != 1 || !tx_isp_ae_speed_guard_mode(&s->g, mode))
		return;
	lat = READ_ONCE(t32_ae_speed_lat);
	lat = lat < 1 ? 1 : lat > 8 ? 8 : lat;
	if (s->n <= lat)
		return;
	x_eff = s->x[(s->n - 1 - lat) & 15];
	if (x_now <= x_eff)	/* falls and the steady state: stock law on the measured luma */
		return;
	m = tx_isp_ae_speed_predict(*mean, x_now, x_eff);
	if (m != *mean) {
		*mean = m;
		t32_ae_speed_runs++;
	}
}
#define T32_AE_SPEED_PREDICT(ch, T, B, m) t32_ae_speed_predict((ch), (T), (B), (m))
#else
/*
 * T33 ae_speed 5 (#1581): the fall floor of this run.  0.5 only while the luma the picture will have once the pending
 * exposure arrives (mean x X_now / X_(now - lat), tx_isp_ae_speed_predict; a lower bound when the luma clips) is still
 * at least twice the target (B + 8570, the law's current target), the run falls by the floor 0.5 itself: one run at 0.5
 * cannot carry the EV past the target.  Near the target the law steps on that predicted luma (the pending exposure is
 * not counted twice: no dark dip) with the vendor floor 0.75; rises, the steady state and a held guard: vendor.
 */
static noinline void t33_ae_speed_predict(u32 ch, const u8 *T, const u8 *B, u32 *mean)
{
	struct t32_ae_pred *s;
	int mode = READ_ONCE(t32_ae_speed_mode), gm;
	u32 sh = T[1736] | (T[1737] << 8), lat, x_now, x_eff, m, tgt;

	if (ch >= ARRAY_SIZE(t32_ae_pred_st))
		return;
	t33_ae_speed_ff[ch] = 0;
	if (!sh || sh > 16)
		return;
	gm = mode == T33_AE_SPEED_FASTFALL ? 1 : 0;	/* the guard counts set 5 as a limited set */
	s = &t32_ae_pred_st[ch];
	x_now = t32_ae_speed_x(B, sh);
	if (s->n)
		tx_isp_ae_speed_guard_step(&s->g, gm, s->x[(s->n - 1) & 15], x_now);
	s->x[s->n & 15] = x_now;
	s->n++;
	if (!gm || !tx_isp_ae_speed_guard_mode(&s->g, gm))
		return;
	lat = READ_ONCE(t32_ae_speed_lat);
	lat = lat < 1 ? 1 : lat > 8 ? 8 : lat;
	if (s->n <= lat)
		return;
	x_eff = s->x[(s->n - 1 - lat) & 15];
	m = x_now < x_eff ? tx_isp_ae_speed_predict(*mean, x_now, x_eff) : *mean;
	tgt = B[8570] | (B[8571] << 8);
	if (tgt && m >= 2 * tgt) {
		t33_ae_speed_ff[ch] = 1;	/* far above: floor 0.5 on the measured (maybe clipped) luma */
		t32_ae_speed_runs++;
	} else if (m != *mean) {
		*mean = m;			/* near: step on the luma the pending exposure gives (no dip) */
		t32_ae_speed_runs++;
	}
}
#define T32_AE_SPEED_PREDICT(ch, T, B, m) t33_ae_speed_predict((ch), (T), (B), (m))
#endif

#endif /* TX_ISP_T32_AESPEED_H */
