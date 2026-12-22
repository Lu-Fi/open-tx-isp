/* SPDX-License-Identifier: MIT */
#ifndef TX_ISP_T41_BCSH_H
#define TX_ISP_T41_BCSH_H
#include "tx_isp_t41_ccm.h"
#define T41_BCSH_PARAM_BYTES 360U
#define T41_BCSH_WORDS 29U

/* Byte offsets in the BCSH block of the tuning bin (little endian). */
enum {
	T41_BCSH_P_EV_NODES = 0x00,	/* u32[9], rising: EV nodes of the 11 curves */
	T41_BCSH_P_CT_NODES = 0x24,	/* u16[6], rising: CT zones of the RGB matrices */
	T41_BCSH_P_RANGE = 0x30,	/* 3 x { u16 enable, low, high }: threshold ranges */
	T41_BCSH_P_CGAIN_EN = 0x66,	/* bit 0 of register word 25 */
	T41_BCSH_P_CGAIN_X0 = 0x68,	/* u16: chroma gain knee, lower x */
	T41_BCSH_P_CGAIN_X1 = 0x6a,	/* u16: chroma gain knee, upper x */
	T41_BCSH_P_YCURVE_EN = 0xb4,	/* bit 0 of register word 21 */
	T41_BCSH_P_BIAS = 0x118,	/* u16[3], 1024 = no offset */
	T41_BCSH_P_CCM = 0x11e,		/* s16[4][9] Q10: RGB matrix per CT node pair */
	T41_BCSH_P_CCM_EN = 0x166,	/* 0: unit matrix */
	T41_BCSH_RANGE_BYTES = 6,
	T41_BCSH_CCM_BYTES = 18,
};

/* The 11 EV curves (u16[9] each) in the order of their offsets[] entries. */
enum {
	T41_BCSH_EV_RANGE_LO,		/* third threshold range, low */
	T41_BCSH_EV_RANGE_HI,		/* third threshold range, high */
	T41_BCSH_EV_CGAIN,		/* 4 chroma gain knee values */
	T41_BCSH_EV_YKNEE = 6,		/* 4 luma knee points: x0, x1, y0, y1 */
	T41_BCSH_EV_BRIGHT = 10,	/* brightness offset */
	T41_BCSH_EV_CURVES
};

static inline int t41_bcsh_round(long long v, unsigned int q)
{
	long long half = 1LL << (q-1);
	return v < 0 ? -(int)((-v+half) >> q) : (int)((v+half) >> q);
}
static inline int t41_bcsh_s32(const unsigned char *p)
{
	return (int)t41_tmo_le32(p);
}
static inline unsigned int t41_bcsh_itp(unsigned int x, unsigned int lo,
		unsigned int hi, unsigned int a, unsigned int b)
{
	if (lo >= hi || x <= lo) return a;
	if (x >= hi) return b;
	return ((hi-x)*a + (x-lo)*b + (hi-lo)/2) / (hi-lo);
}
static inline void t41_bcsh_multiply(int *out, const int *a, const int *b, unsigned int q)
{
	unsigned int row, col, k;
	for (row = 0; row < 3; ++row)
		for (col = 0; col < 3; ++col) {
			long long sum = 0;
			for (k = 0; k < 3; ++k) sum += (long long)a[row*3+k] * b[k*3+col];
			out[row*3+col] = t41_bcsh_round(sum, q);
		}
}

/* Q16 sine table of the stock H_adjust (0, 22.5, 45, 67.5, 90 degrees). */
static inline int t41_bcsh_sin_q16(unsigned int step)
{
	static const int table[5] = { 0, 25080, 46341, 60547, 65536 };
	step &= 7;
	return table[step < 5 ? step : 8 - step];
}

/* BCSH register image as the stock tisp_bcsh_aitp_to_hard builds it,
 * including tisp_bcsh_BCS_adjust and tisp_bcsh_H_adjust.  ctl holds the
 * user controls brightness, contrast, saturation, hue (128 = neutral);
 * ctl == NULL means all neutral.  BH() offsets are those of the stock
 * image (16-bit fields).
 */
