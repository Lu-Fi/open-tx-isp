/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T40 defog (dehaze, TOP bit 11) in plain C.
 *
 * Rebuilt from the flow of the OEM tisp_defog_* / Tiziano_defog_soft
 * functions (tiziano-defog.c in the sc830ai tx-isp-t40.ko):
 *
 *  - init: the frame is split into 10 x 18 statistics cells (cell height
 *    2*((height/2)/10), width 2*((width/2)/18), the first rem rows/columns
 *    are one cell row/column larger); the reciprocals of the four cell
 *    sizes scale the statistics.  The 812-byte defog section of the bank
 *    (+0x10958) is the parameter block ("tool"); the position weights
 *    (0xc020..0xc12c) come from the bank or, for another resolution or zoom,
 *    from count_weight.
 *  - statistics IRQ 10: 180 cells x three 21-bit sums are read from the
 *    statistics DMA buffer (4 slots), event 4 runs the process step.
 *  - process (per frame): the three sums -> per-cell values -> luma; per
 *    cell the three "air light" outputs follow the 17-point curve, the
 *    fourth (transmission) output follows the 5-knot curve whose levels are
 *    interpolated over the exposure (EV); optional motion weighting from the
 *    frame-to-frame luma change, 5x5 smoothing; the four 180-byte outputs go
 *    to the 0x500a0/0x500a4 table.
 *  - EV change / IMP strength (tisp_s_defog_ratio): the transmission levels
 *    are re-interpolated, cached values dropped.
 *
 * This replaces the literal mips2c chain (tx_isp_t40_defog_lit.inc up to
 * open-tx-isp next 1bc9b8e2); tests/t40/c_chains_host compares both.
 * Only the main channel (sensor 0) exists here.  Three OEM flaws are fixed
 * behind parameters (default on, 0 = OEM-exact): caches kept across a
 * day/night refresh, 180 of 256 transmission cache entries dropped on an
 * EV/strength change, motion "variance" from the last window cell only.
 * The visible result of the first two (day transmission for luma >= 180 at
 * night) is kept by default, see t40_defog_trans_day (#332).
 */
#ifndef TX_ISP_T40_DEFOG_H
#define TX_ISP_T40_DEFOG_H

#define T40_DFG_TOOL_OFFSET	0x10958U	/* defog section inside a tuning bank */
#define T40_DFG_TOOL_BYTES	812U
#define T40_DFG_ROWS		10U
#define T40_DFG_COLS		18U
#define T40_DFG_CELLS		(T40_DFG_ROWS * T40_DFG_COLS)
#define T40_DFG_STAT_SLOT	2048U		/* statistics DMA slot (4 slots) */

/* parameter block (OEM defog_main_tool_para) offsets */
#define DFG_T_CTL	0	/* [10] see struct t40_dfg_soft.ctl */
#define DFG_T_CURVE	10	/* [17] air light curve (by value / 16) */
#define DFG_T_K9	27	/* [9] 3x3 weight smoothing kernel */
#define DFG_T_K25	36	/* [25] 5x5 output smoothing kernel */
#define DFG_T_EV	64	/* u32 EV the levels were interpolated for */
#define DFG_T_KNOTS	68	/* u32[9] EV knots */
#define DFG_T_LEVELS	104	/* [5][9] transmission levels per EV knot */
#define DFG_T_YKNOTS	149	/* [5] luma knots of the transmission curve */
#define DFG_T_CUR	154	/* [5] levels at the current EV */
#define DFG_T_C010A	159	/* 0xc010 bits 16.. */
#define DFG_T_C010B	160	/* 0xc010 bits 8.. */
#define DFG_T_LUT_C130	161	/* [32] */
#define DFG_T_LUT_C150	193	/* [32] */
#define DFG_T_C010C	225	/* 0xc010 bits 0.. */
#define DFG_T_LUT_C194	226	/* [32] */
#define DFG_T_C22C_G	258	/* gain of the 0xc22c table */
#define DFG_T_C22C	259	/* [32] */
#define DFG_T_C170_G0	291	/* gains of the two 0xc170 tables */
#define DFG_T_C170_A	292	/* [17] */
#define DFG_T_C170_G1	309
#define DFG_T_C170_B	310	/* [17] */
#define DFG_T_C1B4_G	327	/* [6] gains of the six 0xc1b4 tables */
#define DFG_T_C1B4	333	/* [6][17] */
#define DFG_T_ZOOMK	435	/* position weight zoom (128 = bank weights) */
#define DFG_T_W24	436	/* u16[24] 0xc020.. (13 bit) */
#define DFG_T_W31	484	/* u16[31] 0xc050.. (14 bit) */
#define DFG_T_W5X32	546	/* [5][32] 0xc090.. (5 bit) */
#define DFG_T_MANUAL	706	/* levels fixed, EV ignored */
#define DFG_T_C2A0	707
#define DFG_T_WH	708	/* u16 width, height (LE) the weights were made for */
#define DFG_T_WDR_KNOTS	728	/* u32[9] */
#define DFG_T_WDR_LEVELS 764	/* [5][9] */
#define DFG_T_WEIGHTS_END 706	/* 436..705: everything count_weight makes */

/* soft state (OEM defog_main_soft_para, 3948 bytes, same layout) */
struct t40_dfg_soft {
	uint32_t stat[3][T40_DFG_CELLS];	/*    0 cell sums: bits 42..62, 21..41, 0..20 */
	uint32_t recip[4];			/* 2160 2^31 / cell area: big/big, big/small rows, small/big, small/small */
	uint8_t prev_y[T40_DFG_CELLS];		/* 2176 last luma per cell */
	uint8_t curve[17];			/* 2356 tool copies */
	uint8_t k9[9];				/* 2373 */
	uint8_t k25[25];			/* 2382 */
	/* ctl: [0] simple luma mode, [1] one curve for all channels, [2]/[3] curve
	 * output min/max, [4] simple mode gain, [5] motion weighting (0 for the
	 * first two frames), [6] motion offset, [7]/[8] motion low/high
	 * threshold, [9] output smoothing */
	uint8_t ctl[10];			/* 2407 */
	uint8_t pad2417[39];			/* 2417 (OEM 2448/2452: pointers to tool+149/+154) */
	uint8_t rem_h, rem_w, prec;		/* 2456 */
	uint8_t out[4][T40_DFG_CELLS];		/* 2459 three air light outputs + transmission */
	uint8_t flags[256];			/* 3179 by value: bit 0 curve cached, bit 4 transmission cached */
	uint8_t cache_curve[256];		/* 3435 */
	uint8_t cache_trans[256];		/* 3691 */
	uint8_t pad3947;
};

/* register image of tisp_defog_write_reg_para2 (OEM defog_main_reg2_para) */
struct t40_dfg_reg2 {
	uint8_t c010[4];			/*   0 */
	uint32_t c170[17];			/*   4 */
	uint8_t c22c[32];			/*  72 */
	uint8_t c1b4[6][17];			/* 104 */
	uint8_t pad206[2];
};

struct t40_dfg_ctx {
	uint8_t tool[T40_DFG_TOOL_BYTES];
	struct t40_dfg_soft soft;
	struct t40_dfg_reg2 reg2;
	int16_t dy[T40_DFG_CELLS];		/* luma change against the last frame */
	uint8_t motion[T40_DFG_CELLS];		/* motion weight (255 = moving) */
	uint8_t wdr_sel;			/* tables chosen at the last bank load */
	uint8_t day_bank;			/* the loaded bank is the day bank */
	uint8_t day_seen;			/* a frame was processed with the day bank */
	uint8_t top_air, top_trans;		/* highest value looked up with the day bank (openimp #1931) */
};

static struct t40_dfg_ctx *t40_dfg T40C2;
#ifndef T40_STAT_IRQ_SYNC	/* #2127: a host build has one thread */
#define T40_STAT_IRQ_SYNC()	do { } while (0)
#define T40_STAT_EVENT_LOCK()	do { } while (0)
#define T40_STAT_EVENT_UNLOCK()	do { } while (0)
#endif
/* OEM .data/.bss words that outlive init (defog_ev starts at 99, the strength at 128) */
static uint32_t t40_dfg_ev T40C2 = 0x63;
static uint32_t t40_dfg_frames T40C2;
static uint32_t t40_dfg_wdr T40C2;	/* OEM defog_wdr_en: nothing sets it on this driver */
static uint8_t t40_dfg_zoomk T40C2;
static uint8_t t40_dfg_strength T40C2 = 0x80;

/* Better than the OEM (default on; 0 = OEM-exact, bit-identical to the vendor chain):
 * the OEM keeps the per-value caches across a day/night bank switch (air light curve and
 * transmission of the old bank stay in use), drops only 180 of the 256 transmission cache
 * entries after an EV/strength change (values 180..255 keep the old level) and takes the
 * squared deviation of the last window cell as the motion "variance". */
static bool t40_defog_dn_cache_reset T40C2 = true;
module_param(t40_defog_dn_cache_reset, bool, 0644);
MODULE_PARM_DESC(t40_defog_dn_cache_reset, "defog: 1 (default) drops the curve/transmission caches on a day/night refresh, 0 = OEM (old bank values stay cached)");
static bool t40_defog_trans_reset_all T40C2 = true;
module_param(t40_defog_trans_reset_all, bool, 0644);
MODULE_PARM_DESC(t40_defog_trans_reset_all, "defog: 1 (default) drops all 256 transmission cache entries on an EV/strength change, 0 = OEM (only 180)");
static bool t40_defog_motion_var T40C2 = true;
module_param(t40_defog_motion_var, bool, 0644);
MODULE_PARM_DESC(t40_defog_motion_var, "defog: 1 (default) motion weighting uses the variance over the 5x5 window, 0 = OEM (last cell only)");

/* Air light curve of the day bank (#332).  The OEM caches the air light per value (Tiziano_defog_soft, flags bit 0)
 * and nothing but tisp_defog_init / param_array_set / wdr_en drops that cache: tisp_defog_dn_params_refresh
 * (0x52f18) resets only the four outputs (memset 0x53148..0x53184).  The OEM driver always starts in the day bank
 * (an early SetISPRunningMode fails before the tuning init), so every value it sees before the night switch keeps
 * the day curve and output range (ctl[2]/[3]) for good; in practice the night bank curve is not used (Unicorn,
 * vendor init(day) -> frames -> dn refresh(night) on the .184 night statistics: air light mean 101.0 against 79.5
 * with the night curve, the vendor's darker night picture).  Here the switch is applied before the defog init, so
 * the curve is taken from the day bank explicitly - deterministic, without the OEM's history dependence.
 * openimp #1931: only up to the highest value the day frames contained; brighter ones were never cached by day, the OEM
 * computes them with the night curve.  0 = curve of the active bank (night curve at night). */
static bool t40_defog_air_day T40C2 = true;
module_param(t40_defog_air_day, bool, 0644);
MODULE_PARM_DESC(t40_defog_air_day, "defog: 1 (default, OEM-equal) air light curve + output range from the day bank in both modes, 0 = from the active bank");

/* Transmission of the bright cells from the day bank (#332).  The OEM drops only the transmission cache entries of luma
 * 0..179 on an EV/strength change (tisp_defog_ev_update 0x63144 / tisp_defog_update_trans_k: soft+0xc6b..0xd1f) and
 * none on the day/night refresh (tisp_defog_dn_params_refresh 0x638a8), so luma 180..255 keeps the transmission it
 * was first computed with: in the day bank, because the OEM driver always starts there (see t40_defog_air_day).  On
 * the sc830ai bank the day levels are 0 and the night levels 36..68: the vendor applies no transmission to the bright
 * cells at night, which is the stronger contrast of the vendor night picture (Unicorn: tools/ko_emu/diff_defog_dn.py
 * --trans 1).  Here luma >= 180 takes the day-bank levels (at the EV current when the value is first computed, kept
 * across EV, strength and day/night changes like the OEM), without the OEM's history dependence.
 * openimp #1931: only up to the highest luma the day frames contained.  A brighter cell (IR hot spot, .184: luma >= 238)
 * was never cached by day and gets the night levels (36..40) on the OEM.
 * 0 = transmission of the active bank for every luma (t40_defog_trans_reset_all / t40_defog_dn_cache_reset rules). */
static bool t40_defog_trans_day T40C2 = true;
module_param(t40_defog_trans_day, bool, 0644);
MODULE_PARM_DESC(t40_defog_trans_day, "defog: 1 (default, OEM-equal) transmission of luma >= 180 from the day bank, kept across EV/day-night changes; 0 = active bank for all luma");

static const uint16_t t40_dfg_w24_base[24] = {
	255, 521, 799, 1090, 1395, 1717, 2057, 2417, 2799, 3207, 3643, 4114,
	4624, 5180, 5792, 6471, 7237, 8111, 9133, 10359, 11896, 13953, 17075, 23792
};
static const uint16_t t40_dfg_dist_base[63] = {
	133, 269, 407, 547, 689, 834, 982, 1132, 1285, 1440, 1599, 1761, 1926, 2094, 2266, 2442,
	2621, 2804, 2991, 3183, 3379, 3580, 3785, 3996, 4213, 4435, 4663, 4898, 5140, 5389, 5645, 5910,
	6183, 6465, 6758, 7061, 7375, 7702, 8042, 8397, 8767, 9155, 9562, 9989, 10440, 10916, 11421, 11959,
	12534, 13152, 13819, 14544, 15338, 16216, 17197, 18130, 19595, 21114, 22974, 25371, 28750, 34526, 40368
};

static inline uint32_t t40_dfg_u32(const uint8_t *t, unsigned int o)
{
	return t[o] | t[o + 1] << 8 | t[o + 2] << 16 | (uint32_t)t[o + 3] << 24;
}
static inline void t40_dfg_put32(uint8_t *t, unsigned int o, uint32_t v)
{
	t[o] = v; t[o + 1] = v >> 8; t[o + 2] = v >> 16; t[o + 3] = v >> 24;
}
static inline uint16_t t40_dfg_u16(const uint8_t *t, unsigned int o)
{
	return t[o] | t[o + 1] << 8;
}
static inline void t40_dfg_put16(uint8_t *t, unsigned int o, uint16_t v)
{
	t[o] = v; t[o + 1] = v >> 8;
}

/* EV knots and level tables, chosen at each bank load (OEM tisp_defog_wdr_choose_para) */
static inline unsigned int t40_dfg_knots(const struct t40_dfg_ctx *c)
{
	return c->wdr_sel ? DFG_T_WDR_KNOTS : DFG_T_KNOTS;
}
static inline unsigned int t40_dfg_levels(const struct t40_dfg_ctx *c)
{
	return c->wdr_sel ? DFG_T_WDR_LEVELS : DFG_T_LEVELS;
}

/* levels lt[5][9] at the given EV, linear between the two EV knots around it (OEM tisp_defog_interp_trans_k) */
static void t40_dfg_interp(const uint8_t *tool, unsigned int kn, const uint8_t *lt, uint32_t ev, uint8_t *out)
{
	unsigned int i, j;

	for (i = 0; i < 9; i++)
		if (ev < t40_dfg_u32(tool, kn + 4 * i))
			break;
	for (j = 0; j < 5; j++) {
		const uint8_t *l = lt + 9 * j;

		if (i == 0 || i == 9) {
			out[j] = l[i ? 8 : 0];
		} else {
			uint32_t d1 = ev - t40_dfg_u32(tool, kn + 4 * (i - 1));
			uint32_t d0 = t40_dfg_u32(tool, kn + 4 * i) - ev, s = d0 + d1;

			out[j] = (l[i - 1] * d0 + l[i] * d1 + (s >> 1)) / s;
		}
	}
}

static void t40_dfg_interp_levels(struct t40_dfg_ctx *c, uint32_t ev)
{
	t40_dfg_interp(c->tool, t40_dfg_knots(c), c->tool + t40_dfg_levels(c), ev, c->tool + DFG_T_CUR);
}

/* new levels for the EV / strength; drops the cached transmission values when they changed */
static void t40_dfg_relevel(struct t40_dfg_ctx *c, uint32_t ev)
{
	uint8_t old[5];
	unsigned int i;

	memcpy(old, c->tool + DFG_T_CUR, 5);
	t40_dfg_interp_levels(c, ev);
	if (memcmp(old, c->tool + DFG_T_CUR, 5))
		for (i = 0; i < (t40_defog_trans_reset_all && !t40_defog_trans_day ? 256U : T40_DFG_CELLS); i++)
			c->soft.flags[i] &= 0x0f;	/* OEM: 180 of the 256 */
}

/* OEM tisp_defog_update_trans_k */
static void t40_dfg_update_levels(struct t40_dfg_ctx *c)
{
	if (c->tool[DFG_T_MANUAL] || t40_dfg_u32(c->tool, DFG_T_EV) == t40_dfg_ev)
		return;
	t40_dfg_put32(c->tool, DFG_T_EV, t40_dfg_ev);
	t40_dfg_relevel(c, t40_dfg_ev);
}

/* pack four bytes, each masked */
static inline uint32_t t40_dfg_pack4(const uint8_t *p, uint32_t m)
{
	return (p[0] & m) | (p[1] & m) << 8 | (p[2] & m) << 16 | (uint32_t)(p[3] & m) << 24;
}

/* OEM tisp_defog_write_reg_para1: position weights */
static void t40_dfg_write_weights(const uint8_t *t)
{
	unsigned int i;

	for (i = 0; i < 12; i++)
		system_reg_write(0xc020 + 4 * i, (t40_dfg_u16(t, DFG_T_W24 + 4 * i) & 0x1fff) |
				 (t40_dfg_u16(t, DFG_T_W24 + 4 * i + 2) & 0x1fff) << 16);
	for (i = 0; i < 15; i++)
		system_reg_write(0xc050 + 4 * i, (t40_dfg_u16(t, DFG_T_W31 + 4 * i) & 0x3fff) |
				 (t40_dfg_u16(t, DFG_T_W31 + 4 * i + 2) & 0x3fff) << 16);
	system_reg_write(0xc08c, t40_dfg_u16(t, DFG_T_W31 + 60) & 0x3fff);
	for (i = 0; i < 40; i++)
		system_reg_write(0xc090 + 4 * i, t40_dfg_pack4(t + DFG_T_W5X32 + 4 * i, 0x1f));
}

/* one gain-scaled table byte (OEM: below 65 scale up from 0, above towards max) */
static inline uint32_t t40_dfg_gain(uint32_t g, uint32_t v, uint32_t max)
{
	if (g < 65)
		return (int32_t)(g * v) >> 6;
	return max - ((int32_t)((max - v) * (128 - g)) >> 6);
}

/* OEM tisp_defog_update_reg_para2: register image + soft copies */
static void t40_dfg_update_reg2(struct t40_dfg_ctx *c)
{
	const uint8_t *t = c->tool;
	struct t40_dfg_reg2 *r = &c->reg2;
	struct t40_dfg_soft *s = &c->soft;
	unsigned int i, g;

	for (i = 0; i < 17; i++)
		r->c170[i] = (t40_dfg_gain(t[DFG_T_C170_G1], t[DFG_T_C170_B + i], 127) << 7 & 0x3f80) |
			     (t40_dfg_gain(t[DFG_T_C170_G0], t[DFG_T_C170_A + i], 127) & 0x7f);
	for (i = 0; i < 17; i++)
		for (g = 0; g < 6; g++)
			r->c1b4[g][i] = t40_dfg_gain(t[DFG_T_C1B4_G + g], t[DFG_T_C1B4 + 17 * g + i], 63) & 0x3f;
	for (i = 0; i < 32; i++)
		r->c22c[i] = (t[DFG_T_C22C + i] * t[DFG_T_C22C_G]) >> 7 & 0x7f;
	r->c010[0] = t[DFG_T_CTL];
	r->c010[1] = t[DFG_T_C010A];
	r->c010[2] = t[DFG_T_C010B];
	r->c010[3] = t[DFG_T_C010C];
	memcpy(s->ctl, t + DFG_T_CTL, 10);
	memcpy(s->k9, t + DFG_T_K9, 9);
	memcpy(s->k25, t + DFG_T_K25, 25);
	memcpy(s->curve, t + DFG_T_CURVE, 17);
	if (t40_defog_air_day && tparams_day) {	/* see t40_defog_air_day */
		const uint8_t *d = (const uint8_t *)(uintptr_t)tparams_day + T40_DFG_TOOL_OFFSET;

		memcpy(s->curve, d + DFG_T_CURVE, 17);
		s->ctl[2] = d[DFG_T_CTL + 2];
		s->ctl[3] = d[DFG_T_CTL + 3];
	}
}

/* OEM tisp_defog_write_reg_para2 */
static void t40_dfg_write_reg2(const struct t40_dfg_ctx *c)
{
	const struct t40_dfg_reg2 *r = &c->reg2;
	const uint8_t *t = c->tool;
	unsigned int i, g;

	system_reg_write(0xc010, (r->c010[3] & 0x3f) | (r->c010[2] & 0x3f) << 8 |
			 (r->c010[1] & 0x3f) << 16 | (r->c010[0] & 1) << 24);
	for (i = 0; i < 8; i++)
		system_reg_write(0xc130 + 4 * i, t40_dfg_pack4(t + DFG_T_LUT_C130 + 4 * i, 0x7f));
	for (i = 0; i < 8; i++)
		system_reg_write(0xc150 + 4 * i, t40_dfg_pack4(t + DFG_T_LUT_C150 + 4 * i, 0x7f));
	for (i = 0; i < 8; i++)
		system_reg_write(0xc170 + 4 * i, (r->c170[2 * i] & 0x3fff) | (r->c170[2 * i + 1] & 0x3fff) << 16);
	system_reg_write(0xc190, r->c170[16] & 0x3fff);
	for (i = 0; i < 8; i++)
		system_reg_write(0xc194 + 4 * i, t40_dfg_pack4(t + DFG_T_LUT_C194 + 4 * i, 0x7f));
	for (g = 0; g < 6; g++) {
		for (i = 0; i < 4; i++)
			system_reg_write(0xc1b4 + 20 * g + 4 * i, t40_dfg_pack4(&r->c1b4[g][4 * i], 0x3f));
		system_reg_write(0xc1b4 + 20 * g + 16, r->c1b4[g][16] & 0x3f);
	}
	for (i = 0; i < 8; i++)
		system_reg_write(0xc22c + 4 * i, t40_dfg_pack4(&r->c22c[4 * i], 0x7f));
	system_reg_write(0xc2a0, t[DFG_T_C2A0] & 0x1f);
	system_reg_write(0xc004, 0xf);
}

/* diagnostics: sums of the last table written (air light outputs, transmission) */
static uint32_t t40_dfg_sum_air T40C2, t40_dfg_sum_trans T40C2;
module_param_named(t40_defog_sum_air, t40_dfg_sum_air, uint, 0444);
module_param_named(t40_defog_sum_trans, t40_dfg_sum_trans, uint, 0444);

/* OEM tisp_defog_write_reg_para3: the four outputs per cell into the 0x500a4 table */
static void t40_dfg_write_table(const struct t40_dfg_soft *s)
{
	uint32_t air = 0, trans = 0;
	unsigned int i;

	for (i = 0; i < T40_DFG_CELLS; i++) {
		air += s->out[0][i] + s->out[1][i] + s->out[2][i];
		trans += s->out[3][i];
	}
	t40_dfg_sum_air = air;
	t40_dfg_sum_trans = trans;

	system_reg_write(0xc2ac, 0);
	system_reg_write(0x500a0, 0x101);
	for (i = 0; i < T40_DFG_CELLS; i++)
		system_reg_write(0x500a4, s->out[0][i] | s->out[1][i] << 8 | s->out[2][i] << 16 |
				 (uint32_t)s->out[3][i] << 24);
	system_reg_write(0x500a0, 0xb30102);
	system_reg_write(0xc2ac, 1);
}

#ifdef __KERNEL__
/* #332 diagnostics (read-only): last soft pass per cell as hex lines y (prev_y = cell luma), t (transmission out[3]),
 * m (motion weight), a (air light out[0]); header: EV, the 5 levels at the current EV, ctl[0..9], frames, cached
 * transmission entries (flags bit 4).  Unlocked snapshot: a line can mix two frames. */
static int t40_defog_dump_get(char *buf, const struct kernel_param *kp)
{
	const struct t40_dfg_ctx *c;
	static const char hx[] = "0123456789abcdef";
	static const char tag[4] = { 'y', 't', 'm', 'a' };
	const uint8_t *rows[4];
	unsigned int i, j, nc = 0;
	int n;

	(void)kp;
	T40_STAT_EVENT_LOCK();
	c = t40_dfg;
	if (!c) {
		T40_STAT_EVENT_UNLOCK();
		return scnprintf(buf, PAGE_SIZE, "off\n");
	}
	for (i = 0; i < 256; i++)
		nc += !!(c->soft.flags[i] & 0x10);
	n = scnprintf(buf, PAGE_SIZE, "ev %u lv %u %u %u %u %u ctl", t40_dfg_ev, c->tool[DFG_T_CUR],
		      c->tool[DFG_T_CUR + 1], c->tool[DFG_T_CUR + 2], c->tool[DFG_T_CUR + 3], c->tool[DFG_T_CUR + 4]);
	for (i = 0; i < 10; i++)
		n += scnprintf(buf + n, PAGE_SIZE - n, " %u", c->soft.ctl[i]);
	n += scnprintf(buf + n, PAGE_SIZE - n, " frames %u tcached %u sumt %u suma %u\n", t40_dfg_frames, nc,
		       t40_dfg_sum_trans, t40_dfg_sum_air);
	rows[0] = c->soft.prev_y; rows[1] = c->soft.out[3]; rows[2] = c->motion; rows[3] = c->soft.out[0];
	for (j = 0; j < 4 && n < (int)PAGE_SIZE - 2 * (int)T40_DFG_CELLS - 8; j++) {
		buf[n++] = tag[j]; buf[n++] = ' ';
		for (i = 0; i < T40_DFG_CELLS; i++) {
			buf[n++] = hx[rows[j][i] >> 4];
			buf[n++] = hx[rows[j][i] & 15];
		}
		buf[n++] = '\n';
	}
	T40_STAT_EVENT_UNLOCK();
	buf[n] = 0;
	return n;
}

static const struct kernel_param_ops t40_defog_dump_ops = {
	.get = t40_defog_dump_get,
};
module_param_cb(t40_defog_dump, &t40_defog_dump_ops, NULL, 0444);
#endif

/* weighted mean over the window of in[] around each cell (OEM img_filter9 / img_filter25):
 * radius 1 or 2, the window clipped at the edges; result (sum + w/2) / w */
static void t40_dfg_smooth(uint8_t *io, const uint8_t *k, int rad)
{
	uint8_t tmp[T40_DFG_CELLS];
	int r, cc, dy, dx, n = 2 * rad + 1;

	for (r = 0; r < (int)T40_DFG_ROWS; r++)
		for (cc = 0; cc < (int)T40_DFG_COLS; cc++) {
			uint32_t w = 0, sum = 0;

			for (dy = -rad; dy <= rad; dy++) {
				if (r + dy < 0 || r + dy >= (int)T40_DFG_ROWS)
					continue;
				for (dx = -rad; dx <= rad; dx++) {
					uint32_t kv;

					if (cc + dx < 0 || cc + dx >= (int)T40_DFG_COLS)
						continue;
					kv = k[(dy + rad) * n + dx + rad];
					w += kv;
					sum += io[(r + dy) * T40_DFG_COLS + cc + dx] * kv;
				}
			}
			tmp[r * T40_DFG_COLS + cc] = w ? ((w >> 1) + sum) / w : 0;	/* OEM: w = 0 undefined */
		}
	memcpy(io, tmp, sizeof(tmp));
}

/* 3x3 maximum (OEM tisp_defog_max_filter) */
static void t40_dfg_max3(uint8_t *io)
{
	uint8_t tmp[T40_DFG_CELLS];
	int r, cc, dy, dx;

	for (r = 0; r < (int)T40_DFG_ROWS; r++)
		for (cc = 0; cc < (int)T40_DFG_COLS; cc++) {
			uint8_t m = 0;

			for (dy = r ? -1 : 0; dy <= (r < 9 ? 1 : 0); dy++)
				for (dx = cc ? -1 : 0; dx <= (cc < 17 ? 1 : 0); dx++)
					if (io[(r + dy) * T40_DFG_COLS + cc + dx] > m)
						m = io[(r + dy) * T40_DFG_COLS + cc + dx];
			tmp[r * T40_DFG_COLS + cc] = m;
		}
	memcpy(io, tmp, sizeof(tmp));
}

/* highest value served from the day bank: what the day frames contained (openimp #1931); without a day frame (stream
 * started at night) every value, as the OEM starts in the day bank */
static inline uint32_t t40_dfg_day_top(const struct t40_dfg_ctx *c, uint8_t top)
{
	return c->day_bank || !c->day_seen ? 255 : top;
}

/* air light curve by value, cached per value */
static uint8_t t40_dfg_curve(struct t40_dfg_ctx *c, uint32_t v)
{
	struct t40_dfg_soft *s = &c->soft;
	uint8_t lo = s->ctl[2], hi = s->ctl[3];
	uint32_t a, b, x;

	if (s->flags[v] & 1)
		return s->cache_curve[v];
	a = s->curve[v >> 4];
	b = s->curve[(v >> 4) + 1];
	if (c->day_bank && v > c->top_air)
		c->top_air = v;
	if (t40_defog_air_day && v > t40_dfg_day_top(c, c->top_air)) {	/* not seen by day: active bank */
		a = c->tool[DFG_T_CURVE + (v >> 4)];
		b = c->tool[DFG_T_CURVE + (v >> 4) + 1];
		lo = c->tool[DFG_T_CTL + 2];
		hi = c->tool[DFG_T_CTL + 3];
	}
	x = a + ((int32_t)((b - a) * (v & 15) + 8) >> 4);
	x = x * (uint32_t)(hi - lo) + 127;
	x = (x * 257 + ((uint32_t)lo << 16)) >> 16 & 0xff;
	s->cache_curve[v] = x;
	s->flags[v]++;
	return x;
}

/* levels of the day bank at the current EV and strength (t40_defog_trans_day): what the OEM computes in day mode */
static void t40_dfg_day_levels(const struct t40_dfg_ctx *c, const uint8_t *d, uint8_t *lv)
{
	unsigned int src = c->wdr_sel ? DFG_T_WDR_LEVELS : DFG_T_LEVELS, i;
	uint8_t lt[45], s = t40_dfg_strength;

	for (i = 0; i < 45; i++) {	/* strength as t40_defog_ratio_apply */
		uint8_t a = d[src + i];

		lt[i] = s < 0x80 ? (a * s) >> 7 : s == 0x80 ? a : (uint8_t)~(((uint8_t)~a * (uint8_t)~s) >> 7);
	}
	t40_dfg_interp(d, c->wdr_sel ? DFG_T_WDR_KNOTS : DFG_T_KNOTS, lt,
		       d[DFG_T_MANUAL] ? t40_dfg_u32(d, DFG_T_EV) : t40_dfg_ev, lv);
}

/* transmission by luma: 5-knot curve (knots tool+149, levels tool+154), cached per luma */
static uint8_t t40_dfg_trans(struct t40_dfg_ctx *c, const uint8_t *tool, int32_t y)
{
	struct t40_dfg_soft *s = &c->soft;
	const uint8_t *kn = tool + DFG_T_YKNOTS, *lv = tool + DFG_T_CUR;
	uint8_t v, dl5[5];
	int j;

	if (s->flags[y] & 0x10)
		return s->cache_trans[y];
	if (c->day_bank && y > c->top_trans)
		c->top_trans = y;
	if (t40_defog_trans_day && y >= (int32_t)T40_DFG_CELLS && y <= (int32_t)t40_dfg_day_top(c, c->top_trans) &&
	    tparams_day) {
		const uint8_t *d = (const uint8_t *)(uintptr_t)tparams_day + T40_DFG_TOOL_OFFSET;

		t40_dfg_day_levels(c, d, dl5);
		kn = d + DFG_T_YKNOTS;
		lv = dl5;
	}
	if (y < kn[0]) {
		v = lv[0];
	} else {
		for (j = 0; j < 4 && y >= kn[j + 1]; j++)
			;
		if (j == 4) {
			v = lv[4];
		} else {
			int32_t dk = kn[j + 1] - kn[j], dl = lv[j + 1] - lv[j];

			v = lv[j] + ((y - kn[j]) * dl + (dk >> 1)) / dk;
		}
	}
	s->cache_trans[y] = v;
	s->flags[y] += 16;
	return v;
}

/* motion weight per cell from the luma changes of the 5x5 window (OEM: inside Tiziano_defog_soft) */
static void t40_dfg_motion(struct t40_dfg_ctx *c)
{
	const struct t40_dfg_soft *s = &c->soft;
	int32_t off = s->ctl[6] << 4, lo = s->ctl[7] << 2, hi = s->ctl[8] << 6;
	int r, cc, y, x;

	for (r = 0; r < (int)T40_DFG_ROWS; r++)
		for (cc = 0; cc < (int)T40_DFG_COLS; cc++) {
			int y0 = r < 2 ? 0 : r - 2, y1 = r > 7 ? 9 : r + 2;
			int x0 = cc < 2 ? 0 : cc - 2, x1 = cc > 15 ? 17 : cc + 2;
			int32_t n = (y1 - y0 + 1) * (x1 - x0 + 1), sum = 0, asum = 0, mean, amean, dev, v;
			uint8_t w;

			for (y = y0; y <= y1; y++)
				for (x = x0; x <= x1; x++) {
					int32_t d = c->dy[y * T40_DFG_COLS + x];

					sum += d;
					asum += d > 0 ? d : -d;
				}
			mean = sum / n;
			amean = (asum << 6) / n;
			if (t40_defog_motion_var) {
				dev = 0;
				for (y = y0; y <= y1; y++)
					for (x = x0; x <= x1; x++) {
						int32_t d = c->dy[y * T40_DFG_COLS + x] - mean;

						dev += d * d;
					}
			} else {
				/* OEM: the "variance" keeps only the last cell of the window */
				dev = c->dy[y1 * T40_DFG_COLS + x1] - mean;
				dev *= dev;
			}
			/* 32-bit product as in the OEM; off = 0 is undefined there */
			v = off ? (int32_t)((uint32_t)(dev / n + off) * (uint32_t)amean) / off : 0;
			if (v > hi)
				w = 255;
			else if (v < lo)
				w = 0;
			else
				w = hi > lo ? ((v - lo) << 8) / (hi - lo) : 0;	/* OEM: hi = lo undefined */
			c->motion[r * T40_DFG_COLS + cc] = w;
		}
}

/* OEM Tiziano_defog_soft: one frame of statistics -> the four output tables */
static void t40_dfg_soft(struct t40_dfg_ctx *c)
{
	struct t40_dfg_soft *s = &c->soft;
	int sh = 31 - s->prec;
	unsigned int r, cc, i, k;

	c->day_seen |= c->day_bank;
	for (r = 0; r < T40_DFG_ROWS; r++)
		for (cc = 0; cc < T40_DFG_COLS; cc++) {
			int32_t rc = (int32_t)s->recip[(r < s->rem_h ? 0 : 2) + (cc < s->rem_w ? 0 : 1)];
			int32_t rnd = (rc >> (30 - s->prec)) & 1, v[3], y;

			k = r * T40_DFG_COLS + cc;
			for (i = 0; i < 3; i++) {
				v[i] = (int32_t)(((int64_t)s->stat[i][k] * rc) >> sh) + rnd;
				if (v[i] >= 256)
					v[i] = 255;
			}
			y = (19 * v[0] + 38 * v[1] + 7 * v[2]) >> 6;
			if (y >= 256)
				y = 255;
			c->dy[k] = y - s->prev_y[k];
			s->prev_y[k] = y;
			if (s->ctl[0]) {
				/* simple luma mode: dark and bright ends */
				int32_t e = y < 128 ? y : 255 - y, g = s->ctl[4];
				int32_t f = 2 * e - ((e * e * e) >> 13);

				s->out[0][k] = (y < 128 ? 0 : f * g) >> 7;
				s->out[1][k] = (y < 128 ? f * g : 0) >> 7;
				s->out[3][k] = (e * g) >> 6;
				continue;
			}
			if (s->ctl[1]) {
				s->out[0][k] = s->out[1][k] = s->out[2][k] = t40_dfg_curve(c, y);
			} else {
				for (i = 0; i < 3; i++)
					s->out[i][k] = t40_dfg_curve(c, v[i]);
			}
			s->out[3][k] = t40_dfg_trans(c, c->tool, y);
		}
	if (s->ctl[5] == 1) {
		t40_dfg_motion(c);
		t40_dfg_max3(c->motion);
		t40_dfg_smooth(c->motion, s->k9, 1);
		for (k = 0; k < T40_DFG_CELLS; k++)
			if (c->motion[k])
				s->out[3][k] = ((256 - c->motion[k]) * s->out[3][k]) >> 8;
	}
	if (s->ctl[9] == 1) {
		t40_dfg_smooth(s->out[0], s->k25, 2);
		if (s->ctl[1]) {
			memcpy(s->out[1], s->out[0], T40_DFG_CELLS);
			memcpy(s->out[2], s->out[0], T40_DFG_CELLS);
		} else {
			t40_dfg_smooth(s->out[1], s->k25, 2);
			t40_dfg_smooth(s->out[2], s->k25, 2);
		}
	}
}

/* 5 x 32 weights: mean value per index, clipped to 31, non-decreasing (OEM defog_wei_interpcot) */
static void t40_dfg_weight_table(uint32_t n, const uint8_t *idx, const uint8_t *val, uint8_t *out)
{
	uint32_t sum[32] = { 0 }, cnt[32] = { 0 }, i, v;

	for (i = 0; i < n; i++) {
		sum[idx[i]] += val[i];	/* idx <= 31 by construction */
		cnt[idx[i]]++;
	}
	for (i = 0; i < 32; i++) {
		v = cnt[i] ? ((cnt[i] >> 1) + sum[i]) / cnt[i] & 0xff : 0;
		out[i] = v < 32 ? v : 31;
		if (i && out[i] < out[i - 1])
			out[i] = out[i - 1];
	}
}

/* position weights for a resolution and zoom (OEM defog_count_weight35abc) */
static int t40_dfg_count_weights(uint8_t *tool, uint32_t height, uint32_t width, uint32_t zoomk)
{
	uint32_t rows = (height + 5) / 10, cols = (width + 9) / 18, n = rows * cols, scale, i;
	uint16_t dist[63], w;
	uint8_t *m, *mm[8], *ix[5];
	int32_t row, col, yy, xx;

	scale = ((height * width + 1012) / 2025 * zoomk + 64) >> 7;
	for (i = 0; i < 24; i++)
		t40_dfg_put16(tool, DFG_T_W24 + 2 * i, (t40_dfg_w24_base[i] * scale + 8192) >> 14);
	for (i = 0; i < 63; i++)
		dist[i] = (t40_dfg_dist_base[i] * scale + 4096) >> 13;
	for (i = 0; i < 31; i++)
		t40_dfg_put16(tool, DFG_T_W31 + 2 * i, dist[2 * i + 1]);
	/* keep the tables inside their register fields, strictly increasing at the top */
	if (t40_dfg_u16(tool, DFG_T_W24 + 46) >> 13) {
		t40_dfg_put16(tool, DFG_T_W24 + 46, 8191);
		for (i = 22; i > 0; i--) {
			w = t40_dfg_u16(tool, DFG_T_W24 + 2 * i + 2);
			if (t40_dfg_u16(tool, DFG_T_W24 + 2 * i) < w)
				break;
			t40_dfg_put16(tool, DFG_T_W24 + 2 * i, w - 1);
		}
	}
	if (t40_dfg_u16(tool, DFG_T_W31 + 60) >> 14) {
		t40_dfg_put16(tool, DFG_T_W31 + 60, 16383);
		for (i = 29; i > 0; i--) {
			w = t40_dfg_u16(tool, DFG_T_W31 + 2 * i + 2);
			if (t40_dfg_u16(tool, DFG_T_W31 + 2 * i) < w)
				break;
			t40_dfg_put16(tool, DFG_T_W31 + 2 * i, w - 1);
		}
	}
	if (!n)
		return -EINVAL;
	m = vzalloc(13 * n);
	if (!m)
		return -ENOMEM;
	for (i = 0; i < 8; i++)
		mm[i] = m + i * n;
	for (i = 0; i < 5; i++)
		ix[i] = m + (8 + i) * n;
	/* distance class (63 - first table entry above the squared distance) of each
	 * cell to eight reference points, in units of half cells */
	for (row = 0, yy = 5 * rows - 1; row < (int32_t)rows; row++, yy -= 2) {
		int32_t y2[3] = { yy * yy, (yy - 2 * rows) * (yy - 2 * rows), (yy - 4 * rows) * (yy - 4 * rows) };

		for (col = 0, xx = 5 * cols - 1; col < (int32_t)cols; col++, xx -= 2) {
			int32_t x2[3] = { xx * xx, (xx - 2 * cols) * (xx - 2 * cols), (xx - 4 * cols) * (xx - 4 * cols) };
			static const uint8_t ref[8][2] = { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 1, 0 }, { 1, 1 }, { 1, 2 }, { 2, 0 }, { 2, 1 } };

			for (i = 0; i < 8; i++) {
				uint32_t d = (y2[ref[i][0]] + x2[ref[i][1]] + 32) >> 6, j;

				for (j = 0; j < 63; j++)
					if (d < dist[j]) {
						mm[i][row * cols + col] = 63 - j;
						break;
					}
			}
		}
	}
	for (i = 0; i < n; i++) {
		ix[0][i] = mm[4][i] >> 1;
		ix[1][i] = (mm[4][i] + mm[5][i]) >> 2;
		ix[2][i] = (mm[4][i] + mm[7][i]) >> 2;
		ix[3][i] = mm[5][i] >> 1;
		ix[4][i] = mm[7][i] >> 1;
	}
	t40_dfg_weight_table(n, ix[0], mm[0], tool + DFG_T_W5X32);
	t40_dfg_weight_table(n, ix[1], mm[1], tool + DFG_T_W5X32 + 32);
	t40_dfg_weight_table(n, ix[2], mm[3], tool + DFG_T_W5X32 + 64);
	t40_dfg_weight_table(n, ix[3], mm[2], tool + DFG_T_W5X32 + 96);
	t40_dfg_weight_table(n, ix[4], mm[6], tool + DFG_T_W5X32 + 128);
	vfree(m);
	return 0;
}

