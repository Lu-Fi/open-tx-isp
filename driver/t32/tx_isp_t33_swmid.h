/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 day/night parameter switches: tisp_ccm_switch_para, tisp_csccr_switch_para,
 * tisp_defog_switch_para, tisp_lsc_switch_para.  The block callees (interpolation, register
 * writes, list refresh) are ported / proven elsewhere and are called by their vendor names.
 * Per-channel block states are the vendor's pointer arrays (tparamsP, ccm_para, csccrInfo,
 * defog_info, lsc_para) indexed by channel.
 */
#ifndef TX_ISP_T33_SWMID_H
#define TX_ISP_T33_SWMID_H

#include "tx_isp_t33_blk.h"

#ifndef T33_SW_GLUE	/* the driver maps the callee names (tx_isp_t32_hw.c, before t33_sw_tone) */
extern int tisp_ccm_interp_by_ct(u32 idx, u32 ct, u32 force);
extern int tisp_ccm_interp_by_ev(u32 idx, u32 pad, u32 ev_lo, u32 ev_hi, u32 force);
extern int tisp_ccm_no_interp(u32 idx);
extern int tisp_ccm_calc_para_refresh(u32 idx);
extern int tisp_ccm_write_reg(u32 idx, u32 mode);
extern int tisp_csccr_para_refresh_by_mode(u32 mode, u32 zero);
extern int tisp_csccr_sync_api_para(u32 idx, u32 one);
extern int tisp_csccr_bin_par_update(u32 idx);
extern int defog_count_weight35abc(u32 idx, u32 a, u32 b, u32 c, u8 *p0, u8 *p1, u8 *p2, u8 *p3,
				   u8 *p4, u8 *p5, u8 *p6);
extern int tisp_defog_write_reg_para1(u32 idx);
extern int tisp_defog_interp_trans_k(u32 idx, u32 k, u8 *p0, u8 *p1, u8 *p2, u8 *p3, u8 *p4, u8 *p5,
				     u8 *p6);
extern int tisp_defog_update_reg_para2(u32 idx);
extern int tisp_defog_write_reg_para2(u32 idx);
extern int tisp_defog_write_reg_para3(u32 idx, u32 zero);
extern int tisp_lsc_lut_valid_check(u32 h, u32 w, u32 mh, u32 mw, u8 *p0, u8 *p1, u8 *p2, u8 *p3,
				    u8 *p4, u8 *p5, u8 *p6);
extern int tisp_lsc_interp_by_tgain(u32 idx, u32 gain, u32 force);
extern int tisp_lsc_interp_by_ct(u32 idx, u32 ct, u32 force);
extern int func_lsc_para_update(u32 idx);
extern int tisp_lsc_write_reg(u32 idx, u32 mode);
#endif
extern int t33_swmid_reg_write(u32 idx, u32 list, u32 slot, u32 val) __asm__("tisp_reg_write_t33");
extern int t33_swmid_printf(int lvl, const char *fmt, ...) __asm__("isp_printf");

static inline u32 t33_swmid_w(const void *p)
{
	return (u32)(unsigned long)p;
}

static inline u8 *t33_swmid_p(u32 w)
{
	return (u8 *)(unsigned long)w;
}

static inline void t33_swmid_put16(u8 *p, u16 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
}

static inline void t33_swmid_put32(u8 *p, u32 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
	p[2] = (u8)(v >> 16);
	p[3] = (u8)(v >> 24);
}

/* tisp_ccm_switch_para */
static inline int t33_ccm_switch_para(u32 idx, u8 *const *tp, u32 *const *ccm_para, u8 *refresh)
{
	u8 *p = tp[idx];
	u32 *info = ccm_para[idx];

	info[0] = t33_swmid_w(p + 21536);
	p[23419] = 0;
	tisp_ccm_interp_by_ct(idx, info[4], 1);
	info = ccm_para[idx];
	tisp_ccm_interp_by_ev(idx, info[4], info[2], info[3], 1);
	tisp_ccm_no_interp(idx & 0xff);
	tisp_ccm_calc_para_refresh(idx);
	tisp_ccm_write_reg(idx, 0);
	*refresh = 1;
	return 0;
}

#define T33_SWMID_CSCCR_SEC_OFF	17880U	/* tparamsP + X: the CSCCR IQ section (tx_isp_t33_initC.h) */

/*
 * tisp_csccr_switch_para: csccrInfo[] words 0 / 1 are the C / Y gain and the
 * bytes 8 / 9 / 10 of word 2 the Y output minimum, input minimum and output
 * range (the vendor layout, tx_isp_t32_hw.c t33_csccr_info_init).
 */
