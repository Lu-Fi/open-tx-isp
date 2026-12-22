/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T41 defog (t41_defog=1): the H20250310a defog chain in readable C (openimp #539 / #1480), all 30 functions
 * (tools/t41_vae/c_functions_dfg.txt).  Each one replaced its register-form translation and is proven against it
 * and the vendor module (tools/ko_emu/oracle_t41_dfg_c.py, oracle_t41_vae_direct_1480.py --defog).
 * Same rules as tx_isp_t41_ae_c.inc: the vendor's arithmetic (32-bit wrap), a divide by zero gives 0 and a guard
 * note.  The driver calls the small register-form entries vae_<name>() at the end (tx_isp_t41_dfg.h).
 * Self-contained (the host test builds it without the AE file).  Included by tx_isp_t41_dfg_gen.inc after its
 * prototypes.
 */

#define T41_DFG_W	18	/* the defog statistics image: 18 x 10 zones */
#define T41_DFG_H	10
#define T41_DFG_N	(T41_DFG_W * T41_DFG_H)

/* defog block of a channel: dfg_bss[60 + ch]; pointers are 32-bit words as in the vendor's block */
struct t41_dfg_info {
	u32 records;		/* 0: 4, the records of the statistics buffer */
	u32 stat_buf;		/* 4: statistics buffer, four records of 2048 bytes */
	u32 stat_bus;		/* 8: its bus address; register 0xc2b4 names the record the hardware has finished */
	u32 par;		/* 12: tuning block, struct t41_dfg_par */
	u32 work;		/* 16: statistics and working arrays, struct t41_dfg_work */
	u32 reg2;		/* 20: values for the second register group, struct t41_dfg_reg2 */
	u32 ev;			/* 24: exposure value of the AE >> 10, saturated at 32 bits */
	u32 dim[2];		/* 28, 32: image height, width */
	u32 wdr;		/* 36: not 0 = WDR mode (other strength curves) */
	u32 frames;		/* 40: statistics interrupts so far; 255 again once bit 30 is the top bit set */
	u8 zoomk;		/* 44: par.zoomk the zone weights were worked out for */
	u8 rsv_45[3];
	u32 night;		/* 48: day/night mode of the last tisp_defog_dn_params_refresh (0 = day) */
	u32 vbuf[2];		/* 52, 56: vmalloc buffers of tisp_defog_init */
};

/* tuning block, 728 bytes (tisp_defog_param_array_get / _set move it as a whole) */
struct t41_dfg_par {
	u32 ev;			/* 0: exposure value trans_k was worked out for */
	u16 wei24[24];		/* 4: zone weights, filled by defog_count_weight35abc */
	u16 wei31[31];		/* 52 */
	u8 cfg[10];		/* 114: copied to work.cfg; cfg[5] only from the second frame on (tisp_defog_process) */
	u8 k17[17];		/* 124: copied to work.k17 */
	u8 k9[9];		/* 141: copied to work.k9 */
	u8 k25[25];		/* 150: copied to work.k25 */
	u8 a5[5];		/* 175: used through work.a5 */
	u8 trans_k[5];		/* 180: the five transmission parameters in use (also through work.trans_k) */
	u8 cfg185[2];		/* 185: reg2.cfg[1], cfg[2] */
	u8 tab187[32];		/* 187: used through reg2.tab[0] */
	u8 tab219[32];		/* 219: reg2.tab[1] */
	u8 cfg251;		/* 251: reg2.cfg[3] */
	u8 tab252[32];		/* 252: reg2.tab[2] */
	u8 gain;		/* 284: scale of curve32 (128 = unchanged) */
	u8 curve32[32];		/* 285 */
	u8 str_a;		/* 317: strength of curve_a (64 = unchanged) */
	u8 curve_a[17];		/* 318: 7-bit curve */
	u8 str_b;		/* 335 */
	u8 curve_b[17];		/* 336 */
	u8 str6[6];		/* 353: strengths of the six 6-bit curves */
	u8 curve6[6][17];	/* 359 */
	u8 zoomk;		/* 461: scale of the zone weights */
	u8 wei[5][32];		/* 462: weight curves, filled by defog_count_weight35abc */
	u8 trans_fixed;		/* 622: not 0 = trans_k does not follow the exposure value */
	u8 reg_c2a0;		/* 623: register 0xc2a0 (5 bits) */
	u16 wei_width;		/* 624: image size the weights in the block were worked out for (with zoomk 128) */
	u16 wei_height;
	u8 rsv_628[644 - 628];
	u32 ev_thr[9];		/* 644: exposure values of the nine table columns, rising */
	u8 trans_tab[5][9];	/* 680: trans_k per column */
	u8 rsv_725[3];
};

/* values tisp_defog_update_reg_para2 prepares for the writer of the second register group */
struct t41_dfg_reg2 {
	u32 lut[17];		/* 0: curve_b << 7 | curve_a, both scaled */
	u32 tab[3];		/* 68: par.tab187, tab219, tab252 */
	u8 cfg[4];		/* 80: par.cfg[0], cfg185[0], cfg185[1], cfg251 */
	u8 curve32[32];		/* 84 */
	u8 curve6[6][17];	/* 116 */
};

struct t41_dfg_work {
	u32 stat[3][T41_DFG_N];	/* 0: the three 21-bit counters of every zone, highest first */
	u32 gain[4];		/* 2160: counter -> level gains: zones above / below split_row, each left / right of split_col */
	u32 a5;			/* 2176: par.a5 */
	u32 trans_k;		/* 2180: par.trans_k */
	u8 luma[T41_DFG_N];	/* 2184: zone luma of the last frame */
	u8 k17[17];		/* 2364 */
	u8 k9[9];		/* 2381 */
	u8 k25[25];		/* 2390 */
	u8 cfg[10];		/* 2415 */
	u8 rsv_2425[2455 - 2425];
	u8 split_row;		/* 2455: first zone row / column with the other zone size (tisp_defog_init) */
	u8 split_col;
	u8 shift;		/* 2457: 0..3, levels are counter * gain >> (31 - shift) */
	u8 plane[4][T41_DFG_N];	/* 2458: the four zone images of the third register group (one byte each per word) */
	u8 flags[256];		/* 3178: per level: bit 0 = curve[] valid, bit 4 = trans[] valid */
	u8 curve[256];		/* 3434: contrast curve value of a level */
	u8 trans[256];		/* 3690: transmission of a level */
};
#define T41_DFG_PAR_SIZE 728
#define T41_DFG_WORK_SIZE 0xf6c
#define T41_DFG_REG2_SIZE 0xdc
_Static_assert(__builtin_offsetof(struct t41_dfg_info, frames) == 40 && __builtin_offsetof(struct t41_dfg_info, vbuf) == 52 &&
	       sizeof(struct t41_dfg_par) == T41_DFG_PAR_SIZE && __builtin_offsetof(struct t41_dfg_par, cfg) == 114 &&
	       __builtin_offsetof(struct t41_dfg_par, trans_k) == 180 && __builtin_offsetof(struct t41_dfg_par, gain) == 284 &&
	       __builtin_offsetof(struct t41_dfg_par, curve6) == 359 && __builtin_offsetof(struct t41_dfg_par, trans_fixed) == 622 &&
	       __builtin_offsetof(struct t41_dfg_par, trans_tab) == 680 && __builtin_offsetof(struct t41_dfg_reg2, curve6) == 116 &&
	       __builtin_offsetof(struct t41_dfg_work, a5) == 2176 && __builtin_offsetof(struct t41_dfg_work, cfg) == 2415 &&
	       __builtin_offsetof(struct t41_dfg_work, plane) == 2458 && __builtin_offsetof(struct t41_dfg_work, flags) == 3178 && sizeof(struct t41_dfg_work) == T41_DFG_WORK_SIZE &&
	       sizeof(struct t41_dfg_reg2) <= T41_DFG_REG2_SIZE && __builtin_offsetof(struct t41_dfg_par, wei_width) == 624 &&
	       __builtin_offsetof(struct t41_dfg_work, split_row) == 2455 && sizeof(struct t41_dfg_info) == 60, "T41 defog blocks");

static inline struct t41_dfg_info *t41dfg_info(u32 ch)
{
	return (struct t41_dfg_info *)(uintptr_t)dfg_bss[60 + ch];
}

/* x / y; y == 0 gives 0 and one guard note (site = vendor .text offset of the function) */
static inline u32 t41dfg_udiv(u32 x, u32 y, u32 site)
{
	return (u32)vae_divu(x, y, site);
}

static inline u32 t41dfg_ptr(const void *p)
{
	return (u32)(uintptr_t)p;
}

/* vendor dfg_array_cmp: true when the first n bytes are equal (n <= 0: true) */
static bool t41dfg_array_same(const u8 *a, const u8 *b, s32 n)
{
	s32 i;

	for (i = 0; i < n; i++)
		if (a[i] != b[i])
			return false;
	return true;
}

/* vendor tisp_defog_max_filter: 3 x 3 maximum of the zone image; at the edges only the zones that exist */
static void t41dfg_max_filter(const u8 *src, u8 *dst)
{
	u8 tmp[T41_DFG_N];
	s32 r, c, y, y0, y1, x0, x1;

	for (r = 0; r < T41_DFG_H; r++) {
		y0 = r ? r - 1 : 0;
		y1 = r == T41_DFG_H - 1 ? r : r + 1;
		for (c = 0; c < T41_DFG_W; c++) {
			u32 m = 0, v;

			x0 = c ? c - 1 : 0;
			x1 = c == T41_DFG_W - 1 ? c : c + 1;
			for (y = y0; y <= y1; y++) {
				const u8 *p = src + y * T41_DFG_W + x0, *end = p + (x1 - x0);

				do {
					v = *p;
					if (m < v)
						m = v;
				} while (p++ != end);
			}
			tmp[r * T41_DFG_W + c] = (u8)m;
		}
	}
	memcpy(dst, tmp, T41_DFG_N);
}

/*
 * vendor tisp_defog_img_filter9 (rad 1) / tisp_defog_img_filter25 (rad 2): weighted mean of the zone image with a
 * (2 rad + 1)^2 kernel, rounded; at the edges only the zones that exist, with their weights
 */
static inline void t41dfg_img_filter(const u8 *src, u8 *dst, const u8 *kernel, s32 rad, u32 site)
{
	u8 tmp[T41_DFG_N];
	s32 r, c, dy, dy0, dy1, dx0, dx1, n = 2 * rad + 1;

	for (r = 0; r < T41_DFG_H; r++) {
		dy0 = r < rad ? -r : -rad;
		dy1 = T41_DFG_H - 1 - r < rad ? T41_DFG_H - 1 - r : rad;
		for (c = 0; c < T41_DFG_W; c++) {
			u32 weight = 0, sum = 0;

			dx0 = c < rad ? -c : -rad;
			dx1 = T41_DFG_W - 1 - c < rad ? T41_DFG_W - 1 - c : rad;
			for (dy = dy0; dy <= dy1; dy++) {
				const u8 *k = kernel + (dy + rad) * n + rad + dx0, *end = k + (dx1 - dx0);
				const u8 *p = src + (r + dy) * T41_DFG_W + c + dx0;

				do {
					weight += *k;
					sum += (u32)*p++ * *k;
				} while (k++ != end);
			}
			tmp[r * T41_DFG_W + c] = (u8)t41dfg_udiv((weight >> 1) + sum, weight, site);
		}
	}
	memcpy(dst, tmp, T41_DFG_N);
}

/*
 * vendor tisp_defog_interp_trans_k: the five transmission parameters for exposure value ev, interpolated (rounded)
 * between the two table columns around ev; the first / last column outside the table
 */
static void t41dfg_interp_trans_k(u32 ev, const u32 *thr, const u8 *const tab[5], u8 *out)
{
	u32 i, j, below, above, span;

	for (i = 0; i < 9 && !(ev < thr[i]); i++)
		;
	if (i == 0 || i == 9) {
		for (j = 0; j < 5; j++)
			out[j] = tab[j][i ? 8 : 0];
		return;
	}
	below = ev - thr[i - 1];
	above = thr[i] - ev;
	span = below + above;
	for (j = 0; j < 5; j++)
		out[j] = (u8)t41dfg_udiv(tab[j][i - 1] * above + tab[j][i] * below + (span >> 1), span, 0x45758);
}

/* trans_k of the tuning block for its exposure value */
static void t41dfg_par_trans_k(struct t41_dfg_par *par)
{
	const u8 *tab[5];
	u32 i;

	for (i = 0; i < 5; i++)
		tab[i] = par->trans_tab[i];
	t41dfg_interp_trans_k(par->ev, par->ev_thr, tab, par->trans_k);
}

/* vendor tisp_defog_update_trans_k: trans_k follows the exposure value; a change restarts the zone map */
static void t41dfg_update_trans_k(u32 ch)
{
	const struct t41_dfg_info *info = t41dfg_info(ch);
	struct t41_dfg_par *par = (struct t41_dfg_par *)(uintptr_t)info->par;
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)info->work;
	u8 old[5];
	u32 i;

	memcpy(old, par->trans_k, sizeof(old));
	if (par->trans_fixed || par->ev == info->ev)
		return;
	par->ev = info->ev;
	t41dfg_par_trans_k(par);
	if (t41dfg_array_same(old, par->trans_k, sizeof(old)))
		return;
	for (i = 0; i < T41_DFG_N; i++)	/* the vendor's count: the first 180 of the 256 levels */
		work->flags[i] &= 15;
}

