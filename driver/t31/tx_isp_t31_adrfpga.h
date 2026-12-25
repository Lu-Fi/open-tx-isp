/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T31 ADR curve generator: Tiziano_adr_fpga (vendor tx-isp-t31.ko 0x1c4ec) with its callees subsection_map,
 * subsection, subsection_up, subsection_light, interpolate_adr_x8_y12 and the curve helpers, moved out of
 * tx_isp_tuning.c so the binary oracle block t31_binoracle adrfpga can build it (openimp #563).
 * The includer provides fix_point_div_32, fix_point_mult2_32, tisp_math_exp2, pr_info, adr_log_curve11 and
 * adr_log_grid24.
 */
#ifndef TX_ISP_T31_ADRFPGA_H
#define TX_ISP_T31_ADRFPGA_H

/* last entry of the 129-point lookup (here, not in tx_isp_t31_regs.h: the oracle block adrfpga builds this header
 * without the driver headers, openimp #539) */
#define ADR_LOOKUP_LAST 0x80

/* OEM EXACT: subsection_up — LSC mesh subsection interpolation.
 * Decompiled from OEM at 0x1c314. Finds nearest CT match and scales. */
static int subsection_up(uint32_t *out, const uint32_t *ct_list,
                         const uint32_t *ct_table, uint32_t scale)
{
    /* vendor 0x1c364: signed compares (slt) and signed div, as the OEM; an
     * index sum of 0 gives -1 (openimp #563) */
    int i;
    out[0] = 0;
    out[8] = 0xfff;

    for (i = 1; i < 8; i++) {
        int32_t target = (int32_t)ct_list[i];
        int32_t best_j = 0, best_count = 0;
        int32_t best_dist = 10000;
        int j;

        for (j = 0; j < 512; j++) {
            int32_t t = (int32_t)ct_table[j];
            int32_t dist = (target < t) ? (int32_t)((uint32_t)t - (uint32_t)target) :
                                          (int32_t)((uint32_t)target - (uint32_t)t);
            if (dist < best_dist) {
                best_j = j;
                best_count = 1;
                best_dist = dist;
            } else if (dist == best_dist) {
                best_j += j;
                best_count++;
            }
        }
        if (best_count <= 0)
            best_count = 1;
        out[i] = (uint32_t)(((int32_t)((uint32_t)best_j << 12) / best_count + 0x800) / 0x1000) * scale - 1U;
    }
    return out[7];
}

/* OEM EXACT: subsection_light — LSC light source blending.
 * Decompiled from OEM at 0x1c3e8. Blends two mesh sets based on distance.
 * Vendor 0x1c438: signed compare and signed div by 1000 (a curve entry of -1
 * from subsection_up stays below the table, openimp #563). */
static int subsection_light(const uint32_t *mesh_a, const uint32_t *mesh_b,
                            uint32_t weight, uint32_t *out)
{
    int i;
    for (i = 0; i < 9; i++) {
        uint32_t a = mesh_a[i];
        uint32_t b = mesh_b[i];
        uint32_t val;

        if ((int32_t)b < (int32_t)a)
            val = a * 1000U - (a - b) * weight;
        else
            val = b * 1000U - (b - a) * weight;
        out[i] = (uint32_t)((int32_t)val / 1000);
    }
    return 1000;
}

/* ========================================================================
 * ADR FPGA helper functions — OEM-exact ports from binary decompilation
 * ======================================================================== */

/* subsection_map - OEM at 0x1bb40
 * Finds nearest bin in arg6 (512 entries) to target value arg1, then
 * maps through the gamma LUT (arg4/arg5) with blend factor arg3.
 * arg7 = number of output bins, arg8 = output precision, arg9 = internal precision
 * arg10 = blend mode (1 = always blend, else only blend down)
 */
static int32_t subsection_map(int32_t target, int32_t mapped_val, int32_t blend_pct,
			      int16_t *gam_x, int16_t *gam_y, int32_t *lut,
			      int32_t num_bins, int32_t out_prec, int32_t in_prec,
			      int32_t blend_mode)
{
	int32_t best_dist = 0x2710;
	int32_t best_idx = 0;
	int32_t best_cnt = 0;
	int i;

	for (i = 0; i < 512; i++) {
		int32_t val = lut[i];
		int32_t dist = (target >= val) ? (target - val) : (val - target);
		if (dist < best_dist) {
			best_cnt = 0;
			best_idx = i;
			best_dist = dist;
			best_cnt++;
		} else if (dist == best_dist) {
			best_idx += i;
			best_cnt++;
		}
	}

	if (best_cnt <= 0)
		best_cnt = 1;
	if (best_idx <= 0)
		best_idx = 1;

	{
		int32_t half = (1 << (in_prec & 0x1f)) / 2;
		int32_t t0_val = ((fix_point_div_32(in_prec,
				best_idx << (in_prec & 0x1f),
				best_cnt << (in_prec & 0x1f)) + half)
				>> (in_prec & 0x1f)) * num_bins - 1;
		int32_t s0_val;
		int j;

		/* Lookup t0_val in gam_x table */
		for (j = 0; j < 0x81; j++) {
			int32_t gx = (int32_t)(int16_t)gam_x[j];
			if (t0_val < gx) {
				int16_t *gy_ptr = &gam_y[j];
				int32_t gy_cur = (int32_t)(int16_t)*gy_ptr;
				int32_t gy_prev = (int32_t)(int16_t)*(gam_y + j - 1);
				int32_t gx_prev = (int32_t)(int16_t)*(gam_x + j - 1);
				int32_t slope = fix_point_div_32(in_prec,
					(gy_cur - gy_prev) << (in_prec & 0x1f),
					(gx - gx_prev) << (in_prec & 0x1f));
				int32_t interp = fix_point_mult2_32(in_prec,
					slope, (gx - t0_val) << (in_prec & 0x1f));
				s0_val = gy_cur - ((interp + half) >> (in_prec & 0x1f));
				break;
			}
		}
		if (j == 0x81)
			s0_val = (int32_t)(int16_t)gam_y[0x80];

		/* Blend with mapped_val */
		{
			int64_t blended;
			int32_t a1_val;

			if (blend_mode == 1) {
				blended = (int64_t)mapped_val * 100LL +
					  (int64_t)(s0_val - mapped_val) * blend_pct;
				a1_val = (int32_t)blended;
			} else if (mapped_val >= s0_val) {
				blended = (int64_t)mapped_val * 100LL +
					  (int64_t)(s0_val - mapped_val) * blend_pct;
				a1_val = (int32_t)blended;
			} else {
				a1_val = mapped_val * 100;
			}

			return ((1 << (out_prec & 0x1f)) / 2 +
				fix_point_div_32(out_prec,
					a1_val << (out_prec & 0x1f),
					100 << (out_prec & 0x1f)))
				>> (out_prec & 0x1f);
		}
	}
}

/* subsection - OEM at 0x1bd74
 * Computes 9 curve kneepoints for a given light level, using the gamma LUT.
 * result[0..8] are the 9 kneepoints. result[0]=0, result[8]=0xfff.
 * arg2 = blend percent, arg3 = gam_x (int16_t*), arg4 = gam_y (int16_t*),
 * arg5 = base LUT (512 entries), arg6 = num_bins, arg7/arg8/arg9 = precisions
 */
static void subsection(int32_t *result, int32_t blend_pct,
		       int16_t *gam_lut_a, int16_t *gam_lut_b, int32_t *lut,
		       int32_t num_bins, int32_t prec_a, int32_t prec_b,
		       int32_t blend_mode)
{
	/* OEM EXACT parameter mapping (verified from decompilation at 0x1bd74):
	 * - subsection_map(): forward lookup, iterate arg3 and interpolate arg4
	 * - subsection(): inverse lookup, iterate arg4 and interpolate arg3
	 *
	 * The inline lookups here therefore walk gamma Y and recover gamma X.
	 * This is not the same direction used by subsection_map(). */
	int16_t *lookup_x = gam_lut_a;
	int16_t *lookup_y = gam_lut_b;
	int32_t v0_val = 2 << (prec_a & 0x1f);
	int32_t bins_q;
	int32_t half_a = (1 << (prec_a & 0x1f)) / 2;
	int j;

	result[8] = 0xfff;
	result[0] = 0;

	/* Kneepoint 4 (midpoint) */
	{
		int32_t map_in = (fix_point_div_32(prec_a,
				0xfff << (prec_a & 0x1f), v0_val) + half_a)
				>> (prec_a & 0x1f);
		int32_t mapped = subsection_map(0x1388, map_in, blend_pct,
				gam_lut_a, gam_lut_b, lut, num_bins, prec_a, prec_b,
				blend_mode);

		/* OEM exact: iterate gamma Y and interpolate gamma X. */
		for (j = 0; j < 0x81; j++) {
			int32_t gy_cur = (int32_t)(int16_t)lookup_y[j];
			if (mapped < gy_cur) {
				int32_t gx_cur = (int32_t)(int16_t)lookup_x[j];
				int32_t gy_prev = (int32_t)(int16_t)lookup_y[j - 1];
				int32_t gx_prev = (int32_t)(int16_t)lookup_x[j - 1];
				int32_t slope = fix_point_div_32(prec_a,
					(gx_cur - gx_prev) << (prec_a & 0x1f),
					(gy_cur - gy_prev) << (prec_a & 0x1f));
				int32_t interp = fix_point_mult2_32(prec_a,
					slope, (gy_cur - mapped) << (prec_a & 0x1f));
				result[4] = gx_cur - ((interp + half_a) >> (prec_a & 0x1f));
				break;
			}
		}
		if (j == 0x81)
			result[4] = (int32_t)(int16_t)lookup_x[ADR_LOOKUP_LAST];

		bins_q = num_bins << (prec_a & 0x1f);

		/* Kneepoint 2 */
		{
			int32_t idx = (fix_point_div_32(prec_a,
					result[4] << (prec_a & 0x1f), bins_q) + half_a)
					>> (prec_a & 0x1f);
			int32_t sub_arg1 = lut[idx] / 2;
			int32_t map_in2 = (fix_point_div_32(prec_a,
					mapped << (prec_a & 0x1f), v0_val) + half_a)
					>> (prec_a & 0x1f);
			int32_t mapped2 = subsection_map(sub_arg1, map_in2, blend_pct,
					gam_lut_a, gam_lut_b, lut, num_bins, prec_a, prec_b,
					blend_mode);

			for (j = 0; j < 0x81; j++) {
				int32_t gy_cur = (int32_t)(int16_t)lookup_y[j];
				if (mapped2 < gy_cur) {
					int32_t gx_cur = (int32_t)(int16_t)lookup_x[j];
					int32_t gy_prev = (int32_t)(int16_t)lookup_y[j - 1];
					int32_t gx_prev = (int32_t)(int16_t)lookup_x[j - 1];
					int32_t slope = fix_point_div_32(prec_a,
						(gx_cur - gx_prev) << (prec_a & 0x1f),
						(gy_cur - gy_prev) << (prec_a & 0x1f));
					int32_t interp = fix_point_mult2_32(prec_a,
						slope, (gy_cur - mapped2) << (prec_a & 0x1f));
					result[2] = gx_cur - ((interp + half_a) >> (prec_a & 0x1f));
					break;
				}
			}
			if (j == 0x81)
				result[2] = (int32_t)(int16_t)lookup_x[ADR_LOOKUP_LAST];

			/* OEM EXACT: Kneepoints 1 and 3 via two separate subsection_map calls.
			 * Kneepoint 1 uses result[2] index and mapped2 alone.
			 * Kneepoint 3 uses average of result[4]/result[2] indices and mapped/mapped2. */
			{
				int32_t idx2 = (fix_point_div_32(prec_a,
						result[2] << (prec_a & 0x1f), bins_q) + half_a)
						>> (prec_a & 0x1f);
				int32_t idx4 = (fix_point_div_32(prec_a,
						result[4] << (prec_a & 0x1f), bins_q) + half_a)
						>> (prec_a & 0x1f);

				/* Kneepoint 1: OEM third subsection_map call */
				{
					int32_t sub_arg_kp1 = lut[idx2] / 2;
					int32_t map_in_kp1 = (fix_point_div_32(prec_a,
							mapped2 << (prec_a & 0x1f),
							v0_val) + half_a)
							>> (prec_a & 0x1f);
					int32_t mapped_kp1 = subsection_map(sub_arg_kp1, map_in_kp1,
							blend_pct, gam_lut_a, gam_lut_b, lut, num_bins,
							prec_a, prec_b, blend_mode);

					for (j = 0; j < 0x81; j++) {
						int32_t gy_cur = (int32_t)(int16_t)lookup_y[j];
						if (mapped_kp1 < gy_cur) {
							int32_t gx_cur = (int32_t)(int16_t)lookup_x[j];
							int32_t gy_prev = (int32_t)(int16_t)lookup_y[j - 1];
							int32_t gx_prev = (int32_t)(int16_t)lookup_x[j - 1];
							int32_t slope = fix_point_div_32(prec_a,
								(gx_cur - gx_prev) << (prec_a & 0x1f),
								(gy_cur - gy_prev) << (prec_a & 0x1f));
							int32_t interp = fix_point_mult2_32(prec_a,
								slope, (gy_cur - mapped_kp1) << (prec_a & 0x1f));
							result[1] = gx_cur - ((interp + half_a) >> (prec_a & 0x1f));
							break;
						}
					}
					if (j == 0x81)
						result[1] = (int32_t)(int16_t)lookup_x[ADR_LOOKUP_LAST];
				}

				/* Kneepoint 3: OEM fourth subsection_map call */
				{
					int32_t sub_arg2 = (lut[idx4] + lut[idx2]) / 2;
					int32_t map_in3 = (fix_point_div_32(prec_a,
							(mapped + mapped2) << (prec_a & 0x1f),
							v0_val) + half_a)
							>> (prec_a & 0x1f);
					int32_t mapped3 = subsection_map(sub_arg2, map_in3,
							blend_pct, gam_lut_a, gam_lut_b, lut, num_bins,
							prec_a, prec_b, blend_mode);

					for (j = 0; j < 0x81; j++) {
						int32_t gy_cur = (int32_t)(int16_t)lookup_y[j];
						if (mapped3 < gy_cur) {
							int32_t gx_cur = (int32_t)(int16_t)lookup_x[j];
							int32_t gy_prev = (int32_t)(int16_t)lookup_y[j - 1];
							int32_t gx_prev = (int32_t)(int16_t)lookup_x[j - 1];
							int32_t slope = fix_point_div_32(prec_a,
								(gx_cur - gx_prev) << (prec_a & 0x1f),
								(gy_cur - gy_prev) << (prec_a & 0x1f));
							int32_t interp = fix_point_mult2_32(prec_a,
								slope, (gy_cur - mapped3) << (prec_a & 0x1f));
							result[3] = gx_cur - ((interp + half_a) >> (prec_a & 0x1f));
							break;
						}
					}
					if (j == 0x81)
						result[3] = (int32_t)(int16_t)lookup_x[ADR_LOOKUP_LAST];
				}
			}
		}

		/* Fix up kneepoints 5-7 relative to kneepoint 4 */
		result[5] = result[4] + 1;
		result[7] = result[4] + 3;
		result[6] = result[4] + 2;

		if (result[4] + 3 >= 0xfff) {
			result[4] = 0xffb;
			result[5] = 0xffc;
			result[6] = 0xffd;
			result[7] = 0xffe;
		}

		if (result[8] >= 0x1000)
			result[8] = 0xfff;
	}
}

/* interpolate_adr_x8_y12 - OEM at 0x1c440
 * Linear interpolation between two kneepoint values.
 * Returns interpolated value at position arg5 between arg1..arg2,
 * mapping arg3..arg4 range.
 */
static int32_t interpolate_adr_x8_y12(int32_t ev_lo, int32_t ev_hi,
				       int32_t val_lo, int32_t val_hi,
				       int32_t ev_target)
{
	int32_t diff;
	int32_t val_10bit;
	int32_t interp;
	int sign;

	if (val_lo >= val_hi) {
		diff = val_lo - val_hi;
		sign = 0;
	} else {
		diff = val_hi - val_lo;
		sign = 1;
	}

	val_10bit = val_lo << 0xa;
	{
		int32_t range = ev_hi - ev_lo;
		if (range == 0) range = 1;
		interp = ((diff * (ev_target - ev_lo)) << 0xa) / range;
	}

	if (sign)
		return (val_10bit + interp + 0x200) / 0x400;
	else
		return (val_10bit - interp + 0x200) / 0x400;
}

/* Piecewise linear interpolation helper for 7-segment tone curve.
 * Used by both Path A and Path B to map input X values through the
 * kneepoint curve to produce output Y values.
 * knees[0..8] = the 9 kneepoint Y values (var_16c array)
 * arg10_base = arg10 array (base output Y values for 5 kneepoints + last entry)
 * arg3 = input X values (min_kneepoint_x, 11 entries)
 * arg4 = output Y values (11 entries, later committed into min_kneepoint_y[10]
 *        plus the tail register slot data_9f0a8)
 */
static void adr_compute_output_curve(int32_t *knees, int32_t *y_tab,
				     int32_t *arg3_x, int32_t *arg4_out)
{
	int32_t knee0 = knees[0];  /* slot_16c */
	int32_t knee1 = knees[1];  /* slot_168 */
	int32_t knee2 = knees[2];  /* slot_164 */
	int32_t knee3 = knees[3];  /* slot_160 */
	int32_t knee4 = knees[4];  /* slot_15c */
	int32_t knee8 = knees[8];  /* slot_14c */
	int32_t y_last = y_tab[8];
	int32_t y0 = y_tab[0];
	int32_t gap01 = knee1 - knee0;
	int32_t gap12 = knee2 - knee1;
	int32_t gap23 = knee3 - knee2;
	int32_t gap34 = knee4 - knee3;
	int32_t lvl1, lvl2, lvl3, lvl4;
	int i;
	int32_t *x_ptr = arg3_x;

	/* Compute 5 output kneepoint Y values with minimum gap constraints */
	lvl1 = y0 + gap01;
	if (y_tab[1] - y0 >= gap01)
		lvl1 = y_tab[1];

	lvl2 = y_tab[2] + lvl1 - y_tab[1];
	if (lvl2 - lvl1 < gap12)
		lvl2 = gap12 + lvl1;

	lvl3 = y_tab[3] + lvl2 - y_tab[2];
	if (lvl3 - lvl2 < gap23)
		lvl3 = gap23 + lvl2;

	lvl4 = y_tab[4] + lvl3 - y_tab[3];
	if (lvl4 - lvl3 < gap34)
		lvl4 = gap34 + lvl3;

	if (lvl4 >= 0xfff)
		lvl4 = 0xfff;

	/* Piecewise linear interpolation for 11 output bins */
	for (i = 0; i < 11; i++) {
		int32_t x = *x_ptr++;
		int32_t out;

		if (x < knee0) {
			out = y0 - ((int32_t)(fix_point_mult2_32(0xa,
				fix_point_div_32(0xa, y0 << 0xa, knee0 << 0xa),
				(knee0 - x) << 0xa) + 0x200) >> 0xa);
		} else if (x < knee1) {
			out = lvl1 - ((int32_t)(fix_point_mult2_32(0xa,
				fix_point_div_32(0xa, (lvl1 - y0) << 0xa, gap01 << 0xa),
				(knee1 - x) << 0xa) + 0x200) >> 0xa);
		} else if (x < knee2) {
			out = lvl2 - ((int32_t)(fix_point_mult2_32(0xa,
				fix_point_div_32(0xa, (lvl2 - lvl1) << 0xa, gap12 << 0xa),
				(knee2 - x) << 0xa) + 0x200) >> 0xa);
		} else if (x < knee3) {
			out = lvl3 - ((int32_t)(fix_point_mult2_32(0xa,
				fix_point_div_32(0xa, (lvl3 - lvl2) << 0xa, gap23 << 0xa),
				(knee3 - x) << 0xa) + 0x200) >> 0xa);
		} else if (x < knee4) {
			out = lvl4 - ((int32_t)(fix_point_mult2_32(0xa,
				fix_point_div_32(0xa, (lvl4 - lvl3) << 0xa, gap34 << 0xa),
				(knee4 - x) << 0xa) + 0x200) >> 0xa);
		} else if (x >= knee8) {
			out = y_last;
		} else {
			out = y_last - ((int32_t)(fix_point_mult2_32(0xa,
				fix_point_div_32(0xa, (y_last - lvl4) << 0xa,
					(knee8 - knee4) << 0xa),
				(knee8 - x) << 0xa) + 0x200) >> 0xa);
		}
		arg4_out[i] = out;
	}
}

/* OEM stores the ADR tail entries immediately after the array bodies:
 *   min_kneepoint_y[10] -> data_9f0a8
 *   ctc_kneepoint_y[8]  -> data_9f0cc
 * Our C globals are not laid out that way, so commit the tail entries
 * explicitly instead of relying on out-of-bounds adjacency. */
static void adr_store_min_curve11(const int32_t *curve11, int32_t *min10)
{
	int i;

	for (i = 0; i < 10; i++)
		min10[i] = curve11[i];
	data_9f0a8 = curve11[10];
}

static void adr_store_ctc_curve9(const int32_t *curve9, int32_t *ctc8)
{
	int i;

	for (i = 0; i < 8; i++)
		ctc8[i] = curve9[i];
	data_9f0cc = curve9[8];
}

/* 9-point piecewise interpolation for per-block curves (Path A).
 * Maps arg1[i] (block X values) through a 9-kneepoint curve (var_1b4)
 * using arg13 (base Y values), writes to arg2[i].
 */
static void adr_interp_9pt(int32_t *x_in, int32_t *y_out, int32_t *knot_y,
			   int32_t *curve9, int count)
{
	int i;

	for (i = 0; i < count; i++) {
		int32_t x = x_in[i];

		/* Default: copy from knot_y */
		y_out[i] = knot_y[i];

		if (x < curve9[0]) {
			int32_t y0 = knot_y[0];
			if (y0 >= 0) {
				int32_t v = (int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, y0 << 0xa, curve9[0] << 0xa),
					(curve9[0] - x) << 0xa) + 0x200) >> 0xa;
				y_out[i] = knot_y[0] - v;
			}
		} else if (x < curve9[1]) {
			int32_t y_hi = knot_y[1];
			int32_t y_lo = knot_y[0];
			int32_t diff = y_hi - y_lo;
			int32_t seg = (curve9[1] - curve9[0]) << 0xa;
			int32_t dist = (curve9[1] - x) << 0xa;
			if (diff < 0) {
				y_out[i] = ((int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, (y_lo - y_hi) << 0xa, seg),
					dist) + 0x200) >> 0xa) + knot_y[1];
			} else {
				int32_t v = (int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, diff << 0xa, seg),
					dist) + 0x200) >> 0xa;
				y_out[i] = knot_y[1] - v;
			}
		} else if (x < curve9[2]) {
			int32_t y_hi = knot_y[2];
			int32_t y_lo = knot_y[1];
			int32_t diff = y_hi - y_lo;
			int32_t seg = (curve9[2] - curve9[1]) << 0xa;
			int32_t dist = (curve9[2] - x) << 0xa;
			if (diff < 0) {
				y_out[i] = ((int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, (y_lo - y_hi) << 0xa, seg),
					dist) + 0x200) >> 0xa) + knot_y[2];
			} else {
				int32_t v = (int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, diff << 0xa, seg),
					dist) + 0x200) >> 0xa;
				y_out[i] = knot_y[2] - v;
			}
		} else if (x < curve9[3]) {
			int32_t y_hi = knot_y[3];
			int32_t y_lo = knot_y[2];
			int32_t diff = y_hi - y_lo;
			int32_t seg = (curve9[3] - curve9[2]) << 0xa;
			int32_t dist = (curve9[3] - x) << 0xa;
			if (diff < 0) {
				y_out[i] = ((int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, (y_lo - y_hi) << 0xa, seg),
					dist) + 0x200) >> 0xa) + knot_y[3];
			} else {
				int32_t v = (int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, diff << 0xa, seg),
					dist) + 0x200) >> 0xa;
				y_out[i] = knot_y[3] - v;
			}
		} else if (x < curve9[4]) {
			int32_t y_hi = knot_y[4];
			int32_t y_lo = knot_y[3];
			int32_t diff = y_hi - y_lo;
			int32_t seg = (curve9[4] - curve9[3]) << 0xa;
			int32_t dist = (curve9[4] - x) << 0xa;
			if (diff < 0) {
				y_out[i] = ((int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, (y_lo - y_hi) << 0xa, seg),
					dist) + 0x200) >> 0xa) + knot_y[4];
			} else {
				int32_t v = (int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, diff << 0xa, seg),
					dist) + 0x200) >> 0xa;
				y_out[i] = knot_y[4] - v;
			}
		} else if (x < curve9[5]) {
			int32_t y_hi = knot_y[5];
			int32_t y_lo = knot_y[4];
			int32_t diff = y_hi - y_lo;
			int32_t seg = (curve9[5] - curve9[4]) << 0xa;
			int32_t dist = (curve9[5] - x) << 0xa;
			if (diff < 0) {
				y_out[i] = ((int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, (y_lo - y_hi) << 0xa, seg),
					dist) + 0x200) >> 0xa) + knot_y[5];
			} else {
				int32_t v = (int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, diff << 0xa, seg),
					dist) + 0x200) >> 0xa;
				y_out[i] = knot_y[5] - v;
			}
		} else if (x < curve9[6]) {
			int32_t y_hi = knot_y[6];
			int32_t y_lo = knot_y[5];
			int32_t diff = y_hi - y_lo;
			int32_t seg = (curve9[6] - curve9[5]) << 0xa;
			int32_t dist = (curve9[6] - x) << 0xa;
			if (diff < 0) {
				y_out[i] = ((int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, (y_lo - y_hi) << 0xa, seg),
					dist) + 0x200) >> 0xa) + knot_y[6];
			} else {
				int32_t v = (int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, diff << 0xa, seg),
					dist) + 0x200) >> 0xa;
				y_out[i] = knot_y[6] - v;
			}
		} else if (x >= curve9[8]) {
			y_out[i] = knot_y[8];
		} else if (x >= curve9[7]) {
			int32_t y_hi = knot_y[8];
			int32_t y_lo = knot_y[7];
			int32_t diff = y_hi - y_lo;
			int32_t seg = (curve9[8] - curve9[7]) << 0xa;
			int32_t dist = (curve9[8] - x) << 0xa;
			if (diff < 0) {
				y_out[i] = ((int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, (y_lo - y_hi) << 0xa, seg),
					dist) + 0x200) >> 0xa) + knot_y[8];
			} else {
				int32_t v = (int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, diff << 0xa, seg),
					dist) + 0x200) >> 0xa;
				y_out[i] = knot_y[8] - v;
			}
		} else {
			/* x >= curve9[6] && x < curve9[7] */
			int32_t y_hi = knot_y[7];
			int32_t y_lo = knot_y[6];
			int32_t diff = y_hi - y_lo;
			int32_t seg = (curve9[7] - curve9[6]) << 0xa;
			int32_t dist = (curve9[7] - x) << 0xa;
			if (diff < 0) {
				y_out[i] = ((int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, (y_lo - y_hi) << 0xa, seg),
					dist) + 0x200) >> 0xa) + knot_y[7];
			} else {
				int32_t v = (int32_t)(fix_point_mult2_32(0xa,
					fix_point_div_32(0xa, diff << 0xa, seg),
					dist) + 0x200) >> 0xa;
				y_out[i] = knot_y[7] - v;
			}
		}
	}
}

