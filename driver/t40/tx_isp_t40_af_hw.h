/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T40 AF statistics block set-up from the tuning bank (openimp #1212).
 *
 * Stock tx-isp-t40.ko (1.3.1, b311092b): tisp_af_main_init 0x2e0ec (from tisp_main_init when tparams_status bit 24 is
 * set), tisp_af_dn_params_refresh 0x2f058 (from tisp_day_or_night_s_ctrl, every switch), tisp_af_set_attr 0x2f254,
 * tisp_af_set_weight 0x2f2f0.  They all go through tisp_af_params_transmit 0x2d000 (pointer table), tisp_af_params_refresh
 * 0x2d284 (bank +0x18674 -> outer, zone sizes from the image size), tisp_af_set_attr_refresh 0x2ee10 (API attribute ->
 * outer) and tisp_af_set_hardware_param 0x2d730 (outer -> AF registers 0x1a004..0x1a0c8, sensor 1: 0x1a204..0x1a2c8).
 *
 * The stock code keeps a table of pointers into the outer block and into the inter block; here the same fields are
 * plain offsets.  inter (stMainAfInterOri, 5420 bytes): +0 width (u16), +2 height (u16), +4 weight/array update busy,
 * +5 attribute set from the API, +6 "window registers written", +7 day/night refresh busy, +8 (u32) cleared at init,
 * +0xe parameter set (0 = set A at outer +0x50, else set B at +0x122; latched by the transmit step).
 *
 * Host test: tests/t40/af_hw_host; vendor oracle: tools/ko_emu/oracle_t40_af_hw_1212.py (oracle-proven, not bit-exact).
 */
#ifndef TX_ISP_T40_AF_HW_H
#define TX_ISP_T40_AF_HW_H

#define T40_AF_BANK_OFF      0x18674U  /* AF section in the 0x18ff4-byte tuning bank */
#define T40_AF_OUTER_BYTES   0x54cU    /* stock private_vmalloc(0x54c) */
#define T40_AF_WEIGHT_A      0x244U    /* zone weights of set A (bank +0x188b8) */
#define T40_AF_WEIGHT_B      0x3c8U    /* zone weights of set B (bank +0x18a3c) */
#define T40_AF_WEIGHT_BYTES  0xe1U

#define T40_AF_IN_W          0x0U
#define T40_AF_IN_H          0x2U
#define T40_AF_IN_WBUSY      0x4U
#define T40_AF_IN_API        0x5U
#define T40_AF_IN_WIN_DONE   0x6U
#define T40_AF_IN_DN_BUSY    0x7U
#define T40_AF_IN_CLR        0x8U
#define T40_AF_IN_SET        0xeU

struct t40_af_hw {
	uint8_t outer[T40_AF_OUTER_BYTES] __attribute__((aligned(4)));   /* stock stMainAfOuter */
	uint16_t set;           /* outer offset of the active parameter set: 0x50 (A) or 0x122 (B) */
	uint8_t ready;          /* main init ran */
};

typedef void (*t40_af_wr_fn)(uint32_t reg, uint32_t val);

static inline uint32_t t40_af_u16(const uint8_t *p, unsigned int off)
{
	return (uint32_t)p[off] | ((uint32_t)p[off + 1U] << 8);
}

static inline uint32_t t40_af_u32(const uint8_t *p, unsigned int off)
{
	return t40_af_u16(p, off) | (t40_af_u16(p, off + 2U) << 16);
}

static inline void t40_af_put16(uint8_t *p, unsigned int off, uint32_t v)
{
	p[off] = (uint8_t)v;
	p[off + 1U] = (uint8_t)(v >> 8);
}

/* stock tisp_af_params_transmit: the pointer table picks parameter set A or B by inter +0xe */
static inline void t40_af_transmit(struct t40_af_hw *af, const uint8_t *inter)
{
	af->set = inter[T40_AF_IN_SET] ? 0x122U : 0x50U;
}

/* stock tisp_af_params_refresh: copy the bank section into outer, then the zone sizes from the image size */
static void t40_af_params_refresh(struct t40_af_hw *af, const uint8_t *inter, const uint8_t *src)
{
	/* (offset, length) in stock order after the guarded pair */
	static const uint16_t cp[][2] = {
		{ 0x50, 0x15 }, { 0x66, 10 }, { 0x70, 0x10 }, { 0x80, 8 }, { 0x88, 8 }, { 0x90, 10 }, { 0x9a, 0x10 },
		{ 0xaa, 8 }, { 0xb2, 8 }, { 0xba, 0x14 }, { 0xce, 0x10 }, { 0xde, 8 }, { 0xe6, 8 }, { 0xee, 0x14 },
		{ 0x102, 0x10 }, { 0x112, 8 }, { 0x11a, 8 }, { 0x244, 0xe1 }, { 0x326, 0x14 }, { 0x33a, 0x16 },
		{ 0x350, 0x3c }, { 0x38c, 0x3c }, { 0x122, 0x15 }, { 0x138, 10 }, { 0x142, 0x10 }, { 0x152, 8 },
		{ 0x15a, 8 }, { 0x162, 10 }, { 0x16c, 0x10 }, { 0x17c, 8 }, { 0x184, 8 }, { 0x18c, 0x14 }, { 0x1a0, 0x10 },
		{ 0x1b0, 8 }, { 0x1b8, 8 }, { 0x1c0, 0x14 }, { 0x1d4, 0x10 }, { 0x1e4, 8 }, { 0x1ec, 8 }, { 0x3c8, 0xe1 },
		{ 0x4aa, 0x14 }, { 0x4be, 0x16 }, { 0x4d4, 0x3c }, { 0x510, 0x3c },
	};
	uint8_t *o = af->outer;
	uint32_t cols, rows, i;
	int32_t q;
	uint16_t z;

	memcpy(o, src, 0x50);
	memcpy(o + 500, src + 500, 4);
	if (!inter[T40_AF_IN_DN_BUSY] && !inter[T40_AF_IN_WBUSY]) {
		memcpy(o + 0x1f8, src + 0x1f8, 0x3c);
		memcpy(o + 0x234, src + 0x234, 0x10);
	}
	for (i = 0; i < sizeof(cp) / sizeof(cp[0]); i++)
		memcpy(o + cp[i][0], src + cp[i][0], cp[i][1]);

	/* zone widths: (width - x0 - 14) / columns, even (stock 0x2d330..); heights: (height - y0 - 2) / rows */
	cols = t40_af_u16(o, 6);
	rows = t40_af_u16(o, 2);
	/* guard (not in stock): a zero count divides by zero, a count past the outer block writes beyond it */
	if (cols && 8U + 2U * cols <= T40_AF_OUTER_BYTES) {
		q = (int32_t)(t40_af_u16(inter, T40_AF_IN_W) - t40_af_u16(o, 4) - 14U) / (int32_t)cols;
		z = (uint16_t)q;
		if (q & 1)
			z--;
		for (i = 0; i < cols; i++)
			t40_af_put16(o, 8U + 2U * i, z);
	}
	if (rows && 0x26U + 2U * rows <= T40_AF_OUTER_BYTES) {
		q = (int32_t)(t40_af_u16(inter, T40_AF_IN_H) - t40_af_u16(o, 0) - 2U) / (int32_t)rows;
		z = (uint16_t)q;
		if (q & 1)
			z--;
		for (i = 0; i < rows; i++)
			t40_af_put16(o, 0x26U + 2U * i, z);
	}
}

/* stock tisp_af_set_attr_refresh: the API attribute (76 bytes) into the window words and the active set */
static void t40_af_attr_refresh(struct t40_af_hw *af, const uint8_t *attr)
{
	static const uint8_t blk[4] = { 0x20, 0x4a, 0x7e, 0xb2 };   /* set offsets of the four filter blocks */
	uint8_t *o = af->outer;
	uint8_t *b = o + af->set;
	uint8_t *th = o + (af->set == 0x50U ? 0x326U : 0x4aaU);   /* stock table word 0x25 */
	unsigned int k, a;

	t40_af_put16(th, 4, t40_af_u16(attr, 10));
	t40_af_put16(th, 6, t40_af_u16(attr, 12));
	b[4] = (uint8_t)t40_af_u16(attr, 14);
	t40_af_put16(th, 0, t40_af_u16(attr, 16));
	t40_af_put16(o, 4, attr[0x12]);
	t40_af_put16(o, 0, attr[0x13]);
	t40_af_put16(o, 6, attr[0x14]);
	t40_af_put16(o, 2, attr[0x15]);
	t40_af_put16(th, 2, t40_af_u16(attr, 0x16));
	b[5] = attr[0x18];
	b[6] = attr[0x19];
	b[7] = attr[0x1a];
	b[8] = attr[0x1b];
	for (k = 0; k < 4U; k++) {
		uint8_t *f = o + af->set + blk[k];

		a = 0x1cU + 12U * k;
		t40_af_put16(f, 0, attr[a]);
		t40_af_put16(f, 2, attr[a + 1U]);
		t40_af_put16(f, 4, t40_af_u16(attr, a + 2U));
		t40_af_put16(f, 6, attr[a + 4U]);
		t40_af_put16(f, 8, attr[a + 5U]);
		t40_af_put16(f, 10, attr[a + 6U]);
		t40_af_put16(f, 12, t40_af_u16(attr, a + 8U));
		t40_af_put16(f, 14, attr[a + 10U]);
	}
}

/* three u16 of a filter block packed 8/8/16 (stock "p[2] << 16 | p[1] << 8 | p[0]") */
static inline uint32_t t40_af_f3(const uint8_t *p, unsigned int i)
{
	return t40_af_u16(p, 2U * (i + 2U)) << 16 | t40_af_u16(p, 2U * (i + 1U)) << 8 | t40_af_u16(p, 2U * i);
}

/* four u16 packed bytewise (stock "p[3] << 24 | p[2] << 16 | p[0] | p[1] << 8") */
static inline uint32_t t40_af_f4(const uint8_t *p)
{
	return t40_af_u16(p, 6) << 24 | t40_af_u16(p, 4) << 16 | t40_af_u16(p, 0) | t40_af_u16(p, 2) << 8;
}

/* stock tisp_af_set_hardware_param: outer -> AF registers (ch 0: 0x1a004..0x1a0c8, ch 1: 0x1a204..0x1a2c8) */
static void t40_af_set_hardware_param(struct t40_af_hw *af, uint8_t *inter, unsigned int ch, t40_af_wr_fn wr)
{
	const uint8_t *o = af->outer;
	const uint8_t *s = o + af->set;
	const uint8_t *b = s, *f14 = s + 0x16, *f15 = s + 0x20, *f16 = s + 0x30, *f17 = s + 0x38, *f18 = s + 0x40;
	const uint8_t *f19 = s + 0x4a, *f1a = s + 0x5a, *f1b = s + 0x62, *f1c = s + 0x6a, *f1d = s + 0x7e, *f1e = s + 0x8e;
	const uint8_t *f1f = s + 0x96, *f20 = s + 0x9e, *f21 = s + 0xb2, *f22 = s + 0xc2, *f23 = s + 0xca;
	uint32_t r = ch ? 0x1a2c8U : 0x1a0c8U;
	unsigned int i;

	if (!inter[T40_AF_IN_WIN_DONE]) {
		inter[T40_AF_IN_WIN_DONE] = 1;
		wr(r - 0xc4U, t40_af_u16(o, 6) << 28 | t40_af_u16(o, 4) << 16 | t40_af_u16(o, 0) | t40_af_u16(o, 2) << 12);
		for (i = 0; i < 7U; i++)   /* zone sizes, two per word */
			wr(r - 0xc0U + 4U * i, t40_af_u32(o, 8U + 4U * i));
		wr(r - 0xa4U, t40_af_u16(o, 0x24));
		wr(r - 0xa0U, t40_af_f4(o + 0x26));
		wr(r - 0x9cU, t40_af_f4(o + 0x2e));
		wr(r - 0x98U, t40_af_f4(o + 0x36));
		wr(r - 0x94U, t40_af_u16(o, 0x42) << 16 | t40_af_u16(o, 0x40) << 8 | t40_af_u16(o, 0x3e));
	}
	/* stock system_reg_write_af(1, ch, ...): trigger word 0x1a000 / 0x1a200 first */
	wr(ch ? 0x1a200U : 0x1a000U, 1);
	wr(r - 0x90U, t40_af_u16(o, 0x46) << 16 | (uint32_t)b[4] << 8 | t40_af_u16(o, 0x44) | (uint32_t)b[3] << 7 |
		      (uint32_t)b[2] << 6 | (uint32_t)b[1] << 5 | (uint32_t)b[0] << 4);
	wr(r - 0x8cU, (uint32_t)b[0xc] << 28 | (uint32_t)b[0xb] << 24 | b[5] | (uint32_t)b[10] << 20 |
		      (uint32_t)b[9] << 16 | (uint32_t)b[8] << 12 | (uint32_t)b[7] << 8 | (uint32_t)b[6] << 4);
	wr(r - 0x88U, t40_af_u32(f14, 0));
	wr(r - 0x84U, t40_af_u32(f14, 4));
	wr(r - 0x80U, t40_af_u16(f14, 8));
	wr(r - 0x7cU, t40_af_u32(f18, 0));
	wr(r - 0x78U, t40_af_u32(f18, 4));
	wr(r - 0x74U, t40_af_u16(f18, 8));
	wr(r - 0x70U, t40_af_u16(f1c, 4) << 16 | t40_af_u16(f1c, 0));
	wr(r - 0x6cU, t40_af_u32(f1c, 6));
	wr(r - 0x68U, t40_af_u16(f1c, 14) << 16 | t40_af_u16(f1c, 10));
	wr(r - 0x64U, t40_af_u32(f1c, 16));
	wr(r - 0x60U, t40_af_u16(f20, 4) << 16 | t40_af_u16(f20, 0));
	wr(r - 0x5cU, t40_af_u32(f20, 6));
	wr(r - 0x58U, t40_af_u16(f20, 14) << 16 | t40_af_u16(f20, 10));
	wr(r - 0x54U, t40_af_u32(f20, 16));
	wr(r - 0x50U, t40_af_f3(f15, 0));
	wr(r - 0x4cU, t40_af_f3(f15, 4));
	wr(r - 0x48U, t40_af_f3(f19, 0));
	wr(r - 0x44U, t40_af_f3(f19, 4));
	wr(r - 0x40U, t40_af_f3(f1d, 0));
	wr(r - 0x3cU, t40_af_f3(f1d, 4));
	wr(r - 0x38U, t40_af_f3(f21, 0));
	wr(r - 0x34U, t40_af_f3(f21, 4));
	wr(r - 0x30U, t40_af_u16(f19, 14) << 24 | t40_af_u16(f19, 6) << 16 | t40_af_u16(f15, 6) | t40_af_u16(f15, 14) << 8);
	wr(r - 0x2cU, t40_af_u16(f21, 14) << 24 | t40_af_u16(f21, 6) << 16 | t40_af_u16(f1d, 6) | t40_af_u16(f1d, 14) << 8);
	wr(r - 0x28U, t40_af_f4(f16));
	wr(r - 0x24U, t40_af_f4(f1a));
	wr(r - 0x20U, t40_af_f4(f1e));
	wr(r - 0x1cU, t40_af_f4(f22));
	wr(r - 0x18U, (uint32_t)b[0x14] << 28 | (uint32_t)b[0x13] << 24 | b[0xd] | (uint32_t)b[0x12] << 20 |
		      (uint32_t)b[0x11] << 16 | (uint32_t)b[0x10] << 12 | (uint32_t)b[0xf] << 8 | (uint32_t)b[0xe] << 4);
	wr(r - 0x14U, t40_af_u16(f1b, 2) << 24 | t40_af_u16(f1b, 0) << 16 | t40_af_u16(f17, 0) | t40_af_u16(f17, 2) << 8);
	wr(r - 0x10U, t40_af_u16(f23, 2) << 24 | t40_af_u16(f23, 0) << 16 | t40_af_u16(f1f, 0) | t40_af_u16(f1f, 2) << 8);
	wr(r - 0xcU, t40_af_u32(f17, 4));
	wr(r - 0x8U, t40_af_u32(f1b, 4));
	wr(r - 0x4U, t40_af_u32(f1f, 4));
	wr(r, t40_af_u32(f23, 4));
}

/* stock tisp_af_main_init(width, height) without the IRQ / event hooks (the open driver reads the AF ring on demand) */
static void t40_af_main_init(struct t40_af_hw *af, uint8_t *inter, const uint8_t *bank, uint32_t width, uint32_t height,
			     unsigned int ch, t40_af_wr_fn wr)
{
	memset(af->outer, 0, sizeof(af->outer));
	t40_af_transmit(af, inter);
	t40_af_put16(inter, T40_AF_IN_W, width);
	t40_af_put16(inter, T40_AF_IN_H, height);
	inter[T40_AF_IN_API] = 0;
	inter[T40_AF_IN_WBUSY] = 0;
	inter[T40_AF_IN_WIN_DONE] = 0;
	inter[T40_AF_IN_DN_BUSY] = 0;
	memset(inter + T40_AF_IN_CLR, 0, 4);
	t40_af_params_refresh(af, inter, bank + T40_AF_BANK_OFF);
	t40_af_set_hardware_param(af, inter, ch, wr);
	af->ready = 1;
}

/* stock tisp_af_dn_params_refresh: the AF section of the new bank (an API attribute stays) */
static void t40_af_dn_refresh(struct t40_af_hw *af, uint8_t *inter, const uint8_t *attr, const uint8_t *bank,
			      unsigned int ch, t40_af_wr_fn wr)
{
	inter[T40_AF_IN_WIN_DONE] = 0;
	inter[T40_AF_IN_DN_BUSY] = 1;
	t40_af_transmit(af, inter);
	t40_af_params_refresh(af, inter, bank + T40_AF_BANK_OFF);
	if (inter[T40_AF_IN_API] == 1)
		t40_af_attr_refresh(af, attr);
	t40_af_set_hardware_param(af, inter, ch, wr);
	inter[T40_AF_IN_DN_BUSY] = 0;
}

/* stock tisp_af_set_attr: attr (76 bytes) already copied into the attribute store by the caller */
static void t40_af_set_attr(struct t40_af_hw *af, uint8_t *inter, const uint8_t *attr, unsigned int ch, t40_af_wr_fn wr)
{
	inter[T40_AF_IN_WIN_DONE] = 0;
	t40_af_attr_refresh(af, attr);
	t40_af_set_hardware_param(af, inter, ch, wr);
	inter[T40_AF_IN_API] = 1;
}

/* stock tisp_af_set_weight after the bank copies: refresh from the active bank, no window/weight-pair copy */
static void t40_af_weight_refresh(struct t40_af_hw *af, uint8_t *inter, const uint8_t *bank, unsigned int ch,
				  t40_af_wr_fn wr)
{
	inter[T40_AF_IN_WIN_DONE] = 0;
	inter[T40_AF_IN_WBUSY] = 1;
	t40_af_params_refresh(af, inter, bank + T40_AF_BANK_OFF);
	t40_af_set_hardware_param(af, inter, ch, wr);
	inter[T40_AF_IN_WBUSY] = 0;
}

#endif
