/* SPDX-License-Identifier: MIT */
/*
 * Shared AWB EV-blended CT prior (openimp AWB study 2026-12-02, item B, #1133).
 *
 * The tiziano-1 AWB of T21 and T31 picks one of three CT-threshold tables (outdoor lux high, outdoor lux
 * low, indoor) and one of two CT-prior parameter pairs by HARD compares of the AWB EV against
 * _awb_mode[0] << 10 and _awb_mode[1] << 10: at the boundary the prior jumps in one frame.  The later
 * tiziano-1 firmware of the T23 blends instead (vendor tx-isp-t23.ko JZ_Isp_Awb, nm 0x1f5ac, Ghidra
 * t23 0x2f6bc; md5 7695c89c528697aa65c95dec9be3e33e): over one third of the [mode0, mode1] span above
 * each boundary the thresholds go linearly from one table to the next, and the prior floor
 * (para word 1) goes from the outdoor to the indoor value (or to 0x100 = prior off).  T41 kept the same
 * law (t41_awb_prior_prepare, driver/t41/tx_isp_t41_awb_prior.h: knot sets 0xb0 / 0xc0 / 0xd0, span
 * (high - low) / 3, (a * step + (b - a) * n) / step).
 *
 * tx_isp_awb_prior_t23() is a transcription of the T23 vendor table step (the part before the
 * Tiziano_awb_fpga call): inputs are the three 4-word threshold tables, the two 2-word para pairs,
 * _awb_mode[0..1] and the EV; outputs are the interpolated thresholds (_awb_ct_th_inter) and the
 * interpolated para pair (_awb_ct_wgt_inter).  tests/awb_ext_host.c checks it against the vendor
 * module (Unicorn, tools/ko_emu/oracle_t23_awb_prior.py) and against t41_awb_prior_prepare.
 *
 * tx_isp_awb_prior_mix() is the 4-knot / mesh blend leaf; blending the two zone-weight meshes is OUR
 * step (no vendor blends meshes: T23 and T41 still switch the mesh at mode1), documented as such.
 * tx_isp_awb_prior_t23() and tx_isp_awb_prior_t23_zone() are vendor steps: the T23 runtime runs them every frame
 * (openimp #1136); tx_isp_awb_prior_mix() on meshes only runs with an awb_ev_blend switch set (default 0).
 */
#ifndef TX_ISP_AWB_PRIOR_H
#define TX_ISP_AWB_PRIOR_H

/* (a * step + (b - a) * n) / step in u32 arithmetic, as the T23 / T41 vendor loops */
static inline unsigned int tx_isp_awb_prior_mix(unsigned int a, unsigned int b, unsigned int n, unsigned int step)
{
	return step ? (a * step + (b - a) * n) / step : a;
}

/* where an EV lies: 0 = below mode0 (lux high), 1 = blend lux high -> lux low, 2 = lux low,
 * 3 = blend lux low -> indoor, 4 = indoor; *n = position inside a blend, *step = span / 3 (vendor
 * signed division).  Units as the T23 vendor: ev >> 10 against the _awb_mode words. */
static inline unsigned int tx_isp_awb_prior_region(unsigned int ev, unsigned int m0, unsigned int m1,
						   unsigned int *n, unsigned int *step)
{
	unsigned int u = ev >> 10, st = (unsigned int)((int)(m1 - m0) / 3);

	*step = st;
	*n = 0;
	if (u < m0)
		return 0;
	if (u < m0 + st) {
		*n = u - m0;
		return 1;
	}
	if (u < m1)
		return 2;
	if (u < m1 + st) {
		*n = u - m1;
		return 3;
	}
	return 4;
}

/*
 * The T23 vendor table step.  th_hi / th_lo / th_in: _awb_ct_th_ot_luxhigh / _luxlow / _in (4 words);
 * para_ot / para_in: _awb_ct_para_ot / _in (2 words: enable in the low half of word 0, floor in word 1);
 * mode: _awb_mode (words 0, 1).  th_out (4, vendor _awb_ct_th_inter) and wgt (2, vendor _awb_ct_wgt_inter)
 * are in / out: with an outdoor enable word other than 0 / 1 the vendor leaves th_out as it is; wgt is
 * always rewritten (it starts from the para pair of the mesh side).
 * Returns the region (0..4, tx_isp_awb_prior_region) or -1 on bad pointers.
 */
