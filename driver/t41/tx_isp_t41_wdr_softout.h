/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T41 tisp_wdr_softout_reg_refresh, readable (openimp #1109).
 *
 * Re-lifted from the stock libt41-firmware 1.2.5 tx-isp-t41.ko (SDK ISVP-T41-1.2.5)
 * tisp_wdr_softout_reg_refresh @0x38e84 (0x77c bytes).  The machine lift lost all three
 * divisions (@0x38f14, @0x38f40, @0x395f0), four write values and the curve writes.
 *
 * rec = wdr_info[ch], par = *(rec + 12), hw = *(rec + 20):
 * - fusion flag (deghost_en) = par[1827];
 * - lvl = ((sum of the five u16 at par + 1512..1520) / -5 + 256) << 4, at most 4095 (signed);
 *   wdr_lce_para = (lvl * par.u16[284] + (256 - par.u16[284]) * par.u16[252]) / 256 (signed);
 * - shadow RAM busy (0x5041c != 0): "shadow ram busy", return 0 before any write;
 * - 0x50410 / 0x50414 / 0x50310 = 96 / 0x1010000 / 257 with fusion, 896 / 0x390000 / 257 without;
 * - with fusion: hw[1022..1025] = log2 of the knot steps, the 27 gains at hw + 28
 *   ((par[1819] << 14) + step / 2) / step (0x10000 for a zero step), then the fusion tables
 *   streamed into the table port 0x50314 and a closing 0;
 * - always: the deghost / soft output tables into 0x50314, then 0x50310 = 258, 0x50418 = 1,
 *   0x6040 = hw.u16[790] & 3.
 * Unlike T32 (one register per word, 0x28060..), T41 streams every table word into 0x50314.
 */
#ifndef TX_ISP_T41_WDR_SOFTOUT_H
#define TX_ISP_T41_WDR_SOFTOUT_H

#define T41_WSO_PORT		0x50314U
#define T41_WSO_SEL		0x50310U
#define T41_WSO_CTRL0		0x50410U
#define T41_WSO_CTRL1		0x50414U
#define T41_WSO_DONE		0x50418U
#define T41_WSO_BUSY		0x5041cU
#define T41_WSO_BLEND		0x6040U

struct t41_wso_io {
	uint32_t (*rd)(uint32_t reg);
	void (*wr)(uint32_t reg, uint32_t val);
	int32_t (*log2)(uint32_t x);
	void (*busy)(void);
};

static inline uint32_t t41_wso_r16(const uint8_t *p, unsigned int o)
{
	return (uint32_t)p[o] | (uint32_t)p[o + 1] << 8;
}

static inline uint32_t t41_wso_r32(const uint8_t *p, unsigned int o)
{
	return t41_wso_r16(p, o) | t41_wso_r16(p, o + 2) << 16;
}

static inline void t41_wso_w32(uint8_t *p, unsigned int o, uint32_t v)
{
	p[o] = (uint8_t)v;
	p[o + 1] = (uint8_t)(v >> 8);
	p[o + 2] = (uint8_t)(v >> 16);
	p[o + 3] = (uint8_t)(v >> 24);
}

/* n u16 values from hw + off into the port: pairs (hi << 16 | lo) and a single last word */
static inline void t41_wso_curve(const struct t41_wso_io *io, const uint8_t *hw, unsigned int off,
				 unsigned int n, uint32_t m)
{
	unsigned int i;

	for (i = 0; i + 1 < n; i += 2)
		io->wr(T41_WSO_PORT, ((t41_wso_r16(hw, off + 2 * i + 2) << 16) & (m << 16)) |
				     (t41_wso_r16(hw, off + 2 * i) & m));
	io->wr(T41_WSO_PORT, t41_wso_r16(hw, off + 2 * i) & m);
}

static inline uint32_t t41_wso_pair8(const uint8_t *hw, unsigned int off, uint32_t m)
{
	return (((uint32_t)hw[off + 1] << 16) & (m << 16)) | (hw[off] & m);
}

static inline int t41_wdr_softout_refresh(const uint8_t *par, uint8_t *hw, uint32_t *fusion,
					  uint32_t *lce_para, const struct t41_wso_io *io)
{
	uint32_t sum = 0, w = t41_wso_r16(par, 284), i;
	int32_t lvl;

	*fusion = par[1827];
	for (i = 0; i < 5; i++)
		sum += t41_wso_r16(par, 1512 + 2 * i);
	lvl = ((int32_t)sum / -5 + 256) << 4;			/* div @0x38f14 */
	if (!(lvl < 4096))
		lvl = 4095;
	/* mult/madd keep the low 32 bits, then the signed div @0x38f40 */
	*lce_para = (uint32_t)((int32_t)((uint32_t)lvl * w + (256U - w) * t41_wso_r16(par, 252)) / 256);
	if (io->rd(T41_WSO_BUSY)) {
		io->busy();
		return 0;
	}
	if (*fusion == 1) {
		io->wr(T41_WSO_CTRL0, 96);
		io->wr(T41_WSO_CTRL1, 257U << 16);
	} else {
		io->wr(T41_WSO_CTRL0, 896);
		io->wr(T41_WSO_CTRL1, 57U << 16);
	}
	io->wr(T41_WSO_SEL, 257);
	if (*fusion == 1) {
		for (i = 0; i < 4; i++)
			hw[1022 + i] = (uint8_t)io->log2(t41_wso_r16(hw, 756 + 2 * i) - t41_wso_r16(hw, 754 + 2 * i));
		for (i = 0; i < 27; i++) {
			uint32_t step = t41_wso_r16(hw, 700 + 2 * i);

			t41_wso_w32(hw, 28 + 4 * i, step ? (uint32_t)((int32_t)(((uint32_t)par[1819] << 14) + (step >> 1)) /
								(int32_t)step)	/* div @0x395f0 */
						    : 0x10000);
		}
		t41_wso_curve(io, hw, 160, 81, 0xfff);
		t41_wso_curve(io, hw, 484, 81, 0xfff);
		t41_wso_curve(io, hw, 322, 81, 0xfff);
		t41_wso_curve(io, hw, 646, 27, 0xfff);
		for (i = 0; i < 13; i++)
			io->wr(T41_WSO_PORT, t41_wso_pair8(hw, 996 + 2 * i, 0xf));
		t41_wso_curve(io, hw, 700, 27, 0xfff);
		for (i = 0; i < 27; i++)
			io->wr(T41_WSO_PORT, t41_wso_r32(hw, 28 + 4 * i) & 0x1ffff);
		t41_wso_curve(io, hw, 754, 5, 0xfff);
		io->wr(T41_WSO_PORT, t41_wso_pair8(hw, 1022, 0xf));
		io->wr(T41_WSO_PORT, t41_wso_pair8(hw, 1024, 0xf));
		io->wr(T41_WSO_PORT, t41_wso_pair8(hw, 1026, 0x1f));
		io->wr(T41_WSO_PORT, t41_wso_pair8(hw, 1028, 0x1f));
		io->wr(T41_WSO_PORT, hw[1030] & 0x1f);
		io->wr(T41_WSO_PORT, 0);
	}
	t41_wso_curve(io, hw, 830, 25, 0xfff);
	t41_wso_curve(io, hw, 880, 25, 0xfff);
	t41_wso_curve(io, hw, 930, 33, 0x1ff);
	t41_wso_curve(io, hw, 792, 5, 0x1ff);
	io->wr(T41_WSO_PORT, ((t41_wso_r16(hw, 766) << 16) & 0xfff0000) | (t41_wso_r16(hw, 764) & 0xfff));
	io->wr(T41_WSO_PORT, (t41_wso_r16(hw, 768) << 16) & 0x1fff0000);
	io->wr(T41_WSO_PORT, ((t41_wso_r16(hw, 772) << 16) & 0x1fff0000) | (t41_wso_r16(hw, 770) & 0x1fff));
	io->wr(T41_WSO_PORT, t41_wso_r16(hw, 774) & 0xf);
	io->wr(T41_WSO_PORT, t41_wso_r16(hw, 776));
	io->wr(T41_WSO_PORT, t41_wso_r16(hw, 778) & 0xfff);
	io->wr(T41_WSO_PORT, ((t41_wso_r32(hw, 4) << 16) & 0xfff0000) | (t41_wso_r32(hw, 0) & 0xfff));
	io->wr(T41_WSO_PORT, ((t41_wso_r32(hw, 12) << 16) & 0x1fff0000) | (t41_wso_r32(hw, 8) & 0x1fff));
	io->wr(T41_WSO_PORT, t41_wso_r32(hw, 16) & 0xffffff);
	io->wr(T41_WSO_PORT, t41_wso_r32(hw, 20) & 0x1ffffff);
	io->wr(T41_WSO_PORT, t41_wso_r32(hw, 24) & 0x1ff);
	io->wr(T41_WSO_SEL, 258);
	io->wr(T41_WSO_DONE, 1);
	io->wr(T41_WSO_BLEND, t41_wso_r16(hw, 790) & 3);
	return 0;
}

#endif
