/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) per-frame AWB: the vendor tisp_awb_process with
 * tisp_t33_awb_long_alogrithm, on the T32 port of the AWB algorithm
 * (tx_isp_t32_awb*.h, from Matt Davis' recovered C, PR #15).
 *
 * What the T33 module does differently from the T32 one (Ghidra project
 * t33, vendor tx-isp-t33.ko):
 *  - no tisp_awb_get_statistics unpack: tisp_t33_awb_long_alogrithm and
 *    tisp_t33_awb_sat_weight read the flat zone records
 *    (tx_isp_t33_stats.h) themselves.  Per zone the white sums R / G / B
 *    and the white count take the T32 group 0 places (n_r, den, n_b, w),
 *    the sums and count of all quads group 1.  t33_awb_load fills the T32
 *    per-zone tables that way, so phases 1..6 of the T32 port run
 *    unchanged (same arithmetic: (n << 10) / den, shares n / w, the
 *    1000 * w / area clear, the sat weights).
 *  - after sat_weight the vendor compares the buffer's closing tag with
 *    its head tag; on a mismatch it counts the frame (awbInfo + 0x14) and
 *    leaves before the still test (t33_awb_long_alogrithm returns 2).
 *  - run state: the T32 layout without the 40980 bytes of unpacked zone
 *    tables (T33 0x94a8 = T32 79036 lg_have, 0x10438 = T32 107596, ...);
 *    ours keeps the T32 layout, offsets below 38056 are equal.  The AWB
 *    section (tparamsP + 0xd48) has the T32 field offsets.
 *  - tisp_awb_set_gain keeps 0x10000 / gain (not the gain) in the history
 *    pair (st+0x10450 = T32 hist), writes R / B to AWBG list 7 slots 3 / 4
 *    (the B word through a 16 bit local, tx_isp_t33_awb.h) instead of
 *    0x6040 / 0x6044 and 0x2a040 / 0x2a044.
 *  - tisp_awb_spec_calculate writes AWB list 29 slots (slot s = register
 *    0x1604c + 4 * s) instead of the AWB registers.
 */
#ifndef TX_ISP_T33_AWBALG_H
#define TX_ISP_T33_AWBALG_H

#include "tx_isp_t32_awbinit.h"
#include "tx_isp_t32_tp.h"
#include "tx_isp_t33_stats.h"
#include "tx_isp_t33_awbL.h"
#include "tx_isp_t33_awb.h"

/* the flat zone records of one statistics buffer into the T32 per-zone tables (z = row * 32 + col) */
static inline void t33_awb_load(struct t32_awb_state *st, const u8 *buf, u32 rows, u32 cols)
{
	struct t33_awb_zone zn;
	u32 r, c, z;

	if (rows > T33_AWB_GRID_MAX || cols > T33_AWB_GRID_MAX)
		return;
	for (r = 0; r < rows; r++)
		for (c = 0; c < cols; c++) {
			z = r * 32 + c;
			t33_awb_zone_get(buf, cols, r, c, &zn);
			st->g0_n_r[z] = zn.wr;
			st->g0_den[z] = zn.wg;
			st->g0_n_b[z] = zn.wb;
			st->g0_w[z] = zn.wn;
			st->g1_n_r[z] = zn.r;
			st->g1_den[z] = zn.g;
			st->g1_n_b[z] = zn.b;
			st->g1_w[z] = zn.n;
		}
}

/* t32_awb_lg_gate after its sat_weight: the still test, else the reference means and the cleared detection tables */
static inline int t33_awb_lg_still(struct t32_awb *a, const struct t32_awb_lg *l)
{
	struct t32_awb_state *st = a->st;

	if (st->lg_have == 1) {
		u32 dr = (u16)(st->avg[4] > st->avg[0] ? st->avg[4] - st->avg[0] : st->avg[0] - st->avg[4]);
		u32 db = (u16)(st->avg[5] > st->avg[1] ? st->avg[5] - st->avg[1] : st->avg[1] - st->avg[5]);

		if (st->lg_calm == 1 && (u16)(dr + db) < l->still && !(t32_awb_u32at(st->raw, 107596) & 0x00ff00ffU))
			return 1;
	}
	st->avg[4] = st->avg[0];
	st->avg[5] = st->avg[1];
	memset(st->raw + 79228, 0, 784);
	memset(st->raw + 80012, 0, 784);
	memset(st->raw + 80796, 0, 784);
	memset(st->raw + 81188, 0, 144);
	memset(st->raw + 81332, 0, 720);
	memset(st->raw + 82052, 0, 960);
	memset(st->raw + 87108, 0, 4096);
	memset(st->raw + 91204, 0, 4096);
	memset(st->raw + 95300, 0, 4096);
	memset(st->raw + 99396, 0, 4096);
	memset(st->raw + 103492, 0, 4096);
	return 0;
}

/*
 * tisp_t33_awb_long_alogrithm on the buffer buf (0x7400 bytes, already
 * loaded with t33_awb_load).  0 ran, 1 still picture, 2 tag mismatch
 * (*drops counted), -1 refused (grid over 32 x 32).
 */
static inline int t33_awb_long_alogrithm(struct t32_awb *a, struct t32_awb_ctd *d, u32 tbl, const u8 *buf,
					 u32 *drops, int *path)
{
	const struct t32_awb_par *par = a->par;
	struct t32_awb_state *st = a->st;
	struct t32_awb_lg l;
	int p;

	t32_awb_lg_entry(a, &l);
	if (t32_awb_lg_zones(a, &l))
		return -1;
	t32_awb_lg_means(a, &l);
	t32_awb_lg_shares(a, &l);
	t32_awb_lg_clear(a, &l);
	if ((u16)(par->sat_mode - 1) < 2) {
		if (t32_awb_lg_sat_wb)	/* openimp #1341 awb_sat_weight 3 / 4 (beyond vendor) */
			t32_awb_sat_weight_wb(par, st->g0_n_r, st->g0_den, st->g0_n_b, st->g0_w, st->zt2,
					      a->hw ? a->hw->gain_r : 0, a->hw ? a->hw->gain_b : 0);
		else
			t32_awb_sat_weight(par, st->g0_n_r, st->g0_den, st->g0_n_b, st->g0_w, st->zt2, l.gain);
	}
	if (t33_st_le16(buf) != t33_st_le16(buf + t33_awb_tag_off(l.rows, l.cols))) {
		(*drops)++;
		return 2;
	}
	if (t33_awb_lg_still(a, &l))
		return 1;
	if (t32_awb_lg_detect(a, &l, d, tbl))
		return -1;
	p = t32_awb_lg_apply(a, &l);
	if (path)
		*path = p;
	return 0;
}

/* AWB list 29 slot of an AWB register (0x16060 .. 0x160fc), -1 outside */
static inline int t33_awb_slot(u32 reg)
{
	if (reg == 0x16040 || reg == 0x16044)
		return 3 + (int)((reg - 0x16040) >> 2);
	if (reg >= 0x16060 && reg <= 0x160fc && !(reg & 3))
		return (int)((reg - 0x1604c) >> 2);
	return -1;
}

/* one AWB frame's results for the lists */
struct t33_awb_out {
	struct t32_stats_write spec[2 * T32_AWB_MAX_WRITES];	/* spec_calculate's writes (list 29 registers) */
	unsigned int nspec;
	u32 gain_r, gain_b;	/* AWBG list 7 slots 3 / 4 (B word 16 bit) */
	int gain_set;		/* 0: frozen, nothing for list 7 */
	int rc, path;		/* long algorithm result / apply path */
	u32 ct;			/* event 11 */
};

/*
 * tisp_awb_process: long_par_update, spec_calculate, the T33 long
 * algorithm, set_gain, event 11 and the 0..100 counter.  rd reads the
 * AWB registers (0x1608c, the spec statistics 0x16190..).  Returns -1
 * when the algorithm refuses the grid.
 */
static inline int t33_awb_process(struct t32_awb *a, struct t32_awb_ctd *d, u32 (*rd)(void *, u32), void *rdp,
				  const u8 *buf, u16 *counter, u32 *drops, struct t33_awb_out *o)
{
	struct t32_stats_write w[T32_AWB_MAX_WRITES];
	struct t32_awb_lp lp;
	unsigned int n, i;
	u32 next;

	t32_awb_long_par_update(a, &lp);
	o->nspec = t32_awb_spec_calculate(a, rd, rdp, o->spec);
	o->path = 0;
	o->rc = t33_awb_long_alogrithm(a, d, lp.tbl, buf, drops, &o->path);
	if (o->rc < 0)
		return -1;
	n = t32_awb_set_gain(a, w);
	/* the T33 keeps the inverses in the history pair */
	a->st->hist[0] = a->hw->inv_r;
	a->st->hist[1] = a->hw->inv_b;
	o->gain_set = 0;
	for (i = 0; i < n; i++) {
		if (w[i].reg == 0x6040) {
			o->gain_r = w[i].val;
			o->gain_set = 1;
		} else if (w[i].reg == 0x6044) {
			o->gain_b = w[i].val & 0xffff;	/* vendor: lhu of the gain_reg result */
		}
	}
	o->ct = a->par->ct;
	next = *counter + 1;
	*counter = next < 101 ? next : 0;
	return 0;
}

/*
 * The vendor-layout AWB frame (openimp #99 wiring group 10b): tisp_awb_process
 * with the oracle-proven tisp_t33_awb_long_alogrithm (tx_isp_t33_awbL.h,
 * block awbL) in place of the T32 long algorithm phases above (which stay
 * as the host reference, tests/tx_isp_t33_awb_test.c).  The run state is the
 * T33 vendor layout (T32_AWB_SO), so the T32 port's long_par_update,
 * spec_calculate, ct_detect and set_gain run on the same block.
 *
 * pst_awb_ct_detect (the 192 byte table "d" of the vendor): the words
 * tisp_awb_long_par_update leaves (0 par + 3322, 8 st.vec, 12 st.pair,
 * 16 par + table) and the state table addresses (132 .. 188, see
 * tx_isp_t32_awbdet.h) that tisp_t33_awb_long_alogrithm clears before the
 * detection.  The table holds 32 bit addresses (MIPS32; the host test maps
 * its blocks below 4 GiB).
 */
struct t33_awbv {
	struct t32_awb *a;
	struct t32_awb_ctd *ctd;	/* the T32 port's ct_detect working set */
	u32 (*rd)(void *, u32);		/* AWB register read (0x1608c, the spec statistics) */
	void *rdp;
	u32 ctd_bad;			/* ct_detect refused its input (grid / axis check of the port) */
};

/* openimp #1581: ct_detect calls (the still gate let the frame through); the driver counts in an other unit's word so
 * that no data of this unit moves; without T33_AWBV_CT_RUNS (host tests) nothing is counted */
#ifdef T33_AWBV_CT_RUNS
#define T33_AWBV_CT_COUNT()	(T33_AWBV_CT_RUNS++)
#else
#define T33_AWBV_CT_COUNT()	do { } while (0)
#define T33_AWBV_CT_RUNS	0U
#endif

static inline u32 t33_awbv_addr(const void *p)
{
	return (u32)(unsigned long)p;
}

static inline void t33_awb_tbl_set(u8 *tbl, struct t32_awb_state *st)
{
	static const u32 slot[14][2] = {
		{ 132, 0 }, { 136, 16384 }, { 140, 24576 }, { 144, 79228 }, { 148, 80012 }, { 152, 80796 },
		{ 156, 81188 }, { 160, 81332 }, { 164, 82052 }, { 172, 87108 }, { 176, 91204 },
		{ 180, 95300 }, { 184, 99396 }, { 188, 103492 },
	};
	unsigned int k;

	for (k = 0; k < 14; k++)
		t33_aL_w32(tbl, slot[k][0], t33_awbv_addr(st->raw + T32_AWB_SO(slot[k][1])));
}

/* the callees of tisp_t33_awb_long_alogrithm; t33_awbv_now = the frame's context (serialised by the caller) */
static struct t33_awbv *t33_awbv_now;

static inline u32 t33_awbv_rd(u32 reg)
{
	return t33_awbv_now->rd(t33_awbv_now->rdp, reg);
}

static inline u32 t33_awbv_mult(u32 bits, u32 a, u32 b)
{
	return t33_fpm2_32(bits, a, b);
}

static inline unsigned long long t33_awbv_div(u32 bits, unsigned long long num, unsigned long long den)
{
	return t32_awb_fixdiv64(bits, num, den);
}

static inline void t33_awbv_mxu_begin(u32 mask) { (void)mask; }
static inline void t33_awbv_mxu_end(void) { }

/* tisp_awb_ct_detect_simd_3: the T32 port on the parameter table of word 16 */
static inline void t33_awbv_ct(u8 *d, u32 *rb, u32 *flag)
{
	const u32 *tbl = (const u32 *)(unsigned long)t33_aL_r32(d, 16);

	T33_AWBV_CT_COUNT();
	if (t32_awb_ct_detect(t33_awbv_now->a, t33_awbv_now->ctd, tbl, rb, flag))
		t33_awbv_now->ctd_bad++;
}

/*
 * openimp #1581 (awb_recover on T33): what t33_awbL_long did, in the terms of the T32 port (t32_awb_long_alogrithm rc,
 * t32_awb_lg_apply path), from the state around the call: the vendor-structured function itself reports nothing.
 * rc 2 the buffer was dropped, 1 the still gate (ct_detect did not run), 0 it ran: path 1 calm (history kept, no
 * gain word changed and the calm test of lg_apply holds on the result), 3 a transition started (lg_cnt_a 0 -> 1),
 * 4 one was running (paths 4 .. 6: the gain words are updated), 2 held (no transition, nothing changed).
 */
struct t33_awb_lgpre {
	u32 runs, w[6];
	u8 have;
};

static inline void t33_awb_lg_pre(const struct t33_awbv *v, struct t33_awb_lgpre *p)
{
	const struct t32_awb_par *par = v->a->par;

	p->runs = T33_AWBV_CT_RUNS;
	p->have = v->a->st->lg_have;
	p->w[0] = par->lg_cnt_a;
	p->w[1] = par->lg_cnt_b;
	p->w[2] = par->lg_gr;
	p->w[3] = par->lg_gb;
	p->w[4] = par->wb_r;
	p->w[5] = par->wb_b;
}

static inline void t33_awb_lg_outcome(const struct t33_awbv *v, const struct t33_awb_lgpre *p, int drop, int *rc,
				      int *path)
{
	const struct t32_awb_par *par = v->a->par;
	const struct t32_awb_state *st = v->a->st;

	*path = 0;
	if (drop) {
		*rc = 2;
		return;
	}
	if (T33_AWBV_CT_RUNS == p->runs) {
		*rc = 1;
		return;
	}
	*rc = 0;
	if (p->have == 1 && par->lg_cnt_a == p->w[0] && par->lg_cnt_b == p->w[1] && par->lg_gr == p->w[2] &&
	    par->lg_gb == p->w[3] && par->wb_r == p->w[4] && par->wb_b == p->w[5] &&
	    st->ring_r[13] == st->ring_r[14] && st->ring_b[13] == st->ring_b[14] &&
	    !(t32_awb_u32at(st->raw, T32_AWB_SO(107596)) & 0x00ff00ffU) && par->lg_gr == par->wb_r && par->lg_gb == par->wb_b)
		*path = 1;
	else if (p->w[0])
		*path = 4;
	else if (par->lg_cnt_a == 1)
		*path = 3;
	else
		*path = 2;
}

static const struct t33_awbL_ops t33_awbv_ops = {
	t33_awbv_rd, t33_awbv_mult, t33_awbv_div, t33_awbv_mxu_begin, t33_awbv_ct, t33_awbv_mxu_end,
};

/*
 * tisp_awb_process on the vendor blocks: tbl = pst_awb_ct_detect[ch], bufs =
 * stAwbStatBuff[ch] word 1 (the four statistics buffers), num = num_stat[ch]
 * (the buffer index of tisp_awb_interrupt_static), drops = awbInfo[ch] + 20.
 * rc 2: the buffer's closing tag did not match (drops counted).  Returns -1
 * for a grid over 32 x 32 (the vendor would run past its tables).
 */
static inline int t33_awb_process_v(struct t33_awbv *v, u8 *tbl, const u8 *bufs, u32 num, u8 *drops,
				    u16 *counter, struct t33_awb_out *o)
{
	struct t32_awb *a = v->a;
	struct t32_stats_write w[T32_AWB_MAX_WRITES];
	struct t32_awb_lp lp;
	unsigned int n, i;
	u32 next, d0;

	if (a->par->zones_h > T33_AWB_GRID_MAX || a->par->zones_w > T33_AWB_GRID_MAX)
		return -1;
	t32_awb_long_par_update(a, &lp);
	t33_aL_w32(tbl, 0, t33_awbv_addr(a->par->raw + 3322));
	t33_aL_w32(tbl, 8, t33_awbv_addr(a->st->vec));
	t33_aL_w32(tbl, 12, t33_awbv_addr(a->st->pair));
	t33_aL_w32(tbl, 16, t33_awbv_addr(a->par->raw + lp.tbl));
	o->nspec = t32_awb_spec_calculate(a, v->rd, v->rdp, o->spec);
	o->path = 0;
	d0 = t33_aL_r32(drops, 0);
	t33_awbv_now = v;
	t33_awbL_long(&t33_awbv_ops, tbl, a->par->raw, a->st->raw, a->hw->raw, drops, bufs, num & 3);
	t33_awbv_now = NULL;
	o->rc = t33_aL_r32(drops, 0) != d0 ? 2 : 0;
	n = t32_awb_set_gain(a, w);
	a->st->hist[0] = a->hw->inv_r;
	a->st->hist[1] = a->hw->inv_b;
	o->gain_set = 0;
	for (i = 0; i < n; i++) {
		if (w[i].reg == 0x6040) {
			o->gain_r = w[i].val;
			o->gain_set = 1;
		} else if (w[i].reg == 0x6044) {
			o->gain_b = w[i].val & 0xffff;
		}
	}
	o->ct = a->par->ct;
	next = *counter + 1;
	*counter = next < 101 ? next : 0;
	return 0;
}

/*
 * tisp_awb_init's hardware parameter block awbInfo[ch] + 8 (0x9a bytes; the
 * vendor fills it after tisp_awb_params_refresh, and again in
 * tisp_awb_interrupt_static for tispAwbRefresh 2): zone start x / y, the
 * zone sizes of the section words 0xc78 .. 0xcb2 (low bytes, scattered),
 * the zone counts.  Bytes 126 / 127 / 143 are tisp_awb_malloc_info's.
 */
static inline void t33_awb_aux_fill(const u8 *par, u8 *aux)
{
	static const u8 pos[30] = {
		0x68, 0x79, 0x70, 0x6e, 0x94, 0x5b, 0x8d, 0x81, 0x86, 0x59, 0x58, 0x7a, 0x6d, 0x7d, 0x93,
		0x80, 0x91, 0x5e, 0x71, 0x90, 0x69, 0x62, 0x76, 0x82, 0x95, 0x8e, 0x85, 0x63, 0x77, 0x5d,
	};
	unsigned int k;

	t33_aL_w16(aux, 0x18, t33_aL_r16(par, 0xc74));
	t33_aL_w16(aux, 0xc, t33_aL_r16(par, 0xc70));
	for (k = 0; k < 30; k++)
		aux[pos[k]] = (u8)t33_aL_r16(par, 0xc78 + 2 * k);
	aux[0x75] = (u8)t33_aL_r16(par, 0xc76);
	aux[0x8c] = (u8)t33_aL_r16(par, 0xc72);
}

/* tisp_awb_set_hardware_param's own list 29 words (slots 3, 4, 0xf, 0x2a) from that block */
#define T33_AWB_HW_SLOTS	4U
/*
 * Byte offsets in the hardware parameter block that t33_awb_aux_fill fills: the
 * zone grid origin (x / y), the zone counts, the first zone size and the last
 * statistics buffer index (set by tisp_awb_malloc_info).
 */
enum {
	T33_AWB_AUX_START_Y = 0x0c,
	T33_AWB_AUX_START_X = 0x18,
	T33_AWB_AUX_ZONE_WIDTH = 0x68,
	T33_AWB_AUX_ZONES_W = 0x75,
	T33_AWB_AUX_STAT_BUF_LAST = 0x7e,
	T33_AWB_AUX_ZONE_HEIGHT = 0x80,
	T33_AWB_AUX_ZONES_H = 0x8c,
};

static inline void t33_awb_hw_slots(const u8 *aux, u8 *slot, u32 *val)
{
	slot[0] = 3;
	val[0] = (t33_aL_r16(aux, T33_AWB_AUX_START_X) & 0xfff) << 16 | (t33_aL_r16(aux, T33_AWB_AUX_START_Y) & 0xfff);
	slot[1] = 4;
	val[1] = (u32)(aux[T33_AWB_AUX_ZONES_H] & 0x3f) << 8 | (aux[T33_AWB_AUX_ZONES_W] & 0x3f);
	slot[2] = 0xf;
	val[2] = (aux[T33_AWB_AUX_STAT_BUF_LAST] & 3) | 0x1010100U;
	slot[3] = 0x2a;
	val[3] = (u32)(aux[T33_AWB_AUX_ZONE_HEIGHT] & 0x7f) << 16 | (aux[T33_AWB_AUX_ZONE_WIDTH] & 0x7f);
}

/*
 * tisp_awb_set_regional_threshold and tisp_awb_set_lum_th_freq (T33) on
 * the context, at the AWB interpolation point st->tgain (T33 st 0x10434):
 * the threshold rows of the section into par + T33_AWB_TH_DST and the
 * ct_detect limits st->lim_a / st->lim_b (struct t32_awb_state: the first
 * three and the last four words of each); the list 29 words they give are
 * t33_awb_tg_slots.  The vendor runs both from
 * tisp_awb_set_hardware_param at init (tgain 0x400) and from
 * tisp_awb_tgain_update (AE event 4).  Unlike the T32 there is no luma
 * override (e16c4) and no freeze check on the luma words.
 */
enum {
	T33_AWB_TH_DST = 0x0cb4,	/* section: eight threshold words, 2 bytes apart */
	T33_AWB_TH_SRC = 0x11ec,	/* section: first interpolation table, 0x16 bytes per row */
	T33_AWB_TH_ROW = 0x16,
	T33_AWB_LIM_A = offsetof(struct t32_awb_state, lim_a),	/* state lim_a[0] */
	T33_AWB_LIM_B = offsetof(struct t32_awb_state, lim_b),	/* state lim_b[0] */
	T33_AWB_LIM_WORD = 2,		/* sizeof(u16): next lim_a / lim_b word */
	T33_AWB_LIM_A_SRC = 0x147a,	/* section: interpolated lim_a rows, 0x16 bytes per row */
	T33_AWB_LIM_B_SRC = 0x1556,	/* ... and the lim_b rows */
	T33_AWB_LIM_A_CP = 0x0dac,	/* section: the four lim_a[3..6] words */
	T33_AWB_LIM_B_CP = 0x0db4,	/* ... and lim_b[3..6] */
	T33_AWB_LIM_A_CP_ST = T33_AWB_LIM_A + 3 * T33_AWB_LIM_WORD,	/* state lim_a[3] */
	T33_AWB_LIM_B_CP_ST = T33_AWB_LIM_B + 3 * T33_AWB_LIM_WORD,	/* state lim_b[3] */
};

static inline void t33_awb_regional_threshold(struct t32_awb *a)
{
	static const u16 st_ip[6][2] = {
		{ T33_AWB_LIM_A, T33_AWB_LIM_A_SRC },
		{ T33_AWB_LIM_A + T33_AWB_LIM_WORD, T33_AWB_LIM_A_SRC + T33_AWB_TH_ROW },
		{ T33_AWB_LIM_A + 2 * T33_AWB_LIM_WORD, T33_AWB_LIM_A_SRC + 2 * T33_AWB_TH_ROW },
		{ T33_AWB_LIM_B, T33_AWB_LIM_B_SRC },
		{ T33_AWB_LIM_B + T33_AWB_LIM_WORD, T33_AWB_LIM_B_SRC + T33_AWB_TH_ROW },
		{ T33_AWB_LIM_B + 2 * T33_AWB_LIM_WORD, T33_AWB_LIM_B_SRC + 2 * T33_AWB_TH_ROW },
	};
	u8 *par = a->par->raw, *st = a->st->raw;
	u32 gain = a->st->tgain, i = gain >> 16, f = gain & 0xffff, k;

	for (k = 0; k < 8; k++)
		t32_tp_put16(par + T33_AWB_TH_DST + 2 * k, t32_tp_intp_u16(i, f, par + T33_AWB_TH_SRC + T33_AWB_TH_ROW * k));
	for (k = 0; k < 6; k++)
		t32_tp_put16(st + st_ip[k][0], t32_tp_intp_u16(i, f, par + st_ip[k][1]));
	for (k = 0; k < 4; k++) {
		t32_tp_put16(st + T33_AWB_LIM_A_CP_ST + 2 * k, t32_st16(par, T33_AWB_LIM_A_CP + 2 * k));
		t32_tp_put16(st + T33_AWB_LIM_B_CP_ST + 2 * k, t32_st16(par, T33_AWB_LIM_B_CP + 2 * k));
	}
}

static inline void t33_awb_lum_th_freq(struct t32_awb *a)
{
	static const u16 dst[11] = { 0xcc4, 0xcc6, 0xcc8, 0xcd2, 0xcd4, 0xcd6, 0xcd8, 0xcde, 0xce0, 0xce2, 0xce4 };
	u8 *par = a->par->raw;
	u32 g = a->st->tgain, i = g >> 16, f = g & 0xffff, k;

	for (k = 0; k < 11; k++)
		t32_tp_put16(par + dst[k], t32_tp_intp_u16(i, f, par + 0x129c + 0x16 * k));
}

/* the list 29 words of regional_threshold / lum_th_freq: slots 6..10, 0x28, 0x29, 0x2b (n = 8) */
#define T33_AWB_TG_SLOTS	8U
static inline void t33_awb_tg_slots(const struct t32_awb *a, u8 *slot, u32 *val)
{
	const u8 *p = a->par->raw;
	unsigned int k;

	for (k = 0; k < 4; k++) {
		slot[k] = 6 + k;
		val[k] = t32_st16(p, 0xcb4 + 4 * k) | (u32)t32_st16(p, 0xcb6 + 4 * k) << 16;
	}
	slot[4] = 10;
	val[4] = t32_st16(p, 0xcc4) | t32_st16(p, 0xcc6) << 8 | (u32)t32_st16(p, 0xcc8) << 16 | (u32)t32_st16(p, 0xcca) << 24;
	slot[5] = 0x28;
	val[5] = (t32_st16(p, 0xcd0) & 3) << 16 | (t32_st16(p, 0xcce) & 1);
	slot[6] = 0x29;
	val[6] = (t32_st16(p, 0xcd2) & 0xf) | (t32_st16(p, 0xcd4) & 0xf) << 8 | (t32_st16(p, 0xcd6) & 0xf) << 16 |
		 (u32)(t32_st16(p, 0xcd8) & 0xf) << 24;
	slot[7] = 0x2b;
	val[7] = (t32_st16(p, 0xcde) & 0xf) | (t32_st16(p, 0xce0) & 0xf) << 8 | (t32_st16(p, 0xce2) & 0xf) << 16 |
		 (u32)(t32_st16(p, 0xce4) & 0xf) << 24;
}

/* tisp_awb_tgain_update: the gain (AE event 4, log2 Q16), then both threshold sets */
static inline void t33_awb_tgain_update(struct t32_awb *a, u32 gain)
{
	a->st->tgain = gain;
	t33_awb_regional_threshold(a);
	t33_awb_lum_th_freq(a);
}

/* tisp_awb_ev_update: the exposure measure (AE event 6, EV low word) */
static inline void t33_awb_ev_update(struct t32_awb *a, u32 ev)
{
	a->st->ev = ev >> 10;
}

#endif /* TX_ISP_T33_AWBALG_H */