/* vendor tisp_defog_get_data: unpack the statistics record (8 header bytes, then 64 bits per zone) */
static void t41dfg_get_data(u32 ch, const u32 *rec)
{
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)t41dfg_info(ch)->work;
	u32 i, lo, hi;

	for (i = 0; i < T41_DFG_N; i++) {
		lo = rec[2 + 2 * i];
		hi = rec[3 + 2 * i];
		work->stat[2][i] = lo & 0x1fffff;
		work->stat[1][i] = ((hi << 11) | (lo >> 21)) & 0x1fffff;
		work->stat[0][i] = (hi >> 10) & 0x1fffff;
	}
}

/* vendor tisp_defog_ev_update: the AE's exposure value (event 6) */
static void t41dfg_ev_update(u32 ch, u64 ev)
{
	struct t41_dfg_info *info = t41dfg_info(ch);
	u32 v = (ev >> 42) ? 0xffffffffU : (u32)(ev >> 10);

	if (info->ev == v)
		return;
	info->ev = v;
	t41dfg_update_trans_k(ch);
}

/*
 * vendor tisp_defog_strength_itp: nine curve points scaled by the strength (128 = unchanged): below 128 the
 * values shrink, above 128 their distance to 255 shrinks with (255 - strength)
 */
static void t41dfg_strength_itp(u32 strength, const u8 *src, u8 *dst)
{
	u32 i, inv = ~strength & 255;

	if ((s8)strength >= 0) {
		for (i = 0; i < 9; i++)
			dst[i] = (u8)((s32)(src[i] * strength) >> 7);
	} else if (strength == 128) {
		memcpy(dst, src, 9);
	} else {
		for (i = 0; i < 9; i++)
			dst[i] = (u8)~((s32)((~(u32)src[i] & 255) * inv) >> 7);
	}
}

