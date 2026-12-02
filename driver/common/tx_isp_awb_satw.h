/* SPDX-License-Identifier: MIT */
/*
 * Shared AWB saturation weighting (openimp AWB study 2026-12-02, item C, #1133).
 *
 * The newer Ingenic AWB weighs coloured (saturated) zones down before the CT detection:
 *  - T32 tisp_awb_sat_weight (vendor tx-isp-t32.ko 0x3d6f4; our port t32_awb_sat_weight,
 *    driver/t32/tx_isp_t32_awb.h, oracle tests/t32_oracle t32_awbs_oracle): per zone
 *    p = R * gain_r >> sh, q = B * gain_b >> sh, lim = G; s = min(p, q, lim);
 *    weight = (s << sh) / max(p, q, lim)   (sat_mode 1)   or   (s << sh) / ((p + q + lim) / 3)   (else),
 *    weight 1 for zones with lim == 0, with ref <= sat_thr, or with s == 0.
 *  - T41 tisp_awb_ct_detect (our port t41_awb_detect, driver/t41/tx_isp_t41_awb_detect.h, phase
 *    "saturation scaling", p+0xd56 = 1 / 2): zone weight = fix_div(prec, fix_mul(prec, weight, sat), max_sat)
 *    when max_sat >= 2.
 * The tiziano-1 firmware (T21 / T23 / T31) has neither: a zone inside the mesh weight counts fully, however
 * saturated.  tx_isp_awb_satw_zone() is the T32 leaf on plain arrays (bit-exact, tests/awb_ext_host.c checks
 * it against t32_awb_sat_weight); tx_isp_awb_satw_scale() is the T41 normalisation (checked against the T41
 * fixed-point helpers).  The tiziano-1 adapter (tx_isp_awb_t1x.h) feeds the zone R/G and B/G ratios with
 * the gains in effect, so a grey zone at the current white balance gives full weight.
 */
#ifndef TX_ISP_AWB_SATW_H
#define TX_ISP_AWB_SATW_H

/* T32 DIVU as recovered: x / 0 = 0xffffffff */
static inline unsigned int tx_isp_awb_satw_div(unsigned int a, unsigned int b)
{
	return b ? a / b : 0xffffffffU;
}

/*
 * One zone of tisp_awb_sat_weight.  sat_mode 1 = min / max, any other = min / mean of three.
 * sat_thr: zones whose ref is not above it keep weight 1 (T32 par+4).
 */
static inline unsigned int tx_isp_awb_satw_zone(unsigned int sat_mode, unsigned int sh, unsigned int sat_thr,
						unsigned int a, unsigned int b, unsigned int lim, unsigned int ref,
						const unsigned int gain[2])
{
	unsigned int p, q, s, d;

	sh &= 31;
	if (!lim || !(sat_thr < ref))
		return 1;
	p = a * gain[0] >> sh;
	q = b * gain[1] >> sh;
	s = p < q ? p : q;
	if (s > lim)
		s = lim;
	if (!s)
		return 1;
	if (sat_mode == 1) {
		d = p < q ? q : p;
		if (d < lim)
			d = lim;
	} else {
		d = tx_isp_awb_satw_div(p + q + lim, 3);
	}
	return tx_isp_awb_satw_div(s << sh, d);
}

/* fix_point_mult2_32 / fix_point_div_32 (same arithmetic as tx_isp_awb_gw_mul / _div, kept local so this
 * header stands alone) */
static inline unsigned int tx_isp_awb_satw_fmul(unsigned int s, unsigned int a, unsigned int b)
{
	unsigned int m = s ? (1U << s) - 1 : ~0U;

	return (a & m) * (b >> s) + (a >> s) * (b & m) + ((a >> s) * (b >> s) << s) + (((a & m) * (b & m)) >> s);
}

static inline unsigned int tx_isp_awb_satw_fdiv(unsigned int s, unsigned int a, unsigned int b)
{
	unsigned int i, rem = a % b, frac = 0;

	for (i = 0; i < s; ++i) {
		rem <<= 1;
		frac <<= 1;
		if (rem >= b) {
			rem -= b;
			frac |= 1;
		}
	}
	return frac | (a / b << s);
}

/* T41 saturation scaling of one zone weight: weight * sat / max_sat in prec fixed point; unchanged when
 * max_sat < 2 (vendor gate) */
static inline unsigned int tx_isp_awb_satw_scale(unsigned int prec, unsigned int weight, unsigned int sat,
						 unsigned int max_sat)
{
	if (max_sat < 2)
		return weight;
	return tx_isp_awb_satw_fdiv(prec, tx_isp_awb_satw_fmul(prec, weight, sat), max_sat);
}

#endif /* TX_ISP_AWB_SATW_H */
