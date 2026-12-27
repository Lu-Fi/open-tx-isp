/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) module ratio setters (openimp #2539), the own part of the vendor functions: tisp_s_mdns_ratio
 * (0xa366c) and tisp_s_dpc_ratio (0xec018) scale rows of the tuning section, then refresh the block at its last gain;
 * tisp_s_defog_ratio (0x6def8) scales the five transmission tables and interpolates them; tisp_tmo_drc_ctrl (0xe052c)
 * moves the tone curve for the strength tisp_tmo_api_strength_ctrl stored.  Ratio 128 = the tuning, 0 = off.
 * The vendor scales the DPC and defog rows in place, so a second call works on the result of the first; here the
 * source is always the bin's own row (beyond vendor; the first call is equal).
 * Oracle: tests/t33_ratio_2539_oracle.py (vendor instructions in Unicorn).
 */
#ifndef TX_ISP_T33_RATIO_H
#define TX_ISP_T33_RATIO_H

#define T33_RATIO_KNOTS		11U
#define T33_RATIO_MDNS_ROWS	5U
#define T33_RATIO_DPC_ROWS	4U
#define T33_RATIO_DEFOG_OFF	614U	/* 5 x 9 B in the defog section */
#define T33_RATIO_DEFOG_BYTES	45U
#define T33_TMO_DRC_ON		10840U	/* tmoInfo: u16 on, u16 strength */
#define T33_TMO_CURVE		2736U	/* tmoInfo: 201 x u16 */

/* section offsets: u8 rows ybsnthres, ypbv0stathres, ypbv1stathres, yrefweimin, yrefweiminadjthres */
static const u16 t33_ratio_mdns_off[T33_RATIO_MDNS_ROWS] = { 4382, 4426, 4492, 5172, 5205 };
/* section offsets: u16 rows, two strengths and two thresholds */
static const u16 t33_ratio_dpc_off[T33_RATIO_DPC_ROWS] = { 32, 362, 54, 384 };

static inline u32 t33_ratio_rd16(const u8 *p)
{
	return p[0] | (u32)p[1] << 8;
}

static inline void t33_ratio_wr16(u8 *p, u32 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
}

/* one MDNS entry: a value outside its range counts as 0; above 128 towards the ceiling */
static inline u8 t33_mdns_ratio_one(u32 v, u32 r, int valid, u32 ceil)
{
	if (r <= 128)
		return (u8)(((valid ? v : 0) * r) >> 7);
	return (u8)(v + ((int)((valid ? ceil - v : 0) * (r - 128)) >> 7));
}

/* the rows of tisp_s_mdns_ratio: base[k] = the bin's row k */
static inline void t33_mdns_ratio_rows(u8 *sec, const u8 *const base[T33_RATIO_MDNS_ROWS], u32 r)
{
	static const u8 ceil[T33_RATIO_MDNS_ROWS] = { 128, 128, 128, 180, 255 };
	unsigned int k, i;

	for (k = 0; k < T33_RATIO_MDNS_ROWS; k++)
		for (i = 0; i < T33_RATIO_KNOTS; i++) {
			u32 v = base[k][i];

			sec[t33_ratio_mdns_off[k] + i] = t33_mdns_ratio_one(v, r, v && v < ceil[k], ceil[k]);
		}
}

/*
 * The rows of tisp_s_dpc_ratio: base = the bin's four rows.  As the vendor: above 128 the second strength row keeps the
 * tuning and the second threshold row starts from its value moved towards 1200 (0xec148..0xec174; the T32 scales the
 * strength row).
 */
static inline void t33_dpc_ratio_rows(u8 *sec, const u8 *base, u32 r)
{
	unsigned int k, i;

	for (k = 0; k < T33_RATIO_DPC_ROWS; k++)
		for (i = 0; i < T33_RATIO_KNOTS; i++) {
			int v = (int)t33_ratio_rd16(base + 2 * (k * T33_RATIO_KNOTS + i)), o = v, q = (int)r - 128;

			if (r <= 128) {
				o = k < 2 ? (v * (int)r) >> 7 : (v * (int)r + 128000 - 1000 * (int)r) >> 7;
				if (k < 2 && o < 5)
					o = 5;
			} else {
				if (k == 0 || k == 3)
					o = (v + (1200 - v) * q / 128) & 0xffff;
				if (k >= 2)
					o = (o * (256 - (int)r) + 5 * (int)r - 640) >> 7;
			}
			t33_ratio_wr16(sec + t33_ratio_dpc_off[k] + 2 * i, (u32)o);
		}
}

/* what tisp_defog_strength_itp does on the five tables: towards 0 below 128, towards 255 above */
static inline void t33_defog_ratio_tables(u8 *out, const u8 *in, u32 r)
{
	unsigned int k;

	for (k = 0; k < T33_RATIO_DEFOG_BYTES; k++)
		out[k] = r < 128 ? (u8)((in[k] * r) >> 7) :
			 r == 128 ? in[k] : (u8)~(((~(u32)in[k] & 0xff) * (~r & 0xff)) >> 7);
}

/* the part of tisp_tmo_drc_ctrl after its lumcurve_ev_interp: the curve towards lo (strength < 128) or hi (> 128) */
static inline void t33_tmo_drc_curve(u8 *info, const u16 *lo, const u16 *hi)
{
	u32 s = t33_ratio_rd16(info + T33_TMO_DRC_ON + 2);
	unsigned int k;

	if (s == 128)
		return;
	for (k = 0; k < 201; k++) {
		u8 *p = info + T33_TMO_CURVE + 2 * k;
		u32 v = t33_ratio_rd16(p);

		v = s < 128 ? v * s + (128 - s) * lo[k] : (256 - s) * v + (s - 128) * hi[k];
		t33_ratio_wr16(p, (u32)((int)v / 128));
	}
}

#endif /* TX_ISP_T33_RATIO_H */