/* ---- driver hooks ---- */

static bool regtrace_t40_defog_on = true;
module_param_named(t40_defog_on, regtrace_t40_defog_on, bool, 0644);
MODULE_PARM_DESC(t40_defog_on, "1 (with t40_gates_oem_offset=1) runs the defog chain and clears TOP bit 11 after a successful init (default 1)");
static bool regtrace_t40_defog_active T40C2;

/* statistics IRQ 10 (OEM tisp_defog_main_interrupt_static) */
static int32_t t40_dfg_isr(void)
{
	struct t40_dfg_ctx *c = t40_dfg;
	uint32_t at = system_reg_read(0xc2b4), phys = *(uint32_t *)(tispinfo + 64), ev[12];
	unsigned int slot, k;

	if (!c)
		return 1;
	for (slot = 0; slot < 4; slot++) {
		uint8_t *b;

		if (at != phys + slot * T40_DFG_STAT_SLOT)
			continue;
		b = (uint8_t *)(uintptr_t)*(uint32_t *)(tispinfo + 60);
		if (!b)
			continue;
		b += slot * T40_DFG_STAT_SLOT;
		dma_cache_sync(NULL, b, T40_DFG_STAT_SLOT, (enum dma_data_direction)0);
		/* 180 x 64 bit after an 8-byte header: three 21-bit sums per cell */
		for (k = 0; k < T40_DFG_CELLS; k++) {
			uint32_t lo = t40_dfg_u32(b, 8 + 8 * k), hi = t40_dfg_u32(b, 12 + 8 * k);

			c->soft.stat[2][k] = lo & 0x1fffff;
			c->soft.stat[1][k] = (hi << 11 | lo >> 21) & 0x1fffff;
			c->soft.stat[0][k] = hi >> 10 & 0x1fffff;
		}
	}
	t40_dfg_frames = t40_dfg_frames >> 30 == 1 ? 255 : t40_dfg_frames + 1;
	memset(ev, 0, sizeof(ev));
	ev[2] = 4;
	tisp_event_push(0, (uintptr_t)ev);
	return 1;
}

