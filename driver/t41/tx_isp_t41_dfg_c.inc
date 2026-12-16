/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T41 defog (t41_defog=1): the functions of the H20250310a defog chain that are rewritten into readable C
 * (openimp #539 / #1480).  Each one replaces its register-form translation in tx_isp_t41_dfg_gen.inc and is proven
 * against it and the vendor module (tools/ko_emu/oracle_t41_dfg_c.py).  tools/t41_vae/c_functions_dfg.txt lists them.
 * Same rules as tx_isp_t41_ae_c.inc: the vendor's arithmetic (32-bit wrap), a divide by zero gives 0 and a guard
 * note; functions still in register form are called through vae_<name>() (t41dfg_lifted()) and reach the ones
 * here through the small vae_<name>() entries at the end.  Self-contained (the host test builds it without the AE
 * file).  Included by tx_isp_t41_dfg_gen.inc after its prototypes.
 */

#define T41_DFG_W	18	/* the defog statistics image: 18 x 10 zones */
#define T41_DFG_H	10
#define T41_DFG_N	(T41_DFG_W * T41_DFG_H)

/* defog block of a channel: dfg_bss[60 + ch]; pointers are 32-bit words as in the vendor's block */
struct t41_dfg_info {
	u32 rsv_0;
	u32 stat_buf;		/* 4: statistics buffer, four records of 2048 bytes */
	u32 stat_bus;		/* 8: its bus address; register 0xc2b4 names the record the hardware has finished */
	u32 par;		/* 12: tuning block, struct t41_dfg_par */
	u32 work;		/* 16: statistics and working arrays, struct t41_dfg_work */
	u32 reg2;		/* 20: values for the second register group, struct t41_dfg_reg2 */
	u32 ev;			/* 24: exposure value of the AE >> 10, saturated at 32 bits */
	u32 dim[2];		/* 28, 32: the two image sizes the zone weights are worked out for */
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
	u8 rsv_623[644 - 623];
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
	u8 rsv_2160[16];
	u32 a5;			/* 2176: par.a5 */
	u32 trans_k;		/* 2180: par.trans_k */
	u8 rsv_2184[2364 - 2184];
	u8 k17[17];		/* 2364 */
	u8 k9[9];		/* 2381 */
	u8 k25[25];		/* 2390 */
	u8 cfg[10];		/* 2415 */
	u8 rsv_2425[2458 - 2425];
	u8 plane[4][T41_DFG_N];	/* 2458: the four zone images of the third register group (one byte each per word) */
	u8 map[T41_DFG_N];	/* 3178: cut to its low 4 bits when trans_k changes */
};
#define T41_DFG_PAR_SIZE 728
_Static_assert(__builtin_offsetof(struct t41_dfg_info, frames) == 40 && __builtin_offsetof(struct t41_dfg_info, vbuf) == 52 &&
	       sizeof(struct t41_dfg_par) == T41_DFG_PAR_SIZE && __builtin_offsetof(struct t41_dfg_par, cfg) == 114 &&
	       __builtin_offsetof(struct t41_dfg_par, trans_k) == 180 && __builtin_offsetof(struct t41_dfg_par, gain) == 284 &&
	       __builtin_offsetof(struct t41_dfg_par, curve6) == 359 && __builtin_offsetof(struct t41_dfg_par, trans_fixed) == 622 &&
	       __builtin_offsetof(struct t41_dfg_par, trans_tab) == 680 && __builtin_offsetof(struct t41_dfg_reg2, curve6) == 116 &&
	       __builtin_offsetof(struct t41_dfg_work, a5) == 2176 && __builtin_offsetof(struct t41_dfg_work, cfg) == 2415 &&
	       __builtin_offsetof(struct t41_dfg_work, plane) == 2458 && __builtin_offsetof(struct t41_dfg_work, map) == 3178, "T41 defog blocks");

static inline struct t41_dfg_info *t41dfg_info(u32 ch)
{
	return (struct t41_dfg_info *)(uintptr_t)dfg_bss[60 + ch];
}

/* x / y; y == 0 gives 0 and one guard note (site = vendor .text offset of the function) */
static inline u32 t41dfg_udiv(u32 x, u32 y, u32 site)
{
	return (u32)vae_divu(x, y, site);
}

/* call a function that is still in register form: o32 caller frame (4 home slots + 4 stack argument words) */
static inline u64 t41dfg_lifted(vae_fn_t fn, u32 a0, u32 a1)
{
	u32 frame[8] __aligned(8);

	return vae_call((u32)(uintptr_t)fn, a0, a1, 0, 0, (u32)(uintptr_t)frame, 0);
}

/* the same with all four register arguments and n (<= 8) stack argument words */
static inline u64 t41dfg_lifted_args(vae_fn_t fn, u32 a0, u32 a1, u32 a2, u32 a3, const u32 *stack, u32 n)
{
	u32 frame[4 + 8] __aligned(8) = { 0 };

	memcpy(frame + 4, stack, 4 * n);
	return vae_call((u32)(uintptr_t)fn, a0, a1, a2, a3, (u32)(uintptr_t)frame, 0);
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
	for (i = 0; i < T41_DFG_N; i++)
		work->map[i] &= 15;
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

/* vendor tisp_defog_process: one frame (event 3, after the statistics interrupt) */
static void t41dfg_process(u32 ch)
{
	const struct t41_dfg_info *info = t41dfg_info(ch);
	const struct t41_dfg_par *par = (const struct t41_dfg_par *)(uintptr_t)info->par;
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)info->work;

	t41dfg_update_trans_k(ch);
	work->cfg[5] = info->frames < 2 ? 0 : par->cfg[5];
	t41dfg_lifted(vae_Tiziano_defog_soft, ch, (u32)(uintptr_t)work);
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

/* vendor tisp_defog_wdr_en: WDR mode on / off restarts the zone map */
static void t41dfg_wdr_en(u32 ch, u32 en)
{
	struct t41_dfg_info *info = t41dfg_info(ch);
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)info->work;

	info->wdr = en;
	memset(work->map, 0, sizeof(work->map));
}

/* zone weights of the tuning block for an image of size_a x size_b (vendor defog_count_weight35abc, ten arguments) */
static void t41dfg_count_weight(u32 size_a, u32 size_b, struct t41_dfg_par *par)
{
	const u32 stack[6] = { t41dfg_ptr(par->wei31), t41dfg_ptr(par->wei[0]), t41dfg_ptr(par->wei[1]), t41dfg_ptr(par->wei[2]),
			       t41dfg_ptr(par->wei[3]), t41dfg_ptr(par->wei[4]) };

	t41dfg_lifted_args(vae_defog_count_weight35abc, size_a, size_b, par->zoomk, t41dfg_ptr(par->wei24), stack, 6);
}

/*
 * vendor tisp_defog_dn_params_refresh: the tuning block was replaced (day <-> night): zone weights again when its
 * zoomk differs, trans_k, both register groups, and the zone images start from their idle values.  (With the same
 * zoomk the vendor copies the seven weight tables to its stack and back; nothing changes, left out.)
 */
static void t41dfg_dn_params_refresh(u32 ch, u32 mode, u32 size_b, u32 size_a)
{
	struct t41_dfg_info *info = t41dfg_info(ch);
	struct t41_dfg_par *par = (struct t41_dfg_par *)(uintptr_t)info->par;
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)info->work;

	if (info->zoomk != par->zoomk) {
		info->zoomk = par->zoomk;
		t41dfg_count_weight(size_a, size_b, par);
		t41dfg_lifted(vae_tisp_defog_write_reg_para1, ch, 0);
	}
	if (!par->trans_fixed)
		par->ev = info->ev;
	t41dfg_par_trans_k(par);
	t41dfg_update_reg_para2(ch);
	t41dfg_lifted(vae_tisp_defog_write_reg_para2, ch, 0);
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
	u8 *work = (u8 *)(uintptr_t)info->work;

	memcpy(par, src, T41_DFG_PAR_SIZE);
	if (info->zoomk != par->zoomk) {
		info->zoomk = par->zoomk;
		t41dfg_count_weight(info->dim[0], info->dim[1], par);
		t41dfg_lifted(vae_tisp_defog_write_reg_para1, ch, 0);
	}
	if (!par->trans_fixed)
		par->ev = info->ev;
	t41dfg_par_trans_k(par);
	/* the vendor clears 256 bytes here: the zone map (180) and the 76 bytes of the work block behind it */
	memset(work + __builtin_offsetof(struct t41_dfg_work, map), 0, 256);
	t41dfg_update_reg_para2(ch);
	t41dfg_lifted(vae_tisp_defog_write_reg_para2, ch, 0);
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
	for (i = 0; i < T41_DFG_N; i++)
		work->map[i] &= 15;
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

u64 noinline vae_dfg_array_cmp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return t41dfg_array_same((const u8 *)(uintptr_t)a0, (const u8 *)(uintptr_t)a1, (s32)a2);
}