static inline int t33_csccr_switch_para(u32 ch, u8 *const *tp, u32 *const *csccr_info, const u8 *cfg_mode,
					u8 *csccr_refresh)
{
	u32 idx = ch & 0xff;
	u32 *info = csccr_info[idx];
	u8 *sec;
	u32 c_gain, y_gain, y_out_min, y_in_min, y_out_range;

	info[3] = t33_swmid_w(tp[idx] + T33_SWMID_CSCCR_SEC_OFF);
	sec = t33_swmid_p(info[3]);
	sec[14] = 1;
	tisp_csccr_para_refresh_by_mode(sec[4], 0);
	tisp_csccr_sync_api_para(idx, 1);
	tisp_csccr_bin_par_update(idx);
	info = csccr_info[idx];
	c_gain = (u16)info[0];
	y_gain = (u16)info[1];
	y_out_min = info[2] & 0xff;
	y_in_min = (info[2] >> 8) & 0xff;
	y_out_range = (info[2] >> 16) & 0xff;
	t33_swmid_reg_write(idx, 22, *cfg_mode ? 3 : 0x14040, y_gain & 0x7ff);
	t33_swmid_reg_write(idx, 22, *cfg_mode ? 4 : 0x14044, y_out_range << 8 | y_out_min << 16 | y_in_min);
	t33_swmid_reg_write(idx, 22, *cfg_mode ? 6 : 0x14050, c_gain & 0x7ff);
	t33_swmid_reg_write(idx, 22, *cfg_mode ? 1 : 0x14010, 3);
	*csccr_refresh = 1;
	return 0;
}

/*
 * tisp_defog_switch_para's layouts.  defog_info[ch] is the vendor's 56-byte
 * block state (struct t32_defog_ctx in tx_isp_t32_defog.h); the section is
 * T33 IQ section 14 (tx_isp_t33_defog.h): the EV word / first threshold
 * table, the 24 + 31 position weights, sensor width / height, zoom and the
 * five 32-byte interpolation maps.  The parameter block holds the four
 * 180-byte output grids that tisp_defog_write_reg_para3 writes.
 */
enum {
	T33_DEFOG_W_SEC = 3,		/* section copy */
	T33_DEFOG_W_PAR = 4,		/* parameter / LUT block */
	T33_DEFOG_W_EV = 6,		/* trans-k EV word */
	T33_DEFOG_W_HEIGHT = 8,
	T33_DEFOG_W_WIDTH = 9,
	T33_DEFOG_GAIN_MODE = 48,	/* byte in the block state: section zoom */
};

enum {
	T33_DEFOG_SEC_EV = 4,
	T33_DEFOG_SEC_TBL = 8,		/* first threshold table */
	T33_DEFOG_SEC_W24 = 0x50,	/* 24 x u16 position weights */
	T33_DEFOG_SEC_W31 = 0x80,	/* 31 x u16 position weights */
	T33_DEFOG_SEC_WIDTH = 0xbe,	/* LE16 */
	T33_DEFOG_SEC_HEIGHT = 0xc0,	/* LE16 */
	T33_DEFOG_SEC_CURVE = 0x104,	/* interpolated transmission curve */
	T33_DEFOG_SEC_ZOOM = 0x1b1,	/* weight scale */
	T33_DEFOG_SEC_WTBL0 = 0x1b2,	/* five interpolation maps */
	T33_DEFOG_SEC_WTBL1 = 0x1d2,
	T33_DEFOG_SEC_WTBL2 = 0x1f2,
	T33_DEFOG_SEC_WTBL3 = 0x212,
	T33_DEFOG_SEC_WTBL4 = 0x232,
	T33_DEFOG_SEC_DESCENDING = 0x252,	/* descending EV flag */
	T33_DEFOG_SEC_INTERP0 = 0x266,	/* five threshold tables */
	T33_DEFOG_SEC_INTERP1 = 0x26f,
	T33_DEFOG_SEC_INTERP2 = 0x278,
	T33_DEFOG_SEC_INTERP3 = 0x281,
	T33_DEFOG_SEC_INTERP4 = 0x28a,
};

enum {
	T33_DEFOG_PAR_STRENGTH0 = 2458,	/* 3 x 180 byte strength grids */
	T33_DEFOG_PAR_STRENGTH1 = 2638,
	T33_DEFOG_PAR_STRENGTH2 = 2818,
	T33_DEFOG_PAR_TRANS = 2998,	/* 180 byte transmission grid */
};

