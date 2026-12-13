/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T41 TMO EV curve interpolation and the WDR exposure-ratio curve adjust
 * (openimp #1432): readable C of the vendor functions (tx-isp-t41.ko a7149dfe)
 * tisp_tmo_detailen_ev_interp (0x67fd0), tisp_tmo_ev_interp (0x682a0) and
 * tisp_tmo_timeratio_curve_adjust (0x68640).  Included once by
 * tx_isp_t41_recovered.c (uses tmo_info, timeratio_curve_adjust_flag).
 * Oracle-proven, not bit-exact: tools/ko_emu/oracle_t41_ev13_1432.py (Unicorn,
 * vendor ko), tests/t41_ev13_1432 (host, frozen vendor results).
 *
 * Record tmo_info[ch] (tisp_tmo_init): +0 par (tparams + 9272, 6044 bytes, the
 * tuning bin TMO block), +4 out (201 u16 EV curve), +8 runtime (790 bytes),
 * +32 ev, +36 force_last (EV saturated).  par: u32[10] EV knots at +1312, u16[10]
 * mode-1 weights at +1352, u16 mode at +1372, u16 detail enable at +480; the ten
 * 201-point curves at +4950, +5416, +1416, +1818, ..., +4230 (vendor order: the
 * curve pairs of segment 0 and 1 are (4950, 5416) and (5416, 1416)); s8/u8 detail
 * tables of 11 entries from +5956 / +5826.
 *
 * Vendor quirks kept: the knot searches need K[i] <= ev < K[i + 1] and fall back
 * to the end weights otherwise (non-monotone knots give 0 weight); the return
 * value of tisp_tmo_timeratio_curve_adjust is undefined in the vendor (the
 * caller ignores it): here 0.  Beyond vendor (user OK 2026-12-13): ev_interp /
 * detailen return -EINVAL for a channel >= 2 or a missing tmo_info record, and
 * detailen returns 0 (vendor: 256, unused).
 */
#ifndef TX_ISP_T41_TMO_TR_H
#define TX_ISP_T41_TMO_TR_H

/* vendor .rodata+13984 / +13624: log2 style curve x and y (179 knots),
 * +13444: per segment index into the divisor table +13420 */
static const u16 t41_tmotr_x[179] = {
	1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
	13, 14, 15, 19, 23, 27, 31, 39, 47, 55, 63, 79,
	95, 111, 127, 143, 159, 175, 191, 207, 223, 239, 255, 287,
	319, 351, 383, 415, 447, 479, 511, 575, 639, 703, 767, 831,
	895, 959, 1023, 1151, 1279, 1407, 1535, 1663, 1791, 1919, 2047, 2303,
	2559, 2815, 3071, 3327, 3583, 3839, 4095, 4351, 4607, 4863, 5119, 5375,
	5631, 5887, 6143, 6399, 6655, 6911, 7167, 7423, 7679, 7935, 8191, 8447,
	8703, 8959, 9215, 9471, 9727, 9983, 10239, 10495, 10751, 11007, 11263, 11519,
	11775, 12031, 12287, 12543, 12799, 13055, 13311, 13567, 13823, 14079, 14335, 14591,
	14847, 15103, 15359, 15615, 15871, 16127, 16383, 16895, 17407, 17919, 18431, 18943,
	19455, 19967, 20479, 20991, 21503, 22015, 22527, 23039, 23551, 24063, 24575, 25087,
	25599, 26111, 26623, 27135, 27647, 28159, 28671, 29183, 29695, 30207, 30719, 31231,
	31743, 32255, 32767, 33791, 34815, 35839, 36863, 37887, 38911, 39935, 40959, 41983,
	43007, 44031, 45055, 46079, 47103, 48127, 49151, 50175, 51199, 52223, 53247, 54271,
	55295, 56319, 57343, 58367, 59391, 60415, 61439, 62463, 63487, 64511, 65535,
};

static const u16 t41_tmotr_y[179] = {
	0, 512, 811, 1024, 1189, 1323, 1437, 1536, 1623, 1701, 1771, 1835,
	1894, 1949, 2000, 2175, 2316, 2434, 2536, 2706, 2844, 2960, 3060, 3227,
	3363, 3478, 3578, 3665, 3744, 3815, 3879, 3939, 3994, 4045, 4093, 4180,
	4258, 4329, 4393, 4452, 4507, 4558, 4606, 4693, 4771, 4842, 4906, 4965,
	5020, 5071, 5119, 5206, 5284, 5354, 5418, 5478, 5532, 5583, 5631, 5718,
	5796, 5866, 5931, 5990, 6044, 6095, 6143, 6188, 6230, 6270, 6308, 6344,
	6378, 6411, 6443, 6473, 6502, 6530, 6556, 6582, 6607, 6632, 6655, 6678,
	6700, 6721, 6742, 6762, 6782, 6801, 6820, 6838, 6856, 6873, 6890, 6907,
	6923, 6939, 6955, 6970, 6985, 6999, 7014, 7028, 7042, 7055, 7068, 7082,
	7094, 7107, 7119, 7132, 7144, 7155, 7167, 7190, 7212, 7233, 7254, 7274,
	7294, 7313, 7332, 7350, 7368, 7385, 7402, 7419, 7435, 7451, 7467, 7482,
	7497, 7511, 7526, 7540, 7554, 7567, 7580, 7593, 7606, 7619, 7631, 7644,
	7656, 7667, 7679, 7702, 7724, 7745, 7766, 7786, 7806, 7825, 7844, 7862,
	7880, 7897, 7914, 7931, 7947, 7963, 7979, 7994, 8009, 8023, 8038, 8052,
	8066, 8079, 8092, 8105, 8118, 8131, 8143, 8156, 8168, 8179, 8191,
};

static const u8 t41_tmotr_dsel[178] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2,
	2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4,
	4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 6,
	6, 6, 7, 7, 7, 7, 7, 7, 7, 7, 8, 8, 8, 8, 8, 8,
	8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
	8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
	8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
	8, 8, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
	9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
	9, 9, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10,
	10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10,
	10, 10,
};

