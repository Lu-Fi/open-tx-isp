/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) LSC on the vendor's lsc_para layout (openimp #99 group 13b): tisp_lsc_init's block
 * (0xc4 bytes) and the CT step of tisp_lsc_interp_by_ct on it.
 *
 * Block words: 0 the IQ section (the vendor: tparamsP + 17488), 1 the 0x20-byte parameters (0 / 1 sensor
 * height / width, 2 CT, 3 the last CT zone, 5 gain), 2 the 0x34-byte mesh info (0 cells, 4 stride, 8..11
 * remainders / rows / cols, 0x10 / 0x12 / 0x13 CT / gain / last strength, 0x14 the shift, 0x15 valid,
 * 0x18 the table CTs, 0x1c..0x30 the six planes), 3 a 0xc-byte block, 4 / 5 the mesh table (virtual /
 * physical, tisp_lsc_malloc_info), byte 0x18 the frame done's pending-rewrite flag; words 7..48 the
 * register values (func_lsc_para_update, tx_isp_t33_lscmisc.h).
 *
 * The CT step is t33_lsc_ct of tx_isp_t33_lsc.h (the init builder's blend / strength / distance /
 * packing, QEMU-equal to the vendor, openimp #388) on the mesh info's fields; the planes and CTs of the
 * mesh info are those of its struct t33_lsc.
 */
#ifndef TX_ISP_T33_LSCV_H
#define TX_ISP_T33_LSCV_H

#include "tx_isp_t33_lsc.h"
#include "tx_isp_t33_lscmisc.h"

struct t33_lsc_vblk {
	u32 blk[0xc4 / 4], par[8], mi[0x34 / 4], w3[3];
};

/* the vendor's 0x34-byte LSC mesh info (word 2 of the lsc_para block) */
struct t33_lsc_mi {
	u32 cells;	/* 0x00 */
	u32 stride;	/* 0x04 */
	u8 rem_h;	/* 0x08 */
	u8 rem_w;	/* 0x09 */
	u8 rows;	/* 0x0a */
	u8 cols;	/* 0x0b */
	u32 pad0;	/* 0x0c */
	u8 str_ct;	/* 0x10 */
	u8 pad1;	/* 0x11 */
	u8 str;		/* 0x12 */
	u8 str_last;	/* 0x13 */
	u8 shift;	/* 0x14 */
	u8 valid;	/* 0x15 */
	u16 pad2;	/* 0x16 */
	u32 ct;		/* 0x18: the table CTs (m->ct) */
	u32 pl[6];	/* 0x1c: the six planes (m->pl) */
};

/* the vendor's 0x20-byte LSC parameters (word 1 of the lsc_para block) */
struct t33_lsc_par {
	u32 height;	/* 0x00 */
	u32 width;	/* 0x04 */
	u32 ct;		/* 0x08 */
	u32 ct_zone;	/* 0x0c: the t33_lsc_ct_part result */
	u32 pad;	/* 0x10 */
	u32 gain;	/* 0x14 */
};

/* the section's fields: T33_LSC_SEC_* of tx_isp_t33_lsc.h */

/* tisp_lsc_interp_by_ct(ch, ct, 1) on block blk: m holds the planes / CTs, tab the bin's CT tables */
static inline void t33_lsc_ct_info(u32 *blk, struct t33_lsc *m, const u8 *tab, u32 ct)
{
	struct t33_lsc_par *par = (struct t33_lsc_par *)(unsigned long)blk[1];
	struct t33_lsc_mi *mi = (struct t33_lsc_mi *)(unsigned long)blk[2];
	const u8 *sec = (const u8 *)(unsigned long)blk[0];

	ct &= 0xffff;
	mi->shift = sec[T33_LSC_SEC_SHIFT];
	m->cells = t33_le32((const u8 *)mi);
	m->stride = t33_le32((const u8 *)mi + 4);
	m->rem_h = mi->rem_h;
	m->rem_w = mi->rem_w;
	m->rows = mi->rows;
	m->cols = mi->cols;
	m->str_ct = mi->str_ct;
	m->str = mi->str;
	m->shift = mi->shift;
	m->valid = mi->valid;
	par->ct = ct;
	par->ct_zone = t33_lsc_ct_part(ct, sec[T33_LSC_SEC_TABLES], m->ct, sec + T33_LSC_SEC_CT_HYST);
	t33_lsc_ct(m, sec, tab, ct, (u8 *)(unsigned long)blk[4]);
	mi->str_last = m->str_last;
}

/*
 * tisp_lsc_interp_by_ct(ch, ct, 0) (vendor 0x3d6e8, gate 0x3d7f0..0x3d81c): in the zone of the last run an even zone
 * only keeps the new CT, an odd one drops a step below the section's threshold; the planes stay then.  The mesh table
 * is built again when the planes or the gain strength changed, else it would come out the same.  Returns 1 when built.
 * Not taken over: with an unchanged strength other than 0xff the vendor builds the table without it (0x3db54).
 */
static inline int t33_lsc_ct_step(u32 *blk, struct t33_lsc *m, const u8 *tab, u32 ct)
{
	struct t33_lsc_par *par = (struct t33_lsc_par *)(unsigned long)blk[1];
	struct t33_lsc_mi *mi = (struct t33_lsc_mi *)(unsigned long)blk[2];
	const u8 *sec = (const u8 *)(unsigned long)blk[0];
	u32 zone, last = par->ct & 0xffff, step;

	ct &= 0xffff;
	zone = t33_lsc_ct_part(ct, sec[T33_LSC_SEC_TABLES], m->ct, sec + T33_LSC_SEC_CT_HYST);
	step = ct > last ? ct - last : last - ct;
	if (zone == par->ct_zone && (!(zone & 1) || (int)step < (int)t33_le32(sec + T33_LSC_SEC_CT_STEP))) {
		if (!(zone & 1))
			par->ct = ct;
		if (mi->str == mi->str_last)
			return 0;
		ct = par->ct;
	}
	t33_lsc_ct_info(blk, m, tab, ct);
	return 1;
}

/*
 * tisp_lsc_init up to its write_reg (channel 0): sec the section copy the block points to (its cell
 * size falls back to 80 x 80 like the vendor's), tab / tabbytes the CT tables, h x w the sensor, gain
 * 16.16, ct in K, lut / lut_phys the mesh table.  Returns 0, -1 when the tables do not fit (block unset).
 */
static inline int t33_lsc_vinit(struct t33_lsc_vblk *b, struct t33_lsc *m, u8 *sec, const u8 *tab, u32 tabbytes,
				u32 h, u32 w, u32 gain, u32 ct, u8 *lut, u32 lut_phys)
{
	struct t33_lsc_par *par = (struct t33_lsc_par *)b->par;
	struct t33_lsc_mi *mi = (struct t33_lsc_mi *)(unsigned long)b->mi;
	u32 *v = b->blk, i, n = sec[T33_LSC_SEC_TABLES];

	memset(b, 0, sizeof(*b));
	if (!n || n > 8 || tabbytes < n * T33_LSC_TABLE_BYTES)
		return -1;
	/* the vendor's lsc_para pointer words: section, parameters, mesh info, 0xc-byte block */
	v[0] = (u32)(unsigned long)sec;
	v[1] = (u32)(unsigned long)b->par;
	v[2] = (u32)(unsigned long)b->mi;
	v[3] = (u32)(unsigned long)b->w3;
	par->height = h;
	par->width = w;
	par->ct = ct;
	par->ct_zone = 0xff;
	par->gain = gain;
	mi->str_last = 0xff;
	t33_lsc_mesh_check((int)h, (int)w, sec[T33_LSC_SEC_CELL_H], sec[T33_LSC_SEC_CELL_W],
			   &mi->rem_h, &mi->rem_w, &mi->rows, &mi->cols, &mi->cells, &mi->valid, &mi->stride);
	if (!mi->valid) {
		sec[T33_LSC_SEC_CELL_H] = 0x50;
		sec[T33_LSC_SEC_CELL_W] = 0x50;
		t33_lsc_mesh_check((int)h, (int)w, 0x50, 0x50, &mi->rem_h, &mi->rem_w, &mi->rows, &mi->cols,
				   &mi->cells, &mi->valid, &mi->stride);
	}
	mi->ct = (u32)(unsigned long)m->ct;
	for (i = 0; i < 6; i++)
		mi->pl[i] = (u32)(unsigned long)m->pl[i];
	for (i = 0; i < n; i++)
		m->ct[i] = (u16)t32_tp_le16(tab + i * T33_LSC_TABLE_BYTES);
	v[4] = (u32)(unsigned long)lut;	/* tisp_lsc_malloc_info */
	v[5] = lut_phys;
	t33_lsc_interp_by_tgain_v(v, gain);
	t33_lsc_ct_info(v, m, tab, ct);
	t33_lsc_para_update_info(v);
	return 0;
}

#endif /* TX_ISP_T33_LSCV_H */
