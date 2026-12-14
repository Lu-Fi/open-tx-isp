/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) raw denoise (RDNS), module list 3, IQ bin section 6 (968
 * bytes): tisp_rdns_par_refresh (func_rdns_bin_para_update, the EV
 * interpolation (EV points at section + 0x39c; EV 0xffffffff at init gives
 * the last point), the gain interpolation, func_rdns_para_update, the slot
 * stores).  Block state as the vendor's word array (0x350 bytes).  QEMU
 * trace of the vendor module (openimp #388): list 3 word-equal.
 */
#ifndef TX_ISP_T33_RDNS_H
#define TX_ISP_T33_RDNS_H

#include "tx_isp_t33_blk.h"

#define T33_MOD_RDNS		3
#define T33_SEC_RDNS		6
#define T33_RDNS_SEC_BYTES	968U
#define T33_RDNS_WORDS		0xd4U

static const struct t33_tcmd t33_rdns_tmpl[] = {
	{ 0x26020, 1, 0 }, { 0x26040, 2, 0 }, { 0x260a0, 1, 0 }, { 0x260b4, 6, 0 }, { 0x26048, 8, 1 },
	{ 0x26068, 8, 1 }, { 0x26088, 6, 1 }, { 0x260a4, 4, 1 },
};

/* section copies: { bits, section offset, word } */
static const struct t33_vmap t33_rdns_bin[] = {
	{ 8, 0x4, 0x0 }, { 8, 0x5, 0x1 }, { 8, 0x334, 0x4c }, { 8, 0x335, 0x4d },
	{ 8, 0x336, 0x4e }, { 8, 0x337, 0x4f }, { 8, 0x338, 0x50 }, { 8, 0x339, 0x51 },
	{ 8, 0x33a, 0x52 }, { 8, 0x33b, 0x53 }, { 8, 0x33c, 0x54 }, { 8, 0x33d, 0x55 },
	{ 8, 0x33e, 0x56 }, { 8, 0x33f, 0x57 }, { 8, 0x340, 0x58 }, { 8, 0x341, 0x59 },
};

/* tisp_ev_intp_uint8_t: { bits, section offset, word } */
static const struct t33_vmap t33_rdns_evintp[] = {
	{ 8, 0x342, 0x5a }, { 8, 0x34d, 0x5b }, { 8, 0x358, 0x5c }, { 8, 0x363, 0x5d },
	{ 8, 0x36e, 0x5e }, { 8, 0x379, 0x5f }, { 8, 0x384, 0x60 }, { 8, 0x38f, 0x61 },
};

/* tisp_simple_intp_uint8_t / _uint16_t at the gain: { bits, section offset, word } */
static const struct t33_vmap t33_rdns_intp[] = {
	{ 8, 0x342, 0x5a }, { 8, 0x34d, 0x5b }, { 8, 0x358, 0x5c }, { 8, 0x363, 0x5d },
	{ 8, 0x36e, 0x5e }, { 8, 0x379, 0x5f }, { 8, 0x384, 0x60 }, { 8, 0x38f, 0x61 },
	{ 8, 0x6, 0x2 }, { 8, 0x11, 0x3 }, { 8, 0x1c, 0x4 }, { 8, 0x27, 0x5 },
	{ 8, 0x32, 0x6 }, { 8, 0x3d, 0x7 }, { 8, 0x48, 0x8 }, { 8, 0x53, 0x9 },
	{ 8, 0x5e, 0xa }, { 8, 0x69, 0xb }, { 8, 0x74, 0xc }, { 8, 0x7f, 0xd },
	{ 8, 0x8a, 0xe }, { 8, 0x95, 0xf }, { 8, 0xa0, 0x10 }, { 8, 0xab, 0x11 },
	{ 8, 0xb6, 0x12 }, { 8, 0xc1, 0x13 }, { 8, 0xcc, 0x14 }, { 8, 0xd7, 0x15 },
	{ 8, 0xe2, 0x16 }, { 8, 0xed, 0x17 }, { 8, 0xf8, 0x18 }, { 8, 0x103, 0x19 },
	{ 8, 0x10e, 0x1a }, { 8, 0x119, 0x1b }, { 8, 0x124, 0x1c }, { 8, 0x12f, 0x1d },
	{ 8, 0x13a, 0x1e }, { 8, 0x145, 0x1f }, { 8, 0x150, 0x20 }, { 8, 0x15b, 0x21 },
	{ 8, 0x166, 0x22 }, { 8, 0x171, 0x23 }, { 8, 0x17c, 0x24 }, { 8, 0x187, 0x25 },
	{ 8, 0x192, 0x26 }, { 8, 0x19d, 0x27 }, { 8, 0x1a8, 0x28 }, { 8, 0x1b3, 0x29 },
	{ 8, 0x1be, 0x2a }, { 8, 0x1c9, 0x2b }, { 8, 0x1d4, 0x2c }, { 8, 0x1df, 0x2d },
	{ 8, 0x1ea, 0x2e }, { 8, 0x1f5, 0x2f }, { 8, 0x200, 0x30 }, { 8, 0x20b, 0x31 },
	{ 8, 0x216, 0x32 }, { 8, 0x221, 0x33 }, { 8, 0x22c, 0x34 }, { 8, 0x237, 0x35 },
	{ 8, 0x242, 0x36 }, { 8, 0x24d, 0x37 }, { 8, 0x258, 0x38 }, { 8, 0x263, 0x39 },
	{ 8, 0x26e, 0x3a }, { 8, 0x279, 0x3b }, { 8, 0x284, 0x3c }, { 8, 0x28f, 0x3d },
	{ 8, 0x29a, 0x3e }, { 8, 0x2a5, 0x3f }, { 8, 0x2b0, 0x40 }, { 8, 0x2bb, 0x41 },
	{ 8, 0x2c6, 0x42 }, { 8, 0x2d1, 0x43 }, { 8, 0x2dc, 0x44 }, { 8, 0x2e7, 0x45 },
	{ 8, 0x2f2, 0x46 }, { 8, 0x2fd, 0x47 }, { 8, 0x308, 0x48 }, { 8, 0x313, 0x49 },
	{ 8, 0x31e, 0x4a }, { 8, 0x329, 0x4b },
};

/* rdns_dns_str_quantify */
static const u16 t33_rdns_str_q[256] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19,
	21, 23, 25, 27, 29, 32, 35, 38, 41, 44, 47, 50, 53, 56, 60, 64,
	68, 72, 76, 80, 84, 88, 92, 96, 101, 106, 111, 116, 121, 126, 131, 136,
	141, 147, 153, 159, 165, 171, 177, 183, 189, 195, 201, 208, 215, 222, 229, 236,
	243, 250, 257, 264, 271, 279, 287, 295, 303, 311, 319, 327, 335, 343, 352, 361,
	370, 379, 388, 397, 406, 415, 424, 433, 442, 451, 460, 469, 478, 487, 496, 505,
	514, 523, 532, 541, 550, 559, 568, 577, 586, 595, 604, 613, 622, 631, 640, 649,
	658, 667, 676, 685, 694, 703, 712, 721, 730, 739, 748, 757, 766, 775, 784, 793,
	802, 811, 820, 829, 838, 847, 856, 865, 874, 883, 892, 901, 910, 919, 928, 937,
	946, 955, 964, 973, 982, 991, 1000, 1009, 1018, 1027, 1036, 1045, 1054, 1063, 1072, 1081,
	1090, 1099, 1108, 1117, 1126, 1135, 1144, 1153, 1162, 1171, 1180, 1189, 1198, 1207, 1216, 1225,
	1234, 1243, 1252, 1261, 1270, 1279, 1288, 1297, 1306, 1315, 1324, 1333, 1342, 1351, 1360, 1369,
	1378, 1387, 1396, 1405, 1414, 1423, 1432, 1441, 1450, 1459, 1468, 1477, 1486, 1495, 1504, 1513,
	1522, 1531, 1540, 1549, 1558, 1568, 1578, 1588, 1598, 1608, 1618, 1628, 1639, 1650, 1661, 1672,
	1684, 1696, 1708, 1721, 1734, 1747, 1761, 1775, 1790, 1805, 1821, 1837, 1854, 1872, 1891, 1911,
	1932, 1954, 1977, 2001, 2027, 2055, 2085, 2117, 2152, 2190, 2232, 2278, 2329, 2387, 2453, 2529,
};