static const u16 t41_tmotr_div[12] = {
	1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 0,
};

/* vendor .rodata+11528 (= +13016): default 201-point TMO curve, also the level
 * table of the curve adjust */
static const u16 t41_tmo_defcurve[201] = {
	0, 508, 1018, 1528, 2038, 2548, 3057, 3566, 4075, 4584, 4839, 5094,
	5350, 5478, 5606, 5733, 5861, 5925, 5989, 6053, 6117, 6180, 6244, 6308,
	6372, 6404, 6436, 6468, 6500, 6532, 6564, 6596, 6628, 6660, 6692, 6724,
	6756, 6788, 6820, 6852, 6884, 6900, 6917, 6933, 6949, 6965, 6981, 6997,
	7013, 7029, 7045, 7061, 7077, 7093, 7110, 7126, 7142, 7158, 7174, 7190,
	7206, 7222, 7239, 7255, 7271, 7287, 7303, 7319, 7336, 7352, 7368, 7384,
	7400, 7409, 7417, 7425, 7433, 7441, 7449, 7457, 7465, 7473, 7482, 7490,
	7498, 7506, 7514, 7522, 7530, 7538, 7547, 7555, 7563, 7571, 7579, 7587,
	7595, 7603, 7612, 7620, 7628, 7636, 7644, 7652, 7661, 7669, 7677, 7685,
	7693, 7701, 7710, 7718, 7726, 7734, 7742, 7751, 7759, 7767, 7775, 7784,
	7792, 7800, 7808, 7817, 7825, 7833, 7841, 7850, 7858, 7866, 7875, 7883,
	7891, 7900, 7908, 7916, 7924, 7929, 7933, 7937, 7941, 7945, 7949, 7954,
	7958, 7962, 7966, 7970, 7974, 7979, 7983, 7987, 7991, 7995, 7999, 8004,
	8008, 8012, 8016, 8020, 8024, 8028, 8033, 8037, 8041, 8045, 8049, 8053,
	8058, 8062, 8066, 8070, 8074, 8078, 8083, 8087, 8091, 8095, 8099, 8103,
	8108, 8112, 8116, 8120, 8124, 8128, 8132, 8137, 8141, 8145, 8149, 8153,
	8157, 8161, 8166, 8170, 8174, 8178, 8182, 8186, 8191,
};


/* par members (TMO block) */
#define T41_TMOE_P_DETAIL_EN	480	/* u16: 1 = also tisp_tmo_detailen_ev_interp */
#define T41_TMOE_P_K		1312	/* u32[10]: EV knots */
#define T41_TMOE_P_W		1352	/* u16[10]: mode-1 weights at the knots */
#define T41_TMOE_P_MODE		1372	/* u16: 0 = curve pair blend, 1 = curve 0 vs default */
#define T41_TMOE_P_DET_S	5956	/* s8[8][11]: signed detail tables */
#define T41_TMOE_P_DET_U	5826	/* u8[6][11]: unsigned detail tables */
#define T41_TMOE_NPT		201