/* OEM ADR subsection tables copied by Tiziano_adr_fpga from .rodata+0xf70/+0xf94
 * in the module (file offsets 0x6b200 and 0x6b224). */
static const uint32_t adr_const_table_6b200[9] = {
	0, 1250, 2500, 3750, 5000, 6250, 7500, 8750, 10000
};
static const uint32_t adr_const_table_6b224[9] = {
	0, 157, 350, 608, 1017, 1621, 2309, 3133, 4095
};

/* The three OEM ADR parameter blocks Tiziano_adr_fpga reads (tuning arrays adr_block_light, adr_light_end,
 * adr_map_mode or their _wdr twins, through adr_*_now); word order of the vendor module, field names ours.
 * Mode words: 0 keep, 1 from the statistics, 2 the fixed value, 3 blend of fixed and statistics (weight / 256). */
struct adr_block_light_par {		/* arg16, 15 words */
	int32_t ymean_mode;		/* [0x0] mean luma: 0 keep, 1 histogram mean, 2 map_mode ymean_fix, 3 blend */
	int32_t sigma_mode;		/* [0x1] bright sigma: 0 keep, 1 (ymean - min block mean) / 2, 2 fix, 3 blend */
	int32_t ymean;			/* [0x2] mean luma (kept for mode 0) */
	int32_t sigma;			/* [0x3] bright sigma (kept for mode 0) */
	int32_t sigma_light;		/* [0x4] light sigma input: (x + 200) / 2 (mode 1) or x (mode 2) */
	int32_t res5;			/* [0x5] not read */
	int32_t light_level;		/* [0x6] light level of the global curve (bracket in the weight thresholds) */
	int32_t block_light_level;	/* [0x7] light level of the per-block curve */
	int32_t block_w;		/* [0x8] statistics block size */
	int32_t block_h;		/* [0x9] */
	int32_t knee_gap[4];		/* [0xa..0xd] minimum gaps of the per-block knee points */
	int32_t accum_mode;		/* [0xe] 1: add the corner / edge block adjustments */
};

