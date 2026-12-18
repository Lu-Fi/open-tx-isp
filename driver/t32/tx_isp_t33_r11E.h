/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) small API entry points of the vendor module (openimp #99, oracle block r11E):
 * CCM attribute, scaler level control, autozoom, frame drop, module control, CSC-CR mode and the IPC memory
 * size / configuration.  Block functions and register writes are the proven vendor callees (extern, vendor names).
 */
#ifndef TX_ISP_T33_R11E_H
#define TX_ISP_T33_R11E_H

#include "tx_isp_t33_blk.h"

extern u32 tisp_top_get_bypass(u32 ch);
extern int tisp_top_set_bypass(u32 ch, u32 val);
extern int tisp_ccm_api_set(u32 ch, const u8 *buf);
extern int tisp_msca_t33_api_set_autozoom(u32 ch, const u8 *buf);
extern int tisp_msca_api_get_frame_drop(u32 ch, u32 idx, u8 *out);
extern int tisp_msca_api_set_frame_drop(u32 ch, u32 idx, const u8 *cfg);
extern int tisp_mdns_start(u32 ch);
extern int tisp_lce_top_change_state(u32 ch);
extern int tisp_mdns_t33_reg_trig(u32 ch);
extern int tisp_csccr_api_get(u32 ch, u8 *buf);
extern int tisp_msca_t33_ch_curve_write(u32 ch, u32 set);
extern int tisp_reg_write_t33(u32 ch, u32 mod, u32 reg, u32 val);
extern int system_reg_write(u32 addr, u32 val);
extern int isp_printf(int level, const char *fmt, ...);

/* tisp_s_ccm_attr: top bypass bit 14 = CCM block, bit 7 = BCSH CCM */
static inline int t33_s_ccm_attr(u32 ch, const u8 *buf)
{
	u32 v = tisp_top_get_bypass(ch & 0xff);

	if (v & 0x4000) {
		tisp_ccm_api_set(ch, buf);
		return (v & 0x80) ? -1 : 0;
	}
	if (!(v & 0x80)) {
		tisp_ccm_api_set(ch, buf);
		return -1;
	}
	return 0;
}

static inline void t33_r11e_w16(u8 *p, u32 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
}

/*
 * MSCA parameter block bytes (tx_isp_t33_mscacur.h layout) and request buf
 * fields the scaler level setter uses: per output set the custom-curve flag
 * (202 + set) and the two filter bypass bytes (211 + 2 * set / 212 + 2 * set),
 * the two user curve areas of each set, and buf { u8 set, u32 mode, u8 level }.
 */
enum {
	T33_R11E_SCL_ENABLED = 202,	/* per set: custom curve enabled */
	T33_R11E_SCL_FILTER0 = 211,	/* per set: two scaler filter bypass bytes */
	T33_R11E_SCL_FILTER1 = 212,
	T33_R11E_SCL_FILTER_STRIDE = 2,
	T33_R11E_SCL_CURVE_SET0 = 100,	/* user curve area of sets 0 / 1 / 2 */
	T33_R11E_SCL_CURVE_SET1 = 124,
	T33_R11E_SCL_CURVE_SET2 = 154,
	T33_R11E_SCL_COEF_SET0 = 112,	/* coefficient words of sets 0 / 1 / 2 */
	T33_R11E_SCL_COEF_SET1 = 136,
	T33_R11E_SCL_COEF_SET2 = 166,
	T33_R11E_SCL_BUF_SET = 0,
	T33_R11E_SCL_BUF_MODE = 4,
	T33_R11E_SCL_BUF_LEVEL = 8,
};

/*
 * tisp_set_scaler_level_control_set (tisp_set_scaler_level_control tail-calls it):
 * msca_info[ch] points at the MSCA info whose word 0 is the parameter block.
 * Mode 0 clears the set's filter bypass bytes, mode 1 writes the level curve
 * and sets them; the bypass word goes to slot 6 / 0xf004c, the curve trigger
 * to slot 1 / 0xf0010.
 */
static inline int t33_set_scaler_level_control_set(u8 *const *msca_info, u8 cfg_mode, u32 ch, const u8 *buf)
{
	u32 s = buf[T33_R11E_SCL_BUF_SET], mode, a, denom, coef0, coef1, coef2, bypass, lv[3], tap0, tap1, tap2;
	u8 *b, *curve0, *coef_tab;

	if (s > 2) {
		isp_printf(2, "scaler level: bad set\n");
		return -1;
	}
	b = *(u8 **)msca_info[ch];
	if (b[202 + s] != 1) {
		isp_printf(2, "scaler level: set %d not enabled\n", s);
		return -1;
	}
	curve0 = b + (s == 1 ? T33_R11E_SCL_CURVE_SET1 : s == 2 ? T33_R11E_SCL_CURVE_SET2 : T33_R11E_SCL_CURVE_SET0);
	coef_tab = b + (s == 1 ? T33_R11E_SCL_COEF_SET1 : s == 2 ? T33_R11E_SCL_COEF_SET2 : T33_R11E_SCL_COEF_SET0);
	mode = t33_le32(buf + T33_R11E_SCL_BUF_MODE);
	if (mode == 0) {
		b[T33_R11E_SCL_FILTER0 + T33_R11E_SCL_FILTER_STRIDE * s] = 0;
		b[T33_R11E_SCL_FILTER1 + T33_R11E_SCL_FILTER_STRIDE * s] = 0;
	} else if (mode == 1) {
		a = 3U * buf[T33_R11E_SCL_BUF_LEVEL];
		if (a < 129) {
			lv[0] = 128 - a;
			lv[1] = a + 128;
			lv[2] = a + 128;
		} else if (a - 129 < 256) {
			lv[0] = 0;
			lv[1] = a + 128;
			lv[2] = 384 - a;
		} else {
			lv[0] = 0;
			lv[1] = 512;
			lv[2] = 512;
		}
		b[T33_R11E_SCL_FILTER0 + T33_R11E_SCL_FILTER_STRIDE * s] = 1;
		b[T33_R11E_SCL_FILTER1 + T33_R11E_SCL_FILTER_STRIDE * s] = 1;
		tap0 = (lv[0] << 2) & 0xffff;
		tap1 = (lv[1] << 2) & 0xffff;
		tap2 = (lv[2] << 2) & 0xffff;
		t33_r11e_w16(curve0, tap0);
		t33_r11e_w16(curve0 + 2, tap1);
		t33_r11e_w16(curve0 + 4, tap2);
		t33_r11e_w16(curve0 + 6, tap0);
		t33_r11e_w16(curve0 + 8, 1024);
		t33_r11e_w16(curve0 + 10, 1024);
		if (s == 0) {
			t33_r11e_w16(coef_tab, tap0);
			t33_r11e_w16(coef_tab + 2, tap1);
			t33_r11e_w16(coef_tab + 4, tap2);
			t33_r11e_w16(coef_tab + 6, tap0);
			t33_r11e_w16(coef_tab + 8, 1024);
			t33_r11e_w16(coef_tab + 10, 1024);
		} else {
			denom = 3 * lv[0] + 2 * lv[1] + lv[2];
			coef0 = (lv[0] << 11) / denom;
			coef1 = (lv[1] << 11) / denom;
			coef2 = (lv[2] << 11) / denom;
			t33_r11e_w16(coef_tab, coef0);
			t33_r11e_w16(coef_tab + 2, coef1);
			t33_r11e_w16(coef_tab + 4, coef2);
			t33_r11e_w16(coef_tab + 6, coef0);
			t33_r11e_w16(coef_tab + 8, coef0);
			t33_r11e_w16(coef_tab + 10, 2048 - 3 * (coef0 & 0xffff) - coef1 - coef2);
			t33_r11e_w16(coef_tab + 12, 682);
			t33_r11e_w16(coef_tab + 14, 682);
			t33_r11e_w16(coef_tab + 16, 684);
		}
	} else {
		isp_printf(2, "scaler level: bad mode\n");
		return -1;
	}
	bypass = (b[211] & 1) | (b[213] & 1) << 1 | (b[215] & 1) << 2 |
		 (b[212] & 1) << 4 | (b[214] & 1) << 5 | (b[216] & 1) << 6;
	tisp_reg_write_t33(ch, 23, cfg_mode ? 6 : 0xf004c, bypass);
	tisp_msca_t33_ch_curve_write(ch, s);
	tisp_reg_write_t33(ch, 23, cfg_mode ? 1 : 0xf0010, 1);
	return 0;
}

/* tisp_s_autozoom_control */
static inline int t33_s_autozoom_control(u32 ch, const u8 *buf)
{
	tisp_msca_t33_api_set_autozoom(ch & 0xff, buf);
	return 0;
}

/* tisp_get_frame_drop */
static inline int t33_get_frame_drop(u32 ch, u32 idx, u8 *out)
{
	tisp_msca_api_get_frame_drop(ch, idx, out);
	return 0;
}

/* tisp_set_frame_drop */
static inline int t33_set_frame_drop(u32 ch, u32 idx, const u8 *cfg)
{
	tisp_msca_api_set_frame_drop(ch, idx, cfg);
	return 0;
}

/* tisp_g_module_control */
static inline u32 t33_g_module_control(u32 ch, u32 *out)
{
	u32 v = tisp_top_get_bypass(ch & 0xff) & 0x3fffff;

	*out = v;
	return v;
}

/* tisp_s_module_control: returns the reg_trig result when MDNS (bit 12) changed, else the set_bypass result */
static inline int t33_s_module_control(u32 ch, u32 en)
{
	u32 ch_id = ch & 0xff, v = tisp_top_get_bypass(ch_id), chg = en ^ v;
	u32 bypass = (en & 0x3fffff) | (v & 0xffc00000);
	int ret;

	if (chg & 0x1000)
		tisp_mdns_start(ch);
	if (chg & 0x820)
		tisp_lce_top_change_state(ch);
	ret = tisp_top_set_bypass(ch_id, bypass);
	if (chg & 0x1000)
		return tisp_mdns_t33_reg_trig(ch_id);
	return ret;
}

/* tisp_g_csccr_mode */
static inline int t33_g_csccr_mode(u32 ch, u8 *buf)
{
	return tisp_csccr_api_get(ch & 0xff, buf);
}

/* tisp_top_ipc_get_mem_size: stMemInfo word 13 (+52) = (3 * w * h + 1) / 2 rounded down to 8 KiB */
static inline u32 t33_ipc_get_mem_size(u32 w, u32 h, u32 *mi)
{
	u32 a = (w & 0xffff) * (h & 0xffff), size;
	int x = (int)(3 * a + 1);

	size = ((u32)(x / 2) >> 13) << 13;
	mi[13] = size;
	return size;
}

/* tisp_top_ipc_set_mem_cfg: stMemInfo word 9 (+36) = base; returns the last register write's result */
static inline int t33_ipc_set_mem_cfg(u32 base, u32 *mi)
{
	u32 size;

	mi[9] = base;
	system_reg_write(4244, base);
	size = mi[13];
	isp_printf(0, "t33_ipc_set_mem_cfg %d %x %x\n", 227, size, base);
	system_reg_write(4248, 0x200000 | (size >> 13));
	system_reg_write(4292, (mi[13] << 1) / 18);
	return system_reg_write(4296, (mi[13] << 1) / 18);
}

#endif /* TX_ISP_T33_R11E_H */