/* rdns_sigma_quantify */
static inline int t33_rdns_sigma_q(int x)
{
	if (x > 0x3f) {
		if (x < 0x80)
			x = (x - 0x30) * 4;
		else if (x < 0xc0)
			x = (x - 0x6c) * 0x10;
		else
			x = (x - 0xab) * 0x40;
	}
	return x < 0x1000 ? x : 0xfff;
}

/* rdns_func_val_lut: four thresholds from sigma and strength (weights as SDNS) */
static inline void t33_rdns_val_lut(int sigma, u32 str, u32 *out)
{
	int s = t33_rdns_sigma_q(sigma), q = t33_rdns_str_q[str & 0xff], d;
	unsigned int k;

	for (k = 0; k < 4; k++) {
		/* s^2 - (u32)((-w * q^2) >> 23), the vendor's 64-bit product */
		d = s * s - (int)(u32)((unsigned long long)(-(long long)t33_sdns_w[k] * (long long)(q * q)) >> 23);
		out[k] = d < 0xffe001 ? (u32)t33_fix_sqrt(d, 1, 17) : 0xfff;
	}
}

/* func_rdns_para_update copies */
static const struct t33_vcopy t33_rdns_copy[] = {
	{ 0x62, 0x0, 0, 0 }, { 0x63, 0x1, 0, 0 }, { 0x64, 0x2, 0, 0 }, { 0x65, 0x3, 0, 0 },
	{ 0x66, 0x4, 0, 0 }, { 0x67, 0x5, 0, 0 }, { 0x68, 0x6, 0, 0 }, { 0x69, 0x7, 0, 0 },
	{ 0x6a, 0x8, 0, 0 }, { 0x6b, 0x9, 0, 0 }, { 0x6c, 0xa, 0, 0 }, { 0x6d, 0xb, 0, 0 },
	{ 0x6e, 0xc, 0, 0 }, { 0x6f, 0xd, 0, 0 }, { 0x70, 0xe, 0, 0 }, { 0x71, 0xf, 0, 0 },
	{ 0x72, 0x10, 0, 0 }, { 0x73, 0x11, 0, 0 }, { 0x74, 0x12, 0, 0 }, { 0x75, 0x13, 0, 0 },
	{ 0x76, 0x14, 0, 0 }, { 0x77, 0x15, 0, 0 }, { 0x78, 0x16, 0, 0 }, { 0x79, 0x17, 0, 0 },
	{ 0x7a, 0x18, 0, 0 }, { 0x7b, 0x19, 0, 0 }, { 0x7c, 0x1a, 0, 0 }, { 0x7d, 0x1b, 0, 0 },
	{ 0x7e, 0x1c, 0, 0 }, { 0x7f, 0x1d, 0, 0 }, { 0x80, 0x1e, 0, 0 }, { 0x81, 0x1f, 0, 0 },
	{ 0x82, 0x20, 0, 0 }, { 0x83, 0x21, 0, 0 }, { 0x84, 0x22, 0, 0 }, { 0x85, 0x23, 0, 0 },
	{ 0x86, 0x24, 0, 0 }, { 0x87, 0x25, 0, 0 }, { 0x88, 0x26, 0, 0 }, { 0x89, 0x27, 0, 0 },
	{ 0x8a, 0x28, 0, 0 }, { 0x8b, 0x29, 0, 0 }, { 0x8c, 0x2a, 0, 0 }, { 0x8d, 0x2b, 0, 0 },
	{ 0x8e, 0x2c, 0, 0 }, { 0x8f, 0x2d, 0, 0 }, { 0x90, 0x2e, 0, 0 }, { 0x91, 0x2f, 0, 0 },
	{ 0x92, 0x30, 0, 0 }, { 0x93, 0x31, 0, 0 }, { 0x94, 0x32, 0, 0 }, { 0x95, 0x33, 0, 0 },
	{ 0x96, 0x34, 0, 0 }, { 0x97, 0x35, 0, 0 }, { 0x98, 0x36, 0, 0 }, { 0x99, 0x37, 0, 0 },
	{ 0x9a, 0x38, 0, 0 }, { 0x9b, 0x39, 0, 0 }, { 0x9c, 0x3a, 0, 0 }, { 0x9d, 0x3b, 0, 0 },
	{ 0x9e, 0x3c, 0, 0 }, { 0x9f, 0x3d, 0, 0 }, { 0xa0, 0x3e, 0, 0 }, { 0xa1, 0x3f, 0, 0 },
	{ 0xa2, 0x40, 0, 0 }, { 0xa3, 0x41, 0, 0 }, { 0xa4, 0x42, 0, 0 }, { 0xa5, 0x43, 0, 0 },
	{ 0xa6, 0x44, 0, 0 }, { 0xa7, 0x45, 0, 0 }, { 0xb4, 0x4c, 0, 0 }, { 0xb7, 0x4d, 0, 0 },
	{ 0xb8, 0x4e, 0, 0 }, { 0xb9, 0x4f, 0, 0 }, { 0xba, 0x50, 0, 0 }, { 0xbb, 0x51, 0, 0 },
	{ 0xbc, 0x52, 0, 0 }, { 0xbd, 0x53, 0, 0 }, { 0xbe, 0x54, 0, 0 }, { 0xbf, 0x55, 0, 0 },
	{ 0xc0, 0x56, 0, 0 }, { 0xc1, 0x57, 0, 0 }, { 0xc2, 0x58, 0, 0 }, { 0xc3, 0x59, 0, 0 },
	{ 0xc4, 0x5a, 0, 0 }, { 0xc5, 0x5b, 0, 0 }, { 0xc6, 0x5c, 0, 0 }, { 0xc7, 0x5d, 0, 0 },
	{ 0xc9, 0x5e, 0, 0 }, { 0xca, 0x5f, 0, 0 }, { 0xcb, 0x60, 0, 0 }, { 0xcc, 0x61, 0, 0 },
};

