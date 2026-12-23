/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 MDNS memory configuration: tisp_mdns_t33_set_mem_cfg.
 *
 * The reference frame, statistics plane and motion plane addresses / strides
 * go to the MDNS list (tisp_reg_write_t33: slot in the CfgMode path, the
 * register otherwise).  With the WDR flag of the memory info set, the
 * block's parameter words (mdnsInfo, word index = byte offset / 4) are
 * written as well.  Hardware access goes through ops, the module statics
 * through env.
 */
#ifndef TX_ISP_T33_MDNSMEM_H
#define TX_ISP_T33_MDNSMEM_H

#include "tx_isp_t33_blk.h"

struct t33_mdns_mem_ops {
	void (*reg_write)(u32 chn, u32 blk, u32 reg, u32 val);	/* tisp_reg_write_t33 */
	void (*sys_write)(u32 reg, u32 val);			/* system_reg_write */
	void (*trigger)(u32 chn, u32 blk);			/* tisp_rcfg_module_cfg_trig */
	void (*log)(int line);					/* printk of a RISC-V parameter mismatch */
};

struct t33_mdns_mem_env {
	const u8 *init_par;		/* stIspInitPar (1008 bytes per channel) */
	u8 *mem_info;			/* stMemInfo (76 bytes per channel) */
	const u32 *const *mdns_info;	/* mdnsInfo[chn] */
	const u8 *cfg_mode;		/* mdnsCfgMode */
	const u8 *riscv_en;		/* riscvEnable */
	const u8 *riscv_par;		/* stRiscvPara (12800 bytes per channel) */
};

/*
 * One field of a stored word: the low `bits` bits of a block word at `shift`;
 * bits = T33_MM_IS1: 1 when the block word is 1.
 */
struct t33_mm_field {
	u16 word;
	u8 bits;
	u8 shift;
};

/*
 * One store (runs = 1) or a run of stores through one port: store j goes to
 * list slot + j (the register stays) and takes the block words 2 * j on.
 */
#define T33_MM_IS1	0xff
#define T33_MM_FIELDS	13
struct t33_mm_store {
	u16 slot;
	u16 reg;
	u8 runs;
	struct t33_mm_field f[T33_MM_FIELDS];
};

#define MM_F(word, bits, shift)		{ word, bits, shift }
#define MM_E(word, shift)		{ word, T33_MM_IS1, shift }
#define MM_S(slot, reg, ...)		{ slot, reg, 1, { __VA_ARGS__ } }
#define MM_R(slot, reg, runs, ...)	{ slot, reg, runs, { __VA_ARGS__ } }