/* the ten EV curves in knot order (vendor order, sic: 4950 and 5416 first) */
static const u16 t41_tmoe_curve_off[10] = { 4950, 5416, 1416, 1818, 2220, 2622, 3024, 3426, 3828, 4230 };

/* member off (a u32 word) of the record tmo_info[ch] */
#ifndef t41_tmoe_rec
#define t41_tmoe_rec(ch, off) (*(u32 *)((u8 *)(uintptr_t)tmo_info[ch] + (off)))
#endif

static inline u32 t41_tmoe_k(const u8 *par, u32 i)
{
	return *(const u32 *)(par + T41_TMOE_P_K + 4 * i);
}

/*
 * EV segment search of the vendor: the first i < 9 with K[i] <= ev < K[i + 1]
 * (none while force) gives *w = 256 (K[i + 1] - ev) / (K[i + 1] - K[i]) (16 bit)
 * and returns i; none found: *w = 0, returns 9.
 */
static u32 t41_tmoe_seg(const u8 *par, u32 ev, u32 force, u32 *w)
{
	u32 i;

	for (i = 0; i < 9; i++) {
		u32 k0 = t41_tmoe_k(par, i), k1 = t41_tmoe_k(par, i + 1);

		if (!force && ev >= k0 && ev < k1) {
			*w = (((k1 - ev) << 8) / (k1 - k0)) & 0xffff;
			return i;
		}
	}
	*w = 0;
	return 9;
}

/* OEM tisp_tmo_detailen_ev_interp (a7149dfe 0x67fd0): the 8 signed and 6 unsigned
 * detail parameters of runtime +752 / +768 between the knots of the EV segment */
int32_t tisp_tmo_detailen_ev_interp(int32_t chan_id)
{
	const u8 *par;
	u8 *rt;
	u32 ev, force, w, i, j;

	if (chan_id < 0 || chan_id >= 2 || !tmo_info[chan_id])	/* beyond vendor (user OK 2026-12-13) */
		return -EINVAL;
	par = (const u8 *)(uintptr_t)t41_tmoe_rec(chan_id, 0);
	rt = (u8 *)(uintptr_t)t41_tmoe_rec(chan_id, 8);
	ev = t41_tmoe_rec(chan_id, 32);
	force = t41_tmoe_rec(chan_id, 36);
	i = t41_tmoe_seg(par, ev, force, &w);
	if (force || ev >= t41_tmoe_k(par, 9)) {
		w = 256;
		i = 9;
	}
	if (!force && ev < t41_tmoe_k(par, 0)) {
		w = 256;
		i = 0;
	}
	for (j = 0; j < 8; j++) {
		const s8 *t = (const s8 *)(par + T41_TMOE_P_DET_S + 11 * j);

		rt[752 + j] = (u8)((t[i + 1] * (int)(256 - w) + t[i] * (int)w + 128) / 256);
	}
	for (j = 0; j < 6; j++) {
		const u8 *t = par + T41_TMOE_P_DET_U + 11 * j;

		rt[768 + j] = (u8)((t[i + 1] * (int)(256 - w) + t[i] * (int)w + 128) / 256);
	}
	return 0;
}

/*
 * OEM tisp_tmo_ev_interp (a7149dfe 0x682a0): the 201-point TMO curve out at the
 * current EV.  Mode 0: blend of the two curves of the EV segment (below K[0]
 * curve 0, from K[9] on or saturated the last curve).  Mode 1: curve 0 against
 * the default curve with the weight interpolated from par +1352.  Other modes:
 * curve untouched.  Then the detail parameters when enabled.
 */