/*
 * Block words of t33_rdns_para (u32 words of the 0x350-byte state).  The
 * EV / gain interpolation (t33_rdns_intp) fills INTP0 .. INTP7; the three
 * (sigma, strength) pairs A / B / C are its last table points and select
 * the three four-entry threshold tables THRESH_A .. THRESH_C.  BLC / DG are
 * the list fields, and the two value / shift pairs are the
 * isp_rdns_update_value_ks results that list words 12 / 13 carry.
 */
enum {
	T33_RDNS_V_INTP0	= 0x5a,
	T33_RDNS_V_INTP1,
	T33_RDNS_V_INTP2,
	T33_RDNS_V_INTP3,
	T33_RDNS_V_INTP4,
	T33_RDNS_V_INTP5,
	T33_RDNS_V_INTP6,
	T33_RDNS_V_INTP7,
	T33_RDNS_V_SIGMA_A	= 0x4a,
	T33_RDNS_V_STRENGTH_A	= 0x47,
	T33_RDNS_V_THRESH_A	= 0xa8,	/* four 12-bit thresholds */
	T33_RDNS_V_SIGMA_B	= 0x49,
	T33_RDNS_V_STRENGTH_B	= 0x46,
	T33_RDNS_V_THRESH_B	= 0xac,
	T33_RDNS_V_SIGMA_C	= 0x4b,
	T33_RDNS_V_STRENGTH_C	= 0x48,
	T33_RDNS_V_THRESH_C	= 0xb0,
	T33_RDNS_V_SEC_OPTION	= 0x4c,	/* the section's option byte (t33_rdns_copy) */
	T33_RDNS_V_OPTION	= 0xb4,	/* its bit 0 reaches list word 3 */
	T33_RDNS_V_BLC		= 0xb5,
	T33_RDNS_V_DG		= 0xb6,
	T33_RDNS_V_KS0_VALUE	= 0xc8,	/* 5 bit slope value (list word 12 low half) */
	T33_RDNS_V_KS0_SHIFT	= 0xce,	/* its shift (list word 13 low half) */
	T33_RDNS_V_KS1_VALUE	= 0xcd,	/* 6 bit slope value (list word 12 high half) */
	T33_RDNS_V_KS1_SHIFT	= 0xcf,	/* its shift (list word 13 high half) */
};

