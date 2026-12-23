/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T40 AWB per-frame zone pass.  Hand translation of the Eufy OEM module (tx-isp-t40.ko):
 *   tisp_awb_long_alogrithm   0x32784 (4348 B, 1087 insns)
 * Runs in place of the translated OEM code (VAE_STOP, tx_isp_t40_vawb.h), bit for bit the same
 * (tests/t40_vawb_host.sh with LA_REF: both versions on every call, replay dumps + FUZZL).
 *
 * a0 = ctx = pstMainAwbOri (u32 pointer table), a1 = pstMainAwbCtDetectOri (passed on to ct_detect).
 *   ctx[0]  outer: u16 rows at +2, cols at +6      ctx[1]  u32 minimum zone count
 *   ctx[3]  u16 [0] precision, [1] gain shift
 *   ctx[4]  u16 [0] history depth, [1] restart threshold, [2] start threshold, [3] stable threshold
 *   ctx[5]  u32 convergence state {state, step, target r, target b, current r, current b}
 *   ctx[7]  u32 colour temperature  ctx[9] u32 AWB gains r, b
 *   ctx[22] u16 at +18 weight-pair override (1..4)   ctx[23] u16 group weights [8]   ctx[55] u16 override weights [4]
 *   ctx[24] u16 saturation-weight mode (1/2: tisp_awb_sat_weight)
 *   ctx[39..42] u32 weighted sums R, G, B, count (zone z, second set at z + 225)
 *   ctx[43] u32 ratios: [z] R/G, [z + 225] B/G, [z + 450] / [z + 675] the second set
 *   ctx[44] u32 counts [z], [z + 225]       ctx[45] saturation plane (sat_weight)
 *   ctx[59..98] u32 raw statistics: 8 groups x 5 planes (R, G, B, -, count) per zone
 *   ctx[100] u8 history valid  ctx[103] u8 stable  ctx[118] / ctx[120] u8 hold flags
 *   ctx[104..106] u32 [15] history of gain r, gain b, CT      ctx[123] u16 [6] mean R/G, B/G, previous, last-used
 *   ctx[125..127] u32 per-zone means of the second set
 * Zone index z = r * 15 + c (hardware stride 15).  ctx[43] + 450 is the same memory as ctx[44] on the
 * device layout, so every load and store keeps the OEM order; table pointers are taken once per pass
 * (no table aliases the pointer table itself).  Divisions by zero give 0 like the translated code
 * (the OEM traps there; never seen with real statistics).
 */

extern unsigned int dn_vis;	/* tx_isp_t40_dn_vis.c (common/tx_isp_dn_vis_mod.h) */
void tx_isp_dn_vis_mod_frame(const unsigned int *r, const unsigned int *g, const unsigned int *b, const unsigned int *pix,
			     unsigned int pix_th, unsigned int n);

#define T40_LA_P32(i) ((u32 *)(uintptr_t)ctx[i])
#define T40_LA_P16(i) ((u16 *)(uintptr_t)ctx[i])
#define T40_LA_P8(i)  ((u8 *)(uintptr_t)ctx[i])

static u32 t40_la_divu(u32 x, u32 y, u32 pc)
{
	if (unlikely(!y)) { vawb_fault_note(0, pc); return 0; }
	return x / y;
}

static u32 t40_la_divs(u32 x, u32 y, u32 pc)
{
	s32 a = (s32)x, b = (s32)y;

	if (unlikely(!b || (a == INT_MIN && b == -1))) { vawb_fault_note(0, pc); return 0; }
	return (u32)(a / b);
}

static u32 t40_la_mul2(u32 p, u32 a, u32 b)
{
	return (u32)fix_point_mult2_32((int32_t)p, (int32_t)a, (int32_t)b);
}

/* fix_point_div(p, num, den) of 32-bit operands.  den 0 (a ct_detect gain of 0): the translated OEM
 * quotient is 0 and its bit loop still runs - every step sets a bit, and the step where the shifted
 * remainder is 0 (equal to den) ends the loop with that bit and zeros below it */
static u64 t40_la_div(u32 p, u32 num, u32 den)
{
	u64 rem = num, frac = 0;
	u32 i;

	if (likely(den))
		return (u64)fix_point_div((int32_t)p, 0, (int32_t)num, 0, (int32_t)den, 0);
	vawb_fault_note(0, 4);
	for (i = 0; i != p; i++) {
		rem <<= 1; frac <<= 1;
		if (!rem)
			return (frac | 1) << ((p - 1 - i) & 63);
		frac |= 1;
	}
	return frac;
}