/* event 4 (OEM tisp_defog_main_process) */
static int32_t t40_dfg_process(uint32_t ev0, uint32_t ev1, uint32_t ev2, uint32_t ev3, uint32_t ev4)
{
	struct t40_dfg_ctx *c = t40_dfg;

	(void)ev0; (void)ev1; (void)ev2; (void)ev3; (void)ev4;
	if (!c)
		return 0;
	t40_dfg_update_levels(c);
	/* motion weighting needs two frames of luma */
	c->soft.ctl[5] = t40_dfg_frames >= 2 ? c->tool[DFG_T_CTL + 5] : 0;
	t40_dfg_soft(c);
	t40_dfg_write_table(&c->soft);
	return 0;
}

/* bank loaded into c->tool = day bank (compared by content: tparamsN is a copy); the weights are not part of it */
static void t40_dfg_note_bank(struct t40_dfg_ctx *c)
{
	const uint8_t *n = (const uint8_t *)(uintptr_t)tparamsN[0], *d = (const uint8_t *)(uintptr_t)tparams_day;

	c->wdr_sel = t40_dfg_wdr == 1;
	c->day_bank = d && !memcmp(n + T40_DFG_TOOL_OFFSET, d + T40_DFG_TOOL_OFFSET, DFG_T_W24);
}