struct adr_light_end_par {		/* arg15, 29 words; words 0xb..0xd and 0xf..0x11 are outputs */
	int32_t slope_limit[11];	/* [0x0..0xa] per knee point */
	int32_t hist_mean;		/* [0xb] out: mean of the first 48 block luma words / pixels per block */
	int32_t max_block;		/* [0xc] out: brightest block, mean * 1000 + index */
	int32_t min_block;		/* [0xd] out: darkest block, mean * 1000 + index */
	int32_t subsection;		/* [0xe] 1: OEM subsection curve path, else direct interpolation */
	int32_t ymean_out;		/* [0xf] out: mean luma used */
	int32_t sigma_out;		/* [0x10] out: bright sigma used */
	int32_t sigma_light_out;	/* [0x11] out: light sigma used */
	int32_t clamp_en;		/* [0x12] 1: clamp to the limits below, else to the fixed 20..4000 / 20..600 */
	int32_t ymean_min, ymean_max;	/* [0x13], [0x14] */
	int32_t sigma_min, sigma_max;	/* [0x15], [0x16] */
	int32_t sigma_light_min, sigma_light_max; /* [0x17], [0x18] */
	int32_t slope_limit_en;		/* [0x19] 1: limit the curve slopes by slope_limit */
	int32_t blend_sel;		/* [0x1a] subsection_map blend mode */
	int32_t res1b;			/* [0x1b] not read */
	int32_t weight_offset;		/* [0x1c] added to the spatial weight (Q16 offset) */
};