/* every pointer the pass uses must be a valid (aligned kernel) address, as the guarded loads require */
static bool t40_la_ctx_ok(const u32 *ctx)
{
	static const u8 w32[] = { 1, 5, 7, 9, 39, 40, 41, 42, 43, 44, 45, 104, 105, 106, 125, 126, 127 };
	static const u8 w16[] = { 0, 3, 4, 22, 23, 24, 55, 123 };
	static const u8 w8[] = { 100, 103, 118, 120 };
	u32 i;

	for (i = 0; i < ARRAY_SIZE(w32); i++) if (!vawb_ok(ctx[w32[i]], 3)) return false;
	for (i = 0; i < ARRAY_SIZE(w16); i++) if (!vawb_ok(ctx[w16[i]], 1)) return false;
	for (i = 0; i < ARRAY_SIZE(w8); i++) if (!vawb_ok(ctx[w8[i]], 0)) return false;
	for (i = 59; i <= 98; i++) if (!vawb_ok(ctx[i], 3)) return false;
	return true;
}

static void t40_awb_long_alg(u32 ctx_va, u32 ct_detect_va)
{
	const u32 *ctx = (const u32 *)(uintptr_t)ctx_va;
	u32 loc[6];	/* OEM frame +32..+52: ct flags[2], targets r/b, ct_detect gains r/b */
	const u16 *hist_cfg;
	u32 *conv, *sum_r, *sum_g, *sum_b, *sum_n, *ratio, *zcnt;
	u32 prec, gshift, sh, unity, rows, cols, thr, depth, th_restart, th_start, th_stable, st_state, st_step, st_tr, st_tb, st_cr, st_cb;
	u32 aw0, aw1, aw2, aw3, tw2, tw3, tw4, tw6, sel, r, c, z, gain_r, gain_b;
	u32 cnt1, cnt2, sum1, sum2, half;
	u64 q1, q2;
	u16 *gmean;
	u8 *hist_valid, *stable;

	if (unlikely(!vawb_ok(ctx_va, 3) || !t40_la_ctx_ok(ctx))) { vawb_fault_note(ctx_va, 206768U); return; }
	prec = T40_LA_P16(3)[0]; gshift = T40_LA_P16(3)[1];
	unity = 1U << (prec & 31);
	loc[0] = 0; loc[1] = 0; loc[2] = loc[3] = loc[4] = loc[5] = unity;
	cols = T40_LA_P16(0)[3]; rows = T40_LA_P16(0)[1];
	thr = *T40_LA_P32(1);
	hist_cfg = T40_LA_P16(4); depth = hist_cfg[0]; th_restart = hist_cfg[1]; th_start = hist_cfg[2]; th_stable = hist_cfg[3];
	conv = T40_LA_P32(5); st_state = conv[0]; st_step = conv[1]; st_tr = conv[2]; st_tb = conv[3]; st_cr = conv[4]; st_cb = conv[5];
	hist_valid = T40_LA_P8(100); stable = T40_LA_P8(103);
	{
		const u16 *w23 = T40_LA_P16(23), *w55 = T40_LA_P16(55);

		aw1 = w23[1]; aw2 = w23[2]; aw3 = w23[3]; tw3 = w23[5]; tw4 = w23[6]; tw6 = w23[7];
		sel = T40_LA_P16(22)[9];
		if (sel == 1) {
			aw0 = tw2 = w55[0];
		} else {
			aw0 = w23[0]; tw2 = w23[4];
			if (sel == 2) aw1 = tw3 = w55[1];
			else if (sel == 3) aw2 = tw4 = w55[2];
			else if (sel == 4) aw3 = tw6 = w55[3];
		}
	}
	sum_r = T40_LA_P32(39); sum_g = T40_LA_P32(40); sum_b = T40_LA_P32(41); sum_n = T40_LA_P32(42);
	ratio = T40_LA_P32(43); zcnt = T40_LA_P32(44);

	/* (1) weighted sums of the 8 statistics groups: 4 groups per set, set 2 at z + 225 */
	{
		const u32 *a59 = T40_LA_P32(59), *a60 = T40_LA_P32(60), *a61 = T40_LA_P32(61), *a63 = T40_LA_P32(63);
		const u32 *a64 = T40_LA_P32(64), *a65 = T40_LA_P32(65), *a66 = T40_LA_P32(66), *a68 = T40_LA_P32(68);
		const u32 *a69 = T40_LA_P32(69), *a70 = T40_LA_P32(70), *a71 = T40_LA_P32(71), *a73 = T40_LA_P32(73);
		const u32 *a74 = T40_LA_P32(74), *a75 = T40_LA_P32(75), *a76 = T40_LA_P32(76), *a78 = T40_LA_P32(78);
		const u32 *a79 = T40_LA_P32(79), *a80 = T40_LA_P32(80), *a81 = T40_LA_P32(81), *a83 = T40_LA_P32(83);
		const u32 *a84 = T40_LA_P32(84), *a85 = T40_LA_P32(85), *a86 = T40_LA_P32(86), *a88 = T40_LA_P32(88);
		const u32 *a89 = T40_LA_P32(89), *a90 = T40_LA_P32(90), *a91 = T40_LA_P32(91), *a93 = T40_LA_P32(93);
		const u32 *a94 = T40_LA_P32(94), *a95 = T40_LA_P32(95), *a96 = T40_LA_P32(96), *a98 = T40_LA_P32(98);

		for (r = 0; r < rows; r++)
			for (c = 0; c < cols; c++) {
				u32 x;

				z = r * 15 + c;
				sum_r[z] = aw1 * a64[z] + aw0 * a59[z];
				sum_g[z] = aw1 * a65[z] + aw0 * a60[z];
				sum_b[z] = aw1 * a66[z] + aw0 * a61[z];
				sum_n[z] = aw1 * a68[z] + aw0 * a63[z];
				x = aw3 * a74[z] + aw2 * a69[z]; sum_r[z] += x;
				x = aw3 * a75[z] + aw2 * a70[z]; sum_g[z] += x;
				x = aw3 * a76[z] + aw2 * a71[z]; sum_b[z] += x;
				x = aw3 * a78[z] + aw2 * a73[z]; sum_n[z] += x;
				sum_r[z] >>= 3; sum_g[z] >>= 3; sum_b[z] >>= 3; sum_n[z] >>= 3;
				sum_r[z + 225] = tw3 * a84[z] + tw2 * a79[z];
				sum_g[z + 225] = tw3 * a85[z] + tw2 * a80[z];
				sum_b[z + 225] = tw3 * a86[z] + tw2 * a81[z];
				sum_n[z + 225] = tw3 * a88[z] + tw2 * a83[z];
				x = tw6 * a94[z] + tw4 * a89[z]; sum_r[z + 225] += x;
				x = tw6 * a95[z] + tw4 * a90[z]; sum_g[z + 225] += x;
				x = tw6 * a96[z] + tw4 * a91[z]; sum_b[z + 225] += x;
				x = tw6 * a98[z] + tw4 * a93[z]; sum_n[z + 225] += x;
				sum_r[z + 225] >>= 3; sum_g[z + 225] >>= 3; sum_b[z + 225] >>= 3; sum_n[z + 225] >>= 3;
			}
	}

	/* oimp_dn_plus (openimp #1307, beyond vendor, default 0 = off): the visible-light figure from the weighted group
	 * sums of set 1 (sum_r R, sum_g G, sum_b B, sum_n count; the stock count gate of step (5) is its pixel threshold).
	 * Read-only; the parameter block is tx_isp_t40_dn_vis.c. */
	if (unlikely(*(volatile unsigned int *)&dn_vis))
		tx_isp_dn_vis_mod_frame(sum_r, sum_g, sum_b, sum_n, thr, rows * 15);

	/* (2) per-zone R/G and B/G ratios scaled by the gains, and the counts */
	sh = (prec - 10) & 31;
	gain_r = t40_la_mul2(prec, unity, T40_LA_P32(9)[0] << sh);
	gain_b = t40_la_mul2(prec, unity, T40_LA_P32(9)[1] << sh);
	for (r = 0; r < rows; r++)
		for (c = 0; c < cols; c++) {
			z = r * 15 + c;
			if (sum_g[z] == 0) {
				ratio[z] = 0; ratio[z + 225] = 0; zcnt[z] = 0;
			} else {
				ratio[z] = t40_la_mul2(prec, t40_la_divu(sum_r[z] << 10, sum_g[z], 208476U) << sh, gain_r);
				ratio[z + 225] = t40_la_mul2(prec, t40_la_divu(sum_b[z] << 10, sum_g[z], 208552U) << sh, gain_b);
				zcnt[z] = sum_n[z];
			}
			if (sum_g[z + 225] == 0) {
				ratio[z + 450] = 0; ratio[z + 675] = 0; zcnt[z + 225] = 0;
			} else {
				ratio[z + 450] = t40_la_mul2(prec, t40_la_divu(sum_r[z + 225] << 10, sum_g[z + 225], 208644U) << sh, gain_r);
				ratio[z + 675] = t40_la_mul2(prec, t40_la_divu(sum_b[z + 225] << 10, sum_g[z + 225], 208728U) << sh, gain_b);
				zcnt[z + 225] = sum_n[z + 225];
			}
		}

	/* (3) global mean R/G, B/G of the second set (Q8 in ctx[123][0..1], previous in [2..3]) */
	cnt1 = cnt2 = rows * cols; sum1 = sum2 = 0;
	for (r = 0; r < rows; r++)
		for (c = 0; c < cols; c++) {
			u32 vr, vb;

			z = r * 15 + c;
			vr = ratio[z + 450]; vb = ratio[z + 675];
			sum1 += vr; sum2 += vb;
			if (!vr) cnt1--;
			if (!vb) cnt2--;
		}
	q1 = t40_la_div(prec, sum1, gain_r);
	half = t40_la_divs(1U << (gshift & 31), 2, 208924U);
	q2 = t40_la_div(prec, sum2, gain_b);
	gmean = T40_LA_P16(123);
	gmean[2] = gmean[0]; gmean[3] = gmean[1];
	if (cnt1) {
		u32 lo = (u32)((q1 + (u64)(s64)(s32)half) >> (gshift & 63));

		gmean[0] = (u16)t40_la_divu(lo + (cnt1 >> 1), cnt1, 209164U);
	} else {
		gmean[0] = 256;
	}
	if (cnt2) {
		u32 lo = (u32)((q2 + (u64)(s64)(s32)half) >> (gshift & 63));

		gmean[1] = (u16)t40_la_divu(lo + (cnt2 >> 1), cnt2, 209232U);
	} else {
		gmean[1] = 256;
	}

	/* (4) per-zone means of the second set */
	{
		u32 *m0 = T40_LA_P32(125), *m1 = T40_LA_P32(126), *m2 = T40_LA_P32(127);

		for (r = 0; r < rows; r++)
			for (c = 0; c < cols; c++) {
				z = r * 15 + c;
				if (sum_n[z + 225] == 0) {
					m0[z] = 0; m1[z] = 0; m2[z] = 0;
				} else {
					m0[z] = t40_la_divu(sum_r[z + 225], sum_n[z + 225], 209344U);
					m1[z] = t40_la_divu(sum_g[z + 225], sum_n[z + 225], 209388U);
					m2[z] = t40_la_divu(sum_b[z + 225], sum_n[z + 225], 209432U);
				}
			}
	}

	/* (5) zones at or below the minimum count drop out */
	for (r = 0; r < rows; r++)
		for (c = 0; c < cols; c++) {
			z = r * 15 + c;
			if (!(thr < sum_n[z])) { ratio[z] = 0; ratio[z + 225] = 0; zcnt[z] = 0; }
			if (!(thr < sum_n[z + 225])) { ratio[z + 450] = 0; ratio[z + 675] = 0; zcnt[z + 225] = 0; }
		}

	/* (6) saturation weight (writes the four gains at loc[2..5]) */
	if ((u32)(*T40_LA_P16(24) - 1U) < 2U) {
		t40_awb_sat_weight(T40_LA_P32(39), T40_LA_P32(40), T40_LA_P32(41), T40_LA_P32(42), T40_LA_P32(45), &loc[2], ctx);
	}

	/* (7) unchanged scene: keep the last result */
	gmean = T40_LA_P16(123);
	{
		u32 m0 = gmean[0];

		if (*T40_LA_P8(100) == 1) {
			u32 d0 = gmean[4] < m0 ? m0 - gmean[4] : gmean[4] - m0, d1;

			d0 &= 0xffff;
			d1 = gmean[5] < gmean[1] ? gmean[1] - gmean[5] : gmean[5] - gmean[1];
			d1 &= 0xffff;
			if (*stable == 1 && ((d0 + d1) & 0xffff) < th_stable && *T40_LA_P8(120) == 0 && *T40_LA_P8(118) == 0)
				return;
		}
		gmean[4] = (u16)m0;
		gmean = T40_LA_P16(123);
		gmean[5] = gmean[1];
	}
	(void)tisp_awb_ct_detect(ct_detect_va, (uintptr_t)&loc[4], (u32)(uintptr_t)&loc[0]);

	/* (8) 15-deep history of gains and CT, weighted mean over the last depth entries (weights 16 - depth .. 15) */
	{
		u32 *h0 = T40_LA_P32(104), *h1 = T40_LA_P32(105), *h2 = T40_LA_P32(106), i;

		if (*T40_LA_P8(100) == 1) {
			u32 w, sw = 0, ar = 0, ab = 0, ac = 0;

			for (i = 1; i < 15; i++) { h0[i - 1] = h0[i]; h1[i - 1] = h1[i]; h2[i - 1] = h2[i]; }
			h0[14] = loc[4]; h1[14] = loc[5]; h2[14] = *T40_LA_P32(7);
			if (depth >= 16) depth = 15;
			else if (depth == 0) depth = 1;
			for (w = 16 - depth; w <= 15; w++) {
				i = w - 1;
				sw += w; ar += w * h0[i]; ab += w * h1[i]; ac += w * h2[i];
			}
			loc[4] = t40_la_divu(ar + (sw >> 1), sw, 210192U);
			loc[5] = t40_la_divu(ab + (sw >> 1), sw, 210220U);
			*T40_LA_P32(7) = t40_la_divu(ac + (sw >> 1), sw, 210236U);
		} else {
			for (i = 0; i < 15; i++) { h0[i] = loc[4]; h1[i] = loc[5]; h2[i] = *T40_LA_P32(7); }
		}
		hist_valid = T40_LA_P8(100);
		if (*hist_valid != 1) {
			*hist_valid = 1; *stable = 0; depth = 1;
		} else if (h0[13] == h0[14] && h1[13] == h1[14] && *T40_LA_P8(120) == 0 && *T40_LA_P8(118) == 0 &&
			   conv[2] == conv[4] && conv[3] == conv[5]) {
			*stable = 1;
			return;
		}
	}

	/* (9) targets 1 / gain and the convergence state machine in ctx[5] */
	{
		u32 rnd = 1U << ((gshift - 1) & 31), tr, tb, dr, db, d, n;

		loc[2] = (u32)t40_la_div(prec, unity, loc[4]);
		tb = (u32)t40_la_div(prec, unity, loc[5]);
		tr = (loc[2] + rnd) >> (gshift & 31); tb = (tb + rnd) >> (gshift & 31);
		loc[2] = tr; loc[3] = tb;
		dr = st_tr < tr ? tr - st_tr : st_tr - tr;
		db = st_tb < tb ? tb - st_tb : st_tb - tb;
		d = dr + db;
		if (st_state == 0) {
			if (!(th_start < d) || loc[0] == 1) { conv[0] = 0; conv[1] = 0; return; }
			conv[0] = 1; conv[1] = 1;
			conv[2] = tr;
			n = t40_la_divs(tr - st_tr, depth, 210772U);
			conv[3] = tb;
			conv[4] = n + st_cr;
			conv[5] = t40_la_divs(tb - st_tb, depth, 210808U) + st_cb;
			return;
		}
		if (th_restart < d && loc[0] != 1) {
			conv[0] = 1; conv[1] = 1;
			conv[2] = tr;
			n = t40_la_divs(tr - st_cr, depth, 211020U);
			conv[3] = tb;
			conv[4] = n + st_cr;
			conv[5] = t40_la_divs(tb - st_cb, depth, 211056U) + st_cb;
			return;
		}
		if (st_step + 1 == depth || depth == 1) {
			conv[0] = 0;
			conv[4] = conv[2];
			conv[5] = conv[3];
		} else {
			conv[0] = 1;
			depth -= st_step;
			conv[4] = t40_la_divs(tr - st_cr, depth, 210948U) + st_cr;
			conv[5] = t40_la_divs(tb - st_cb, depth, 210980U) + st_cb;
		}
		conv[1] = conv[1] + 1;
	}
}

/* VAE_STOP adapter: same o32 arguments as the OEM call; the caller does not use the return value */
static u64 vawb_s_tisp_awb_long_alogrithm(u32 ctx_va, u32 ct_detect_va, u32 unused2, u32 unused3, u32 csp)
{
	t40_awb_long_alg(ctx_va, ct_detect_va);
	return 0;
}

#undef T40_LA_P32
#undef T40_LA_P16
#undef T40_LA_P8