/* registers + soft state from the parameter block (common tail of init and the day/night refresh) */
static void t40_dfg_apply(struct t40_dfg_ctx *c)
{
	struct t40_dfg_soft *s = &c->soft;

	if (!c->tool[DFG_T_MANUAL])
		t40_dfg_put32(c->tool, DFG_T_EV, t40_dfg_ev);
	t40_dfg_interp_levels(c, t40_dfg_u32(c->tool, DFG_T_EV));
	t40_dfg_update_reg2(c);
	t40_dfg_write_reg2(c);
	memset(s->out[0], 0x80, sizeof(s->out[0]) * 3);
	memset(s->out[3], 0, sizeof(s->out[3]));
	t40_dfg_write_table(s);
}

static int t40_defog_cleanup_state(void);

/* every user of the context outside the block init holds this lock; the clean-up takes the pointer away under it */
static int32_t t40_dfg_event(uint32_t ev0, uint32_t ev1, uint32_t ev2, uint32_t ev3, uint32_t ev4)
{
	int32_t ret;

	T40_STAT_EVENT_LOCK();
	ret = t40_dfg_process(ev0, ev1, ev2, ev3, ev4);
	T40_STAT_EVENT_UNLOCK();
	return ret;
}

/* OEM tisp_main_init -> tisp_defog_init(sensor 0, width, height) */
static int t40_defog_init(uint32_t width, uint32_t height)
{
	struct t40_dfg_ctx *c;
	struct t40_dfg_soft *s;
	uint32_t ch = (height >> 1) / 10 * 2, cw = (width >> 1) / 18 * 2, a[4], i;
	int ret = -EINVAL;

	if (regtrace_t40_defog_active)
		t40_defog_cleanup_state();
	if (!ch || !cw || !tparamsN[0])
		goto out;
	ret = -ENOMEM;
	c = vzalloc(sizeof(*c));
	if (!c)
		goto out;
	t40_dfg = c;
	s = &c->soft;
	t40_dfg_frames = 0;

	a[0] = (ch + 2) * (cw + 2);
	a[1] = (ch + 2) * cw;
	a[2] = ch * (cw + 2);
	a[3] = ch * cw;
	for (i = 0; i < 4; i++)
		s->recip[i] = ((a[i] >> 1) + 0x80000000U) / a[i];
	s->rem_h = (height >> 1) % 10;
	s->rem_w = (width >> 1) % 18;
	s->prec = a[0] <= 8192 ? 0 : a[0] <= 16384 ? 1 : a[0] <= 32768 ? 2 : 3;
	system_reg_write(0xc008, (ch << 16 & 0xff0000) | (cw & 0xff));
	system_reg_write(0xc00c, (uint32_t)s->rem_h << 16 | s->rem_w);
	system_reg_write(0xc014, 0);
	system_reg_write(0xc280, 0);
	system_reg_write(0xc284, s->prec);
	system_reg_write(0xc28c, 2);
	system_reg_write(0xc004, 3);

	memcpy(c->tool, (const uint8_t *)(uintptr_t)tparamsN[0] + T40_DFG_TOOL_OFFSET, T40_DFG_TOOL_BYTES);
	t40_dfg_note_bank(c);
	t40_dfg_zoomk = c->tool[DFG_T_ZOOMK];
	/* the bank weights fit only the resolution they were made for */
	if (t40_dfg_zoomk != 0x80 || t40_dfg_u16(c->tool, DFG_T_WH) != width ||
	    t40_dfg_u16(c->tool, DFG_T_WH + 2) != height) {
		ret = t40_dfg_count_weights(c->tool, height, width, t40_dfg_zoomk);
		if (ret)
			goto fail;
		t40_dfg_put16(c->tool, DFG_T_WH, width);
		t40_dfg_put16(c->tool, DFG_T_WH + 2, height);
	}
	t40_dfg_write_weights(c->tool);
	/* OEM: the init takes the EV of sensor 0 (same here) */
	t40_dfg_apply(c);
	system_irq_func_set(10, (int32_t)(uintptr_t)t40_dfg_isr);
	tisp_event_set_cb(0, 4, (int32_t)(uintptr_t)t40_dfg_event);
	ret = 0;
	goto out;
fail:
	t40_dfg = NULL;
	vfree(c);
out:
	regtrace_t40_defog_active = !ret;
	if (ret)	/* KERN_INFO lines of this driver are dropped (t40_printk) */
		printk(KERN_ERR "tx_isp_t40_recovered: defog init %ux%u failed (%d), TOP bit 11 stays bypassed\n",
		       width, height, ret);
	return ret;
}