/*
 * func_rdns_para_update after the copies; blc: BLC list slot 3 (0x3044),
 * dg: DG list slot 3 (0x4060), as the vendor reads them with
 * tisp_reg_read_t33.
 */
static inline void t33_rdns_para(u32 *v, u32 blc, u32 dg)
{
	t33_rdns_val_lut((int)v[T33_RDNS_V_SIGMA_A], v[T33_RDNS_V_STRENGTH_A],
			 &v[T33_RDNS_V_THRESH_A]);
	t33_rdns_val_lut((int)v[T33_RDNS_V_SIGMA_B], v[T33_RDNS_V_STRENGTH_B],
			 &v[T33_RDNS_V_THRESH_B]);
	t33_rdns_val_lut((int)v[T33_RDNS_V_SIGMA_C], v[T33_RDNS_V_STRENGTH_C],
			 &v[T33_RDNS_V_THRESH_C]);
	v[T33_RDNS_V_OPTION] = v[T33_RDNS_V_SEC_OPTION];
	v[T33_RDNS_V_BLC] = blc & 0xffff;
	v[T33_RDNS_V_DG] = (dg & 0xffff) >> 4;
	/* isp_rdns_update_value_ks (8, 4 / 5, 1) */
	t33_itp_ks(t33_iabs((int)(v[T33_RDNS_V_INTP3] - v[T33_RDNS_V_INTP2])),
		   t33_iabs((int)(v[T33_RDNS_V_INTP1] - v[T33_RDNS_V_INTP0])), 5, 9,
		   &v[T33_RDNS_V_KS0_VALUE], &v[T33_RDNS_V_KS0_SHIFT]);
	t33_itp_ks(t33_iabs((int)(v[T33_RDNS_V_INTP7] - v[T33_RDNS_V_INTP6])),
		   t33_iabs((int)(v[T33_RDNS_V_INTP5] - v[T33_RDNS_V_INTP4])), 6, 9,
		   &v[T33_RDNS_V_KS1_VALUE], &v[T33_RDNS_V_KS1_SHIFT]);
}