/* the WDR part of tisp_mdns_t33_set_mem_cfg in the vendor's order: block words of mdnsInfo[chn] */
static const struct t33_mm_store t33_mm_prog[] = {
	MM_S(3, 0xd01c, MM_F(0x3b9, 8, 0)),
	MM_S(4, 0xd020, MM_F(0x3b2, 1, 0), MM_F(0x4f4, 1, 4), MM_F(0x3ba, 1, 16), MM_F(0x3bb, 1, 17), MM_F(0x3bc, 1, 18),
		MM_F(0x4f7, 1, 20), MM_F(0x4f8, 1, 21), MM_F(0x4f9, 1, 22), MM_F(0x4fa, 1, 23), MM_F(0x3bd, 1, 24), MM_F(0x3be, 1, 25),
		MM_F(0x3bf, 1, 26), MM_F(0x3c0, 1, 27)),
	MM_S(5, 0xd024, MM_F(0x3b3, 1, 0), MM_F(0x3b4, 1, 4), MM_F(0x4f5, 1, 8), MM_F(0x4f6, 1, 12), MM_F(0x3b6, 1, 21),
		MM_F(0x3b7, 1, 22), MM_F(0x3b8, 1, 23), MM_E(0x88e, 28), MM_F(0x4e7, 1, 29), MM_F(0x3c1, 1, 31)),
	MM_S(59, 0xd200, MM_F(0x621, 1, 0), MM_F(0x622, 8, 4), MM_F(0x623, 1, 12), MM_F(0x624, 1, 16), MM_F(0x625, 1, 20),
		MM_F(0x626, 1, 24), MM_F(0x627, 1, 28)),
	MM_S(60, 0xd204, MM_F(0x628, 3, 0), MM_F(0x629, 1, 4), MM_F(0x632, 4, 8), MM_F(0x633, 4, 12), MM_F(0x634, 4, 16), MM_F(0x635, 4, 20)),
	MM_S(61, 0xd208, MM_F(0x636, 8, 0), MM_F(0x637, 3, 8), MM_F(0x640, 1, 12), MM_F(0x641, 8, 16), MM_F(0x642, 3, 24)),
	MM_S(64, 0xd214, MM_F(0x67a, 9, 0), MM_F(0x67b, 4, 12)),
	MM_S(254, 0xd220, MM_F(0x58d, 9, 0), MM_F(0x5b8, 9, 12)),
	MM_R(255, 0xd220, 15, MM_F(0x5b9, 9, 0), MM_F(0x5ba, 9, 12)),
	MM_S(270, 0xd220, MM_F(0x5d7, 9, 0)),
	MM_S(66, 0xd224, MM_F(0x571, 2, 0), MM_F(0x572, 2, 4), MM_F(0x573, 3, 8), MM_F(0x574, 1, 12), MM_F(0x575, 1, 16), MM_F(0x576, 5, 20)),
	MM_S(68, 0xd22c, MM_F(0x57b, 5, 0), MM_F(0x57c, 2, 8), MM_F(0x57d, 2, 12), MM_F(0x57e, 2, 16), MM_F(0x5ad, 9, 20)),
	MM_S(69, 0xd230, MM_F(0x5ae, 4, 0), MM_F(0x5af, 8, 4), MM_F(0x5b0, 8, 12), MM_F(0x5b1, 8, 20)),
	MM_S(70, 0xd234, MM_F(0x5b2, 8, 0), MM_F(0x5b3, 5, 8), MM_F(0x5b4, 3, 16), MM_F(0x5b5, 1, 20)),
	MM_S(71, 0xd238, MM_F(0x5b6, 8, 0), MM_F(0x5b7, 8, 8), MM_F(0x5d8, 1, 16), MM_F(0x5d9, 1, 20)),
	MM_S(287, 0xd240, MM_F(0x60d, 8, 0), MM_F(0x60e, 8, 8), MM_F(0x60f, 8, 16)),
	MM_S(288, 0xd240, MM_F(0x610, 8, 0), MM_F(0x611, 8, 8)),
	MM_S(73, 0xd244, MM_F(0x5da, 4, 0), MM_F(0x5db, 4, 4), MM_F(0x5dc, 5, 8), MM_F(0x5dd, 6, 16), MM_F(0x5de, 6, 24)),
	MM_S(74, 0xd248, MM_F(0x5df, 6, 0), MM_F(0x612, 9, 8), MM_F(0x613, 9, 20)),
	MM_S(75, 0xd24c, MM_F(0x614, 9, 0), MM_F(0x615, 4, 12), MM_F(0x616, 4, 16), MM_F(0x617, 4, 20), MM_F(0x618, 5, 24)),
	MM_S(294, 0xd254, MM_F(0x699, 8, 0), MM_F(0x69a, 8, 8), MM_F(0x69b, 8, 16)),
	MM_S(295, 0xd254, MM_F(0x69c, 8, 0), MM_F(0x69d, 8, 8), MM_F(0x6a4, 8, 16)),
	MM_S(297, 0xd254, MM_F(0x6a8, 8, 0), MM_F(0x6a9, 8, 8), MM_F(0x6aa, 8, 16)),
	MM_S(298, 0xd254, MM_F(0x6ab, 8, 0), MM_F(0x6b2, 8, 8), MM_F(0x6b4, 8, 16)),
	MM_S(77, 0xd258, MM_F(0x67c, 4, 0), MM_F(0x67d, 10, 4), MM_F(0x67e, 4, 16), MM_F(0x67f, 10, 20)),
	MM_S(78, 0xd25c, MM_F(0x680, 4, 0), MM_F(0x681, 10, 4), MM_F(0x682, 4, 16), MM_F(0x683, 4, 20), MM_F(0x684, 5, 24)),
	MM_S(79, 0xd260, MM_F(0x685, 5, 0), MM_F(0x686, 5, 8), MM_F(0x687, 2, 16), MM_F(0x688, 1, 20), MM_F(0x689, 1, 24), MM_F(0x68a, 1, 28)),
	MM_S(80, 0xd264, MM_F(0x68b, 1, 0), MM_F(0x68c, 7, 4), MM_F(0x69e, 9, 12)),
	MM_S(81, 0xd268, MM_F(0x69f, 9, 0), MM_F(0x6a0, 9, 12), MM_F(0x6a1, 4, 24)),
	MM_S(82, 0xd26c, MM_F(0x6a2, 4, 0), MM_F(0x6a3, 4, 4), MM_F(0x6ac, 9, 8), MM_F(0x6ad, 9, 20)),
	MM_S(83, 0xd270, MM_F(0x6ae, 9, 0), MM_F(0x6af, 4, 12), MM_F(0x6b0, 4, 16), MM_F(0x6b1, 4, 20)),
	MM_S(84, 0xd274, MM_F(0x6b6, 9, 0), MM_F(0x6b7, 4, 12), MM_F(0x6b8, 5, 16)),
	MM_S(86, 0xd284, MM_F(0x7c2, 1, 0), MM_F(0x7c3, 8, 4), MM_F(0x7c4, 1, 12), MM_F(0x7c5, 1, 16), MM_F(0x7c6, 1, 20),
		MM_F(0x7c7, 1, 24), MM_F(0x7c8, 1, 28)),
	MM_S(87, 0xd288, MM_F(0x7c9, 3, 0), MM_F(0x7ca, 1, 4), MM_F(0x7d3, 4, 8), MM_F(0x7d4, 4, 12), MM_F(0x7d5, 4, 16), MM_F(0x7d6, 4, 20)),
	MM_S(88, 0xd28c, MM_F(0x7d7, 8, 0), MM_F(0x7d8, 3, 8), MM_F(0x7e1, 1, 12), MM_F(0x7e2, 8, 16), MM_F(0x7e3, 3, 24)),
	MM_S(91, 0xd298, MM_F(0x81b, 9, 0), MM_F(0x81c, 4, 12)),
	MM_S(340, 0xd2a0, MM_F(0x72a, 8, 0), MM_F(0x72b, 8, 8), MM_F(0x72c, 8, 16)),
	MM_S(341, 0xd2a0, MM_F(0x72d, 8, 0), MM_F(0x72e, 8, 8), MM_F(0x72f, 8, 16)),
	MM_S(342, 0xd2a0, MM_F(0x730, 8, 0), MM_F(0x731, 8, 8), MM_F(0x732, 8, 16)),
	MM_S(353, 0xd2a4, MM_F(0x6ff, 9, 0), MM_F(0x749, 9, 12)),
	MM_R(354, 0xd2a4, 15, MM_F(0x74a, 9, 0), MM_F(0x74b, 9, 12)),
	MM_S(369, 0xd2a4, MM_F(0x768, 9, 0)),
	MM_S(93, 0xd2ac, MM_F(0x6b9, 2, 0), MM_F(0x6ba, 2, 4), MM_F(0x6bb, 3, 8), MM_F(0x6bc, 1, 12), MM_F(0x6bd, 1, 16),
		MM_F(0x6ee, 2, 20), MM_F(0x6ef, 2, 24), MM_F(0x6f0, 2, 28)),
	MM_S(95, 0xd2b4, MM_F(0x73e, 9, 0), MM_F(0x73f, 4, 12), MM_F(0x740, 8, 16)),
	MM_S(97, 0xd2bc, MM_F(0x745, 3, 0), MM_F(0x746, 1, 4), MM_F(0x769, 1, 8), MM_F(0x76a, 1, 12)),
	MM_S(404, 0xd2c4, MM_F(0x7ad, 8, 0), MM_F(0x7ae, 8, 8), MM_F(0x7af, 8, 16)),
	MM_S(405, 0xd2c4, MM_F(0x7b0, 8, 0), MM_F(0x7b1, 8, 8), MM_F(0x7b2, 8, 16)),
	MM_S(99, 0xd2c8, MM_F(0x76b, 4, 0), MM_F(0x76c, 4, 4), MM_F(0x76d, 5, 8), MM_F(0x76e, 6, 16), MM_F(0x76f, 6, 24)),
	MM_S(100, 0xd2cc, MM_F(0x770, 6, 0), MM_F(0x7b3, 9, 8), MM_F(0x7b4, 9, 20)),
	MM_S(101, 0xd2d0, MM_F(0x7b5, 9, 0), MM_F(0x7b6, 4, 12), MM_F(0x7b7, 4, 16), MM_F(0x7b8, 4, 20), MM_F(0x7b9, 5, 24)),
	MM_S(411, 0xd2d8, MM_F(0x83a, 8, 0), MM_F(0x83b, 8, 8), MM_F(0x83c, 8, 16)),
	MM_S(412, 0xd2d8, MM_F(0x83d, 8, 0), MM_F(0x83e, 8, 8), MM_F(0x845, 8, 16)),
	MM_S(414, 0xd2d8, MM_F(0x849, 8, 0), MM_F(0x84a, 8, 8), MM_F(0x84b, 8, 16)),
	MM_S(415, 0xd2d8, MM_F(0x84c, 8, 0), MM_F(0x853, 8, 8), MM_F(0x85b, 8, 16)),
	MM_S(416, 0xd2d8, MM_F(0x863, 8, 0), MM_F(0x86b, 8, 8), MM_F(0x854, 8, 16)),
	MM_S(417, 0xd2d8, MM_F(0x85c, 8, 0), MM_F(0x864, 8, 8), MM_F(0x86c, 8, 16)),
	MM_S(419, 0xd2d8, MM_F(0x86d, 8, 0), MM_F(0x856, 8, 8), MM_F(0x85e, 8, 16)),
	MM_S(420, 0xd2d8, MM_F(0x866, 8, 0), MM_F(0x86e, 8, 8), MM_F(0x857, 8, 16)),
	MM_S(421, 0xd2d8, MM_F(0x85f, 8, 0), MM_F(0x867, 8, 8), MM_F(0x86f, 8, 16)),
	MM_S(423, 0xd2d8, MM_F(0x870, 8, 0), MM_F(0x859, 8, 8), MM_F(0x861, 8, 16)),
	MM_S(424, 0xd2d8, MM_F(0x869, 8, 0), MM_F(0x871, 8, 8), MM_F(0x85a, 8, 16)),
	MM_S(425, 0xd2d8, MM_F(0x862, 8, 0), MM_F(0x86a, 8, 8), MM_F(0x872, 8, 16)),
	MM_S(427, 0xd2dc, MM_F(0x83f, 9, 0), MM_F(0x840, 9, 12)),
	MM_S(428, 0xd2dc, MM_F(0x841, 9, 0), MM_F(0x84d, 9, 12)),
	MM_S(429, 0xd2dc, MM_F(0x84e, 9, 0), MM_F(0x84f, 9, 12)),
	MM_S(430, 0xd2dc, MM_F(0x873, 9, 0), MM_F(0x874, 9, 12)),
	MM_S(431, 0xd2dc, MM_F(0x875, 9, 0), MM_F(0x876, 9, 12)),
	MM_S(432, 0xd2dc, MM_F(0x877, 9, 0), MM_F(0x878, 9, 12)),
	MM_S(433, 0xd2dc, MM_F(0x879, 9, 0), MM_F(0x87a, 9, 12)),
	MM_S(103, 0xd2e0, MM_F(0x842, 4, 0), MM_F(0x843, 4, 4), MM_F(0x844, 4, 8), MM_F(0x850, 4, 12), MM_F(0x851, 4, 16),
		MM_F(0x852, 4, 20), MM_F(0x87b, 4, 24)),
	MM_S(104, 0xd2e4, MM_F(0x87c, 4, 0), MM_F(0x87d, 4, 4), MM_F(0x87e, 4, 8), MM_F(0x87f, 4, 12), MM_F(0x880, 4, 16),
		MM_F(0x881, 4, 20), MM_F(0x882, 4, 24)),
	MM_S(105, 0xd2e8, MM_F(0x81d, 4, 0), MM_F(0x81e, 10, 4), MM_F(0x81f, 4, 16), MM_F(0x820, 10, 20)),
	MM_S(106, 0xd2ec, MM_F(0x821, 4, 0), MM_F(0x822, 10, 4), MM_F(0x823, 4, 16), MM_F(0x824, 4, 20), MM_F(0x825, 5, 24)),
	MM_S(107, 0xd2f0, MM_F(0x826, 5, 0), MM_F(0x827, 5, 8), MM_F(0x828, 2, 16), MM_F(0x829, 1, 20), MM_F(0x82a, 1, 24), MM_F(0x82b, 1, 28)),
	MM_S(108, 0xd2f4, MM_F(0x82c, 1, 0), MM_F(0x82d, 7, 4), MM_F(0x883, 5, 12)),
};

