/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T41 vendor AE (t41_vendor_ae=1): the functions of the H20250310a AE chain that are rewritten into readable C
 * (openimp #539 / #1480).  Each one replaces its register-form translation in tx_isp_t41_vae_gen.inc and is
 * proven against it and the vendor module with tools/ko_emu/oracle_t41_vae_direct_1480.py (same results in
 * every AE object, fewer instructions).  tools/t41_vae/c_functions.txt lists them.
 *
 * Rules of this file:
 * - same arithmetic as the vendor instruction for instruction where it matters: 32-bit wrap, unsigned/signed
 *   divide, shift counts masked like the CPU does (& 31, & 63);
 * - a divide by zero gives 0 and a "vendor AE guard" note (the vendor traps), see t41ae_udiv();
 * - not yet rewritten callees are called through their register-form entry vae_<name>() (t41ae_lifted());
 *   not yet rewritten callers reach a function here through the small vae_<name>() entry below it.
 * Included by tx_isp_t41_vae_gen.inc after its prototypes.
 */

#define T41_AE_ZONES	15	/* statistics grid: at most 15 x 15 zones, arrays are always 15 wide */

/* AE tuning bank: ae_info[ch] word 0, 2320 bytes.  Only the fields used by the functions below are named. */
struct t41_vae_bank {
	u8 rsv_000[0x4ee];
	u8 roi_weight[T41_AE_ZONES][T41_AE_ZONES];	/* 0x4ee: 0..8 per zone */
	u8 rsv_5cf[0x68c - 0x5cf];
	u32 comp_en;		/* 0x68c: 1 = bright-band gain and histogram compensation of the mean */
	u8 rsv_690[0x6c0 - 0x690];
	u32 fix_pos;		/* 0x6c0: fraction bits of the AE fixed-point values */
	u8 rsv_6c4[0x70a - 0x6c4];
	u16 zone_rows;		/* 0x70a */
	u16 rsv_70c;
	u16 zone_cols;		/* 0x70e */
	u16 rsv_710;
	u16 hist_knee;		/* 0x712: histogram compensation starts at 2/3 of this bin */
	u8 rsv_714[0x7b4 - 0x714];
	u16 band_gain;		/* 0x7b4: gain of the bright band (numerator) */
	u16 hist_gain;		/* 0x7b6: gain of the histogram compensation (numerator) */
	u16 gain_den;		/* 0x7b8: denominator of both gains */
	u8 rsv_7ba[0x82e - 0x7ba];
	u8 zone_weight[T41_AE_ZONES][T41_AE_ZONES];	/* 0x82e: metering weight per zone */
	u8 rsv_90f[2320 - 0x90f];
};

/* AE statistics and state: ae_info[ch] word 1, 9752 bytes. */
struct t41_vae_state {
	u32 hist[256];						/* 0x000: luma histogram */
	u8 rsv_400[0x800 - 0x400];
	u32 zone_sum[3][T41_AE_ZONES][T41_AE_ZONES];		/* 0x800: luma sum per zone, bright band first */
	u32 zone_cnt[2][T41_AE_ZONES][T41_AE_ZONES];		/* 0x128c: pixels per zone in the bright band, 0x1610: in the second band */
	u8 rsv_1994[0x1d18 - 0x1994];
	u32 bv_sum[3];						/* 0x1d18 */
	u8 rsv_1d24[0x1de0 - 0x1d24];
	u32 zone_mean[T41_AE_ZONES][T41_AE_ZONES];		/* 0x1de0: mean luma per zone */
	u8 rsv_2164[0x21fc - 0x2164];
	u16 zone_h[T41_AE_ZONES];				/* 0x21fc: zone height in pixels, per row */
	u16 zone_w[T41_AE_ZONES];				/* 0x221a: zone width in pixels, per column */
	u8 rsv_2238[9752 - 0x2238];
};

/* AE working values: ae_cache[ch], 1672 bytes. */
struct t41_vae_cache {
	u8 rsv_000[0x504];
	u32 bv_div;		/* 0x504 */
	u32 rsv_508;
	u8 rsv_50c;
	u8 bv_mix_en;		/* 0x50d: mix the zone mean with the BV mean */
	u8 rsv_50e[0x5f0 - 0x50e];
	u32 zone_mean;		/* 0x5f0: weighted zone mean of the frame */
	u32 bv_mean;		/* 0x5f4 */
	u32 mix_w_zone;		/* 0x5f8 */
	u32 mix_w_bv;		/* 0x5fc */
	u8 rsv_600[1672 - 0x600];
};

#define T41AE_AT(type, field, off) _Static_assert(offsetof(struct type, field) == (off), #type "." #field)
T41AE_AT(t41_vae_bank, roi_weight, 0x4ee); T41AE_AT(t41_vae_bank, comp_en, 0x68c); T41AE_AT(t41_vae_bank, fix_pos, 0x6c0);
T41AE_AT(t41_vae_bank, zone_rows, 0x70a); T41AE_AT(t41_vae_bank, zone_cols, 0x70e); T41AE_AT(t41_vae_bank, hist_knee, 0x712);
T41AE_AT(t41_vae_bank, band_gain, 0x7b4); T41AE_AT(t41_vae_bank, gain_den, 0x7b8); T41AE_AT(t41_vae_bank, zone_weight, 0x82e);
T41AE_AT(t41_vae_state, zone_sum, 0x800); T41AE_AT(t41_vae_state, zone_cnt, 0x128c); T41AE_AT(t41_vae_state, bv_sum, 0x1d18);
T41AE_AT(t41_vae_state, zone_mean, 0x1de0); T41AE_AT(t41_vae_state, zone_h, 0x21fc); T41AE_AT(t41_vae_state, zone_w, 0x221a);
T41AE_AT(t41_vae_cache, bv_div, 0x504); T41AE_AT(t41_vae_cache, bv_mix_en, 0x50d); T41AE_AT(t41_vae_cache, zone_mean, 0x5f0);
T41AE_AT(t41_vae_cache, mix_w_bv, 0x5fc);
_Static_assert(sizeof(struct t41_vae_bank) == 2320 && sizeof(struct t41_vae_state) == 9752 && sizeof(struct t41_vae_cache) == 1672,
	       "T41 AE block sizes");

/* ae_info[ch] points at three words: bank, state, third block */
static inline struct t41_vae_bank *t41ae_bank(u32 ch)
{
	return (struct t41_vae_bank *)(uintptr_t)((u32 *)(uintptr_t)ae_info[ch])[0];
}
static inline struct t41_vae_state *t41ae_state(u32 ch)
{
	return (struct t41_vae_state *)(uintptr_t)((u32 *)(uintptr_t)ae_info[ch])[1];
}
static inline struct t41_vae_cache *t41ae_cache(u32 ch)
{
	return (struct t41_vae_cache *)(uintptr_t)((u32 *)(void *)ae_cache)[ch];
}

/* x / y; y == 0 gives 0 and one guard note (site = vendor .text offset of the function) */
static inline u32 t41ae_udiv(u32 x, u32 y, u32 site)
{
	return (u32)vae_divu(x, y, site);
}

/* call a function that is still in register form: o32 caller frame (4 home slots + 4 stack argument words) */
static inline u64 t41ae_lifted(vae_fn_t fn, u32 a0, u32 a1, u32 a2, u32 a3)
{
	u32 frame[8] __aligned(8);

	return vae_call((u32)(uintptr_t)fn, a0, a1, a2, a3, (u32)(uintptr_t)frame, 0);
}

/* ---- fixed-point helpers ---- */

/* a * b with pos fraction bits, 32-bit wrap (vendor fix_point_mult2_32).  pos == 0: the mask is all ones. */
static u32 t41ae_fix_mult2_32(u32 pos, u32 a, u32 b)
{
	u32 sh = pos & 31;
	u32 mask = 0xffffffffU >> ((0U - pos) & 31);
	u32 ah = a >> sh, bh = b >> sh;
	u32 al = a & mask, bl = b & mask;

	return ((ah * bh) << sh) + al * bh + ah * bl + ((al * bl) >> sh);
}

/* vendor fix_point_mult3_32 */
static u32 t41ae_fix_mult3_32(u32 pos, u32 a, u32 b, u32 c)
{
	return t41ae_fix_mult2_32(pos, t41ae_fix_mult2_32(pos, a, b), c);
}

/* num / den with pos fraction bits (vendor fix_point_div_32): integer part by divide, fraction by long division;
 * a remainder that equals the divisor ends the division with a one bit (vendor quirk, kept). */
static u32 t41ae_fix_div_32(u32 pos, u32 num, u32 den)
{
	u64 qr = vae_divu(num, den, 0x174e0);
	u32 quot = (u32)qr, rem = (u32)(qr >> 32);
	u32 frac = 0, i;

	for (i = 0; i != pos; i++) {
		rem <<= 1;
		frac <<= 1;
		if (den < rem) {
			frac |= 1;
			rem -= den;
		} else if (den == rem) {
			frac = (frac | 1) << ((pos - 1 - i) & 31);
			break;
		}
	}
	return frac | (u32)((u64)quot << (pos & 63));
}

/* 64-bit a * b with pos fraction bits (vendor fix_point_mult2).  pos == 0: no low parts (mask 0). */
static u64 t41ae_fix_mult2(u32 pos, u64 a, u64 b)
{
	u32 sh = pos & 63;
	u64 mask = pos ? ~0ULL >> ((64 - pos) & 63) : 0;
	u64 ah = a >> sh, bh = b >> sh;
	u64 al = a & mask, bl = b & mask;

	return ((ah * bh) << sh) + ah * bl + al * bh + ((al * bl) >> sh);
}

/* vendor fix_point_mult3 */
static u64 t41ae_fix_mult3(u32 pos, u64 a, u64 b, u64 c)
{
	return t41ae_fix_mult2(pos, t41ae_fix_mult2(pos, a, b), c);
}

/* 64-bit num / den with pos fraction bits (vendor fix_point_div, also fix_point_div_64); den == 0 gives a
 * zero integer part and a guard note. */
static u64 t41ae_fix_div(u32 pos, u64 num, u64 den)
{
	u64 quot, rem, frac = 0;
	u32 i;

	if (unlikely(!den)) {
		vae_fault_note(0, 4);
		quot = 0;
	} else {
		quot = div64_u64(num, den);
	}
	rem = num - quot * den;
	for (i = 0; i != pos; i++) {
		rem <<= 1;
		frac <<= 1;
		if (rem > den) {
			rem -= den;
			frac |= 1;
		} else if (rem == den) {
			frac = (frac | 1) << ((pos - 1 - i) & 63);
			break;
		}
	}
	return (quot << (pos & 63)) | frac;
}

/* signed x >> shift, rounded to nearest (vendor tisp_round_int64); shift outside 1..62: x unchanged */
static s64 t41ae_round_int64(s64 x, u32 shift)
{
	if (shift - 1 >= 62)
		return x;
	return (s64)((u64)(x >> shift) + ((u64)(x >> (shift - 1)) & 1));
}

/* a + (b - a) * frac / 4096, rounded, as s16 (vendor tisp_clm_itp); the product is taken as unsigned 32 bit */
static s32 t41ae_clm_itp(u32 a, u32 b, u32 frac)
{
	return (s16)(a + (u32)t41ae_round_int64((s64)(u64)((b - a) * frac), 12));
}

/* vendor tisp_max: the larger of two signed 64-bit values */
static s64 t41ae_max(s64 x, s64 y)
{
	return x > y ? x : y;
}

/* log2(val) with prec fraction bits, shifted left by out_shift with the next mantissa bits below
 * (vendor tisp_log2_int_to_fixed); val == 0 gives 0 */
static u32 t41ae_log2_int_to_fixed(u32 val, s32 prec, u32 out_shift)
{
	u32 msb, frac = 0, sq;
	s32 i;

	if (!val)
		return 0;
	msb = 31 - __builtin_clz(val);
	if (msb < 16)
		val <<= 15 - msb;
	else
		val >>= msb - 15;
	for (i = 0; i < prec; i++) {
		sq = val * val;
		frac <<= 1;
		if ((s32)sq < 0) {
			val = sq >> 16;
			frac++;
		} else {
			val = sq >> 15;
		}
	}
	return (((msb << (prec & 31)) + frac) << (out_shift & 31)) | ((val & 0x7fff) >> ((15 - out_shift) & 31));
}

/* log2 of a value with in_fix fraction bits, result with prec fraction bits (vendor tisp_log2_fixed_to_fixed) */
static u32 t41ae_log2_fixed_to_fixed(u32 val, u32 in_fix, u32 prec)
{
	return t41ae_log2_int_to_fixed(val, (s32)prec, 0) - (in_fix << (prec & 31));
}

/* vendor system_reg_set_ae_trig */
static u32 t41ae_reg_set_ae_trig(void)
{
	return (u32)system_reg_write(0x19000, 1);
}

/* ---- metering ---- */

/*
 * Weighted mean luma of the frame (vendor tisp_ae_weight_mean, .text+0x29938), returned clamped to 255.
 * band_ratio[0..1]: share of the second-band / gained bright-band pixels in fix_pos fixed point;
 * roi_mean[0..1]: mean weighted with roi_weight and with 8 - roi_weight.
 * Also fills state zone_mean, y_arr (for the flicker detector) and cache zone_mean / bv_mean.
 */
static u32 t41ae_weight_mean(u32 ch, u32 band_ratio[2], u32 band_gain, u16 hist_gain, u32 roi_mean[2])
{
	enum { SITE = 0x29938 };
	const struct t41_vae_bank *par = t41ae_bank(ch);
	struct t41_vae_state *st = t41ae_state(ch);
	struct t41_vae_cache *cache;
	const u8 *zone_weight = &par->zone_weight[0][0], *roi_weight = &par->roi_weight[0][0];
	const u32 *sum_bright = &st->zone_sum[0][0][0], *sum_b = &st->zone_sum[1][0][0], *sum_c = &st->zone_sum[2][0][0];
	const u32 *cnt_bright = &st->zone_cnt[0][0][0], *cnt_second = &st->zone_cnt[1][0][0];
	u32 *zone_mean = &st->zone_mean[0][0], *y = (u32 *)(void *)y_arr_storage;
	u32 rows = par->zone_rows, cols = par->zone_cols, comp_en = par->comp_en;
	u32 hist_knee = par->hist_knee, gain_den = par->gain_den;
	u32 pos = (u16)par->fix_pos, sh = pos & 31;
	u32 zone_h0 = st->zone_h[0], zone_w0 = st->zone_w[0];
	u32 num = 0, den = 0, second = 0, bright = 0;
	u32 roi_num = 0, roi_den = 0, inv_num = 0, inv_den = 0;
	u32 row, col, mean, bv;

	for (row = 0; row < rows; row++) {
		for (col = 0; col < cols; col++) {
			u32 z = row * T41_AE_ZONES + col;	/* the 15-wide arrays */
			u32 packed = row * cols + col;		/* y_arr: cols wide */
			u32 pixels = (u32)st->zone_h[row] * st->zone_w[col];
			u32 total = sum_bright[z] + sum_b[z] + sum_c[z];
			u32 w = zone_weight[z], rw = roi_weight[z];
			u32 second_w, bright_w;

			zone_mean[z] = t41ae_udiv(total, pixels, SITE);
			/* the vendor reads the mean back at the packed index (same zone only with 15 columns) */
			y[packed] = zone_mean[packed] << 4;

			roi_num += total * rw;
			roi_den += rw * pixels;
			inv_num += total * (8 - rw);
			inv_den += (8 - rw) * pixels;

			second_w = w * cnt_second[z];
			bright_w = t41ae_udiv((band_gain - 1) * cnt_bright[z], gain_den, SITE) + w * cnt_bright[z];
			num += t41ae_udiv((band_gain - 1) * sum_bright[z], gain_den, SITE) + total * w;
			den += second_w + bright_w + (pixels - (cnt_bright[z] + cnt_second[z])) * w;
			second += second_w;
			bright += bright_w;
		}
	}

	t41ae_lifted(vae_tisp_ae_fliker_detect, ch, (u32)(uintptr_t)y_arr_storage, 0, 0);

	cache = t41ae_cache(ch);
	mean = t41ae_udiv(num, den, SITE);
	cache->zone_mean = mean;
	if (!mean)
		mean = 1;
	roi_mean[0] = t41ae_udiv(roi_num, roi_den, SITE);
	roi_mean[1] = t41ae_udiv(inv_num, inv_den, SITE);

	t41ae_lifted(vae_tisp_ae_get_bv, ch, 0, 0, 0);

	st = t41ae_state(ch);
	bv = t41ae_udiv(st->bv_sum[0] + st->bv_sum[1] + st->bv_sum[2], cache->bv_div, SITE);
	cache->bv_mean = bv;
	if (cache->bv_mix_en)
		mean = t41ae_udiv(cache->mix_w_bv * bv + cache->mix_w_zone * cache->zone_mean,
				  cache->mix_w_bv + cache->mix_w_zone, SITE);

	band_ratio[0] = t41ae_fix_div_32(pos, second << sh, den << sh);
	band_ratio[1] = t41ae_fix_div_32(pos, bright << sh, den << sh);

	if (comp_en == 1) {
		/* add the histogram above the knee, weighted with gain * ((bin - knee) / (256 - knee))^2 */
		u32 knee = hist_knee < 255 ? (u16)(hist_knee * 2 / 3) : 255;
		u32 gain = t41ae_fix_div_32(16, ((u32)hist_gain - 1) << 16, gain_den << 16);
		u32 span = (256 - knee) << 16;
		u32 frame_pixels = cols * rows * zone_h0 * zone_w0;
		u32 extra = 0, bin = knee, t;

		do {
			t = t41ae_fix_div_32(16, (bin - knee) << 16, span);
			t = t41ae_fix_mult2_32(16, t, t);
			t = t41ae_fix_mult2_32(16, gain, t);
			extra += t41ae_fix_mult2_32(5, t41ae_state(ch)->hist[bin] << 5, t >> 11) >> 5;
		} while (++bin != 256);
		mean = (t41ae_fix_div_32(pos, frame_pixels + extra, frame_pixels) * mean) >> sh;
	}
	return mean < 256 ? mean : 255;
}

/* One AE step: meter the frame, then tune the exposure (vendor tisp_ae_algorithm).  The vendor also copies
 * a state word to fliker_ae_stable here, which nothing reads. */
static void t41ae_algorithm(u32 ch)
{
	const struct t41_vae_bank *par = t41ae_bank(ch);
	u32 band_ratio[2] = { 0, 0 }, roi_mean[2] = { 0, 0 };
	u32 band_gain = 1, hist_gain = 1, mean;
	u32 frame[8] __aligned(8);

	if (par->comp_en == 1) {
		band_gain = par->band_gain;
		hist_gain = par->hist_gain;
	}
	mean = t41ae_weight_mean(ch, band_ratio, band_gain, (u16)hist_gain, roi_mean);
	/* through vae_call: the -DT41_AE_TUNE_DUMP build records this call */
	vae_call((u32)(uintptr_t)vae_tisp_ae_tune, ch, mean, (u32)(uintptr_t)band_ratio, (u32)(uintptr_t)roi_mean,
		 (u32)(uintptr_t)frame, 0);
}

/* ---- register-form entries (a0..a3, caller frame) for the callers that are not rewritten yet ---- */
#define T41AE_STACK_ARG(csp, n) vd_lw((csp) + 16U + 4U * (n), 0)	/* o32 stack argument n = 5th, 6th .. argument */
#define T41AE_U64(lo, hi) (((u64)(hi) << 32) | (lo))

u64 noinline vae_fix_point_mult2_32(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return t41ae_fix_mult2_32(a0, a1, a2);
}

u64 noinline vae_fix_point_mult3_32(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return t41ae_fix_mult3_32(a0, a1, a2, a3);
}

u64 noinline vae_fix_point_div_32(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return t41ae_fix_div_32(a0, a1, a2);
}

u64 noinline vae_fix_point_mult2(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return t41ae_fix_mult2(a0, T41AE_U64(a2, a3), T41AE_U64(T41AE_STACK_ARG(csp, 0), T41AE_STACK_ARG(csp, 1)));
}

u64 noinline vae_fix_point_mult3(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return t41ae_fix_mult3(a0, T41AE_U64(a2, a3), T41AE_U64(T41AE_STACK_ARG(csp, 0), T41AE_STACK_ARG(csp, 1)),
			       T41AE_U64(T41AE_STACK_ARG(csp, 2), T41AE_STACK_ARG(csp, 3)));
}

u64 noinline vae_fix_point_div(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return t41ae_fix_div(a0, T41AE_U64(a2, a3), T41AE_U64(T41AE_STACK_ARG(csp, 0), T41AE_STACK_ARG(csp, 1)));
}

u64 noinline vae_fix_point_div_64(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return t41ae_fix_div(a0, T41AE_U64(a2, a3), T41AE_U64(T41AE_STACK_ARG(csp, 0), T41AE_STACK_ARG(csp, 1)));
}

u64 noinline vae_tisp_round_int64(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return (u64)t41ae_round_int64((s64)T41AE_U64(a0, a1), a2);
}

u64 noinline vae_tisp_clm_itp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return (u32)t41ae_clm_itp(a0, a1, a2);
}

u64 noinline vae_tisp_max(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return (u64)t41ae_max((s64)T41AE_U64(a0, a1), (s64)T41AE_U64(a2, a3));
}

u64 noinline vae_tisp_log2_int_to_fixed(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return t41ae_log2_int_to_fixed(a0, (s32)a1, a2);
}

u64 noinline vae_tisp_log2_fixed_to_fixed(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return t41ae_log2_fixed_to_fixed(a0, a1, a2);
}

u64 noinline vae_system_reg_set_ae_trig(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	return t41ae_reg_set_ae_trig();
}

u64 noinline vae_tisp_ae_weight_mean(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	*(u32 *)(uintptr_t)a1 = t41ae_weight_mean(a0, (u32 *)(uintptr_t)a2, a3, (u16)T41AE_STACK_ARG(csp, 0),
						  (u32 *)(uintptr_t)T41AE_STACK_ARG(csp, 1));
	return 0;
}

u64 noinline vae_tisp_ae_algorithm(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	t41ae_algorithm(a0);
	return 0;
}