u64 noinline vae_tisp_defog_max_filter(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_max_filter((const u8 *)(uintptr_t)a0, (u8 *)(uintptr_t)a1);
	return 0;
}

u64 noinline vae_tisp_defog_img_filter9(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_img_filter((const u8 *)(uintptr_t)a0, (u8 *)(uintptr_t)a1, (const u8 *)(uintptr_t)a2, 1, 0x44b60);
	return 0;
}

u64 noinline vae_tisp_defog_img_filter25(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_img_filter((const u8 *)(uintptr_t)a0, (u8 *)(uintptr_t)a1, (const u8 *)(uintptr_t)a2, 2, 0x44c90);
	return 0;
}

u64 noinline vae_tisp_defog_interp_trans_k(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	const u8 *tab[5] = {
		(const u8 *)(uintptr_t)a2, (const u8 *)(uintptr_t)a3, (const u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 0),
		(const u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 1), (const u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 2),
	};

	t41dfg_interp_trans_k(a0, (const u32 *)(uintptr_t)a1, tab, (u8 *)(uintptr_t)T41DFG_STACK_ARG(csp, 3));
	return 0;
}

u64 noinline vae_tisp_defog_update_trans_k(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_update_trans_k(a0);
	return 0;
}

u64 noinline vae_tisp_defog_get_data(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_get_data(a0, (const u32 *)(uintptr_t)a1);
	return a1 + 1448;	/* v0 as the vendor leaves it */
}