/* SetModule_Ratio (defog), OEM tisp_s_defog_ratio: strength from the tuning attributes
 * (enable +864, ratio +868) scales the bank levels */
static int t40_defog_ratio_apply(struct t40_dfg_ctx *c)
{
	const uint8_t *bank = (const uint8_t *)(uintptr_t)tparamsN[0] + T40_DFG_TOOL_OFFSET;
	uint8_t *tune = (uint8_t *)(uintptr_t)tisp_get_tuning();
	/* OEM: the bank tables follow the WDR flag now, the destination the last bank load */
	unsigned int src = t40_dfg_wdr ? DFG_T_WDR_LEVELS : DFG_T_LEVELS, dst = t40_dfg_levels(c), j, i;
	uint8_t s = 0x80;

	if (tune && *(uint32_t *)(tune + 864))
		s = tune[868];
	t40_dfg_strength = s;
	for (j = 0; j < 5; j++) {
		const uint8_t *a = bank + src + 9 * j;
		uint8_t *b = c->tool + dst + 9 * j;

		for (i = 0; i < 9; i++) {
			if (s < 0x80)
				b[i] = (a[i] * s) >> 7;
			else if (s == 0x80)
				b[i] = a[i];
			else	/* above 128: towards 255 */
				b[i] = ~(((uint8_t)~a[i] * (uint8_t)~s) >> 7);
		}
	}
	if (c->tool[DFG_T_MANUAL])
		return 0;
	t40_dfg_put32(c->tool, DFG_T_EV, t40_dfg_ev);
	t40_dfg_relevel(c, t40_dfg_ev);
	return 0;
}