/* x scaled by a strength (64 = unchanged) inside 0..top: below 65 towards 0, above towards top */
static inline u32 t41dfg_scale(u32 strength, u32 x, s32 top)
{
	if (strength < 65)
		return (u32)((s32)(strength * x) >> 6);
	return (u32)(top - ((s32)((top - (s32)x) * (128 - (s32)strength)) >> 6));
}

/* vendor tisp_defog_update_reg_para2: the tuning block's curves, scaled, and its constants for the register writers */
static void t41dfg_update_reg_para2(u32 ch)
{
	const struct t41_dfg_info *info = t41dfg_info(ch);
	const struct t41_dfg_par *par = (const struct t41_dfg_par *)(uintptr_t)info->par;
	struct t41_dfg_reg2 *reg2 = (struct t41_dfg_reg2 *)(uintptr_t)info->reg2;
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)info->work;
	u32 i, j;

	for (i = 0; i < 17; i++)
		reg2->lut[i] = (t41dfg_scale(par->str_b, par->curve_b[i], 127) & 127) << 7 |
			       (t41dfg_scale(par->str_a, par->curve_a[i], 127) & 127);
	for (i = 0; i < 17; i++)
		for (j = 0; j < 6; j++)
			reg2->curve6[j][i] = t41dfg_scale(par->str6[j], par->curve6[j][i], 63) & 63;
	for (i = 0; i < 32; i++)
		reg2->curve32[i] = (u8)(((u32)par->curve32[i] * par->gain & 0x3fff) >> 7);
	reg2->cfg[3] = par->cfg251;
	reg2->cfg[2] = par->cfg185[1];
	reg2->cfg[1] = par->cfg185[0];
	reg2->cfg[0] = par->cfg[0];
	reg2->tab[0] = t41dfg_ptr(par->tab187);
	reg2->tab[1] = t41dfg_ptr(par->tab219);
	reg2->tab[2] = t41dfg_ptr(par->tab252);
	memcpy(work->cfg, par->cfg, sizeof(work->cfg));
	memcpy(work->k9, par->k9, sizeof(work->k9));
	memcpy(work->k25, par->k25, sizeof(work->k25));
	memcpy(work->k17, par->k17, sizeof(work->k17));
	work->a5 = t41dfg_ptr(par->a5);
	work->trans_k = t41dfg_ptr(par->trans_k);
}

/* vendor tisp_defog_write_reg_para3: the four zone images, one register word per zone; returns the last write's result */
static u32 t41dfg_write_reg_para3(u32 ch)
{
	const struct t41_dfg_work *work = (const struct t41_dfg_work *)(uintptr_t)t41dfg_info(ch)->work;
	u32 i;

	system_reg_write(0xc2ac, 0);
	system_reg_write(0x500a0, 0x101);
	for (i = 0; i < T41_DFG_N; i++)
		system_reg_write(0x500a4, work->plane[0][i] | (u32)work->plane[1][i] << 8 | (u32)work->plane[2][i] << 16 |
					  (u32)work->plane[3][i] << 24);
	system_reg_write(0x500a0, 0xb30102);
	return (u32)system_reg_write(0xc2ac, 1);
}

/*
 * vendor defog_wei_interpcot: out[k] = rounded mean of the val[] of the n zones whose idx[] is k (0 when there is
 * none), at most 31 and never below out[k - 1].  The vendor has no check of idx[] against its two 32-entry arrays;
 * its only caller (defog_count_weight35abc) gives values up to 31.  Here a larger one is skipped with a guard note.
 */
static void t41dfg_wei_interpcot(u32 n, const u8 *idx, const u8 *val, u8 *out)
{
	u32 count[32] = { 0 }, sum[32] = { 0 }, i, q;

	for (i = 0; i != n; i++) {
		if (idx[i] >= 32) {
			vae_fault_note(idx[i], 0x44e00);
			continue;
		}
		count[idx[i]]++;
		sum[idx[i]] += val[i];
	}
	for (i = 0; i < 32; i++) {
		if (!count[i]) {
			out[i] = 0;
		} else {
			q = ((count[i] >> 1) + sum[i]) / count[i];
			out[i] = (q & 255) < 32 ? (u8)q : 31;
		}
		if (i && out[i] < out[i - 1])
			out[i] = out[i - 1];
	}
}

static inline u32 t41dfg_rd16(const u8 *p)
{
	return p[0] | (u32)p[1] << 8;
}

/* first entry of the rising 63-entry distance table that is above d gives ring 63 - entry; none: the map keeps its 0 */
static inline void t41dfg_ring(const u16 *dist, u32 d, u8 *ring)
{
	u32 k;

	for (k = 0; k < 63; k++) {
		if (d < dist[k]) {
			*ring = (u8)(63 - k);
			return;
		}
	}
}

/* a rising table is cut at top: the last entry becomes top, entries before it that are not below their successor step down */
static inline void t41dfg_cap_table(u16 *tab, u32 last, u32 top)
{
	u32 i;

	tab[last] = (u16)top;
	for (i = last - 1; i != 0; i--) {
		if (tab[i] < tab[i + 1])
			break;
		tab[i] = tab[i + 1] - 1;
	}
}

/*
 * vendor defog_count_weight35abc: the weight tables of the tuning block for an image of height x width.
 * wei24 / wei31: two constant distance tables scaled with the zone area and zoomk.  The five 32-entry curves come
 * from ring maps of one zone grid (height / 10 x width / 18 cells): for every cell the squared distance to the
 * grid centre, also one and two grids further down / right, is turned into a ring number 63..1 with the scaled
 * distance table; each curve is the mean ring of one map over the cells that share an index (defog_wei_interpcot).
 * The vendor allocates the 13 maps one by one and does not check the results; here a failed allocation ends the
 * function with a guard note (the five curves keep their old contents).
 */