#undef MM_F
#undef MM_E
#undef MM_S
#undef MM_R

/* the word of store j of a row */
static inline u32 t33_mm_pack(const u32 *v, const struct t33_mm_store *s, u32 j)
{
	u32 val = 0, k, w;

	for (k = 0; k < T33_MM_FIELDS && s->f[k].bits; k++) {
		w = v[s->f[k].word + 2 * j];
		val |= (s->f[k].bits == T33_MM_IS1 ? w == 1 : w & ((1U << s->f[k].bits) - 1)) << s->f[k].shift;
	}
	return val;
}

/* the WDR part of tisp_mdns_t33_set_mem_cfg: t33_mm_prog to the list slots (mode) or the registers */
static inline void t33_mdns_mem_words(u32 chn, u32 mode, const u32 *v, const struct t33_mdns_mem_ops *ops)
{
	unsigned int k, j;

	for (k = 0; k < ARRAY_SIZE(t33_mm_prog); k++) {
		const struct t33_mm_store *s = &t33_mm_prog[k];

		for (j = 0; j < s->runs; j++)
			ops->reg_write(chn, 15, mode ? s->slot + j : s->reg, t33_mm_pack(v, s, j));
	}
}

/* tisp_mdns_t33_set_mem_cfg: chn, ISP memory base pa */
static inline void t33_mdns_set_mem_cfg(u8 chn, u32 pa, const struct t33_mdns_mem_env *e,
					const struct t33_mdns_mem_ops *ops)
{
	const u8 *ip = e->init_par + chn * 1008;
	u8 *mi = e->mem_info + chn * 76;
	u32 w = ip[12] | ip[13] << 8, h = ip[14] | ip[15] << 8;
	u32 r = mi[8] | mi[9] << 8;
	u32 mode = *e->cfg_mode, sw904 = t33_le32(e->init_par + 904);
	u32 bytes, off, units, wl, st, uv_stride;

	mi[16] = pa & 0xff;
	mi[17] = pa >> 8 & 0xff;
	mi[18] = pa >> 16 & 0xff;
	mi[19] = pa >> 24;
	if (r <= 1000)
		bytes = (w * h * 3) >> 1;
	else
		bytes = (((((w + 31) >> 5) * (0x5dc00 / r) * h) + 63) >> 6) << 3;
	off = (((bytes + 255) >> 8) + 2) << 8;
	units = off >> 8;
	ops->reg_write(chn, 15, mode ? 9 : 0xd040, pa);
	if (sw904 == 1)
		ops->sys_write(0xd080, units);
	else
		ops->reg_write(chn, 15, mode ? 18 : 0xd080, units);
	wl = (w + 7) >> 3;
	ops->reg_write(chn, 15, mode ? 10 : 0xd044, wl << 3);
	ops->reg_write(chn, 15, mode ? 12 : 0xd04c, wl << 3);
	st = ((wl + 15) >> 4) << 3;
	ops->reg_write(chn, 15, mode ? 13 : 0xd050, pa + off);
	ops->reg_write(chn, 15, mode ? 14 : 0xd054, st);
	off += ((((h + 7) * st) >> 3) + 1023) >> 10 << 10;
	if (mi[11] != 1) {
		uv_stride = ((w >> 1) + 7) & 0xfff8;
		ops->reg_write(chn, 15, mode ? 15 : 0xd058, pa + off);
		ops->reg_write(chn, 15, mode ? 16 : 0xd05c, uv_stride);
		off += (((h * uv_stride) >> 1) + 1023) >> 10 << 10;
	} else {
		t33_mdns_mem_words(chn, mode, e->mdns_info[chn], ops);
	}
	if (e->riscv_en[chn] == 1) {
		const u8 *rp = e->riscv_par + chn * 12800;

		if (pa != t33_le32(rp + 12616))
			ops->log(7122);
		else if (off != t33_le32(rp + 12620))
			ops->log(7125);
	}
	if ((u32)(sw904 - 1) == chn)
		ops->trigger(0, 15);
}

#endif /* TX_ISP_T33_MDNSMEM_H */