/* tisp_defog_switch_para */
static inline int t33_defog_switch_para(u32 ch, u32 *const *defog_info)
{
	u32 idx = ch & 0xff;
	u32 *info = defog_info[idx];
	u8 *sec = t33_swmid_p(info[T33_DEFOG_W_SEC]);
	u8 *par = t33_swmid_p(info[T33_DEFOG_W_PAR]);
	u8 zoom = sec[T33_DEFOG_SEC_ZOOM];

	if (!(info[T33_DEFOG_W_HEIGHT] == t32_tp_le16(sec + T33_DEFOG_SEC_HEIGHT) &&
	      info[T33_DEFOG_W_WIDTH] == t32_tp_le16(sec + T33_DEFOG_SEC_WIDTH))) {
		defog_count_weight35abc(idx, info[T33_DEFOG_W_HEIGHT], info[T33_DEFOG_W_WIDTH], zoom,
					sec + T33_DEFOG_SEC_W24, sec + T33_DEFOG_SEC_W31,
					sec + T33_DEFOG_SEC_WTBL0, sec + T33_DEFOG_SEC_WTBL1,
					sec + T33_DEFOG_SEC_WTBL2, sec + T33_DEFOG_SEC_WTBL3,
					sec + T33_DEFOG_SEC_WTBL4);
		info = defog_info[idx];
		t33_swmid_put16(sec + T33_DEFOG_SEC_WIDTH, (u16)info[T33_DEFOG_W_WIDTH]);
		t33_swmid_put16(sec + T33_DEFOG_SEC_HEIGHT, (u16)info[T33_DEFOG_W_HEIGHT]);
	}
	info = defog_info[idx];
	((u8 *)info)[T33_DEFOG_GAIN_MODE] = zoom;
	tisp_defog_write_reg_para1(idx);
	if (!sec[T33_DEFOG_SEC_DESCENDING])
		t33_swmid_put32(sec + T33_DEFOG_SEC_EV, info[T33_DEFOG_W_EV]);
	tisp_defog_interp_trans_k(idx, t33_le32(sec + T33_DEFOG_SEC_EV), sec + T33_DEFOG_SEC_TBL,
				  sec + T33_DEFOG_SEC_INTERP0, sec + T33_DEFOG_SEC_INTERP1,
				  sec + T33_DEFOG_SEC_INTERP2, sec + T33_DEFOG_SEC_INTERP3,
				  sec + T33_DEFOG_SEC_INTERP4, sec + T33_DEFOG_SEC_CURVE);
	tisp_defog_update_reg_para2(idx);
	tisp_defog_write_reg_para2(idx);
	memset(par + T33_DEFOG_PAR_STRENGTH0, 128, 180);
	memset(par + T33_DEFOG_PAR_STRENGTH1, 128, 180);
	memset(par + T33_DEFOG_PAR_STRENGTH2, 128, 180);
	memset(par + T33_DEFOG_PAR_TRANS, 0, 180);
	tisp_defog_write_reg_para3(idx, 0);
	return 0;
}

/* tisp_lsc_switch_para */
static inline int t33_lsc_switch_para(u32 idx, u8 *const *tp, u32 *const *lsc_para)
{
	u8 *p = tp[idx];
	u32 *info = lsc_para[idx];
	u32 *pa;
	u8 *p2;

	info[0] = t33_swmid_w(p + 17488);
	pa = (u32 *)t33_swmid_p(info[1]);
	p2 = t33_swmid_p(info[2]);
	tisp_lsc_lut_valid_check(pa[0], pa[1], p[17576], p[17577], p2 + 8, p2 + 9, p2 + 10, p2 + 11, p2,
				 p2 + 21, p2 + 4);
	if (!p2[21]) {
		t33_swmid_printf(1, "%s[%d]: lsc mesh %d x %d invalid (cell %d x %d), using 80\n", __func__,
				 1039, pa[0], pa[1], p[17576], p[17577]);
		p[17576] = 80;
		p[17577] = 80;
		tisp_lsc_lut_valid_check(pa[0], pa[1], p[17576], p[17577], p2 + 8, p2 + 9, p2 + 10, p2 + 11,
					 p2, p2 + 21, p2 + 4);
	}
	pa = (u32 *)t33_swmid_p(lsc_para[idx][1]);
	tisp_lsc_interp_by_tgain(idx, pa[5], 1);
	pa = (u32 *)t33_swmid_p(lsc_para[idx][1]);
	tisp_lsc_interp_by_ct(idx & 0xff, (u16)pa[2], 1);
	func_lsc_para_update(idx);
	tisp_lsc_write_reg(idx, 0);
	return 0;
}

#endif /* TX_ISP_T33_SWMID_H */