static void t41dfg_count_weight35abc(u32 height, u32 width, u32 zoomk, u16 *wei24, u16 *wei31, u8 *const curve[5])
{
	const u8 *base24 = dfg_rodata + 8144, *base63 = dfg_rodata + 8192;
	u32 zh = (height + 5) / 10, zw = (width + 9) / 18, n = zh * zw;
	u32 scale = (((height * width + 2025 / 2) / 2025) * zoomk + (1 << 6)) >> 7, i, r, c;	/* area in 45 x 45 units, Q7 zoom */
	u16 dist[63];
	u8 *map[8], *idx[5];
	bool failed = false;

	for (i = 0; i < 24; i++)
		wei24[i] = (u16)((t41dfg_rd16(base24 + 2 * i) * scale + (1 << 13)) >> 14);
	for (i = 0; i < 63; i++)
		dist[i] = (u16)((t41dfg_rd16(base63 + 2 * i) * scale + (1 << 12)) >> 13);
	for (i = 0; i < 31; i++)
		wei31[i] = dist[2 * i + 1];
	if (wei24[23] >> 13)
		t41dfg_cap_table(wei24, 23, 0x1fff);
	if (wei31[30] >> 14)
		t41dfg_cap_table(wei31, 30, 0x3fff);

	for (i = 0; i < 8; i++)
		map[i] = (u8 *)(uintptr_t)(u32)vae_x_private_kmalloc(n, 0x24000c0, 0, 0, 0);
	for (i = 0; i < 5; i++)
		idx[i] = (u8 *)(uintptr_t)(u32)vae_x_private_kmalloc(n, 0x24000c0, 0, 0, 0);
	for (i = 0; i < 13; i++)
		failed |= !(i < 8 ? map[i] : idx[i - 8]);
	if (failed) {
		vae_fault_note(n, 0x44f48);
		goto out;
	}
	for (i = 0; i < 8; i++)
		memset(map[i], 0, n);

	for (r = 0; r < zh; r++) {
		s32 y0 = (s32)(zh * 5 - 1 - 2 * r), y1 = y0 - (s32)(2 * zh), y2 = y1 - (s32)(2 * zh);

		for (c = 0; c < zw; c++) {
			s32 x0 = (s32)(zw * 5 - 1 - 2 * c), x1 = x0 - (s32)(2 * zw), x2 = x1 - (s32)(2 * zw);
			const s32 yy[3] = { y0 * y0, y1 * y1, y2 * y2 }, xx[3] = { x0 * x0, x1 * x1, x2 * x2 };

			/* maps 0..7: (y, x) = (0,0) (0,1) (0,2) (1,0) (1,1) (1,2) (2,0) (2,1) */
			for (i = 0; i < 8; i++)
				t41dfg_ring(dist, (u32)((yy[i / 3] + xx[i % 3] + 32) >> 6), &map[i][r * zw + c]);
		}
	}
	for (i = 0; i != n; i++) {
		idx[0][i] = map[4][i] >> 1;
		idx[1][i] = (u8)((map[4][i] + map[5][i]) >> 2);
		idx[2][i] = (u8)((map[4][i] + map[7][i]) >> 2);
		idx[3][i] = map[5][i] >> 1;
		idx[4][i] = map[7][i] >> 1;
	}
	t41dfg_wei_interpcot(n, idx[0], map[0], curve[0]);
	t41dfg_wei_interpcot(n, idx[1], map[1], curve[1]);
	t41dfg_wei_interpcot(n, idx[2], map[3], curve[2]);
	t41dfg_wei_interpcot(n, idx[3], map[2], curve[3]);
	t41dfg_wei_interpcot(n, idx[4], map[6], curve[4]);
out:
	for (i = 0; i < 13; i++)
		vae_x_private_kfree(t41dfg_ptr(i < 8 ? map[i] : idx[i - 8]), 0, 0, 0, 0);
}

/* zone weights of the tuning block for an image of height x width */
static void t41dfg_count_weight(u32 height, u32 width, struct t41_dfg_par *par)
{
	u8 *const curve[5] = { par->wei[0], par->wei[1], par->wei[2], par->wei[3], par->wei[4] };

	t41dfg_count_weight35abc(height, width, par->zoomk, par->wei24, par->wei31, curve);
}

static inline u32 t41dfg_pack4(const u8 *b, u32 mask)
{
	return (b[0] & mask) | (b[1] & mask) << 8 | (b[2] & mask) << 16 | (b[3] & mask) << 24;
}

/* vendor tisp_defog_write_reg_para1: the zone weights (two distance tables, five curves); returns the last write's result */
static u32 t41dfg_write_reg_para1(u32 ch)
{
	const struct t41_dfg_par *par = (const struct t41_dfg_par *)(uintptr_t)t41dfg_info(ch)->par;
	u32 i;

	for (i = 0; i < 12; i++)
		system_reg_write(0xc020 + 4 * i, (par->wei24[2 * i + 1] & 0x1fff) << 16 | (par->wei24[2 * i] & 0x1fff));
	for (i = 0; i < 15; i++)
		system_reg_write(0xc050 + 4 * i, (par->wei31[2 * i + 1] & 0x3fff) << 16 | (par->wei31[2 * i] & 0x3fff));
	system_reg_write(0xc08c, par->wei31[30] & 0x3fff);
	for (i = 0; i < 39; i++)
		system_reg_write(0xc090 + 4 * i, t41dfg_pack4(&par->wei[0][0] + 4 * i, 31));
	return (u32)system_reg_write(0xc12c, t41dfg_pack4(&par->wei[0][0] + 156, 31));
}

/* vendor tisp_defog_write_reg_para2: the curves and constants tisp_defog_update_reg_para2 prepared; returns the last write's result */
static u32 t41dfg_write_reg_para2(u32 ch)
{
	const struct t41_dfg_info *info = t41dfg_info(ch);
	const struct t41_dfg_par *par = (const struct t41_dfg_par *)(uintptr_t)info->par;
	const struct t41_dfg_reg2 *reg2 = (const struct t41_dfg_reg2 *)(uintptr_t)info->reg2;
	u32 i, j;

	system_reg_write(0xc010, (reg2->cfg[2] & 63) << 8 | (reg2->cfg[1] & 63) << 16 | (reg2->cfg[3] & 63) | (reg2->cfg[0] & 1) << 24);
	for (i = 0; i < 8; i++)
		system_reg_write(0xc130 + 4 * i, t41dfg_pack4((const u8 *)(uintptr_t)reg2->tab[0] + 4 * i, 127));
	for (i = 0; i < 8; i++)
		system_reg_write(0xc150 + 4 * i, t41dfg_pack4((const u8 *)(uintptr_t)reg2->tab[1] + 4 * i, 127));
	for (i = 0; i < 8; i++)
		system_reg_write(0xc170 + 4 * i, (reg2->lut[2 * i + 1] & 0x3fff) << 16 | (reg2->lut[2 * i] & 0x3fff));
	system_reg_write(0xc190, reg2->lut[16] & 0x3fff);
	for (i = 0; i < 8; i++)
		system_reg_write(0xc194 + 4 * i, t41dfg_pack4((const u8 *)(uintptr_t)reg2->tab[2] + 4 * i, 127));
	for (j = 0; j < 6; j++) {
		for (i = 0; i < 4; i++)
			system_reg_write(0xc1b4 + 20 * j + 4 * i, t41dfg_pack4(reg2->curve6[j] + 4 * i, 63));
		system_reg_write(0xc1c4 + 20 * j, reg2->curve6[j][16] & 63);
	}
	for (i = 0; i < 8; i++)
		system_reg_write(0xc22c + 4 * i, t41dfg_pack4(reg2->curve32 + 4 * i, 127));
	system_reg_write(0xc2a0, par->reg_c2a0 & 31);
	return (u32)system_reg_write(0xc004, 15);
}

/* event record of tisp_event_push, 48 bytes */
struct t41_dfg_event {
	u32 rsv_00[2];
	u32 id;
	u32 rsv_0c[9];
};