static inline int tx_isp_awb_prior_t23(unsigned int ev, const unsigned int *mode, const unsigned int *th_hi,
				       const unsigned int *th_lo, const unsigned int *th_in,
				       const unsigned int *para_ot, const unsigned int *para_in,
				       unsigned int th_out[4], unsigned int wgt[2])
{
	unsigned int m0, m1, u, st, u7, en_in, f_ot, f_in, i, n;
	int region;

	if (!mode || !th_hi || !th_lo || !th_in || !para_ot || !para_in || !th_out || !wgt)
		return -1;
	m0 = mode[0];
	m1 = mode[1];
	u = ev >> 10;
	en_in = para_in[0] & 0xffff;
	f_ot = para_ot[1];
	f_in = para_in[1];
	region = (int)tx_isp_awb_prior_region(ev, m0, m1, &n, &st);
	u7 = m1 + st;
	/* vendor: the pair starts as the para of the mesh side (ev below either boundary << 10 -> outdoor),
	 * enable word cut to its low half */
	if (ev < m0 << 10 || ev < m1 << 10) {
		wgt[0] = para_ot[0] & 0xffff;
		wgt[1] = f_ot;
	} else {
		wgt[0] = en_in;
		wgt[1] = f_in;
	}
	if ((para_ot[0] & 0xffff) == 1) {
		if (u < m0) {
			for (i = 0; i < 4; ++i)
				th_out[i] = th_hi[i];
			goto after_th;
		}
		if (u < m0 + st) {
			for (i = 0; i < 4; ++i)
				th_out[i] = tx_isp_awb_prior_mix(th_hi[i], th_lo[i], u - m0, st);
			goto after_th;
		}
		if (u < m1) {
			for (i = 0; i < 4; ++i)
				th_out[i] = th_lo[i];
			goto after_th;
		}
		if (u < u7) {
			for (i = 0; i < 4; ++i)
				th_out[i] = tx_isp_awb_prior_mix(th_lo[i], th_in[i], u - m1, st);
			wgt[1] = tx_isp_awb_prior_mix(f_ot, f_in, u - m1, st);
			if (en_in)
				return region;
			goto ot_lo;
		}
		for (i = 0; i < 4; ++i)
			th_out[i] = th_in[i];
		if (en_in)
			return region;
		goto in_off;
after_th:
		if (en_in == 0) {
			if (u7 <= u)
				goto in_off;
			if (m1 <= u)
				goto ot_lo;
		}
		return region;
ot_lo:
		wgt[0] = para_ot[0] & 0xffff;
		for (i = 0; i < 4; ++i)
			th_out[i] = th_lo[i];
		wgt[1] = st ? (f_ot * st + (0x100 - f_ot) * (u - m1)) / st : f_ot;
		return region;
in_off:
		wgt[0] = en_in;
		for (i = 0; i < 4; ++i)
			th_out[i] = th_lo[i];
		wgt[1] = 0x100;
		return region;
	}
	if ((para_ot[0] & 0xffff) == 0) {
		for (i = 0; i < 4; ++i)
			th_out[i] = th_in[i];
		wgt[1] = 0x100;
		if (en_in == 1) {
			if (u < m1) {
				if (u >= u7)
					wgt[1] = f_in;
				return region;
			}
			if (u < u7) {
				wgt[1] = st ? (st * 0x100 - (0x100 - f_in) * (u - m1)) / st : 0x100;
				return region;
			}
			wgt[1] = f_in;
		}
		return region;
	}
	/* outdoor enable word neither 0 nor 1: the vendor leaves both buffers as they are */
	return region;
}

/*
 * The per-zone CT-prior step of the T23 vendor Tiziano_Awb_Ct_Detect (tx-isp-t23.ko md5 7695c89c, nm 0x14188,
 * Ghidra t23 0x24298), openimp #1136.  With _awb_ct_wgt_inter[0] == 1 (the pair tx_isp_awb_prior_t23 builds) the
 * vendor multiplies every zone's mesh weight by func_zone_ct_weight (nm 0x140b0): 0x100 inside th[0..2], the floor
 * wgt[1] outside (th[1], th[3]), linear ramps between (slopes precomputed once per frame), on the zone CT read from
 * the colour-temperature mesh (_color_temp_mesh, Ct_Detect arg 12) with the vendor's own interpolation
 * (ISPAWBInterpolation1 nm 0x13f60 along R/G, ISPAWBInterpolation2 nm 0x14010 along B/G, fix_point_mult2_32 nm 0x13824,
 * fix_point_div_32 nm 0x13894).  Done before the light-source maximum (vendor order).
 * tools/ko_emu/oracle_t23_awb_ctdet.py runs the vendor Ct_Detect with the prior off and on and checks
 * tx_isp_awb_prior_t23_zone(off weight) == on weight for every zone.
 */
static inline unsigned int tx_isp_awb_prior_fmul(unsigned int s, unsigned int a, unsigned int b)
{
	unsigned int m = s ? (1U << s) - 1 : ~0U;

	return (a & m) * (b >> s) + (a >> s) * (b & m) + ((a >> s) * (b >> s) << s) + (((a & m) * (b & m)) >> s);
}

