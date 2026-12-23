/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) LSF, module list 37 (0x25), registers 0x25040..0x25134: the
 * LSF part of tisp_lce_init (IQ bin section 15, the LCE section).
 *
 *  - tisp_rcfg_lsf_reg_init: the list layout (70 words, nine commands).
 *  - tisp_lce_malloc_cfg: the 0x2420-byte LSF buffer into slots 7 and 8
 *    (0x25068 / 0x2506c; the vendor stores slot 8 straight into the list).
 *  - tisp_lce_bin_para_update, the init's EV / BV interpolations of the u8
 *    tables and func_lce_para_update: the register fields from the section
 *    (after tisp_lce_size_para_calc, t33_lce_size), the 7 x 7 Gauss low pass
 *    (tisp_lce_gauss_lpf, ten Q12 weights of a quadrant) and four sets of 32
 *    Gauss weights (tisp_lce_gauss_wgt) packed four to a port word.
 *  - the mode with sec[0x2fb] = sec[0xc8] = 1 also stores the 0x4840-byte
 *    histogram buffer into slot 5 (the LCE list is then not built either,
 *    t33_lce_init).
 *
 * The vendor runs list 37 only from its LCE interrupt (tisp_lce_interrupt_static:
 * statistics part address into slot 4, slot 5 = histogram buffer, slot 0x45 = 1,
 * started when 0x25040 reads 0); its stream-on (tisp_rcfg_t33_write_all_reg)
 * does not start it.  func_lce_para_update also writes the four weight sets
 * back into the section (+0x117, +0x137, +0x1a3, +0x1c3); so does ours (s is
 * the driver's copy).  Checked against the vendor module's list 37 memory
 * after its init (QEMU, openimp #388).
 */
#ifndef TX_ISP_T33_LSF_H
#define TX_ISP_T33_LSF_H

#include "tx_isp_t33_lce.h"
#include "tx_isp_t32_lcetg.h"

#define T33_MOD_LSF		37
#define T33_LSF_BUF_BYTES	0x2420U		/* slots 7 / 8 */
#define T33_LSF_HIST_BYTES	0x4840U		/* slot 5 */
#define T33_LSF_SLOT_STAT	4
#define T33_LSF_SLOT_HIST	5
#define T33_LSF_SLOT_START	0x45

static const struct t33_tcmd t33_lsf_tmpl[] = {
	{ 0x25040, 5, 0 }, { 0x25068, 13, 0 }, { 0x250e0, 5, 0 }, { 0x25054, 5, 1 },
	{ 0x250a0, 8, 1 }, { 0x250c0, 8, 1 }, { 0x250f8, 8, 1 }, { 0x25118, 8, 1 },
	{ 0x25040, 1, 1 },
};

#define T33_LSF_S_LPF_SIGMA	0x1f	/* 11-point u8 table: sigma of the 7 x 7 low pass */

/*
 * list 37: slot, kind, shift, section offset, mask (func_lce_para_update).
 * Two filter stages of the same layout (0x25078.. and 0x25090..) and the
 * size fields of t33_lce_size.
 */
static const struct t33_lce_field t33_lsf_map[] = {
	/* 0x2505c .. 0x2506c: remainders, cell and pixel reciprocals */
	{ 9, T33_LCE_F_U8, 8, T33_LCE_S_REM_H, 0xf }, { 9, T33_LCE_F_U8, 0, T33_LCE_S_REM_W, 0x1f },
	{ 0xa, T33_LCE_F_U16, 0, T33_LCE_S_CELL_RCP + 0, 0xffff }, { 0xa, T33_LCE_F_U16, 16, T33_LCE_S_CELL_RCP + 2, 0xffff },
	{ 0xb, T33_LCE_F_U16, 0, T33_LCE_S_CELL_RCP + 4, 0xffff }, { 0xb, T33_LCE_F_U16, 16, T33_LCE_S_CELL_RCP + 6, 0xffff },
	{ 0xc, T33_LCE_F_U32, 0, T33_LCE_S_PIXELS, 0x7fffff },
	{ 0xd, T33_LCE_F_U8, 0, T33_LCE_S_PIXEL_RCP, 0x7ff },
	/* 0x25070 */
	{ 0xe, T33_LCE_F_U8, 0, T33_LCE_S_LSF_EN, 1 }, { 0xe, T33_LCE_F_U8, 4, 0xc9, 1 },
	{ 0xe, T33_LCE_F_U8, 8, 0x2ca, 0x3f }, { 0xe, T33_LCE_F_TAB8, 24, 0xb8, 0xff },
	/* first stage */
	{ 0xf, T33_LCE_F_U8, 0, 0xd7, 1 }, { 0xf, T33_LCE_F_TAB8, 8, 0xcc, 0x1f }, { 0xf, T33_LCE_F_U8, 16, 0xcb, 0x1f },
	{ 0x10, T33_LCE_F_U8, 0, 0xd8, 0xff }, { 0x10, T33_LCE_F_U8, 16, 0xd9, 0xff },
	{ 0x11, T33_LCE_F_TAB8, 0, 0xda, 0xff }, { 0x11, T33_LCE_F_TAB8, 8, 0xe5, 0xff },
	{ 0x11, T33_LCE_F_TAB8, 16, 0xf0, 0xff }, { 0x11, T33_LCE_F_TAB8, 24, 0xfb, 0xff },
	{ 0x12, T33_LCE_F_U8, 0, 0x111, 0xff }, { 0x12, T33_LCE_F_U8, 8, 0x112, 0xff },
	{ 0x12, T33_LCE_F_U8, 16, 0x113, 0xff }, { 0x12, T33_LCE_F_TAB8, 24, 0x106, 0xff },
	{ 0x13, T33_LCE_F_U8, 0, 0x114, 1 }, { 0x13, T33_LCE_F_U8, 8, 0x115, 1 }, { 0x13, T33_LCE_F_U8, 16, 0x116, 1 },
	/* second stage */
	{ 0x15, T33_LCE_F_U8, 0, 0x163, 1 }, { 0x15, T33_LCE_F_TAB8, 8, 0x158, 0x1f }, { 0x15, T33_LCE_F_U8, 16, 0x157, 0x1f },
	{ 0x16, T33_LCE_F_U8, 0, 0x164, 0xff }, { 0x16, T33_LCE_F_U8, 16, 0x165, 0xff },
	{ 0x17, T33_LCE_F_TAB8, 0, 0x166, 0xff }, { 0x17, T33_LCE_F_TAB8, 8, 0x171, 0xff },
	{ 0x17, T33_LCE_F_TAB8, 16, 0x17c, 0xff }, { 0x17, T33_LCE_F_TAB8, 24, 0x187, 0xff },
	{ 0x18, T33_LCE_F_U8, 0, 0x19d, 0xff }, { 0x18, T33_LCE_F_U8, 8, 0x19e, 0xff },
	{ 0x18, T33_LCE_F_U8, 16, 0x19f, 0xff }, { 0x18, T33_LCE_F_TAB8, 24, 0x192, 0xff },
	{ 0x19, T33_LCE_F_U8, 0, 0x1a0, 1 }, { 0x19, T33_LCE_F_U8, 8, 0x1a1, 1 }, { 0x19, T33_LCE_F_U8, 16, 0x1a2, 1 },
};

/*
 * The four sets of 32 Gauss weights: parameter triple k of the section,
 * the section offset the vendor writes the set back to, its first list slot
 * (eight port words).
 */
static const struct {
	u16 back;
	u8 slot;
} t33_lsf_wgt[4] = {
	{ 0x1a3, 0x33 }, { 0x1c3, 0x3c }, { 0x117, 0x21 }, { 0x137, 0x2a },
};

/*
 * tisp_lce_gauss_lpf: 7 x 7 kernel e^-(r^2 / sigma^2) (sigma at least 9),
 * normalised to 0x1000 (the centre takes the rounding rest); out gets the
 * ten weights of the upper left quadrant, centre first.
 */
static inline void t33_lce_gauss_lpf(u32 sigma, u32 out[10])
{
	u32 w[7][7];
	u16 q[7][7];
	u32 sigma_sq, tot = 0, r, c, u5 = 9;
	u16 sum = 0;
	int dy, dx;

	if (sigma < 9)
		sigma = 9;
	sigma_sq = sigma * sigma;
	for (dy = -3; dy <= 3; dy++) {
		for (dx = -3; dx <= 3; dx++) {
			u32 r2 = (u32)(dx * dx + dy * dy) & 0xff;
			int e = (int)t32_calc_exp((r2 * 0x80000U + (sigma_sq >> 1)) / sigma_sq, 15, 10, 8);
			u32 v = (u32)t32_lce_sdiv((u32)((e >> 1) + 0x100000), (u32)e);

			w[dy + 3][dx + 3] = v;
			tot += v;
		}
	}
	for (r = 0; r < 7; r++)
		for (c = 0; c < 7; c++) {
			q[r][c] = (u16)t32_tp_div64((unsigned long long)(long long)(int)w[r][c] << 12, (unsigned long long)(long long)(int)tot);
			sum = (u16)(sum + q[r][c]);
		}
	if (sum != 0x1000)
		q[3][3] = (u16)(q[3][3] + 0x1000 - sum);
	for (r = 0; r < 4; r++) {
		for (c = r; c < 4; c++)
			out[(r + u5 - c) & 0xff] = q[r][c];
		u5 = (u5 + r - 4) & 0xff;
	}
}

/* tisp_lce_gauss_wgt (T33: all 32 weights): scale / e^((8 i - centre)^2 / (2 sigma^2)) */
static inline void t33_lce_gauss_wgt(u32 scale, u32 sigma, u32 centre, u8 w[32])
{
	u32 den = (sigma * 2) * sigma;
	int i, dist;

	for (i = 0; i < 32; i++) {
		u32 expv;

		dist = 8 * i - (int)centre;
		expv = t32_calc_exp(t32_lce_sdiv((u32)(dist * dist * 0x1000) + (u32)((int)den >> 1), den),
				    10, 12, 12);
		w[i] = (u8)t32_lce_sdiv((u32)((int)expv >> 1) + scale * 0x1000, expv);
	}
}

/* four weights into one port word, byte k from w[k] */
static inline u32 t33_lsf_pack4(const u8 *w)
{
	return (u32)w[0] | (u32)w[1] << 8 | (u32)w[2] << 16 | (u32)w[3] << 24;
}

/*
 * List 37 into l (capacity cap words).  s: the driver's copy of section 15
 * after t33_lce_size (the weight sets are written back into it), ev / bv the
 * exposure values (0 at init), buf the physical address of the LSF buffer,
 * hist the one of the histogram buffer (stored only in the LSF mode).
 * Returns the list length.
 */
static inline int t33_lsf_init(u8 *s, u32 ev, u32 bv, u32 buf, u32 hist, u32 *l, u32 cap)
{
	int isbv = s[T33_LCE_S_BV_MODE] != 0, len;
	u32 lpf[10], k, j;
	u8 w[32];

	len = t33_rcfg_tmpl_init(l, cap, t33_lsf_tmpl, ARRAY_SIZE(t33_lsf_tmpl));
	if (len <= 0)
		return len;
	/* tisp_lce_malloc_cfg */
	T33_SW(l, 7, buf);
	T33_SW(l, 8, buf);
	if (t33_lce_lsf_mode(s))
		T33_SW(l, T33_LSF_SLOT_HIST, hist);
	/* func_lce_para_update: the low pass at the EV's sigma, five words of two weights */
	t33_lce_gauss_lpf(t33_intp_u8(isbv ? bv : ev, s + (isbv ? T33_LCE_S_BV_KNOT : T33_LCE_S_EV_KNOT),
				      s + T33_LSF_S_LPF_SIGMA, isbv) & 0xff, lpf);
	for (k = 0; k < 5; k++)
		T33_SW(l, 0x1b + k, (lpf[2 * k + 1] & 0xfffU) << 16 | (lpf[2 * k] & 0xfffU));
	/* the four weight sets: into their ports and back into the section */
	for (k = 0; k < ARRAY_SIZE(t33_lsf_wgt); k++) {
		const u8 *par = s + T33_LCE_S_GAUSS + 3 * k;

		t33_lce_gauss_wgt(par[0], par[1], par[2], w);
		memcpy(s + t33_lsf_wgt[k].back, w, sizeof(w));
		for (j = 0; j < 8; j++)
			T33_SW(l, t33_lsf_wgt[k].slot + j, t33_lsf_pack4(w + 4 * j));
	}
	/* bit 16 of 0x2506c: the soft update state is not 4; then every field of the section */
	T33_SW(l, 0xd, (u32)(s[T33_LCE_S_SOFT] != 4) << 16);
	t33_lce_fields(s, ev, bv, t33_lsf_map, ARRAY_SIZE(t33_lsf_map), l);
	return len;
}

#endif /* TX_ISP_T33_LSF_H */