/*
 * vendor tisp_defog_interrupt_static: unpack the statistics record the hardware has finished, count the frame and
 * ask for the frame work (event 3).  The buffer is always the one of channel 0 (as in the vendor module).  The
 * vendor sets only the id of the event record; the other 44 bytes are zero here (stack contents there).
 */
static void t41dfg_interrupt_static(u32 ch)
{
	const struct t41_dfg_info *first = t41dfg_info(0);
	struct t41_dfg_info *info;
	struct t41_dfg_event ev = { .id = 3 };
	u32 done = (u32)system_reg_read(0xc2b4), i, rec;

	for (i = 0; i < 4; i++) {
		if (first->stat_bus + 2048 * i != done)
			continue;
		rec = first->stat_buf + 2048 * i;
		vae_x_private_dma_cache_sync(0, rec, 2048, 0, 0);
		t41dfg_get_data(ch, (const u32 *)(uintptr_t)rec);
	}
	info = t41dfg_info(ch);
	info->frames = info->frames >> 30 == 1 ? 255 : info->frames + 1;
	vae_x_tisp_event_push(0, t41dfg_ptr(&ev), 0, 0, 0);
}

/* x / y, signed; y == 0 gives 0 and one guard note */
static inline s32 t41dfg_sdiv(s32 x, s32 y, u32 site)
{
	return (s32)(u32)vae_divs((u32)x, (u32)y, site);
}

/*
 * one zone counter as a level 0..255: counter * gain >> (31 - shift code), plus one bit of the gain as rounding
 * (so the vendor).  Gain and counter are positive (tisp_defog_init, 21-bit counters); a negative result, which the
 * vendor would use as an index before its tables, is 0 here.
 */
static inline s32 t41dfg_level(u32 count, s32 gain, u32 code)
{
	u64 p = (u64)count * (u64)(s64)gain;
	s32 v = (s32)((gain >> ((30 - code) & 31)) & 1) + (s32)(u32)vae_x___ashrdi3((u32)p, (u32)(p >> 32), 31 - code, 0, 0);

	if (v < 0)
		return 0;
	return v < 256 ? v : 255;
}

/* contrast curve value of a level: the 17-point curve k17, linear between the points, mapped to cfg[2]..cfg[3]; cached per level */
static u8 t41dfg_curve(struct t41_dfg_work *work, s32 v)
{
	if (!(work->flags[v] & 1)) {
		const u8 *k = work->k17 + (v >> 4);
		s32 x = ((((s32)k[1] - k[0]) * (v & 15) + 8) >> 4) + k[0];

		work->curve[v] = (u8)((((u32)work->cfg[2] << 16) + (u32)(x * ((s32)work->cfg[3] - work->cfg[2]) + 127) * 257) >> 16);
		work->flags[v]++;
	}
	return work->curve[v];
}

/* transmission of a level: trans_k over the five knots, linear (rounded) between them; cached per level */
static u8 t41dfg_trans(struct t41_dfg_work *work, s32 y, const u8 *knot, const u8 *trans_k)
{
	u32 j;
	u8 t;

	if (work->flags[y] & 16)
		return work->trans[y];
	if (y < knot[0]) {
		t = trans_k[0];
	} else {
		for (j = 0; j < 4 && !(y < knot[j + 1]); j++)
			;
		if (j == 4) {
			t = trans_k[4];
		} else {
			s32 span = (s32)knot[j + 1] - knot[j];

			t = (u8)(trans_k[j] + t41dfg_sdiv((y - knot[j]) * ((s32)trans_k[j + 1] - trans_k[j]) + (span >> 1), span, 0x47d3c));
		}
	}
	work->trans[y] = t;
	work->flags[y] += 16;
	return t;
}

/*
 * texture of the zone image: for every zone the frame-to-frame luma change in its 5 x 5 neighbourhood (cut at the
 * edges): mean absolute change, raised with the squared deviation from the mean change (the vendor's loop keeps
 * only the last zone's term, not the sum), mapped to 0..255 between the thresholds cfg[7] * 4 and cfg[8] * 64
 */
static void t41dfg_texture(const struct t41_dfg_work *work, const s16 *diff, u8 *tex)
{
	s32 k = work->cfg[6] * 16, lo = work->cfg[7] * 4, hi = work->cfg[8] * 64;
	s32 r, c, y, x, r0, r1, c0, c1, n, sum, sabs, d, dev, val;

	for (r = 0; r < T41_DFG_H; r++) {
		r0 = (r > 2 ? r : 2) - 2;
		r1 = (r < 8 ? r : 7) + 2;
		for (c = 0; c < T41_DFG_W; c++) {
			c0 = (c > 2 ? c : 2) - 2;
			c1 = (c < 16 ? c : 15) + 2;
			n = (c1 - c0 + 1) * (r1 - r0 + 1);
			sum = 0;
			sabs = 0;
			for (y = r0; y <= r1; y++) {
				for (x = c0; x <= c1; x++) {
					d = diff[y * T41_DFG_W + x];
					sum += d;
					sabs += d <= 0 ? -d : d;
				}
			}
			dev = diff[r1 * T41_DFG_W + c1] - t41dfg_sdiv(sum, n, 0x47d3c);
			val = t41dfg_sdiv((t41dfg_sdiv(dev * dev, n, 0x47d3c) + k) * t41dfg_sdiv(sabs << 6, n, 0x47d3c), k, 0x47d3c);
			if (hi < val)
				tex[r * T41_DFG_W + c] = 255;
			else if (val < lo)
				tex[r * T41_DFG_W + c] = 0;
			else
				tex[r * T41_DFG_W + c] = (u8)t41dfg_sdiv((val - lo) << 8, hi - lo, 0x47d3c);
		}
	}
}

/*
 * vendor Tiziano_defog_soft: the frame work.  Every zone: the three counters become levels, their weighted sum the
 * zone's luma (the change against the last frame is kept for the texture step).  cfg[0] == 0: the three colour
 * planes are the contrast curve of the levels (cfg[1]: of the luma for all three) and the fourth plane is the
 * transmission of the luma; cfg[0] != 0: planes 0 / 1 and the fourth come from the luma's distance to black / white.
 * cfg[5] == 1: textured zones get less transmission.  cfg[9] == 1: the colour planes are smoothed (5 x 5 kernel k25).
 */