struct adr_map_mode_par {		/* arg14, 11 words */
	int32_t ymean_fix, ymean_wt;	/* [0x0], [0x1] fixed mean luma, its blend weight / 256 */
	int32_t sigma_fix, sigma_wt;	/* [0x2], [0x3] */
	int32_t sigma_light_mode;	/* [0x4] 0 keep, 1 (sigma_light + 200) / 2, 2 sigma_light, 3 blend */
	int32_t sigma_light_fix, sigma_light_wt; /* [0x5], [0x6] */
	int32_t final_blend_en;		/* [0x7] 1: blend the curve result towards the histogram value below */
	int32_t final_blend_lo, final_blend_hi; /* [0x8], [0x9] blend range */
	int32_t final_blend_hist_idx;	/* [0xa] index into the normalised cumulative histogram */
};
_Static_assert(sizeof(struct adr_block_light_par) == 15 * 4, "adr_block_light: 15 words");
_Static_assert(sizeof(struct adr_light_end_par) == 29 * 4, "adr_light_end: 29 words");
_Static_assert(sizeof(struct adr_map_mode_par) == 11 * 4, "adr_map_mode: 11 words");

/* Tiziano_adr_fpga - ADR tone-mapping curve generator
 * OEM: function at 0x1c49c. Computes map_kneepoint_y from histogram data,
 * block statistics, and all the interpolated parameters.
 *
 * Args (mapped from the caller tiziano_adr_algorithm):
 *   arg1  = ctc_kneepoint_x[9]        (TizianoAdrFpgaStructMe)
 *   arg2  = ctc_kneepoint_y[8] + data_9f0cc tail (data_c03cc)
 *   arg3  = min_kneepoint_x[11]       (data_c03d0)
 *   arg4  = min_kneepoint_y[10] + data_9f0a8 tail (data_c03d4)
 *   arg5  = map_kneepoint_x[11]       (data_c03d8)
 *   arg6  = map_kneepoint_y[264]      (data_c03dc) — output: 24 blocks x 11
 *   arg7  = adr_hist[512]             (data_c03e0)
 *   arg8  = adr_block_y[192]          (data_c03e4)
 *   arg9  = adr_block_hist[720]       (data_c03e8)
 *   arg10 = adr_tm_base_lut[9]        (data_c03ec)
 *   arg11 = param_adr_gam_x[0x102]    (data_c03f0) — int16_t*
 *   arg12 = param_adr_gam_y_def[0x102](data_c03f4) — int16_t*
 *   arg13 = adr_ctc_map2cut_y_now[9]  (data_c03f8)
 *   arg14 = adr_map_mode_now[]        (data_c03fc)
 *   arg15 = adr_light_end_now[]       (data_c0400)
 *   arg16 = adr_block_light_now[]     (data_c0404)
 */