#define T33_RDNS_SEC_WORD	0xd0	/* rdnsInfo word: the RDNS section pointer */

/* func_rdns_bin_para_update: the bin bytes of the section (binary oracle block rdnspar) */
static inline void t33_rdns_bin_para_update(u32 *v, const u8 *sec)
{
	t33_vb_bin(v, sec, t33_rdns_bin, ARRAY_SIZE(t33_rdns_bin));
}

/*
 * func_rdns_para_update (block rdnspar): the copies, then the LUT / ks part;
 * blc / dg: what the vendor reads with tisp_reg_read_t33 (BLC / DG list slot 3).
 */
static inline void t33_rdns_para_update(u32 *v, u32 blc, u32 dg)
{
	t33_vb_copy(v, t33_rdns_copy, ARRAY_SIZE(t33_rdns_copy));
	t33_rdns_para(v, blc, dg);
}

/* list stores (slots of t33_rdns_tmpl) */
static inline void t33_rdns_store(const u32 *v, u32 *l)
{
	T33_SW(l, 8, ((v[0xc5] & 0xff) << 0x10) | (v[0xc4] & 0xff));
	T33_SW(l, 9, ((v[0xc7] & 0xf) << 0x10) | (v[0xc6] & 0xf));
	T33_SW(l, 10, ((v[0xca] & 0xff) << 0x10) | (v[0xc9] & 0xff));
	T33_SW(l, 11, ((v[0xcc] & 0x1f) << 0x10) | (v[0xcb] & 0x1f));
	T33_SW(l, 12, ((v[0xcd] & 0x3f) << 0x10) | (v[0xc8] & 0x1f));
	T33_SW(l, 13, ((v[0xcf] & 0xf) << 0x10) | (v[0xce] & 0xf));
	T33_SW(l, 4, ((v[0x65] & 7) << 8) | ((v[0x66] & 3) << 0x10) | (v[0x64] & 7) | ((v[0x67] & 3) << 0x18));
	T33_SW(l, 15, ((v[0x69] & 0x3f) << 8) | ((v[0x6a] & 0x3f) << 0x10) | (v[0x68] & 0x3f) | ((v[0x6b] & 0x3f) << 0x18));
	T33_SW(l, 16, ((v[0x6d] & 0x3f) << 8) | ((v[0x6e] & 0x3f) << 0x10) | (v[0x6c] & 0x3f) | ((v[0x6f] & 0x3f) << 0x18));
	T33_SW(l, 17, ((v[0x71] & 0x3f) << 8) | ((v[0x72] & 0x3f) << 0x10) | (v[0x70] & 0x3f) | ((v[0x73] & 0x3f) << 0x18));
	T33_SW(l, 18, ((v[0x75] & 0x3f) << 8) | ((v[0x76] & 0x3f) << 0x10) | (v[0x74] & 0x3f) | ((v[0x77] & 0x3f) << 0x18));
	T33_SW(l, 19, ((v[0x79] & 0x3f) << 8) | ((v[0x7a] & 0x3f) << 0x10) | (v[0x78] & 0x3f) | ((v[0x7b] & 0x3f) << 0x18));
	T33_SW(l, 20, ((v[0x7d] & 0x3f) << 8) | ((v[0x7e] & 0x3f) << 0x10) | (v[0x7c] & 0x3f) | ((v[0x7f] & 0x3f) << 0x18));
	T33_SW(l, 21, ((v[0x81] & 0x3f) << 8) | ((v[0x82] & 0x3f) << 0x10) | (v[0x80] & 0x3f) | ((v[0x83] & 0x3f) << 0x18));
	T33_SW(l, 22, ((v[0x85] & 0x3f) << 8) | ((v[0x86] & 0x3f) << 0x10) | (v[0x84] & 0x3f) | ((v[0x87] & 0x3f) << 0x18));
	T33_SW(l, 24, ((v[0x89] & 0x3f) << 8) | ((v[0x8a] & 0x3f) << 0x10) | (v[0x88] & 0x3f) | ((v[0x8b] & 0x3f) << 0x18));
	T33_SW(l, 25, ((v[0x8d] & 0x3f) << 8) | ((v[0x8e] & 0x3f) << 0x10) | (v[0x8c] & 0x3f) | ((v[0x8f] & 0x3f) << 0x18));
	T33_SW(l, 26, ((v[0x91] & 0x3f) << 8) | ((v[0x92] & 0x3f) << 0x10) | (v[0x90] & 0x3f) | ((v[0x93] & 0x3f) << 0x18));
	T33_SW(l, 27, ((v[0x95] & 0x3f) << 8) | ((v[0x96] & 0x3f) << 0x10) | (v[0x94] & 0x3f) | ((v[0x97] & 0x3f) << 0x18));
	T33_SW(l, 28, ((v[0x99] & 0x3f) << 8) | ((v[0x9a] & 0x3f) << 0x10) | (v[0x98] & 0x3f) | ((v[0x9b] & 0x3f) << 0x18));
	T33_SW(l, 29, ((v[0x9d] & 0x3f) << 8) | ((v[0x9e] & 0x3f) << 0x10) | (v[0x9c] & 0x3f) | ((v[0x9f] & 0x3f) << 0x18));
	T33_SW(l, 30, ((v[0xa1] & 0x3f) << 8) | ((v[0xa2] & 0x3f) << 0x10) | (v[0xa0] & 0x3f) | ((v[0xa3] & 0x3f) << 0x18));
	T33_SW(l, 31, ((v[0xa5] & 0x3f) << 8) | ((v[0xa6] & 0x3f) << 0x10) | (v[0xa4] & 0x3f) | ((v[0xa7] & 0x3f) << 0x18));
	T33_SW(l, 33, ((v[0xa9] & 0xfff) << 0x10) | (v[0xa8] & 0xfff));
	T33_SW(l, 34, ((v[0xab] & 0xfff) << 0x10) | (v[0xaa] & 0xfff));
	T33_SW(l, 35, ((v[0xad] & 0xfff) << 0x10) | (v[0xac] & 0xfff));
	T33_SW(l, 36, ((v[0xaf] & 0xfff) << 0x10) | (v[0xae] & 0xfff));
	T33_SW(l, 37, ((v[0xb1] & 0xfff) << 0x10) | (v[0xb0] & 0xfff));
	T33_SW(l, 38, ((v[0xb3] & 0xfff) << 0x10) | (v[0xb2] & 0xfff));
	T33_SW(l, 3, ((v[0x63] & 3) << 0x10) | ((v[0xb4] & 1) << 0x18) | (v[0x62] & 7));
	T33_SW(l, 6, ((v[0xb6] & 0x1fff) << 0x10) | (v[0xb5] & 0x1ff));
	T33_SW(l, 40, (v[0xb7] & 0xff) | (v[0xba] << 0x18) | ((v[0xb8] & 0xff) << 8) | ((v[0xb9] & 0xff) << 0x10));
	T33_SW(l, 41, (v[0xbb] & 0xff) | (v[0xbe] << 0x18) | ((v[0xbc] & 0xff) << 8) | ((v[0xbd] & 0xff) << 0x10));
	T33_SW(l, 42, (v[0xbf] & 0xff) | (v[0xc2] << 0x18) | ((v[0xc0] & 0xff) << 8) | ((v[0xc1] & 0xff) << 0x10));
	T33_SW(l, 43, v[0xc3] & 0xff);
	T33_SW(l, 1, 1);
}

/*
 * Block init at gain (16.16) into list l (capacity cap words); v:
 * T33_RDNS_WORDS words of block state.  Returns the list length.
 */
static inline int t33_rdns_init(const u8 *sec, u32 gain, u32 ev, u32 blc, u32 dg, u32 *v, u32 *l, u32 cap)
{
	int len = t33_rcfg_tmpl_init(l, cap, t33_rdns_tmpl, ARRAY_SIZE(t33_rdns_tmpl));
	unsigned int k;

	for (k = 0; k < T33_RDNS_WORDS; k++)
		v[k] = 0;
	t33_rdns_bin_para_update(v, sec);
	t33_vb_evintp(v, sec, ev, sec + 0x39c, t33_rdns_evintp, ARRAY_SIZE(t33_rdns_evintp));
	t33_vb_intp(v, sec, gain, t33_rdns_intp, ARRAY_SIZE(t33_rdns_intp));
	t33_rdns_para_update(v, blc, dg);
	if (len > 0)
		t33_rdns_store(v, l);
	return len;
}

#endif /* TX_ISP_T33_RDNS_H */