static void t41dfg_soft(u32 ch, struct t41_dfg_work *work)
{
	const struct t41_dfg_info *info = t41dfg_info(ch);
	s16 *diff = (s16 *)(uintptr_t)info->vbuf[0];
	u8 *tex = (u8 *)(uintptr_t)info->vbuf[1];
	const u8 *knot = (const u8 *)(uintptr_t)work->a5, *trans_k = (const u8 *)(uintptr_t)work->trans_k;
	const u8 *cfg = work->cfg;
	s32 r, c, i, k, lv[3], y, z, p0, p1;

	for (r = 0; r < T41_DFG_H; r++) {
		for (c = 0; c < T41_DFG_W; c++) {
			s32 gain = (s32)work->gain[(r < work->split_row ? 0 : 2) + (c < work->split_col ? 0 : 1)];

			i = r * T41_DFG_W + c;
			for (k = 0; k < 3; k++)
				lv[k] = t41dfg_level(work->stat[k][i], gain, work->shift);
			y = (lv[1] * 38 + lv[0] * 19 + lv[2] * 7) >> 6;
			if (y > 255)
				y = 255;
			diff[i] = (s16)(y - work->luma[i]);
			work->luma[i] = (u8)y;
			if (!cfg[0]) {
				if (!cfg[1]) {
					for (k = 0; k < 3; k++)
						work->plane[k][i] = t41dfg_curve(work, lv[k]);
				} else {
					work->plane[0][i] = work->plane[1][i] = work->plane[2][i] = t41dfg_curve(work, y);
				}
				work->plane[3][i] = t41dfg_trans(work, y, knot, trans_k);
			} else {
				z = y < 128 ? y : 255 - y;
				p1 = y < 128 ? 2 * z - ((z * z * z) >> 13) : 0;
				p0 = y < 128 ? 0 : 2 * z - ((z * z * z) >> 13);
				work->plane[0][i] = (u8)((p0 * cfg[4]) >> 7);
				work->plane[1][i] = (u8)((p1 * cfg[4]) >> 7);
				work->plane[3][i] = (u8)((z * cfg[4]) >> 6);
			}
		}
	}
	if (cfg[5] == 1) {
		t41dfg_texture(work, diff, tex);
		t41dfg_max_filter(tex, tex);
		t41dfg_img_filter(tex, tex, work->k9, 1, 0x44b60);
		for (i = 0; i < T41_DFG_N; i++)
			if (tex[i])
				work->plane[3][i] = (u8)(((256 - tex[i]) * work->plane[3][i]) >> 8);
	}
	if (cfg[9] != 1)
		return;
	t41dfg_img_filter(work->plane[0], work->plane[0], work->k25, 2, 0x44c90);
	if (cfg[1]) {
		memcpy(work->plane[1], work->plane[0], T41_DFG_N);
		memcpy(work->plane[2], work->plane[0], T41_DFG_N);
	} else {
		t41dfg_img_filter(work->plane[1], work->plane[1], work->k25, 2, 0x44c90);
		t41dfg_img_filter(work->plane[2], work->plane[2], work->k25, 2, 0x44c90);
	}
}

/* vendor tisp_defog_process: one frame (event 3, after the statistics interrupt) */
static void t41dfg_process(u32 ch)
{
	const struct t41_dfg_info *info = t41dfg_info(ch);
	const struct t41_dfg_par *par = (const struct t41_dfg_par *)(uintptr_t)info->par;
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)info->work;

	t41dfg_update_trans_k(ch);
	work->cfg[5] = info->frames < 2 ? 0 : par->cfg[5];
	t41dfg_soft(ch, work);
	t41dfg_write_reg_para3(ch);
}

/* vendor tisp_defog_deinit: free the channel's buffers (the tuning block is not the defog's) and drop the PM callbacks */
static void t41dfg_deinit(u32 ch)
{
	struct t41_dfg_info *info = t41dfg_info(ch);

	if (info) {
		if (info->stat_buf) {
			vae_x_private_kfree(info->stat_buf, 0, 0, 0, 0);
			info->stat_buf = 0;
			info->stat_bus = 0;
		}
		if (info->work) {
			vae_x_private_kfree(info->work, 0, 0, 0, 0);
			info->work = 0;
		}
		if (info->reg2) {
			vae_x_private_kfree(info->reg2, 0, 0, 0, 0);
			info->reg2 = 0;
		}
		if (info->vbuf[0]) {
			vae_x_private_vfree(info->vbuf[0], 0, 0, 0, 0);
			info->vbuf[0] = 0;
		}
		if (info->vbuf[1]) {
			vae_x_private_vfree(info->vbuf[1], 0, 0, 0, 0);
			info->vbuf[1] = 0;
		}
		vae_x_private_kfree(t41dfg_ptr(info), 0, 0, 0, 0);
		dfg_bss[60 + ch] = 0;
	}
	dfg_tpm_cb[30] = 0;
	dfg_tpm_cb[31] = 0;
	dfg_tpm_cb[32] = 0;
}

/* zone geometry of an image: zone size, the row / column where the zone size changes, counter gains and shift code */
static void t41dfg_geometry(struct t41_dfg_work *work, u32 height, u32 width, u32 *zone_h, u32 *zone_w)
{
	u32 zh, zw, n;

	if (height == 1080 && width == 1920) {
		work->gain[0] = 0x2c21d;
		work->gain[1] = 0x2cf6f;
		work->gain[2] = 0x2cf30;
		work->gain[3] = 0x2dcc2;
		work->split_row = 0;
		work->split_col = 6;
		work->shift = 1;
		*zone_h = 108;
		*zone_w = 106;
		return;
	}
	zh = (height >> 1) / 10 * 2;
	zw = (width >> 1) / 18 * 2;
	n = (zh + 2) * (zw + 2);
	work->gain[0] = t41dfg_udiv((n >> 1) + 0x80000000U, n, 0x48bd8);
	work->gain[1] = t41dfg_udiv(((zh + 2) * zw >> 1) + 0x80000000U, (zh + 2) * zw, 0x48bd8);
	work->gain[2] = t41dfg_udiv(((zw + 2) * zh >> 1) + 0x80000000U, (zw + 2) * zh, 0x48bd8);
	work->gain[3] = t41dfg_udiv((zh * zw >> 1) + 0x80000000U, zh * zw, 0x48bd8);
	work->split_row = (u8)((height >> 1) % 10);
	work->split_col = (u8)((width >> 1) % 18);
	work->shift = n > 0x8000 ? 3 : n > 0x4000 ? 2 : n > 0x2000 ? 1 : 0;
	*zone_h = zh;
	*zone_w = zw;
}

/*
 * vendor tisp_defog_init: buffers, zone geometry and statistics registers, the tuning block of the tuning bin with
 * its weights, all three register groups, interrupt and frame callback, PM callbacks.  size: width, height.
 * Not as the vendor: the info block starts zeroed (the vendor leaves the day/night word and the padding as
 * kmalloc gave them), and a failed allocation of the info, work, reg2 or vmalloc buffers ends with -1 after freeing
 * what was allocated (the vendor prints / goes on and writes through the null pointer).
 */