static int t40_defog_ratio(void)
{
	int ret = -ENODEV;

	T40_STAT_EVENT_LOCK();
	if (regtrace_t40_defog_active && t40_dfg && tparamsN[0])
		ret = t40_defog_ratio_apply(t40_dfg);
	T40_STAT_EVENT_UNLOCK();
	return ret;
}

/* OEM tisp_day_or_night_s_ctrl -> tisp_defog_dn_params_refresh(sensor, width, height) */
static int t40_defog_dn_refresh(uint32_t width, uint32_t height)
{
	struct t40_dfg_ctx *c;
	uint8_t keep[DFG_T_WEIGHTS_END - DFG_T_W24];
	int ret = 0;

	T40_STAT_EVENT_LOCK();
	c = t40_dfg;
	if (!regtrace_t40_defog_active || !c || !tparamsN[0])
		goto out;
	memcpy(keep, c->tool + DFG_T_W24, sizeof(keep));
	memcpy(c->tool, (const uint8_t *)(uintptr_t)tparamsN[0] + T40_DFG_TOOL_OFFSET, T40_DFG_TOOL_BYTES);
	t40_dfg_note_bank(c);
	if (t40_dfg_zoomk != c->tool[DFG_T_ZOOMK]) {
		t40_dfg_zoomk = c->tool[DFG_T_ZOOMK];
		/* OEM: no failure path; on -ENOMEM the bank weights stay */
		(void)t40_dfg_count_weights(c->tool, height, width, t40_dfg_zoomk);
		t40_dfg_write_weights(c->tool);
	} else {
		memcpy(c->tool + DFG_T_W24, keep, sizeof(keep));
	}
	if (t40_defog_dn_cache_reset) {	/* the cached values belong to the old bank's curves */
		unsigned int i;

		/* t40_defog_trans_day: the day transmission of luma >= 180 stays */
		for (i = 0; i < 256; i++)
			c->soft.flags[i] &= t40_defog_trans_day && i >= T40_DFG_CELLS &&
					    (!c->day_seen || i <= c->top_trans) ? 0x10 : 0;
	}
	t40_dfg_apply(c);
	ret = t40_defog_ratio_apply(c);
out:
	T40_STAT_EVENT_UNLOCK();
	return ret;
}