u64 noinline vae_tisp_defog_ev_update(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_ev_update(a0, ((u64)a3 << 32) | a2);
	return 0;
}

u64 noinline vae_tisp_defog_process(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_process(a0);
	return 0;
}

u64 noinline vae_tisp_defog_strength_itp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_strength_itp(a0, (const u8 *)(uintptr_t)a1, (u8 *)(uintptr_t)a2);
	return 0;
}

/* vendor tisp_defog_api_set_strength / tisp_defog_api_get_strength: empty in the vendor module */
u64 noinline vae_tisp_defog_api_set_strength(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return 0;
}

u64 noinline vae_tisp_defog_api_get_strength(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return 0;
}

/* vendor tisp_defog_pm_get_regsize: the defog block saves 199 register words over suspend */
u64 noinline vae_tisp_defog_pm_get_regsize(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	if (!vae_ok(a1, 3)) {
		vae_fault_note(a1, 0x44930);
		return 0;
	}
	*(u32 *)(uintptr_t)a1 += 199;
	return 0;
}

u64 noinline vae_tisp_defog_update_reg_para2(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_update_reg_para2(a0);
	return 0;
}

u64 noinline vae_tisp_defog_write_reg_para3(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return t41dfg_write_reg_para3(a0);
}

u64 noinline vae_defog_wei_interpcot(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_wei_interpcot(a0, (const u8 *)(uintptr_t)a1, (const u8 *)(uintptr_t)a2, (u8 *)(uintptr_t)a3);
	return 0;
}

u64 noinline vae_tisp_defog_interrupt_static(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_interrupt_static(a0);
	return 1;
}

u64 noinline vae_tisp_defog_deinit(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_deinit(a0);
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

u64 noinline vae_tisp_defog_wdr_en(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	if (t41dfg_has_block(a0, 0x493a4))
		t41dfg_wdr_en(a0, a1);
	return 0;
}

u64 noinline vae_tisp_defog_dn_params_refresh(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	if (t41dfg_has_block(a0, 0x493f0))
		t41dfg_dn_params_refresh(a0, a1, a2, a3);
	return 0;
}

u64 noinline vae_tisp_defog_param_array_get(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	if (!t41dfg_has_block(a0, 0x4977c) || !vae_ok(a1, 0) || !vae_ok(a2, 3))
		return 0;
	memcpy((void *)(uintptr_t)a1, (const void *)(uintptr_t)t41dfg_info(a0)->par, T41_DFG_PAR_SIZE);
	*(u32 *)(uintptr_t)a2 = T41_DFG_PAR_SIZE;
	return 0;
}

u64 noinline vae_tisp_defog_param_array_set(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	if (t41dfg_has_block(a0, 0x497d8) && vae_ok(a1, 0))
		t41dfg_param_array_set(a0, (const void *)(uintptr_t)a1);
	return 0;
}

u64 noinline vae_tisp_s_defog_ratio(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	if (t41dfg_has_block(a0, 0x49a5c))
		t41dfg_s_ratio(a0);
	return 0;
}

u64 noinline vae_tisp_defog_pm_suspend(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	if (!vae_ok(a1, 3) || !vae_ok(*(u32 *)(uintptr_t)a1, 3)) {
		vae_fault_note(a1, 0x44944);
		return 0;
	}
	t41dfg_pm_suspend((u32 *)(uintptr_t)a1);
	return 0;
}

u64 noinline vae_tisp_defog_pm_resume(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41dfg_write_reg_para3(0);
	system_reg_write(0xc2ac, 1);
	return 0;
}