static s32 t41dfg_init(u32 ch, const u32 *size)
{
	u32 width = size[0], height = size[1], buf, zone_h, zone_w;
	struct t41_dfg_info *info = (struct t41_dfg_info *)(uintptr_t)(u32)vae_x_private_kmalloc(sizeof(*info), 0xd0, 0, 0, 0);
	struct t41_dfg_par *par;
	struct t41_dfg_work *work;

	dfg_bss[60 + ch] = t41dfg_ptr(info);
	if (!info) {
		vae_fault_note(0, 0x48bd8);
		return -1;
	}
	memset(info, 0, sizeof(*info));
	buf = (u32)vae_x_private_kmalloc(4 * 2048, 0xd0, 0, 0, 0);
	if (!buf) {
		t41dfg_deinit(ch);
		return -1;
	}
	system_reg_write(0xc290, buf - 0x80000000U);
	system_reg_write(0xc294, buf - 0x80000000U + 2048);
	system_reg_write(0xc298, buf - 0x80000000U + 2 * 2048);
	system_reg_write(0xc29c, buf - 0x80000000U + 3 * 2048);
	system_reg_write(0xc28c, 3);
	info->records = 4;
	info->stat_buf = buf;
	info->par = ((const u32 *)(const void *)tparamsP_storage)[ch] + 0x13acc;
	info->ev = 99;
	info->stat_bus = buf - 0x80000000U;
	info->work = (u32)vae_x_private_kmalloc(T41_DFG_WORK_SIZE, 0xd0, 0, 0, 0);
	info->reg2 = (u32)vae_x_private_kmalloc(T41_DFG_REG2_SIZE, 0xd0, 0, 0, 0);
	info->vbuf[0] = (u32)vae_x_private_vmalloc(T41_DFG_N * sizeof(s16), 0, 0, 0, 0);
	info->vbuf[1] = (u32)vae_x_private_vmalloc(T41_DFG_N, 0, 0, 0, 0);
	if (!info->work || !info->reg2 || !info->vbuf[0] || !info->vbuf[1] || !vae_ok(info->par, 3)) {
		vae_fault_note(info->par, 0x48bd8);
		t41dfg_deinit(ch);
		return -1;
	}
	par = (struct t41_dfg_par *)(uintptr_t)info->par;
	work = (struct t41_dfg_work *)(uintptr_t)info->work;
	memset(work, 0, T41_DFG_WORK_SIZE);
	memset((void *)(uintptr_t)info->reg2, 0, T41_DFG_REG2_SIZE);
	info->frames = 0;
	info->dim[0] = height;
	info->dim[1] = width;
	info->wdr = 0;
	t41dfg_geometry(work, height, width, &zone_h, &zone_w);
	system_reg_write(0xc008, (zone_h & 255) << 16 | (zone_w & 255));
	system_reg_write(0xc00c, (work->split_row & 31) << 16 | (work->split_col & 31));
	system_reg_write(0xc014, 0);
	system_reg_write(0xc280, 0);
	system_reg_write(0xc284, work->shift);
	system_reg_write(0xc28c, 2);
	system_reg_write(0xc004, 3);

	info->zoomk = par->zoomk;
	if (par->zoomk != 128 || par->wei_width != width || par->wei_height != height) {
		t41dfg_count_weight(height, width, par);
		par->wei_width = (u16)width;
		par->wei_height = (u16)height;
	}
	t41dfg_write_reg_para1(ch);
	if (!par->trans_fixed)
		par->ev = info->ev;
	t41dfg_par_trans_k(par);
	t41dfg_update_reg_para2(ch);
	t41dfg_write_reg_para2(ch);
	memset(work->plane[0], 128, 3 * T41_DFG_N);
	memset(work->plane[3], 0, T41_DFG_N);
	t41dfg_write_reg_para3(ch);
	vae_x_system_irq_func_set(ch, ch * 42 + 10, t41dfg_ptr(vae_tisp_defog_interrupt_static), 0, 0);
	vae_x_tisp_event_set_cb(ch, 3, t41dfg_ptr(vae_tisp_defog_process), 0, 0);
	system_reg_write(0x32c, 0x20220802);
	dfg_tpm_cb[30] = t41dfg_ptr(vae_tisp_defog_pm_get_regsize);
	dfg_tpm_cb[31] = t41dfg_ptr(vae_tisp_defog_pm_suspend);
	dfg_tpm_cb[32] = t41dfg_ptr(vae_tisp_defog_pm_resume);
	return 0;
}

/* vendor tisp_defog_wdr_en: WDR mode on / off restarts the zone map */
static void t41dfg_wdr_en(u32 ch, u32 en)
{
	struct t41_dfg_info *info = t41dfg_info(ch);
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)info->work;

	info->wdr = en;
	memset(work->flags, 0, T41_DFG_N);	/* the first 180 of the 256 levels, as the vendor */
}

/*
 * vendor tisp_defog_dn_params_refresh: the tuning block was replaced (day <-> night): zone weights again when its
 * zoomk differs, trans_k, both register groups, and the zone images start from their idle values.  (With the same
 * zoomk the vendor copies the seven weight tables to its stack and back; nothing changes, left out.)
 */
static void t41dfg_dn_params_refresh(u32 ch, u32 mode, u32 width, u32 height)
{
	struct t41_dfg_info *info = t41dfg_info(ch);
	struct t41_dfg_par *par = (struct t41_dfg_par *)(uintptr_t)info->par;
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)info->work;

	if (info->zoomk != par->zoomk) {
		info->zoomk = par->zoomk;
		t41dfg_count_weight(height, width, par);
		t41dfg_write_reg_para1(ch);
	}
	if (!par->trans_fixed)
		par->ev = info->ev;
	t41dfg_par_trans_k(par);
	t41dfg_update_reg_para2(ch);
	t41dfg_write_reg_para2(ch);
	memset(work->plane[0], 128, 3 * T41_DFG_N);
	memset(work->plane[3], 0, T41_DFG_N);
	t41dfg_write_reg_para3(ch);
	info->night = mode;
}

/* vendor tisp_defog_param_array_set: a new tuning block from the tuning tool (its two debug prints are left out) */
static void t41dfg_param_array_set(u32 ch, const void *src)
{
	struct t41_dfg_info *info = t41dfg_info(ch);
	struct t41_dfg_par *par = (struct t41_dfg_par *)(uintptr_t)info->par;
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)info->work;

	memcpy(par, src, T41_DFG_PAR_SIZE);
	if (info->zoomk != par->zoomk) {
		info->zoomk = par->zoomk;
		t41dfg_count_weight(info->dim[0], info->dim[1], par);
		t41dfg_write_reg_para1(ch);
	}
	if (!par->trans_fixed)
		par->ev = info->ev;
	t41dfg_par_trans_k(par);
	memset(work->flags, 0, sizeof(work->flags));
	t41dfg_update_reg_para2(ch);
	t41dfg_write_reg_para2(ch);
}

/*
 * vendor tisp_s_defog_ratio: the strength of the tuning attributes (128 when not enabled) scales the five trans_k
 * table rows of the tuning bin (day or night bank, linear or WDR set) into the tuning block; trans_k follows
 */
static void t41dfg_s_ratio(u32 ch)
{
	const struct t41_dfg_info *info = t41dfg_info(ch);
	struct t41_dfg_par *par = (struct t41_dfg_par *)(uintptr_t)info->par;
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)info->work;
	u32 bank = ((const u32 *)(const void *)(info->night ? tparams_night_storage : tparams_day_storage))[ch];
	u32 tuning = (u32)vae_x_tisp_get_tuning(0, 0, 0, 0, 0), strength = 128, i;
	const u8 *src;
	u8 old[5];

	if (!vae_ok(bank, 0)) {
		vae_fault_note(bank, 0x49a5c);
		return;
	}
	if (tuning && *(const u32 *)(uintptr_t)(tuning + ch * 128 + 216))
		strength = *(const u8 *)(uintptr_t)(tuning + ch * 128 + 220);
	src = (const u8 *)(uintptr_t)(bank + (info->wdr ? 0x16ee0 : 0x16e8c));
	for (i = 0; i < 5; i++)
		t41dfg_strength_itp(strength, src + 9 * i, par->trans_tab[i]);
	memcpy(old, par->trans_k, sizeof(old));
	if (par->trans_fixed)
		return;
	par->ev = info->ev;
	t41dfg_par_trans_k(par);
	if (t41dfg_array_same(old, par->trans_k, sizeof(old)))
		return;
	for (i = 0; i < T41_DFG_N; i++)	/* the vendor's count: the first 180 of the 256 levels */
		work->flags[i] &= 15;
}