/* OEM tisp_main_long_ev_update -> tisp_defog_ev_update(sensor, -, ev_lo, ev_hi): ev = IT x gain (Q10), kept >> 10 */
static void t40_defog_ev_update(uint64_t ev_q10)
{
	uint32_t ev = (uint32_t)(ev_q10 >> 32) << 22 | (uint32_t)ev_q10 >> 10;

	if (!regtrace_t40_defog_active || ev == t40_dfg_ev)
		return;
	T40_STAT_EVENT_LOCK();	/* a second stream start may have taken the context away */
	if (regtrace_t40_defog_active && t40_dfg) {
		t40_dfg_ev = ev;
		t40_dfg_update_levels(t40_dfg);
	}
	T40_STAT_EVENT_UNLOCK();
}

/* unhook IRQ 10 / event 4, free the state (module exit, re-init) */
static int t40_defog_cleanup_state(void)
{
	struct t40_dfg_ctx *c = t40_dfg;

	regtrace_t40_defog_active = false;
	system_irq_func_set(10, 0);
	T40_STAT_IRQ_SYNC();
	tisp_event_set_cb(0, 4, 0);
	T40_STAT_EVENT_LOCK();
	t40_dfg = NULL;
	T40_STAT_EVENT_UNLOCK();
	vfree(c);
	return 0;
}

static void t40_defog_cleanup(void)
{
	if (regtrace_t40_defog_active)
		t40_defog_cleanup_state();
}

#endif