static int Tiziano_adr_fpga(void *ctc_x_p, uint32_t *ctc_y_p, uint32_t *min_x_p,
			     uint32_t *min_y_p, uint32_t *map_x_p, uint32_t *map_y_p,
			     uint32_t *hist_p, uint32_t *block_y_p, uint32_t *block_hist_p,
			     uint32_t *tm_base_p, uint8_t *gam_x_p, uint8_t *gam_y_p,
			     uint32_t *map2cut_p, uint32_t *map_mode_p,
			     uint32_t *light_end_p, uint32_t *block_light_p)
{
	int32_t *ctc_x = (int32_t *)ctc_x_p;
	int32_t *ctc_y = (int32_t *)ctc_y_p;
	int32_t *min_knee_x = (int32_t *)min_x_p;  /* min_kneepoint_x */
	int32_t *min_knee_y = (int32_t *)min_y_p;  /* min_kneepoint_y */
	int32_t *map_knee_x = (int32_t *)map_x_p;  /* map_kneepoint_x */
	int32_t *map_knee_y = (int32_t *)map_y_p;  /* map_kneepoint_y output */
	int32_t *hist_in = (int32_t *)hist_p;
	int32_t *block_y_in = (int32_t *)block_y_p;
	int32_t *tm_base = (int32_t *)tm_base_p;
	int32_t *map2cut_y = (int32_t *)map2cut_p;
	const struct adr_map_mode_par *mm = (const struct adr_map_mode_par *)map_mode_p;
	struct adr_light_end_par *le = (struct adr_light_end_par *)light_end_p;
	const struct adr_block_light_par *bl = (const struct adr_block_light_par *)block_light_p;

	/* Local variables matching OEM register/stack assignments */
	int32_t log2e_q16;     /* scaling constant from fix_point_div_32 */
	int32_t ymean_mode;     /* mean Y mode */
	int32_t knee_gap0;     /* kneepoint gap[0] */
	int32_t sigma_mode;     /* contrast mode */
	int32_t ymean_cur;  /* mean_y / contrast param */
	int32_t knee_gap1;     /* kneepoint gap[1] */
	int32_t sigma_bright;  /* sigma_bright initial */
	int32_t sigma_light_in;     /* sigma param */
	int32_t knee_gap2;     /* kneepoint gap[2] */
	int32_t block_light_level;     /* light level ($block_light_level, used in Path A second search) */
	int32_t knee_gap3;     /* kneepoint gap[3] */
	int32_t light_level;       /* current light level for Path A first search */
	int32_t block_w;    /* block size W */
	int32_t block_h;   /* block size H */
	int32_t accum_mode;       /* accumulate mode flag */
	int32_t clamp_en;     /* clamp control flag */
	int32_t ymean_min, ymean_max; /* clamp limits */
	int32_t sigma_min, sigma_max; /* sigma clamp limits */
	int32_t sigma_light_min, sigma_light_max; /* sigma_light clamp limits */
	int32_t slope_limit_en;    /* slope limiting enable */
	int32_t weight_offset;    /* spatial weight scale */
	int32_t subsection_path;     /* path select (!=1=direct, 1=subsection path) */
	int32_t blend_sel;       /* blend mode for subsection */

	/* map_mode fields */
	int32_t ymean_fix, ymean_wt, sigma_fix, sigma_wt, sigma_light_mode;
	int32_t sigma_light_cur;  
	int32_t sigma_light_wt, final_blend_en, final_blend_lo, final_blend_hi;
	int32_t final_blend_idx;      

	/* Slope limit table (light_end words 0..10) */
	int32_t slope_limits[11];

	/* Light level thresholds (8 entries) */
	int32_t weight_thresh[8] = { 0, 0x1e, 0x28, 0x32, 0x3c, 0x46, 0x50, 0x64 };

	/* x_knot: working curve, blk_curve_a: per-block curve, knee_interp: spatial curve */
	int32_t x_knot[9], blk_curve_a[9], knee_interp[9];
	int32_t min_curve11[11];
	int32_t ctc_curve9[9];

	/* 8 light levels x 9 kneepoints = 72 entries */
	int32_t knee_tab[72];

	/* 9-entry monotonic curve for per-block processing */
	int32_t blk_curve_b[9];

	int32_t block_pixels;     /* total pixel count per block */
	int32_t hist_mean;      /* histogram sum / pixel count */
	int32_t min_block_mean; /* min block mean Y */
	int32_t ymean_eff, sigma_bright_eff, sigma_light_eff;

	int i, j, k;
	int result = 1;

	/* === Setup: compute scaling constant === */
	log2e_q16 = fix_point_div_32(0x10, 0x385b0000, 0x27100000);

	/* === Read block_light_p parameters === */
	ymean_mode   = bl->ymean_mode;    /* mean Y mode */
	knee_gap0   = bl->knee_gap[0];  /* kneepoint gap[0] */
	sigma_mode   = bl->sigma_mode;    /* contrast mode */
	ymean_cur = bl->ymean;   /* mean Y / contrast value */
	knee_gap1   = bl->knee_gap[1];  /* kneepoint gap[1] */
	sigma_bright = bl->sigma;   /* sigma_bright */
	sigma_light_in   = bl->sigma_light;    /* sigma param */
	knee_gap2   = bl->knee_gap[2];  /* kneepoint gap[2] */
	block_light_level   = bl->block_light_level;    /* light level for per-block curve */
	knee_gap3   = bl->knee_gap[3];  /* kneepoint gap[3] */
	light_level     = bl->light_level;    /* light level for global curve */
	block_h = bl->block_h;    /* block H */
	block_w  = bl->block_w;    /* block W */
	accum_mode     = bl->accum_mode;  /* accumulate mode */

	/* === Read light_end_p parameters === */
	for (i = 0; i < 11; i++)
		slope_limits[i] = le->slope_limit[i];

	clamp_en   = le->clamp_en;
	ymean_min   = le->ymean_min;
	ymean_max   = le->ymean_max;
	sigma_min   = le->sigma_min;
	sigma_max   = le->sigma_max;
	sigma_light_min  = le->sigma_light_min;
	sigma_light_max  = le->sigma_light_max;
	slope_limit_en  = le->slope_limit_en;
	weight_offset  = le->weight_offset;
	subsection_path   = le->subsection;
	blend_sel     = le->blend_sel;

	/* === Read map_mode_p parameters === */
	ymean_fix  = mm->ymean_fix;
	ymean_wt  = mm->ymean_wt;
	sigma_fix  = mm->sigma_fix;
	sigma_wt  = mm->sigma_wt;
	sigma_light_mode  = mm->sigma_light_mode;
	sigma_light_cur = mm->sigma_light_fix;
	sigma_light_wt  = mm->sigma_light_wt;
	final_blend_en  = mm->final_blend_en;
	final_blend_lo  = mm->final_blend_lo;
	final_blend_hi  = mm->final_blend_hi;
	final_blend_idx  = mm->final_blend_hist_idx;

	/* === Initialize 3 working copies of tm_base_p base LUT === */
	for (i = 0; i < 9; i++) {
		int32_t val = tm_base[i];
		x_knot[i] = val;
		blk_curve_a[i] = val;
		knee_interp[i] = val;
	}

	/* === Compute pixel count per block === */
	block_pixels = (int32_t)block_w * block_h / 4;
	if (block_pixels < 0x1400)
		block_pixels = 0x1400;

	/* === Sum first 48 entries of block_y_p, compute mean === */
	{
		int32_t sum = 0;
		for (i = 0; i < 0x30; i++)
			sum += block_y_in[i];
		hist_mean = sum / block_pixels;
	}

	/* === Build cumulative histogram in adr_hist_512 === */
	{
		int32_t cum = 0;
		for (i = 0; i < 512; i++) {
			cum += hist_in[i];
			if (cum >= block_pixels)
				cum = block_pixels;
			adr_hist_512[i] = cum;
		}
	}

	/* === Store histogram metric === */
	le->hist_mean = hist_mean;

	/* === Normalize histogram into data_980b0 === */
	{
		int32_t denom = block_pixels >> 8;
		for (i = 0; i < 512; i++) {
			int32_t num = ((int32_t)adr_hist_512[i]) << 8;
			data_980b0[i] = (num / denom) * 0x2710 / 0x10000;
		}
	}

	/* === Extract block histogram data from block_hist_p === */
	/* block_hist_p layout: starts at offset 0x78 bytes (30 words).
	 * For each of 6 rows (i_4 from 0 to 0x1e0 step 0x50=80):
	 *   Inner loop j=1..4: reads 5 values per iteration from block_hist_p
	 *   Each row produces 20 histogram entries in adr_block_hist_120 */
	{
		uint8_t *hist_row = (uint8_t *)block_hist_p + 0x78;
		for (i = 0; i < 6; i++) {
			uint32_t *src = (uint32_t *)hist_row;
			int32_t *dst = (int32_t *)&adr_block_hist_120[i * 20];

			/* OEM HLIL:
			 *   dst[0] = *(src + 0x14)
			 *   dst[1] = *(src + 0x18)
			 *   dst[2] = *(src + 0x1c)
			 *   src += 0x14
			 *   dst[3] = *(src + 0x0c)
			 *   dst[4] = *(src + 0x10)
			 * repeated 4 times per row. */
			for (j = 0; j < 4; j++) {
				dst[0] = src[5];
				dst[1] = src[6];
				dst[2] = src[7];
				src += 5;
				dst[3] = src[3];
				dst[4] = src[4];
				dst += 5;
			}
			hist_row += 0x78;
		}
	}

	/* === Extract per-block Y values from block_y_p into adr_block_y_24 === */
	{
		uint32_t *src = &block_y_p[6];
		for (i = 0; i < 6; i++) {
			for (j = 0; j < 4; j++)
				adr_block_y_24[i * 4 + j] = src[j + 1];
			src += 6;
		}
	}

	/* === Accumulate mode (accum_mode == 1): add corner/edge adjustments === */
	/* block_y_in is the 8 x 6 statistics grid; the 6 x 4 ADR blocks are its inner rows 1..6, columns 1..4.
	 * Accumulate mode adds each border block to its nearest ADR block (corners take three). */
#define ADR_BY(r, c) block_y_in[(r) * 6 + (c)]
	if (accum_mode == 1) {
		adr_block_y_24[0] += ADR_BY(0, 0) + ADR_BY(0, 1) + ADR_BY(1, 0);
		adr_block_y_24[1] += ADR_BY(0, 2);
		adr_block_y_24[2] += ADR_BY(0, 3);
		adr_block_y_24[3] += ADR_BY(0, 4) + ADR_BY(0, 5) + ADR_BY(1, 5);
		adr_block_y_24[4] += ADR_BY(2, 0);
		adr_block_y_24[7] += ADR_BY(2, 5);
		adr_block_y_24[8] += ADR_BY(3, 0);
		adr_block_y_24[11] += ADR_BY(3, 5);
		adr_block_y_24[12] += ADR_BY(4, 0);
		adr_block_y_24[15] += ADR_BY(4, 5);
		adr_block_y_24[16] += ADR_BY(5, 0);
		adr_block_y_24[19] += ADR_BY(5, 5);
		adr_block_y_24[20] += ADR_BY(6, 0) + ADR_BY(7, 0) + ADR_BY(7, 1);
		adr_block_y_24[21] += ADR_BY(7, 2);
		adr_block_y_24[22] += ADR_BY(7, 3);
		adr_block_y_24[23] += ADR_BY(6, 5) + ADR_BY(7, 4) + ADR_BY(7, 5);
	}
#undef ADR_BY

	/* === Compute per-block mean luminance === */
	{
		int32_t max_y = 0, min_y = 0xfff;
		int max_idx = 0, min_idx = 0;
		int32_t div = block_pixels / 0x18;

		for (i = 0; i < 24; i++) {
			int32_t mean = (int32_t)adr_block_y_24[i] / div;
			block_mean_y[i] = mean;
			if (mean > max_y) {
				max_y = mean;
				max_idx = i;
			}
			if (mean < min_y) {
				min_y = mean;
				min_idx = i;
			}
		}
		min_block_mean = min_y;
		le->max_block = max_y * 0x3e8 + max_idx;
		le->min_block = min_y * 0x3e8 + min_idx;
	}

	/* === Compute 8x9 kneepoint table (knee_tab) ===
	 * For each of 8 light levels, call subsection() to compute 9 kneepoints.
	 * OEM: calls (&data_20000 - 0x428c) = subsection at 0x1bd74 */
	for (i = 0; i < 8; i++) {
		int32_t result[9];
		subsection(result, weight_thresh[i],
			   (int16_t *)gam_x_p, (int16_t *)gam_y_p,
			   (int32_t *)data_980b0, 8, 0xa, 0x10, blend_sel);
		for (j = 0; j < 9; j++)
			knee_tab[i * 9 + j] = result[j];
	}

	/* === Main curve computation — two paths based on subsection_path === */
	if (subsection_path != 1) {
		/* ====== Path B (subsection_path != 1): Direct interpolation ======
		 * Search weight_thresh[0..7] for the bracket containing light_level,
		 * then interpolate or copy the 9-entry curve. */
		int found = 0;
		int idx;
		int32_t knot0;

		for (idx = 0; idx < 8; idx++) {
			int32_t thresh = weight_thresh[idx];
			int32_t base = idx * 9;

			if (light_level == thresh) {
				/* Exact match: copy directly */
				for (k = 0; k < 9; k++)
					x_knot[k] = knee_tab[base + k];
				knot0 = x_knot[0];
				found = 1;
				break;
			}
			if (light_level < thresh) {
				if (idx != 0) {
					/* Interpolate between idx-1 and idx */
					int32_t ev_lo = weight_thresh[idx - 1];
					int32_t ev_hi = thresh;
					/* OEM EXACT: only entries 1..4 come from the light-level table
					 * in the interpolated case. Entry 0 and entries 5..8 stay on the
					 * tm_base_p-derived base curve initialized at function entry. */
					x_knot[1] = interpolate_adr_x8_y12(ev_lo, ev_hi,
						knee_tab[(idx - 1) * 9 + 1],
						knee_tab[base + 1], light_level);
					x_knot[2] = interpolate_adr_x8_y12(ev_lo, ev_hi,
						knee_tab[(idx - 1) * 9 + 2],
						knee_tab[base + 2], light_level);
					x_knot[3] = interpolate_adr_x8_y12(ev_lo, ev_hi,
						knee_tab[(idx - 1) * 9 + 3],
						knee_tab[base + 3], light_level);
					x_knot[4] = interpolate_adr_x8_y12(ev_lo, ev_hi,
						knee_tab[(idx - 1) * 9 + 4],
						knee_tab[base + 4], light_level);
				} else {
					/* Below first level: use first entry */
					for (k = 0; k < 9; k++)
						x_knot[k] = knee_tab[k];
				}
				knot0 = x_knot[0];
				found = 1;
				break;
			}
		}
		if (!found) {
			/* Above all levels: use last entry (level 7) */
			for (k = 0; k < 9; k++)
				x_knot[k] = knee_tab[7 * 9 + k];
			knot0 = x_knot[0];
		}

		/* === Monotonicity enforcement on x_knot === */
		if (knot0 <= 0)
			x_knot[0] = 0;
		{
			int32_t prev = x_knot[0];
			for (k = 1; k < 9; k++) {
				if (prev < x_knot[k]) {
					prev = x_knot[k];
				} else {
					x_knot[k] = prev + 1;
					prev = x_knot[k];
				}
			}
		}

		/* === Compute global output curve (min_y_p) === */
		adr_compute_output_curve(x_knot, tm_base, min_knee_x, min_curve11);
		adr_store_min_curve11(min_curve11, min_knee_y);

		/* === Per-block curve: find bracket for block_light_level in weight_thresh ===
		 * Then compute blk_curve_a (9-entry curve for per-block weighting) */
		{
			int blk_found = 0;
			int blk_idx = 0;

			for (blk_idx = 0; blk_idx < 8; blk_idx++) {
				int32_t thresh = weight_thresh[blk_idx];

				if (block_light_level == thresh) {
					int32_t base = blk_idx * 9;
					for (k = 0; k < 9; k++)
						blk_curve_a[k] = knee_tab[base + k];
					blk_found = 1;
					break;
				}
				if (block_light_level < thresh) {
					if (blk_idx != 0) {
						int32_t base = blk_idx * 9;
						int32_t ev_lo = weight_thresh[blk_idx - 1];
						int32_t ev_hi = thresh;
						int32_t seg_range = (ev_hi - ev_lo) << 0xa;
						int32_t seg_pos = (block_light_level - ev_lo) << 0xa;

						/* OEM EXACT: Only interpolate entries 1..4.
						 * Entries 0 and 5-8 retain their tm_base_p init values
						 * (set at the top of the function), NOT from knee_tab. */
						for (k = 1; k <= 4; k++) {
							int32_t val_hi = knee_tab[base + k];
							int32_t val_lo = knee_tab[base - 9 + k];
							int32_t diff, interp;
							int sign;
							if (val_lo >= val_hi) {
								diff = val_lo - val_hi;
								sign = 0;
							} else {
								diff = val_hi - val_lo;
								sign = 1;
							}
							interp = (int32_t)(fix_point_mult2_32(0xa,
								fix_point_div_32(0xa,
									diff << 0xa, seg_range),
								seg_pos) + 0x200) >> 0xa;
							blk_curve_a[k] = sign ? val_lo + interp : val_lo - interp;
						}
					} else {
						for (k = 0; k < 9; k++)
							blk_curve_a[k] = knee_tab[k];
					}
					blk_found = 1;
					break;
				}
			}
			if (!blk_found) {
				for (k = 0; k < 9; k++)
					blk_curve_a[k] = knee_tab[7 * 9 + k];
			}
		}

		/* Monotonicity on blk_curve_a, min 1 for entry[1] */
		if (blk_curve_a[1] < 2)
			blk_curve_a[1] = 1;
		/* Copy to blk_curve_b with monotonicity enforcement */
		{
			int32_t prev = blk_curve_a[0];
			blk_curve_b[0] = prev;
			for (k = 1; k < 9; k++) {
				if (k < 8 && prev >= blk_curve_a[k]) {
					blk_curve_a[k] = prev + 1;
				}
				blk_curve_b[k] = blk_curve_a[k];
				prev = blk_curve_a[k];
			}
		}

		/* === Per-block 9-point interpolation === */
		adr_interp_9pt(ctc_x, ctc_y, map2cut_y, blk_curve_b, 8);
	} else {
		/* ====== Path A (subsection_path == 1): OEM subsection path ====== */
		uint32_t subsection_up_curve[9];
		uint32_t blended_curve[9];

		subsection_up(subsection_up_curve, adr_const_table_6b200,
			      data_980b0, 8);
		subsection_light(subsection_up_curve, adr_const_table_6b224,
				 block_light_level * 10, blended_curve);

		for (k = 0; k < 9; k++)
			x_knot[k] = blended_curve[k];

		if (x_knot[0] <= 0)
			x_knot[0] = 0;
		for (k = 1; k < 9; k++) {
			if (x_knot[k - 1] >= x_knot[k])
				x_knot[k] = x_knot[k - 1] + 1;
		}

		adr_compute_output_curve(x_knot, tm_base, min_knee_x, min_curve11);
		adr_store_min_curve11(min_curve11, min_knee_y);

		subsection_light(subsection_up_curve, adr_const_table_6b224,
				 0, (uint32_t *)blk_curve_a);
		for (k = 0; k < 9; k++)
			blk_curve_b[k] = blk_curve_a[k];

		/* OEM special-case: x < curve[0] holds map2cut_p[0] instead of scaling down. */
		adr_interp_9pt(ctc_x, ctc_curve9, map2cut_y, blk_curve_b, 9);
		for (k = 0; k < 9; k++) {
			if (ctc_x[k] < blk_curve_b[0])
				ctc_curve9[k] = map2cut_y[0];
		}
		adr_store_ctc_curve9(ctc_curve9, ctc_y);
	}

	{
		static int adr_curve_log;

		if (adr_curve_log < 3 || (adr_curve_log % 300) == 0) {
			pr_info("ADR_X_CTC[%d]: %d,%d,%d,%d,%d,%d,%d,%d,%d\n",
				adr_curve_log,
				ctc_x[0], ctc_x[1], ctc_x[2], ctc_x[3], ctc_x[4],
				ctc_x[5], ctc_x[6], ctc_x[7], ctc_x[8]);
			pr_info("ADR_CTCSRC[%d]: %d,%d,%d,%d,%d,%d,%d,%d,%d\n",
				adr_curve_log,
				map2cut_y[0], map2cut_y[1], map2cut_y[2], map2cut_y[3], map2cut_y[4],
				map2cut_y[5], map2cut_y[6], map2cut_y[7], map2cut_y[8]);
			pr_info("ADR_CTCY[%d]: %d,%d,%d,%d,%d,%d,%d,%d last=%u\n",
				adr_curve_log,
				ctc_y[0], ctc_y[1], ctc_y[2], ctc_y[3],
				ctc_y[4], ctc_y[5], ctc_y[6], ctc_y[7], data_9f0cc);
			pr_info("ADR_CURVE_BASE[%d]: %d,%d,%d,%d,%d,%d,%d,%d,%d\n",
				adr_curve_log,
				tm_base[0], tm_base[1], tm_base[2], tm_base[3], tm_base[4],
				tm_base[5], tm_base[6], tm_base[7], tm_base[8]);
			pr_info("ADR_CURVE_G9[%d]: %d,%d,%d,%d,%d,%d,%d,%d,%d\n",
				adr_curve_log,
				x_knot[0], x_knot[1], x_knot[2], x_knot[3], x_knot[4],
				x_knot[5], x_knot[6], x_knot[7], x_knot[8]);
			pr_info("ADR_CURVE_OUT11[%d]: %d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
				adr_curve_log,
				min_knee_y[0], min_knee_y[1], min_knee_y[2], min_knee_y[3], min_knee_y[4],
				min_knee_y[5], min_knee_y[6], min_knee_y[7], min_knee_y[8], min_knee_y[9],
				data_9f0a8);
			pr_info("ADR_CURVE_BLK9[%d]: %d,%d,%d,%d,%d,%d,%d,%d,%d\n",
				adr_curve_log,
				blk_curve_b[0], blk_curve_b[1], blk_curve_b[2], blk_curve_b[3], blk_curve_b[4],
				blk_curve_b[5], blk_curve_b[6], blk_curve_b[7], blk_curve_b[8]);
		}
		adr_curve_log++;
	}

	/* === Mean Y / contrast parameter computation (OEM: $v0_171 switch) ===
	 * Based on ymean_mode (block_light_p[0]):
	 *   0: no change to ymean_cur
	 *   1: ymean_cur = hist_mean (histogram mean)
	 *   2: ymean_cur = ymean_fix (map_mode_p[0])
	 *   3: ymean_cur = blend(ymean_fix, hist_mean, ymean_wt)
	 * The three mode-3 blends are signed like the stock (0x1d7b0: mult, madd, div): a weight above
	 * 256 makes the second factor negative.  The products wrap in 32 bits, the quotient is signed. */
	switch (ymean_mode) {
	case 1:
		ymean_cur = hist_mean;
		break;
	case 2:
		ymean_cur = ymean_fix;
		break;
	case 3: {
		uint32_t blend = (uint32_t)ymean_fix * (uint32_t)ymean_wt +
				 (uint32_t)(0x100 - ymean_wt) * (uint32_t)hist_mean;
		ymean_cur = (int32_t)blend / 0x100;
		break;
	}
	default:
		break;
	}

	/* === Contrast/sigma parameter computation ===
	 * Complex multi-mode logic for ymean_eff, sigma_bright_eff, sigma_light_eff
	 * Based on clamp_en (clamp flag), sigma_mode (contrast mode), sigma_light_mode (sigma mode) */
	if (clamp_en != 1) {
		/* Non-clamped path */
		if (ymean_cur < 0x14)
			ymean_eff = 0x14;
		else if (ymean_cur >= 0xfa1)
			ymean_eff = 0xfa0;
		else
			ymean_eff = ymean_cur;

		/* Sigma bright computation based on sigma_mode */
		if (sigma_mode == 0) {
			/* No override, use sigma_bright as-is */
		} else if (sigma_mode == 1) {
			sigma_bright = (ymean_eff - min_block_mean) / 2;
		} else if (sigma_mode == 2) {
			sigma_bright = sigma_fix;
		} else if (sigma_mode == 3) {
			uint32_t blend = (uint32_t)sigma_fix * (uint32_t)sigma_wt +
					 (uint32_t)((ymean_eff - min_block_mean) / 2) *
					 (uint32_t)(0x100 - sigma_wt);
			sigma_bright = (int32_t)blend / 0x100;
		}

		/* Clamp sigma_bright */
		if (sigma_bright < 0x14)
			sigma_bright_eff = 0x14;
		else if (sigma_bright >= 0x259)
			sigma_bright_eff = 0x258;
		else
			sigma_bright_eff = sigma_bright;

		/* Sigma light computation based on sigma_light_mode */
		if (sigma_light_mode == 1) {
			sigma_light_cur = (sigma_light_in + 200) / 2;
		} else if (sigma_light_mode == 2) {
			sigma_light_cur = sigma_light_in;
		} else if (sigma_light_mode == 3) {
			uint32_t blend = (uint32_t)sigma_light_cur * (uint32_t)sigma_light_wt +
					 (uint32_t)((sigma_light_in + 200) / 2) *
					 (uint32_t)(0x100 - sigma_light_wt);
			sigma_light_cur = (int32_t)blend / 0x100;
		}

		/* Clamp the light sigma */
		if (sigma_light_cur < 0x14)
			sigma_light_eff = 0x14;
		else if (sigma_light_cur >= 0x259)
			sigma_light_eff = 0x258;
		else
			sigma_light_eff = sigma_light_cur;
	} else {
		/* Clamped path (clamp_en == 1) */
		int32_t clamped = ymean_cur;
		if (clamped < ymean_min)
			clamped = ymean_min;
		if (clamped < ymean_max)
			; /* keep clamped */
		else
			clamped = ymean_max;
		ymean_eff = clamped;

		/* Sigma bright with clamp */
		if (sigma_mode != 0) {
			if (sigma_mode == 1) {
				sigma_bright = (ymean_eff - min_block_mean) / 2;
			} else if (sigma_mode == 2) {
				sigma_bright = sigma_fix;
			} else if (sigma_mode == 3) {
				uint32_t blend = (uint32_t)sigma_fix * (uint32_t)sigma_wt +
						 (uint32_t)((ymean_eff - min_block_mean) / 2) *
						 (uint32_t)(0x100 - sigma_wt);
				sigma_bright = (int32_t)blend / 0x100;
			}
		}
		{
			int32_t sc = sigma_bright;
			if (sc < sigma_min) sc = sigma_min;
			if (sc < sigma_max) ; else sc = sigma_max;
			sigma_bright_eff = sc;
		}

		/* Sigma light with clamp */
		if (sigma_light_mode != 0) {
			if (sigma_light_mode == 1)
				sigma_light_cur = (sigma_light_in + 200) / 2;
			else if (sigma_light_mode == 2)
				sigma_light_cur = sigma_light_in;
			else if (sigma_light_mode == 3) {
				uint32_t blend = (uint32_t)sigma_light_cur * (uint32_t)sigma_light_wt +
						 (uint32_t)((sigma_light_in + 200) / 2) *
						 (uint32_t)(0x100 - sigma_light_wt);
				sigma_light_cur = (int32_t)blend / 0x100;
			}
		}
		{
			int32_t lc = sigma_light_cur;
			if (lc < sigma_light_min) lc = sigma_light_min;
			if (lc < sigma_light_max) ; else lc = sigma_light_max;
			sigma_light_eff = lc;
		}
	}

	/* Store computed parameters back to light_end */
	le->ymean_out = ymean_eff;
	le->sigma_out = sigma_bright_eff;
	le->sigma_light_out = sigma_light_eff;

	/* === Gaussian spatial weighting: per-block output curves ===
	 * For each of 24 blocks, compute spatial weight based on distance
	 * from the block's mean_y to ymean_eff, then use tisp_math_exp2
	 * to generate a Gaussian weight. Blend between per-block and global curves. */
	{
		int32_t *out_base = map_knee_y;  /* output: 24 blocks x 11 entries */
		int32_t *out_ptr = out_base;
		int32_t weight_offset_q16 = weight_offset << 0x10;
		int32_t *bmy_ptr = (int32_t *)block_mean_y;
		int32_t mapped_weight_grid[24] = {0};
		int32_t max_sq = 0x3ffffc;

		{
			static int adr_wt_log;
			if (adr_wt_log < 5 || (adr_wt_log % 300) == 0) {
				pr_info("ADR_WT[%d]: weight_offset=%d log2e_q16=%d ymean_eff=%d sigma_bright_eff=%d sigma_light_eff=%d weight_offset_q16=0x%x subsection_path=%d block_light_level=%d light_level=%d\n",
					adr_wt_log, weight_offset, log2e_q16, ymean_eff, sigma_bright_eff, sigma_light_eff, weight_offset_q16, subsection_path, block_light_level, light_level);
			}
			adr_wt_log++;
		}

		for (i = 0; i < 24; i++) {
			int32_t bmy = *bmy_ptr;
			int32_t weight;

			/* Ensure minimum block_mean_y of 1 */
			if (bmy < 2) {
				bmy = 1;
				block_mean_y[i] = 1;
			}

			/* Compute Gaussian weight based on distance to ymean_eff */
			if (ymean_eff >= bmy) {
				int32_t d = ymean_eff - bmy;
				int32_t d_sq = d * d;
				int32_t sigma_sq;
				int32_t exp_arg, exp_val;

				if (d_sq >= 0x3ffffd)
					d_sq = max_sq;

				sigma_sq = ((sigma_bright_eff << 1) * sigma_bright_eff) << 0xa;
				exp_arg = fix_point_div_32(0xa, d_sq << 0xa, sigma_sq);
				exp_val = fix_point_mult2_32(0x10, exp_arg << 6, log2e_q16);
				if (exp_val >= 0xf0000)
					exp_val = 0xeffff;

				/* signed >> 16 like the stock (0x1dc20 subu, 0x1dc24 sra): the quotient exceeds the
				 * offset when the exponent wrapped (sigma of 1..3) */
				weight = ((int32_t)(weight_offset_q16 - fix_point_div_32(0x10, weight_offset_q16,
					tisp_math_exp2(exp_val, 0x10, 0x10))) >> 0x10) + weight_offset;
			} else {
				int32_t d = bmy - ymean_eff;
				int32_t d_sq = d * d;
				int32_t sigma_sq;
				int32_t exp_arg, exp_val;

				if (d_sq >= 0x3ffffd)
					d_sq = max_sq;

				sigma_sq = ((sigma_light_eff << 1) * sigma_light_eff) << 0xa;
				exp_arg = fix_point_div_32(0xa, d_sq << 0xa, sigma_sq);
				exp_val = fix_point_mult2_32(0x10, exp_arg << 6, log2e_q16);
				if (exp_val >= 0xf0000)
					exp_val = 0xeffff;

				/* signed >> 16 like the stock (0x1db9c sra) */
				weight = (int32_t)fix_point_div_32(0x10, weight_offset_q16,
					tisp_math_exp2(exp_val, 0x10, 0x10)) >> 0x10;
			}

			/* Clamp weight to 0x2710 (10000) max */
			if (weight >= 0x2711)
				weight = 0x2710;

			/* Map weight through normalized histogram.
			 * OEM EXACT: uses fix_point_div_32, NOT mult.
			 * 0x19000 = 102400 = 100*1024. Division normalizes
			 * weight (0..10000) into an index for tone curve
			 * interpolation. Multiplication overflows → garbage. */
			{
				int32_t mapped_weight = (int32_t)(fix_point_div_32(0xa,
					weight << 0xa, 0x19000) + 0x200) >> 0xa;

				mapped_weight_grid[i] = mapped_weight;

				{
					static int adr_blk_log;
					if (adr_blk_log < 48) {
						pr_info("ADR_BLK[%d/%d]: bmy=%d wt=%d mw=%d\n",
							adr_blk_log / 24, i, bmy, weight, mapped_weight);
					}
					adr_blk_log++;
				}

				/* Find bracket in weight_thresh for mapped_weight, interpolate knee_interp */
				for (j = 0; j < 8; j++) {
					int32_t thresh = weight_thresh[j];
					if (mapped_weight == thresh) {
						int32_t base = j * 9;
						for (k = 0; k < 9; k++)
							knee_interp[k] = knee_tab[base + k];
						break;
					}
					if (mapped_weight < thresh) {
						if (j != 0) {
							int32_t base = j * 9;
							int32_t ev_lo = weight_thresh[j - 1];
							int32_t seg = (thresh - ev_lo) << 0xa;
							int32_t pos = (mapped_weight - ev_lo) << 0xa;
							/* OEM HLIL only rewrites kneepoints 1..4 in the
							 * interpolated spatial path. Entries 0 and 5..8
							 * retain the current working state. */
							for (k = 1; k <= 4; k++) {
								int32_t vhi = knee_tab[base + k];
								int32_t vlo = knee_tab[base - 9 + k];
								int32_t diff, interp;
								int sign;
								if (vlo >= vhi) {
									diff = vlo - vhi;
									sign = 0;
								} else {
									diff = vhi - vlo;
									sign = 1;
								}
								interp = (int32_t)(fix_point_mult2_32(0xa,
									fix_point_div_32(0xa,
										diff << 0xa, seg),
									pos) + 0x200) >> 0xa;
								knee_interp[k] = sign ? vlo + interp : vlo - interp;
							}
						} else {
							for (k = 0; k < 9; k++)
								knee_interp[k] = knee_tab[k];
						}
						break;
					}
				}
				/* No bracket (mapped weight above the last threshold; only with a negative weight,
				 * i.e. a wrapped exponent): the stock falls out of the loop (0x1dfa8) and keeps the
				 * nine knee points of the block before. */
			}

			/* Monotonicity on knee_interp */
			if (knee_interp[0] < 2)
				knee_interp[0] = 1;
			{
				int32_t prev = knee_interp[0];
				for (k = 1; k < 9; k++) {
					if (prev >= knee_interp[k]) {
						knee_interp[k] = prev + 1;
					}
					prev = knee_interp[k];
				}
			}

			/* Compute per-block output curve (11 entries) using 7-segment
			 * piecewise interpolation through knee_interp kneepoints */
			{
				int32_t knee0 = knee_interp[0];
				int32_t knee1 = knee_interp[1] - knee0;
				int32_t knee2_gap = knee_interp[2] - knee_interp[1];
				int32_t knee3_gap = knee_interp[3] - knee_interp[2];
				int32_t knee4_gap = knee_interp[4] - knee_interp[3];
				int32_t knee8 = knee_interp[8];
				int32_t y0 = tm_base[0];
				int32_t y_last = tm_base[8];
				int32_t gap0 = knee1;
				int32_t s4b, s2b, s3b, s1b;

				s4b = y0 + gap0;
				if (knee_gap0 < gap0)
					s4b = y0 + gap0;
				else
					s4b = y0 + knee_gap0;

				s2b = knee_gap1 + s4b;
				if (knee_gap1 < knee2_gap)
					s2b = s4b + knee2_gap;

				s3b = knee_gap2 + s2b;
				if (knee_gap2 < knee3_gap)
					s3b = s2b + knee3_gap;

				s1b = knee_gap3 + s3b;
				if (knee_gap3 < knee4_gap)
					s1b = s3b + knee4_gap;
				/* no 0xfff clamp here: vendor 0x1e000..0x1e0d8 (this block path) has none; only the
				 * tm-base curves (0x1cdb0, 0x1e658) clamp (openimp #563, oracle block adrfpga) */

				for (j = 0; j < 11; j++) {
					int32_t x = map_knee_x[j];
					int32_t out;

					if (x < knee0) {
						out = y0 - ((int32_t)(fix_point_mult2_32(0xa,
							fix_point_div_32(0xa,
								y0 << 0xa, knee0 << 0xa),
							(knee0 - x) << 0xa) + 0x200) >> 0xa);
					} else if (x < knee_interp[1]) {
						out = s4b - ((int32_t)(fix_point_mult2_32(0xa,
							fix_point_div_32(0xa,
								(s4b - y0) << 0xa,
								gap0 << 0xa),
							(knee_interp[1] - x) << 0xa) + 0x200) >> 0xa);
					} else if (x < knee_interp[2]) {
						out = s2b - ((int32_t)(fix_point_mult2_32(0xa,
							fix_point_div_32(0xa,
								(s2b - s4b) << 0xa,
								knee2_gap << 0xa),
							(knee_interp[2] - x) << 0xa) + 0x200) >> 0xa);
					} else if (x < knee_interp[3]) {
						out = s3b - ((int32_t)(fix_point_mult2_32(0xa,
							fix_point_div_32(0xa,
								(s3b - s2b) << 0xa,
								knee3_gap << 0xa),
							(knee_interp[3] - x) << 0xa) + 0x200) >> 0xa);
					} else if (x < knee_interp[4]) {
						out = s1b - ((int32_t)(fix_point_mult2_32(0xa,
							fix_point_div_32(0xa,
								(s1b - s3b) << 0xa,
								knee4_gap << 0xa),
							(knee_interp[4] - x) << 0xa) + 0x200) >> 0xa);
					} else if (x >= knee8) {
						out = y_last;
					} else {
						out = y_last - ((int32_t)(fix_point_mult2_32(0xa,
							fix_point_div_32(0xa,
								(y_last - s1b) << 0xa,
								(knee8 - knee_interp[4]) << 0xa),
							(knee8 - x) << 0xa) + 0x200) >> 0xa);
					}
					out_ptr[j] = out;
				}

				/* === Slope limiting (when slope_limit_en == 1) === */
				if (slope_limit_en == 1) {
					for (j = 0; j < 11; j++) {
						int32_t x_cur = map_knee_x[j];
						int32_t max_slope_val = slope_limits[j];

						if (j != 0) {
							int32_t x_prev = map_knee_x[j - 1];
							int32_t x_diff = x_cur - x_prev;
							int32_t y_prev = out_ptr[j - 1];
							int32_t y_cur = out_ptr[j];
							int32_t actual_slope;

							actual_slope = ((y_cur - y_prev) << 0x10) / x_diff;
							if (max_slope_val < actual_slope) {
								out_ptr[j] = (x_diff * max_slope_val + (y_prev << 0x10)) / 0x10000;
							}
						} else {
							int32_t actual_slope;

							actual_slope = (out_ptr[0] << 0x10) / x_cur;
							if (max_slope_val < actual_slope) {
								out_ptr[0] = x_cur * max_slope_val / 0x10000;
							}
						}
					}
				}

				if (i == 0) {
					static int adr_blk_curve_log;

					if (adr_blk_curve_log < 5 || (adr_blk_curve_log % 300) == 0) {
						pr_info("ADR_BLK9[%d]: %d,%d,%d,%d,%d,%d,%d,%d,%d\n",
							adr_blk_curve_log,
							knee_interp[0], knee_interp[1], knee_interp[2], knee_interp[3], knee_interp[4],
							knee_interp[5], knee_interp[6], knee_interp[7], knee_interp[8]);
						pr_info("ADR_BLKOUT11[%d]: %d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
							adr_blk_curve_log,
							out_ptr[0], out_ptr[1], out_ptr[2], out_ptr[3], out_ptr[4],
							out_ptr[5], out_ptr[6], out_ptr[7], out_ptr[8], out_ptr[9],
							out_ptr[10]);
					}
					adr_blk_curve_log++;
				}
			}

			bmy_ptr++;
			out_ptr += 11;
		}

		{
			static int adr_preblend_log;

			if (adr_preblend_log < 5 || (adr_preblend_log % 300) == 0) {
				int32_t hist_idx = final_blend_idx;
				int32_t hist_val = 0;

				if (hist_idx >= 0 && hist_idx < 512)
					hist_val = data_980b0[hist_idx];

				pr_info("ADR_BLEND[%d]: en=%d idx=%d hist=%d lo=%d hi=%d path=%d blend_sel=%d mean0=%d mean5=%d mean12=%d mean23=%d\n",
					adr_preblend_log, final_blend_en, hist_idx, hist_val, final_blend_lo, final_blend_hi,
					subsection_path, blend_sel, block_mean_y[0], block_mean_y[5],
					block_mean_y[12], block_mean_y[23]);
				adr_log_curve11("ADR_PRE11", adr_preblend_log, 0, (uint32_t *)&map_knee_y[0 * 11]);
				adr_log_curve11("ADR_PRE11", adr_preblend_log, 5, (uint32_t *)&map_knee_y[5 * 11]);
				adr_log_curve11("ADR_PRE11", adr_preblend_log, 12, (uint32_t *)&map_knee_y[12 * 11]);
				adr_log_curve11("ADR_PRE11", adr_preblend_log, 23, (uint32_t *)&map_knee_y[23 * 11]);
			}
			adr_preblend_log++;
		}

			/* === Final blending (when final_blend_en == 1) ===
			 * OEM exact: blend per-block Y curves toward map_knee_x, which is the
			 * shared map_kneepoint_x axis. This looks counterintuitive, but the
			 * decompiled OEM routine does in fact use map_x_p here, not min_knee_y. */
			if (final_blend_en == 1) {
				result = (int32_t)data_980b0[final_blend_idx];

				if (result >= final_blend_lo) {
					if (final_blend_hi >= result) {
						/* Blend proportionally. */
						int32_t blend_amt = result - final_blend_lo;
						int32_t blend_range = final_blend_hi - final_blend_lo;
						int32_t *blk_ptr = map_knee_y;

						for (i = 0; i < 24; i++) {
							for (j = 0; j < 11; j++) {
								int32_t blk_y = blk_ptr[j];
								int32_t glob_y = map_knee_x[j];
								int32_t diff_val = (blk_y - glob_y) * blend_amt;
								blk_ptr[j] = ((blk_y << 0xa) - ((diff_val << 0xa) / blend_range)) / 0x400;
							}
							blk_ptr += 11;
						}
					} else {
						/* Above threshold: OEM copies map_knee_x to all blocks and returns 0. */
						int32_t *blk_ptr = map_knee_y;

						result = 0;
						for (i = 0; i < 24; i++) {
							for (j = 0; j < 11; j++)
								blk_ptr[j] = map_knee_x[j];
							blk_ptr += 11;
						}
					}
				}
			}

		if (adr_grid_debug_budget > 0) {
			int32_t mean_grid[24];
			int32_t curve_p4[24];
			int32_t curve_p10[24];
			int log_idx = adr_grid_debug_budget;

			for (i = 0; i < 24; i++) {
				mean_grid[i] = (int32_t)block_mean_y[i];
				curve_p4[i] = map_knee_y[i * 11 + 4];
				curve_p10[i] = map_knee_y[i * 11 + 10];
			}

			adr_log_grid24("ADR_GRID_MEAN", log_idx, mean_grid);
			adr_log_grid24("ADR_GRID_MW", log_idx, mapped_weight_grid);
			adr_log_grid24("ADR_GRID_P4", log_idx, curve_p4);
			adr_log_grid24("ADR_GRID_P10", log_idx, curve_p10);
			adr_grid_debug_budget--;
		}
	}

	return result;
}

#endif /* TX_ISP_T31_ADRFPGA_H */