int64_t tisp_tmo_ev_interp(uint32_t channel)
{
	const u8 *par;
	u16 *out;
	u32 ev, force, mode, w, i, j;

	if (channel >= 2 || !tmo_info[channel])	/* beyond vendor (user OK 2026-12-13) */
		return -EINVAL;
	par = (const u8 *)(uintptr_t)t41_tmoe_rec(channel, 0);
	out = (u16 *)(uintptr_t)t41_tmoe_rec(channel, 4);
	ev = t41_tmoe_rec(channel, 32);
	force = t41_tmoe_rec(channel, 36);
	mode = *(const u16 *)(par + T41_TMOE_P_MODE);
	if (mode == 0) {
		const u16 *a, *b;

		i = t41_tmoe_seg(par, ev, force, &w);
		if (force || ev >= t41_tmoe_k(par, 9)) {
			w = 0;
			i = 9;
		}
		if (!force && ev < t41_tmoe_k(par, 0)) {
			w = 256;
			i = 0;
		}
		if (i > 8)
			i = 8;	/* w = 0: the last curve */
		a = (const u16 *)(par + t41_tmoe_curve_off[i]);
		b = (const u16 *)(par + t41_tmoe_curve_off[i + 1]);
		for (j = 0; j < T41_TMOE_NPT; j++)
			out[j] = (u16)((int)(a[j] * w + (256 - w) * b[j]) / 256);
	} else if (mode == 1) {
		const u16 *a = (const u16 *)(par + t41_tmoe_curve_off[0]), *wt = (const u16 *)(par + T41_TMOE_P_W);
		int v;

		i = t41_tmoe_seg(par, ev, force, &w);
		v = 0;
		if (i < 9) {
			u32 k0 = t41_tmoe_k(par, i), k1 = t41_tmoe_k(par, i + 1);

			v = (u16)(wt[i] - (u32)(wt[i] - wt[i + 1]) * (ev - k0) / (k1 - k0));
		}
		if (force || ev >= t41_tmoe_k(par, 9))
			v = wt[9];
		if (!force && ev < t41_tmoe_k(par, 0))
			v = wt[0];
		for (j = 0; j < T41_TMOE_NPT; j++)
			out[j] = (u16)((a[j] * v + (256 - v) * t41_tmo_defcurve[j]) / 256);
	}
	if (*(const u16 *)(par + T41_TMOE_P_DETAIL_EN) == 1)
		tisp_tmo_detailen_ev_interp(channel);
	return 0;
}

/*
 * OEM tisp_tmo_timeratio_curve_adjust (a7149dfe 0x68640, called by the WDR fusion
 * with the exposure ratio (8.8), the WDR mode, the enable and four knot bytes):
 * with enable == 1, mode == 3 and ratio <= lim * 32 the TMO curve is saturated
 * (0x1fff) from the level of the scaled ratio on (log2 style curve) and the n
 * points below that level ramp up to it; the next frame that does not adjust
 * recomputes the curve from the EV once (timeratio_curve_adjust_flag).
 */
int32_t tisp_tmo_timeratio_curve_adjust(uint32_t ch, uint32_t ratio, uint32_t mode, uint32_t en, u8 lim, u8 nsm,
					u8 manual, u16 man_gain)
{
	u32 g, x, lvl = 0, n, k, m, s, t;
	u16 *out, base;

	if (ratio < 1281)
		g = (u32)(((int)(ratio * 140) >> 8) + 2000);
	else if (ratio < 2561)
		g = (u32)((int)(ratio * (u32)-140) / 256 + 3400);
	else
		g = 2500;
	if (manual == 1)
		g = man_gain;
	if (en != 1 || mode != 3 || ((u32)lim << 5) < ratio) {
		if (*(u8 *)&timeratio_curve_adjust_flag == 1)	/* vendor byte */
			tisp_tmo_ev_interp(ch);
		*(u8 *)&timeratio_curve_adjust_flag = 0;
		return 0;
	}
	x = ((ratio * g) >> 8) & 0xffff;
	if (x >= 2) {
		for (t = 0; t < 178; t++) {
			if (t41_tmotr_x[t] < x && t41_tmotr_x[t + 1] >= x) {
				int num = (int)((u32)(t41_tmotr_x[t + 1] - t41_tmotr_x[t]) * t41_tmotr_y[t] +
						(u32)(t41_tmotr_y[t + 1] - t41_tmotr_y[t]) * (x - t41_tmotr_x[t]));

				lvl = (u32)(num / (int)t41_tmotr_div[t41_tmotr_dsel[t]]) & 0xffff;
				break;
			}
		}
	}
	out = (u16 *)(uintptr_t)t41_tmoe_rec(ch, 4);
	if (manual == 1)
		tisp_tmo_ev_interp(ch);
	for (t = 0; t < T41_TMOE_NPT; t++)
		if (t41_tmo_defcurve[t] >= lvl)
			out[t] = 0x1fff;
	n = 0;
	for (t = 0; t < 200; t++)
		if (t41_tmo_defcurve[t] < lvl && t41_tmo_defcurve[t + 1] >= lvl) {
			n = t + 1;
			break;
		}
	if (n >= 6 && n <= 12) {
		k = ((n - 2) >> 1) & 0xffff;
	} else {
		k = n < 6 ? 1 : 10;
		if (n < 3)
			goto done;
	}
	m = k < nsm ? k : nsm;
	base = out[n - m - 1];
	for (s = 1; (int)s < (int)(m + 1); s++)
		out[n - s] = (u16)(base + (int)((0x1fff - base) * (m + 1 - s)) / (int)(m + 1));
done:
	*(u8 *)&timeratio_curve_adjust_flag = 1;
	return 0;
}

#endif /* TX_ISP_T41_TMO_TR_H */