/* vendor tisp_defog_pm_suspend: register address and value of the defog block (0xc000..0xc31c without 0xc2ac), 199 pairs */
static void t41dfg_pm_suspend(u32 *cursor)
{
	u32 reg, *p;

	for (reg = 0xc000; reg != 0xc320; reg += 4) {
		if (reg == 0xc2ac)
			continue;
		p = (u32 *)(uintptr_t)*cursor;
		p[0] = reg;
		*cursor = t41dfg_ptr(p + 2);
		p[1] = (u32)system_reg_read(reg);
	}
}

/* ---- register-form entries (a0..a3, caller frame) for the callers that are not rewritten yet ---- */
#define T41DFG_STACK_ARG(csp, n) (*(u32 *)(uintptr_t)((csp) + 16U + 4U * (n)))	/* o32 stack argument n = 5th, 6th .. argument */

u64 noinline vae_dfg_array_cmp(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41dfg_array_same((const u8 *)(uintptr_t)x0, (const u8 *)(uintptr_t)x1, (s32)x2);
}

u64 noinline vae_tisp_defog_max_filter(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_max_filter((const u8 *)(uintptr_t)x0, (u8 *)(uintptr_t)x1);
	return 0;
}

u64 noinline vae_tisp_defog_img_filter9(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_img_filter((const u8 *)(uintptr_t)x0, (u8 *)(uintptr_t)x1, (const u8 *)(uintptr_t)x2, 1, 0x44b60);
	return 0;
}

u64 noinline vae_tisp_defog_img_filter25(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_img_filter((const u8 *)(uintptr_t)x0, (u8 *)(uintptr_t)x1, (const u8 *)(uintptr_t)x2, 2, 0x44c90);
	return 0;
}

u64 noinline vae_tisp_defog_interp_trans_k(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	const u8 *tab[5] = {
		(const u8 *)(uintptr_t)x2, (const u8 *)(uintptr_t)x3, (const u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 0),
		(const u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 1), (const u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 2),
	};

	t41dfg_interp_trans_k(x0, (const u32 *)(uintptr_t)x1, tab, (u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 3));
	return 0;
}

u64 noinline vae_tisp_defog_update_trans_k(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_update_trans_k(x0);
	return 0;
}

u64 noinline vae_tisp_defog_get_data(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_get_data(a0, (const u32 *)(uintptr_t)a1);
	return a1 + 1448;	/* v0 as the vendor leaves it */
}

u64 noinline vae_tisp_defog_ev_update(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_ev_update(x0, ((u64)x3 << 32) | x2);
	return 0;
}

u64 noinline vae_tisp_defog_process(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_process(x0);
	return 0;
}

u64 noinline vae_tisp_defog_strength_itp(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_strength_itp(x0, (const u8 *)(uintptr_t)x1, (u8 *)(uintptr_t)x2);
	return 0;
}

/* vendor tisp_defog_api_set_strength / tisp_defog_api_get_strength: empty in the vendor module */
u64 noinline vae_tisp_defog_api_set_strength(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return 0;
}

u64 noinline vae_tisp_defog_api_get_strength(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return 0;
}

/* vendor tisp_defog_pm_get_regsize: the defog block saves 199 register words over suspend */
u64 noinline vae_tisp_defog_pm_get_regsize(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	if (!vae_ok(x1, 3)) {
		vae_fault_note(x1, 0x44930);
		return 0;
	}
	*(u32 *)(uintptr_t)x1 += 199;
	return 0;
}

u64 noinline vae_tisp_defog_update_reg_para2(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_update_reg_para2(x0);
	return 0;
}

u64 noinline vae_tisp_defog_write_reg_para3(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41dfg_write_reg_para3(x0);
}

u64 noinline vae_defog_wei_interpcot(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_wei_interpcot(x0, (const u8 *)(uintptr_t)x1, (const u8 *)(uintptr_t)x2, (u8 *)(uintptr_t)x3);
	return 0;
}

u64 noinline vae_tisp_defog_interrupt_static(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_interrupt_static(x0);
	return 1;
}

u64 noinline vae_tisp_defog_deinit(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_deinit(x0);
	return 0;
}

/* the entries below belong to the tuning / mode paths: a channel without a defog block gives a guard note, no access */
static bool t41dfg_has_block(u32 ch, u32 site)
{
	const struct t41_dfg_info *info = ch < 2 ? t41dfg_info(ch) : NULL;

	if (info && vae_ok(info->par, 3) && vae_ok(info->work, 3) && vae_ok(info->reg2, 3))
		return true;
	vae_fault_note(ch, site);
	return false;
}

u64 noinline vae_tisp_defog_wdr_en(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	if (t41dfg_has_block(x0, 0x493a4))
		t41dfg_wdr_en(x0, x1);
	return 0;
}

u64 noinline vae_tisp_defog_dn_params_refresh(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	if (t41dfg_has_block(x0, 0x493f0))
		t41dfg_dn_params_refresh(x0, x1, x2, x3);
	return 0;
}

u64 noinline vae_tisp_defog_param_array_get(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	if (!t41dfg_has_block(x0, 0x4977c) || !vae_ok(x1, 0) || !vae_ok(x2, 3))
		return 0;
	memcpy((void *)(uintptr_t)x1, (const void *)(uintptr_t)t41dfg_info(x0)->par, T41_DFG_PAR_SIZE);
	*(u32 *)(uintptr_t)x2 = T41_DFG_PAR_SIZE;
	return 0;
}

u64 noinline vae_tisp_defog_param_array_set(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	if (t41dfg_has_block(x0, 0x497d8) && vae_ok(x1, 0))
		t41dfg_param_array_set(x0, (const void *)(uintptr_t)x1);
	return 0;
}

u64 noinline vae_tisp_s_defog_ratio(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	if (t41dfg_has_block(x0, 0x49a5c))
		t41dfg_s_ratio(x0);
	return 0;
}

u64 noinline vae_tisp_defog_pm_suspend(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	if (!vae_ok(x1, 3) || !vae_ok(*(u32 *)(uintptr_t)x1, 3)) {
		vae_fault_note(x1, 0x44944);
		return 0;
	}
	t41dfg_pm_suspend((u32 *)(uintptr_t)x1);
	return 0;
}

u64 noinline vae_tisp_defog_pm_resume(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_write_reg_para3(0);
	system_reg_write(0xc2ac, 1);
	return 0;
}

u64 noinline vae_defog_count_weight35abc(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	u8 *const curve[5] = {
		(u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 1), (u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 2), (u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 3),
		(u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 4), (u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 5),
	};

	t41dfg_count_weight35abc(x0, x1, x2, (u16 *)(uintptr_t)x3, (u16 *)(uintptr_t)T41DFG_STACK_ARG(csp, 0), curve);
	return 0;
}

u64 noinline vae_tisp_defog_write_reg_para1(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41dfg_write_reg_para1(x0);
}

u64 noinline vae_tisp_defog_write_reg_para2(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41dfg_write_reg_para2(x0);
}

u64 noinline vae_Tiziano_defog_soft(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41dfg_soft(x0, (struct t41_dfg_work *)(uintptr_t)x1);
	return 0;
}

u64 noinline vae_tisp_defog_init(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	if (x0 >= 2 || !vae_ok(x1, 3)) {
		vae_fault_note(x1, 0x48bd8);
		return (u32)-1;
	}
	return (u32)t41dfg_init(x0, (const u32 *)(uintptr_t)x1);
}