static inline int t41_bcsh_compute_api(const unsigned char *p, unsigned int bytes,
		unsigned int ct, unsigned int ev, const unsigned char *csc,
		unsigned int csc_bytes, const unsigned char *ctl, const short *manual,
		unsigned int *words)
{
	unsigned int bri = ctl ? ctl[0] : 128, con = ctl ? ctl[1] : 128;
	unsigned int sat = ctl ? ctl[2] : 128, hue = ctl ? ctl[3] : 128;
	unsigned int th[4], frac;
	int sin_v, cos_v, half;
	static const unsigned short offsets[T41_BCSH_EV_CURVES] = {
		0x42, 0x54, 0x6c, 0x7e, 0x90, 0xa2, 0xbe, 0xd0, 0xe2, 0xf4, 0x106,
	};
	unsigned short h[85] = {0};
	unsigned int i, j, index = 0, zone = 0, v[T41_BCSH_EV_CURVES], low, high;
	int matrix[9], forward[9], inverse[9], tmp[9], result[9], bias[3];
#define BH(off) h[(off)/2]
#define BL(off) t41_tmo_le16(p+(off))
#define EV_NODE(n) t41_tmo_le32(p+T41_BCSH_P_EV_NODES+(n)*4)
#define EV_NODE_BELOW(n) t41_tmo_le32(p+T41_BCSH_P_EV_NODES+(n)*4-4)
#define CT_NODE(n) BL(T41_BCSH_P_CT_NODES+(n)*2)
#define KNEE(n) v[T41_BCSH_EV_YKNEE+(n)]
#define CGAIN(n) v[T41_BCSH_EV_CGAIN+(n)]
	if (!p || bytes != T41_BCSH_PARAM_BYTES || !csc || csc_bytes != 92 ||
	    !words || ct > 32767 || p[T41_BCSH_P_CCM_EN] > 1)
		return -1;
	for (i = 0; i < 9; ++i)
		if (i && EV_NODE(i) <= EV_NODE(i-1)) return -1;
	for (i = 0; i < 6; ++i)
		if (!CT_NODE(i) || (i && CT_NODE(i) <= CT_NODE(i-1))) return -1;
	for (i = 0; i < 9; ++i) {
		forward[i] = t41_bcsh_s32(csc+4+i*4);
		inverse[i] = t41_bcsh_s32(csc+48+i*4);
		if (forward[i] < -262144 || forward[i] > 262144 ||
		    inverse[i] < -262144 || inverse[i] > 262144) return -1;
	}
	while (index < 8 && ev >= EV_NODE(index)) ++index;
	for (i = 0; i < T41_BCSH_EV_CURVES; ++i) {
		if (!index) v[i] = BL(offsets[i]);
		else v[i] = t41_bcsh_itp(ev, EV_NODE_BELOW(index),
			EV_NODE(index), BL(offsets[i]+index*2-2), BL(offsets[i]+index*2));
	}
	/* Optional CT-dependent RGB matrix, selected before CSC conversion. */
	while (zone < 6 && ct > CT_NODE(zone)) ++zone;
	for (i = 0; i < 9; ++i) {
		unsigned int a = T41_BCSH_P_CCM + (zone/2)*T41_BCSH_CCM_BYTES + i*2;
		matrix[i] = t41_ccm_s16(p+a);
		if (zone & 1) {
			int d = CT_NODE(zone) - CT_NODE(zone-1);
			int n = ct - CT_NODE(zone-1);
			int value = matrix[i]*(d-n) + t41_ccm_s16(p+a+T41_BCSH_CCM_BYTES)*n;
			matrix[i] = (value + (value > 0 ? d/2 : -d/2)) / d;
		}
		if (!p[T41_BCSH_P_CCM_EN]) matrix[i] = i%4 == 0 ? 1024 : 0;
		/* User matrix (SetCCMAttr, ManualEn): Q10, replaces the
		 * calibration choice; applied here when BCSH carries the
		 * colour correction. */
		if (manual) matrix[i] = manual[i];
	}
	t41_bcsh_multiply(tmp, forward, matrix, 10);
	t41_bcsh_multiply(result, tmp, inverse, 16);
	/* H_adjust: rotate the two chroma rows by (hue-128)*360/256 degrees. */
	frac = hue & 15;
	sin_v = (int)t41_bcsh_itp(frac, 0, 16, t41_bcsh_sin_q16(hue >> 4),
				  t41_bcsh_sin_q16((hue >> 4) + 1));
	cos_v = (int)t41_bcsh_itp(frac, 0, 16, t41_bcsh_sin_q16((hue >> 4) + 4),
				  t41_bcsh_sin_q16((hue >> 4) + 5));
	if (hue < 128) sin_v = -sin_v;
	if (hue - 64U >= 128U) cos_v = -cos_v;
	for (i = 0; i < 3; ++i) {
		long long r1 = result[3+i], r2 = result[6+i];
		tmp[i] = t41_bcsh_round(result[i], 6);
		tmp[3+i] = t41_bcsh_round(cos_v*r1 + sin_v*r2, 22);
		tmp[6+i] = t41_bcsh_round(cos_v*r2 - sin_v*r1, 22);
	}
	for (i = 0; i < 9; ++i) result[i] = tmp[i];
	for (i = 0; i < 3; ++i) bias[i] = (int)BL(T41_BCSH_P_BIAS+i*2) - 1024;
	for (i = 0; i < 3; ++i) {
		long long sum = 0;
		for (j = 0; j < 3; ++j) sum += (int)(unsigned int)((long long)forward[i*3+j]*bias[j]);
		BH(0x6a+i*4) = t41_bcsh_round(sum, 16) +
			(i ? 1024 : csc[40]*4 + ((v[T41_BCSH_EV_BRIGHT]*bri + 64) >> 7));
	}
	BH(0x50) = BH(0x58) = csc[42]*4;
	BH(0x52) = BH(0x5a) = csc[43] == 255 ? 1023 : 940;
	BH(0x56) = (csc[43]-csc[42])*4;
	BH(0x5c) = BH(0x64) = csc[44]*4;
	BH(0x5e) = BH(0x66) = csc[45] == 255 ? 1023 : 960;
	BH(0x62) = (csc[45]-csc[44])*4;
	BH(0x68) = (256-csc[40])*4;
	BH(0x6c) = BH(0x70) = 1024;
	/* Chroma/luminance thresholds. Reversed pairs have zero slope. */
	for (i = 0; i < 3; ++i) {
		low = i == 2 ? v[T41_BCSH_EV_RANGE_LO] : BL(T41_BCSH_P_RANGE+2+i*T41_BCSH_RANGE_BYTES);
		high = i == 2 ? v[T41_BCSH_EV_RANGE_HI] : BL(T41_BCSH_P_RANGE+4+i*T41_BCSH_RANGE_BYTES);
		BH(0x74+i*6) = low < high ? 1024 / (high-low) : 0;
		BH(0x76+i*6) = low < high ? low : high;
		BH(0x78+i*6) = low < high ? high : low;
	}
	BH(0x86) = BL(T41_BCSH_P_YCURVE_EN);
	/* BCS_adjust: brightness below 128 fades saturation. */
	if (bri < 128) sat = t41_bcsh_itp(bri, 0, 128, 0, sat);
	/* Contrast reshapes the luma knee points (and fades saturation below 128). */
	th[0] = KNEE(0); th[1] = KNEE(1); th[2] = KNEE(2); th[3] = KNEE(3);
	if (con > 128) {
		half = ((int)KNEE(1) - (int)KNEE(0)) >> 1;
		th[0] = t41_bcsh_itp(con, 128, 256, KNEE(0), KNEE(0) + half);
		th[1] = t41_bcsh_itp(con, 128, 256, KNEE(1), KNEE(1) - half);
		th[2] = t41_bcsh_itp(con, 128, 256, KNEE(2), 0);
		th[3] = t41_bcsh_itp(con, 128, 256, KNEE(3), 1023);
	} else if (con < 128) {
		half = ((int)KNEE(3) - (int)KNEE(2)) >> 1;
		th[0] = t41_bcsh_itp(con, 0, 128, 0, KNEE(0));
		th[1] = t41_bcsh_itp(con, 0, 128, 1023, KNEE(1));
		th[2] = t41_bcsh_itp(con, 0, 128, KNEE(2) + half, KNEE(2));
		th[3] = t41_bcsh_itp(con, 0, 128, KNEE(3) - half, KNEE(3));
		sat = t41_bcsh_itp(con, 0, 128, 0, sat);
	}
	BH(0x8e) = th[0]; BH(0x90) = th[1]; BH(0x92) = th[2]; BH(0x94) = th[3];
	if (BH(0x8e) >= BH(0x90) || BH(0x94) < BH(0x92)) {
		BH(0x88) = 0; BH(0x8a) = 1024; BH(0x8c) = 0;
		BH(0x8e) = 0; BH(0x90) = 1023; BH(0x92) = 0; BH(0x94) = 1023;
	} else {
		BH(0x88) = BH(0x8e) ? (int)(BH(0x92)<<10)/(int)BH(0x8e) : 0;
		BH(0x8a) = (int)((BH(0x94)-BH(0x92))<<10)/(int)(BH(0x90)-BH(0x8e));
		BH(0x8c) = BH(0x90) != 1023 ?
			(int)((1023-(int)BH(0x94))*1024)/(1023-(int)BH(0x90)) : 0;
	}
	/* Saturation scales the chroma gain knee points (max 6144). */
	for (i = 0; i < 4; ++i)
		h[0x9e/2+i] = sat > 128 ? t41_bcsh_itp(sat, 128, 255, CGAIN(i), 6144) :
			sat < 128 ? t41_bcsh_itp(sat, 0, 128, 0, CGAIN(i)) : CGAIN(i);
	BH(0x9a) = BL(T41_BCSH_P_CGAIN_X0); BH(0x9c) = BL(T41_BCSH_P_CGAIN_X1);
	if (BH(0x9a) >= BH(0x9c) || BH(0xa0) < BH(0x9e) || BH(0xa4) < BH(0xa2)) {
		BH(0x9a) = 0; BH(0x9c) = 1;
		BH(0x9e) = BH(0xa0) = BH(0xa2) = BH(0xa4) = 1024;
	} else {
		BH(0x96) = (int)(BH(0xa0)-BH(0x9e))/(int)(BH(0x9c)-BH(0x9a));
		BH(0x98) = (int)(BH(0xa4)-BH(0xa2))/(int)(BH(0x9c)-BH(0x9a));
	}
	for (i = 0; i < 6; ++i)
		words[i] = ((BH(0x50+i*4)&1023U)<<16) | (BH(0x52+i*4)&1023);
	for (i = 0; i < 3; ++i)
		words[6+i] = (BH(0x68+i*4)&2047) | ((BH(0x6a+i*4)&2047U)<<16);
	for (i = 0; i < 3; ++i) {
		words[9+i*2] = (result[i*3]&16383) | ((result[i*3+1]&16383U)<<16);
		words[10+i*2] = result[i*3+2]&16383;
	}
	for (i = 0; i < 3; ++i) {
		words[15+i*2] = ((BH(0x74+i*6)&1023U)<<16) | (p[T41_BCSH_P_RANGE+i*T41_BCSH_RANGE_BYTES]&1);
		words[16+i*2] = (BH(0x76+i*6)&1023) | ((BH(0x78+i*6)&1023U)<<16);
	}
	words[21] = (BH(0x86)&1) | ((BH(0x88)&32767U)<<16);
	words[22] = (BH(0x8a)&32767) | ((BH(0x8c)&32767U)<<16);
	words[23] = (BH(0x8e)&1023) | ((BH(0x90)&1023U)<<16);
	words[24] = (BH(0x92)&1023) | ((BH(0x94)&1023U)<<16);
	words[25] = (p[T41_BCSH_P_CGAIN_EN]&1) | ((BH(0x96)<<3)&65535) | ((BH(0x98)&8191U)<<16);
	words[26] = (BH(0x9a)&1023) | ((BH(0x9c)&1023U)<<16);
	words[27] = ((BH(0x9e)&8191U)<<16) | (BH(0xa0)&8191);
	words[28] = ((BH(0xa2)&8191U)<<16) | (BH(0xa4)&8191);
#undef BH
#undef BL
#undef EV_NODE
#undef EV_NODE_BELOW
#undef CT_NODE
#undef KNEE
#undef CGAIN
	return 0;
}

static inline int t41_bcsh_compute(const unsigned char *p, unsigned int bytes,
		unsigned int ct, unsigned int ev, const unsigned char *csc,
		unsigned int csc_bytes, unsigned int *words)
{
	return t41_bcsh_compute_api(p, bytes, ct, ev, csc, csc_bytes, NULL, NULL, words);
}
#endif