/* fix_point_div_32; b == 0 is not trapped by the vendor (MIPS divu, result undefined): 0 here */
static inline unsigned int tx_isp_awb_prior_fdiv(unsigned int s, unsigned int a, unsigned int b)
{
	unsigned int i, rem, frac = 0;

	if (!b)
		return 0;
	rem = a % b;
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

/* ISPAWBInterpolation1 (y raw) / ISPAWBInterpolation2 (y in Q s): x in Q s, x0 / x1 integer knots */
static inline unsigned int tx_isp_awb_prior_ip(unsigned int s, unsigned int x, unsigned int x0, unsigned int x1,
					       unsigned int y0, unsigned int y1, int raw)
{
	unsigned int d = x - (x0 << s), span = (x1 - x0) << s, v;

	if (y1 < y0) {
		v = tx_isp_awb_prior_fdiv(s, tx_isp_awb_prior_fmul(s, raw ? (y0 - y1) << s : y0 - y1, d), span);
		return (raw ? y0 << s : y0) - v;
	}
	v = tx_isp_awb_prior_fdiv(s, tx_isp_awb_prior_fmul(s, raw ? (y1 - y0) << s : y1 - y0, d), span);
	return (raw ? y0 << s : y0) + v;
}

/* knot index as the vendor: 15 at the last knot, else k + 1 with pos[k] << s <= x < pos[k + 1] << s */
static inline unsigned int tx_isp_awb_prior_knot(unsigned int s, unsigned int x, const unsigned int *pos)
{
	unsigned int k;

	if (x == pos[14] << s)
		return 15;
	for (k = 0; k < 14; ++k)
		if (pos[k] << s <= x && x < pos[k + 1] << s)
			return k + 1;
	return 15;
}

/* slopes of the two ramps (Ct_Detect: once per frame when wgt[0] == 1) */
static inline void tx_isp_awb_prior_t23_slopes(unsigned int s, const unsigned int th[4], unsigned int floor_w,
					       unsigned int *hi, unsigned int *lo)
{
	unsigned int f = (0x100 - floor_w) << s;

	*hi = tx_isp_awb_prior_fdiv(s, f, (th[3] - th[2]) << s);
	*lo = tx_isp_awb_prior_fdiv(s, f, (th[0] - th[1]) << s);
}

/*
 * One zone: rg / bg = the zone ratios clamped to [pos[0], pos[14]] (Q s), w = its mesh weight (Q s), ctm = the
 * colour-temperature mesh (15 x 15, row = B/G knot).  Returns the weight after the CT prior.
 */
static inline unsigned int tx_isp_awb_prior_t23_zone(unsigned int s, unsigned int rg, unsigned int bg,
						     const unsigned int *rp, const unsigned int *bp,
						     const unsigned int *ctm, unsigned int w, const unsigned int th[4],
						     unsigned int floor_w, unsigned int hi, unsigned int lo)
{
	unsigned int i = tx_isp_awb_prior_knot(s, rg, rp), j, ct, f, d, slope;

	if (!i)
		return w;
	if (bg == bp[14] << s) {
		if (i == 15)
			ct = ctm[224];
		else
			ct = tx_isp_awb_prior_ip(s, rg, rp[i - 1], rp[i], ctm[210 + i - 1], ctm[210 + i], 1) >> s;
	} else {
		j = tx_isp_awb_prior_knot(s, bg, bp);
		if (i == 15)
			ct = tx_isp_awb_prior_ip(s, bg, bp[j - 1], bp[j], ctm[(j - 1) * 15 + 14], ctm[j * 15 + 14], 1) >> s;
		else
			ct = tx_isp_awb_prior_ip(s, bg, bp[j - 1], bp[j],
				tx_isp_awb_prior_ip(s, rg, rp[i - 1], rp[i], ctm[(j - 1) * 15 + i - 1], ctm[(j - 1) * 15 + i], 1),
				tx_isp_awb_prior_ip(s, rg, rp[i - 1], rp[i], ctm[j * 15 + i - 1], ctm[j * 15 + i], 1), 0) >> s;
	}
	/* a zero mesh CT: the vendor's 1000000 / 0 is an untrapped MIPS divu (undefined); taken as an infinite CT
	 * (floor weight), which is also what the vendor gives in the emulator */
	ct = ct ? 1000000U / ct : ~0U;
	/* func_zone_ct_weight */
	if (ct < th[3] && th[1] < ct) {
		if (th[2] < ct) {
			d = th[3] - ct;
			slope = hi;
		} else {
			d = ct - th[1];
			slope = lo;
			if (th[0] <= ct) {
				f = 0x100U << s;
				goto out;
			}
		}
		f = (floor_w << s) + tx_isp_awb_prior_fmul(s, d << s, slope);
	} else {
		f = floor_w << s;
	}
out:
	return tx_isp_awb_prior_fdiv(s, tx_isp_awb_prior_fmul(s, w, f), 0x100U << s);
}

#endif /* TX_ISP_AWB_PRIOR_H */
