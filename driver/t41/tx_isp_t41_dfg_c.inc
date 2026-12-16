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

/* defog block of a channel: dfg_bss[60 + ch]; only the fields used by the functions below are named */
struct t41_dfg_info {
	u32 rsv_0[3];
	u32 par;		/* 12: tuning block, struct t41_dfg_par */
	u32 work;		/* 16: statistics and working arrays, struct t41_dfg_work */
	u32 rsv_20;
	u32 ev;			/* 24: exposure value of the AE >> 10, saturated at 32 bits */
	u32 rsv_28[3];
	u32 word_40;		/* 40: below 2: work.flag_2420 is 0, else par.byte_119 (tisp_defog_process) */
};

struct t41_dfg_par {
	u32 ev;			/* 0: exposure value trans_k was worked out for */
	u8 rsv_4[119 - 4];
	u8 byte_119;
	u8 rsv_120[180 - 120];
	u8 trans_k[5];		/* 180: the five transmission parameters in use */
	u8 rsv_185[622 - 185];
	u8 trans_fixed;		/* 622: not 0 = trans_k does not follow the exposure value */
	u8 rsv_623[644 - 623];
	u32 ev_thr[9];		/* 644: exposure values of the nine table columns, rising */
	u8 trans_tab[5][9];	/* 680: trans_k per column */
};

struct t41_dfg_work {
	u32 stat[3][T41_DFG_N];	/* 0: the three 21-bit counters of every zone, highest first */
	u8 rsv_2160[2420 - 2160];
	u8 flag_2420;
	u8 rsv_2421[3178 - 2421];
	u8 map[T41_DFG_N];	/* 3178: cut to its low 4 bits when trans_k changes */
};
_Static_assert(__builtin_offsetof(struct t41_dfg_info, word_40) == 40 && __builtin_offsetof(struct t41_dfg_par, trans_fixed) == 622 &&
	       __builtin_offsetof(struct t41_dfg_par, trans_tab) == 680 && __builtin_offsetof(struct t41_dfg_work, map) == 3178, "T41 defog blocks");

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

/* vendor tisp_defog_update_trans_k: trans_k follows the exposure value; a change restarts the zone map */
static void t41dfg_update_trans_k(u32 ch)
{
	const struct t41_dfg_info *info = t41dfg_info(ch);
	struct t41_dfg_par *par = (struct t41_dfg_par *)(uintptr_t)info->par;
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)info->work;
	const u8 *tab[5];
	u8 old[5];
	u32 i;

	memcpy(old, par->trans_k, sizeof(old));
	if (par->trans_fixed || par->ev == info->ev)
		return;
	par->ev = info->ev;
	for (i = 0; i < 5; i++)
		tab[i] = par->trans_tab[i];
	t41dfg_interp_trans_k(par->ev, par->ev_thr, tab, par->trans_k);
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

/* vendor tisp_defog_process: one frame (event 3, after the statistics interrupt) */
static void t41dfg_process(u32 ch)
{
	const struct t41_dfg_info *info = t41dfg_info(ch);
	const struct t41_dfg_par *par = (const struct t41_dfg_par *)(uintptr_t)info->par;
	struct t41_dfg_work *work = (struct t41_dfg_work *)(uintptr_t)info->work;

	t41dfg_update_trans_k(ch);
	work->flag_2420 = info->word_40 < 2 ? 0 : par->byte_119;
	t41dfg_lifted(vae_Tiziano_defog_soft, ch, (u32)(uintptr_t)work);
	t41dfg_lifted(vae_tisp_defog_write_reg_para3, ch, 0);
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
