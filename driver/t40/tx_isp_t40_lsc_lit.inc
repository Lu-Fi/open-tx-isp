/*
 * Generated T40 LSC literal chain from OEM tx-isp-t40.ko (.text 0x36b50-0x37ad8).
 *
 * The native recovered tisp_lsc_* bodies carry decompiler artifacts that make
 * them unusable: tisp_lsc_write_reg drops the divu/mflo mesh-step quotient and
 * loses the value argument of two system_reg_write calls, and
 * tisp_lsc_real_write_lut pointer-scales the port addresses so the mesh LUT
 * streams to 0x50080/0x500C0 instead of 0x50020/0x50030. Bring-up must not
 * call them; this chain is the faithful re-translation.
 *
 * Hardware map (verified against OEM disassembly):
 *   - config window: base = (bank + 96) << 7 -> 0x3000 main / 0x3080 secondary
 *       base+0x0  cell sizes,  base+0x4 count/mode/msb,
 *       base+0x8  mesh X {flag<<31 | step<<16 | end<<8 | start},
 *       base+0xc  mesh Y,      base+0x10 global gains
 *   - LUT write port: ctrl 0x50020 data 0x50024 (main),
 *                     ctrl 0x50030 data 0x50034 (secondary)
 *   - tool para = tparamsN blob + 13036 (0xa324 bytes):
 *       @0 mode, @2 count, @4 cell_w, @6 cell_h,
 *       @8/@16 mesh X/Y descriptors {flag,start,end,step},
 *       @24/@46 linear gain tables (u16[11]), @72/@94 WDR gain tables,
 *       @68/@116 msb-flag table, @120 lut word count,
 *       @122 CT breakpoints (u16[4]),
 *       @292 lut0, @14116 lut1, @27940 lut2 (3456 u32 words each)
 */
static bool regtrace_enable_lsc_lit;
module_param_named(enable_lsc_lit, regtrace_enable_lsc_lit, bool, 0644);
static uint regtrace_lsc_lit_ct = 5000; /* CT used for the static init interp */
module_param_named(lsc_lit_ct, regtrace_lsc_lit_ct, uint, 0644);
static uint regtrace_lsc_lit_gain; /* 16.16 log-gain for the static init interp */
module_param_named(lsc_lit_gain, regtrace_lsc_lit_gain, uint, 0644);
/*
 * Forensic CT estimator from the userspace-3A WB gains.  The OEM AWB derives
 * CT independently from its calibrated zone-statistics mesh; WBG ratios are
 * not portable between sensors, illuminants, or gain calibrations.  Keep this
 * helper for explicit lab sweeps, but never feed it into LSC/CCM automatically.
 * The active image path retains the tuning bank's calibrated 5000 K reference
 * until the repaired AWB path exposes a valid CT result.
 */
static bool regtrace_lsc_lit_ct_track = true;
module_param_named(lsc_lit_ct_track, regtrace_lsc_lit_ct_track, bool, 0644);
static uint regtrace_lsc_lit_ct_warm_x = 1074;
module_param_named(lsc_lit_ct_warm_x, regtrace_lsc_lit_ct_warm_x, uint, 0644);
static uint regtrace_lsc_lit_ct_warm_ct = 3300;
module_param_named(lsc_lit_ct_warm_ct, regtrace_lsc_lit_ct_warm_ct, uint, 0644);
static uint regtrace_lsc_lit_ct_cool_x = 730;
module_param_named(lsc_lit_ct_cool_x, regtrace_lsc_lit_ct_cool_x, uint, 0644);
static uint regtrace_lsc_lit_ct_cool_ct = 6500;
module_param_named(lsc_lit_ct_cool_ct, regtrace_lsc_lit_ct_cool_ct, uint, 0644);
static uint regtrace_lsc_lit_ct_min = 2300;
t40_bringup_param_named(lsc_lit_ct_min, regtrace_lsc_lit_ct_min, uint, 0444);
static uint regtrace_lsc_lit_ct_max = 8000;
t40_bringup_param_named(lsc_lit_ct_max, regtrace_lsc_lit_ct_max, uint, 0444);
static uint regtrace_lsc_lit_ct_now; /* last CT pushed into the LSC chain */
module_param_named(lsc_lit_ct_now, regtrace_lsc_lit_ct_now, uint, 0444);

#define LSC_LIT_TOOL_BYTES   0xa324
#define LSC_LIT_TOOL_OFFSET  13036
#define LSC_LIT_REAL_BYTES   27656
#define LSC_LIT_MAX_WORDS    3456
#define LSC_LIT_MAX_NODES    1152

/* tool para field offsets */
#define LSC_LIT_T_MODE       0
#define LSC_LIT_T_COUNT      2
#define LSC_LIT_T_CELL_W     4
#define LSC_LIT_T_CELL_H     6
#define LSC_LIT_T_MESH_X     8
#define LSC_LIT_T_MESH_Y     16
#define LSC_LIT_T_GAIN0_LIN  24
#define LSC_LIT_T_GAIN1_LIN  46
#define LSC_LIT_T_MSB_LIN    68
#define LSC_LIT_T_GAIN0_WDR  72
#define LSC_LIT_T_GAIN1_WDR  94
#define LSC_LIT_T_MSB_WDR    116
#define LSC_LIT_T_WORDS      120
#define LSC_LIT_T_CT_NODES   122
#define LSC_LIT_T_LUT0       292
#define LSC_LIT_T_LUT1       14116
#define LSC_LIT_T_LUT2       27940

/* real para field offsets */
#define LSC_LIT_R_GAIN0      0
#define LSC_LIT_R_GAIN1      2
#define LSC_LIT_R_INTER      4
#define LSC_LIT_R_NODES      13828
#define LSC_LIT_R_PACKED     13832

struct lsc_lit_mesh { /* mirrors tool @8 / @16 descriptors */
	uint16_t flag;
	uint16_t start;
	uint16_t end;
	uint16_t step;
};

struct lsc_lit_bank {
	uint8_t *tool;
	uint8_t *real;
	spinlock_t lock;
	uint32_t last_gain;
	uint16_t last_ct;
	uint8_t zone; /* CT zone 0..4 */
	uint8_t wdr;
	bool alive;
	bool loaded;			/* last_ct / last_gain are valid */
};

static struct lsc_lit_bank lsc_lit_banks[2];

/*
 * OEM lsc_mirror_en / lsc_flip_en (u8 per bank): orientation the tool LUTs
 * are in.  Every load of a bank (init, day/night) turns the new tables the same
 * way, like OEM tisp_lsc_dn_params_refresh 0x38350.  The session end clears them,
 * the sensor starts unturned (the OEM keeps them and then ignores the first flip
 * request of the next session, openimp #2129).
 */
static uint8_t lsc_lit_mirror_en[2];
static uint8_t lsc_lit_flip_en[2];

static void regtrace_lsc_lit_session_end(void)
{
	memset(lsc_lit_flip_en, 0, sizeof(lsc_lit_flip_en));
	memset(lsc_lit_mirror_en, 0, sizeof(lsc_lit_mirror_en));
}

/* OEM valid mesh cell sizes (stack table in tisp_lsc_lut_valid_judge) */
static const uint8_t lsc_lit_cell_sizes[10] = {
	0x10, 0x14, 0x18, 0x1c, 0x20, 0x24, 0x28, 0x30, 0x40, 0x50,
};

static inline uint16_t lsc_lit_t16(const struct lsc_lit_bank *b, uint32_t off)
{
	return *(const uint16_t *)(b->tool + off);
}

static inline const uint16_t *lsc_lit_gain_tab(const struct lsc_lit_bank *b, int which)
{
	if (which == 0)
		return (const uint16_t *)(b->tool + (b->wdr ? LSC_LIT_T_GAIN0_WDR : LSC_LIT_T_GAIN0_LIN));
	return (const uint16_t *)(b->tool + (b->wdr ? LSC_LIT_T_GAIN1_WDR : LSC_LIT_T_GAIN1_LIN));
}

/* OEM tisp_simple_intp_int16: 11-entry u16 table, idx = gain>>16, frac = gain&0xffff */
static uint32_t lsc_lit_intp_u16(uint32_t idx, uint32_t frac, const uint16_t *tab)
{
	uint32_t lo, hi, diff, adj;

	if (idx >= 10)
		return tab[10];
	lo = tab[idx];
	hi = tab[idx + 1];
	if (lo == hi)
		return hi;
	diff = (lo < hi) ? (hi - lo) : (lo - hi);
	adj = diff * frac;
	adj = (adj >> 16) + ((adj >> 15) & 1);
	return (lo < hi) ? ((lo + adj) & 0xffff) : ((lo - adj) & 0xffff);
}

/* OEM tisp_lsc_lut_valid_judge(height, width, cell_h, cell_w, count) */
static int lsc_lit_valid_judge(uint32_t height, uint32_t width,
			       uint32_t cell_h, uint32_t cell_w, uint32_t count)
{
	bool found_h = false, found_w = false;
	uint32_t i, rows, cols;

	for (i = 0; i < 10; i++) {
		found_h |= (lsc_lit_cell_sizes[i] == cell_h);
		found_w |= (lsc_lit_cell_sizes[i] == cell_w);
	}
	if (!found_h && !found_w) {
		printk(KERN_WARNING "tx_isp_t40_recovered: lsc-lit invalid cell sizes %u x %u\n",
		       cell_w, cell_h);
		return -1;
	}
	if (!cell_h || !cell_w)
		return -1;

	rows = ((height / cell_h) & 0xffff) + ((height % cell_h) ? 2 : 1);
	cols = ((width / cell_w) & 0xffff) + ((width % cell_w) ? 2 : 1);
	if (cols & 1)
		cols++;
	cols &= 0xffff;
	if (cols != count * 2) {
		printk(KERN_WARNING "tx_isp_t40_recovered: lsc-lit cols %u != count*2 (%u)\n",
		       cols, count * 2);
		return -1;
	}
	if (((rows * count) & 0xffff) >= 1153) {
		printk(KERN_WARNING "tx_isp_t40_recovered: lsc-lit node total %u too large\n",
		       (rows * count) & 0xffff);
		return -1;
	}
	return 1;
}

/* OEM tisp_lsc_tool_to_awdr tail: nodes = lut words / 3.  Out of line like
 * the OEM call (mirror/flip oracle, openimp #1408). */
static noinline void lsc_lit_refresh_nodes(struct lsc_lit_bank *b);
static void lsc_lit_refresh_nodes(struct lsc_lit_bank *b)
{
	*(uint16_t *)(b->real + LSC_LIT_R_NODES) = lsc_lit_t16(b, LSC_LIT_T_WORDS) / 3;
}

/*
 * OEM pack loop shared by all interp_by_ct exits: repack three 24-bit
 * intermediate words into the 9-byte hardware node format, under the bank
 * lock (real+4 -> real+13832).
 */
static void lsc_lit_pack_and_store(struct lsc_lit_bank *b, uint32_t words)
{
	const uint32_t *src = (const uint32_t *)(b->real + LSC_LIT_R_INTER);
	uint32_t *dst = (uint32_t *)(b->real + LSC_LIT_R_PACKED);
	unsigned long flags;
	uint32_t i;

	spin_lock_irqsave(&b->lock, flags);
	for (i = 0; i < words; i += 3) {
		uint32_t in0 = src[0], in1 = src[1], in2 = src[2];

		dst[0] = (in1 << 24) | (in0 & 0xffffff);
		dst[1] = ((in1 >> 8) & 0xffff) | (in2 << 16);
		dst[2] = (in2 >> 16) & 0xff;
		src += 3;
		dst += 3;
	}
	spin_unlock_irqrestore(&b->lock, flags);
}

/* weighted blend of two LUTs into the intermediate buffer (OEM zone 1/3 loop) */
static void lsc_lit_blend_luts(struct lsc_lit_bank *b, uint32_t lut_a_off,
			       uint32_t lut_b_off, uint32_t w_a, uint32_t frac,
			       uint32_t span, uint32_t words)
{
	const uint32_t *a = (const uint32_t *)(b->tool + lut_a_off);
	const uint32_t *bb = (const uint32_t *)(b->tool + lut_b_off);
	uint32_t *dst = (uint32_t *)(b->real + LSC_LIT_R_INTER);
	uint32_t i;

	for (i = 0; i < words; i++) {
		uint32_t va = a[i], vb = bb[i];
		uint32_t hi = ((((va >> 12) & 0xfff) * w_a +
				((vb >> 12) & 0xfff) * frac) / span) << 12;
		uint32_t lo = (((va & 0xfff) * w_a +
				(vb & 0xfff) * frac) / span) & 0xfff;

		dst[i] = (hi & 0xfff000) | lo;
	}
}

/*
 * OEM tisp_lsc_interp_by_ct(bank, -, ct, -, force): pick/blend the CT LUT.
 * Returns 1 when nothing changed, 0 after repacking, -1 on bad breakpoints.
 */
static int lsc_lit_interp_by_ct(uint32_t bank, uint32_t ct, int force)
{
	struct lsc_lit_bank *b = &lsc_lit_banks[bank];
	const uint16_t *bp = (const uint16_t *)(b->tool + LSC_LIT_T_CT_NODES);
	uint32_t words = lsc_lit_t16(b, LSC_LIT_T_WORDS);
	uint16_t delta;

	ct &= 0xffff;
	delta = (b->last_ct < ct) ? (ct - b->last_ct) : (b->last_ct - ct);
	if (delta < 64 && !force)
		return 1;
	b->last_ct = ct;

	if (ct < bp[0]) {
		if (!force && b->zone == 0)
			return 1;
		memcpy(b->real + LSC_LIT_R_INTER, b->tool + LSC_LIT_T_LUT0, words * 4);
		b->zone = 0;
	} else if (ct < bp[1]) {
		int span = (int)bp[1] - (int)bp[0];

		if (span <= 0) {
			printk(KERN_WARNING "tx_isp_t40_recovered: lsc-lit bad ct span [0]=%u [1]=%u\n",
			       bp[0], bp[1]);
			return -1;
		}
		b->zone = 1;
		lsc_lit_blend_luts(b, LSC_LIT_T_LUT0, LSC_LIT_T_LUT1,
				   span - (ct - bp[0]), ct - bp[0], span, words);
	} else if (ct < bp[2]) {
		if (!force && b->zone == 2)
			return 1;
		memcpy(b->real + LSC_LIT_R_INTER, b->tool + LSC_LIT_T_LUT1, words * 4);
		b->zone = 2;
	} else if (ct < bp[3]) {
		int span = (int)bp[3] - (int)bp[2];

		if (span <= 0) {
			printk(KERN_WARNING "tx_isp_t40_recovered: lsc-lit bad ct span [2]=%u [3]=%u\n",
			       bp[2], bp[3]);
			return -1;
		}
		b->zone = 3;
		lsc_lit_blend_luts(b, LSC_LIT_T_LUT1, LSC_LIT_T_LUT2,
				   span - (ct - bp[2]), ct - bp[2], span, words);
	} else {
		if (!force && b->zone == 4)
			return 1;
		memcpy(b->real + LSC_LIT_R_INTER, b->tool + LSC_LIT_T_LUT2, words * 4);
		b->zone = 4;
	}

	lsc_lit_pack_and_store(b, words);
	return 0;
}

/* OEM tisp_lsc_interp_by_gain(bank, -, gain, -, force): refresh global gains */
static int lsc_lit_interp_by_gain(uint32_t bank, uint32_t gain, int force)
{
	struct lsc_lit_bank *b = &lsc_lit_banks[bank];
	uint32_t delta = (b->last_gain < gain) ? (gain - b->last_gain)
					       : (b->last_gain - gain);
	uint32_t idx, frac;

	if (!(delta >> 8) && !force)
		return 1;
	b->last_gain = gain;
	idx = gain >> 16;
	frac = gain & 0xffff;
	*(uint16_t *)(b->real + LSC_LIT_R_GAIN0) =
		(uint16_t)lsc_lit_intp_u16(idx, frac, lsc_lit_gain_tab(b, 0));
	*(uint16_t *)(b->real + LSC_LIT_R_GAIN1) =
		(uint16_t)lsc_lit_intp_u16(idx, frac, lsc_lit_gain_tab(b, 1));
	return 0;
}

/* OEM tisp_lsc_write_reg: program the 0x3000/0x3080 config window */
static void lsc_lit_write_reg(uint32_t bank)
{
	struct lsc_lit_bank *b = &lsc_lit_banks[bank];
	uint32_t base = (bank + 96) << 7;
	const uint16_t *msb = (const uint16_t *)(b->tool + (b->wdr ? LSC_LIT_T_MSB_WDR : LSC_LIT_T_MSB_LIN));
	struct lsc_lit_mesh *mesh;
	uint32_t val;
	int axis;

	(void)system_reg_write(base,
		(((uint32_t)lsc_lit_t16(b, LSC_LIT_T_CELL_H) << 16) & 0xff0000) |
		(uint8_t)lsc_lit_t16(b, LSC_LIT_T_CELL_W));
	(void)system_reg_write(base + 4,
		(((uint32_t)lsc_lit_t16(b, LSC_LIT_T_COUNT) << 16) & 0x3ff0000) |
		(lsc_lit_t16(b, LSC_LIT_T_MODE) & 3) |
		(((uint32_t)msb[0] << 15) & 0xffff));

	for (axis = 0; axis < 2; axis++) {
		mesh = (struct lsc_lit_mesh *)(b->tool +
			(axis ? LSC_LIT_T_MESH_Y : LSC_LIT_T_MESH_X));
		if (mesh->end >= (uint32_t)mesh->start + 2) {
			uint32_t step = 1024 / (mesh->end - mesh->start);

			mesh->step = (uint16_t)step;
			val = ((uint32_t)mesh->flag << 31) |
			      ((step << 16) & 0x3ff0000) |
			      (((uint32_t)mesh->end << 8) & 0xff00) |
			      (mesh->start & 0xff);
		} else {
			printk(KERN_WARNING "tx_isp_t40_recovered: lsc-lit bad mesh %c start=%u end=%u\n",
			       axis ? 'Y' : 'X', mesh->start, mesh->end);
			val = 0x2000200;
		}
		(void)system_reg_write(base + 8 + axis * 4, val);
	}

	(void)system_reg_write(base + 16,
		(((uint32_t)*(uint16_t *)(b->real + LSC_LIT_R_GAIN1) << 16) & 0xff0000) |
		*(uint8_t *)(b->real + LSC_LIT_R_GAIN0));
}

/* OEM tisp_lsc_real_write_lut: stream the packed mesh through the write port */
static void lsc_lit_real_write_lut(uint32_t bank)
{
	struct lsc_lit_bank *b = &lsc_lit_banks[bank];
	uint32_t ctrl = bank ? 0x50030 : 0x50020;
	uint32_t nodes = *(uint16_t *)(b->real + LSC_LIT_R_NODES);
	const uint32_t *src = (const uint32_t *)(b->real + LSC_LIT_R_PACKED);
	unsigned long flags;
	uint32_t i;

	spin_lock_irqsave(&b->lock, flags);
	(void)system_reg_write(ctrl, 0x101);
	for (i = 0; i < nodes * 3; i++)
		(void)system_reg_write(ctrl + 4, src[i]);
	(void)system_reg_write(ctrl, ((nodes - 1) << 16) | 0x102);
	spin_unlock_irqrestore(&b->lock, flags);
}

/*
 * OEM tisp_lsc_init(bank, width, height), data sourced from the live
 * tparamsN tuning blob at +13036 like the OEM memcpy.
 */
static void lsc_lit_turn_luts(struct lsc_lit_bank *b, uint32_t width, uint32_t height, bool flip, bool mirror);
static int regtrace_lsc_main_init_lit(uint32_t bank, const uint8_t *nblob,
				      uint32_t width, uint32_t height)
{
	struct lsc_lit_bank *b = &lsc_lit_banks[bank];
	const uint8_t *tool = nblob + LSC_LIT_TOOL_OFFSET;
	uint32_t words, cell_w, cell_h, count, ct = regtrace_lsc_lit_ct, gain = regtrace_lsc_lit_gain;

	if (bank > 1 || !nblob)
		return -EINVAL;

	/* checked before it is taken over: the gain and colour-temperature follow run on b->tool in every frame, also while
	 * the block is bypassed, and trust its word count */
	words = *(const uint16_t *)(tool + LSC_LIT_T_WORDS);
	if (!words || words > LSC_LIT_MAX_WORDS || (words % 3)) {
		printk(KERN_WARNING "tx_isp_t40_recovered: lsc-lit bad lut word count %u\n",
		       words);
		return -EINVAL;
	}

	cell_w = *(const uint16_t *)(tool + LSC_LIT_T_CELL_W);
	cell_h = *(const uint16_t *)(tool + LSC_LIT_T_CELL_H);
	count = *(const uint16_t *)(tool + LSC_LIT_T_COUNT);
	if (lsc_lit_valid_judge(height, width, cell_h, cell_w, count) < 0) {
		/* OEM only warns and continues; refuse instead of writing a
		 * wrong-geometry mesh. */
		printk(KERN_WARNING "tx_isp_t40_recovered: lsc-lit layout judge failed (%ux%u cells %ux%u count %u)\n",
		       width, height, cell_w, cell_h, count);
		return -EINVAL;
	}

	if (!b->alive) {
		spin_lock_init(&b->lock);
		b->tool = vzalloc(LSC_LIT_TOOL_BYTES);
		b->real = vzalloc(LSC_LIT_REAL_BYTES);
		if (!b->tool || !b->real) {
			vfree(b->tool);
			vfree(b->real);
			b->tool = NULL;
			b->real = NULL;
			return -ENOMEM;
		}
		b->alive = true;
	}

	memcpy(b->tool, tool, LSC_LIT_TOOL_BYTES);

	lsc_lit_turn_luts(b, width, height, lsc_lit_flip_en[bank], lsc_lit_mirror_en[bank]);
	lsc_lit_refresh_nodes(b);
	/* a new bank (day/night) is interpolated at the stored CT and gain, stock tisp_lsc_dn_params_refresh
	 * 0x3847c / 0x384a4 (lsc_ct, lsc_gain): the CT event only comes after a CT change (openimp #2564) */
	if (b->loaded) {
		ct = b->last_ct;
		gain = b->last_gain;
	}
	(void)lsc_lit_interp_by_ct(bank, ct, 1);
	(void)lsc_lit_interp_by_gain(bank, gain, 1);
	b->loaded = true;
	lsc_lit_write_reg(bank);
	lsc_lit_real_write_lut(bank);
	regtrace_lsc_lit_ct_now = ct;

	printk(KERN_INFO "tx_isp_t40_recovered: lsc-lit init bank=%u %ux%u words=%u nodes=%u ct=%u zone=%u bp=[%u %u %u %u]\n",
	       bank, width, height, words,
	       *(uint16_t *)(b->real + LSC_LIT_R_NODES),
	       ct, b->zone,
	       *(const uint16_t *)(b->tool + LSC_LIT_T_CT_NODES),
	       *(const uint16_t *)(b->tool + LSC_LIT_T_CT_NODES + 2),
	       *(const uint16_t *)(b->tool + LSC_LIT_T_CT_NODES + 4),
	       *(const uint16_t *)(b->tool + LSC_LIT_T_CT_NODES + 6));
	return 0;
}

/* runtime hooks (OEM tisp_lsc_ct_update / tisp_lsc_gain_update without the
 * deferred wlut-frequency machinery: flush immediately on change) */
static void __maybe_unused regtrace_lsc_lit_ct_update(uint32_t bank, uint32_t ct)
{
	if (!lsc_lit_banks[bank].alive)
		return;
	if (lsc_lit_interp_by_ct(bank, ct, 0) == 0)
		lsc_lit_real_write_lut(bank);
}

static uint32_t regtrace_lsc_lit_ct_from_gains(uint32_t rgain, uint32_t bgain)
{
	uint32_t wx = regtrace_lsc_lit_ct_warm_x, wc = regtrace_lsc_lit_ct_warm_ct;
	uint32_t cx = regtrace_lsc_lit_ct_cool_x, cc = regtrace_lsc_lit_ct_cool_ct;
	uint32_t x;
	int32_t ct;

	if (!rgain || wx <= cx || wc >= cc)
		return wc;
	x = (bgain * 1024U) / rgain;
	/* higher x (more blue boost vs red) = warmer light = lower CT */
	ct = (int32_t)wc + (int32_t)(wx - x) * ((int32_t)cc - (int32_t)wc) /
	     (int32_t)(wx - cx);
	if (ct < (int32_t)regtrace_lsc_lit_ct_min)
		ct = regtrace_lsc_lit_ct_min;
	if (ct > (int32_t)regtrace_lsc_lit_ct_max)
		ct = regtrace_lsc_lit_ct_max;
	return (uint32_t)ct;
}

/* called from the frame-done path whenever the userspace 3A WB gains change */
static void regtrace_lsc_lit_track_wb_gains(uint32_t rgain, uint32_t bgain)
{
	uint32_t ct;
	uint8_t zone_before, zone_after;

	if (!regtrace_enable_lsc_lit || !regtrace_lsc_lit_ct_track ||
	    !lsc_lit_banks[0].alive || READ_ONCE(t40_vawb_live))
		return;
	ct = regtrace_lsc_lit_ct_from_gains(rgain, bgain);
	zone_before = lsc_lit_banks[0].zone;
	regtrace_lsc_lit_ct_update(0, ct);
	zone_after = lsc_lit_banks[0].zone;
	if (zone_after != zone_before)
		printk(KERN_INFO "tx_isp_t40_recovered: lsc-lit ct-track rgain=%u bgain=%u ct=%u zone=%u->%u\n",
		       rgain, bgain, ct, zone_before, zone_after);
	regtrace_lsc_lit_ct_now = ct;
}

static void __maybe_unused regtrace_lsc_lit_gain_update(uint32_t bank, uint32_t gain)
{
	if (!lsc_lit_banks[bank].alive)
		return;
	if (lsc_lit_interp_by_gain(bank, gain, 0) == 0)
		lsc_lit_write_reg(bank);
}

/* OEM tisp_lsc_upside_down_lut(lut, rows, stride): swap row i with row
 * rows-1-i; a row is stride / 2 cell pairs of 3 words (stride * 6 bytes). */
static int lsc_lit_upside_down_lut(uint8_t *lut, int32_t rows, int32_t stride)
{
	uint32_t row = (uint32_t)stride * 6;
	uint8_t *top = lut, *bottom, *tmp;
	int32_t i;

	tmp = vmalloc(row);
	if (!tmp)
		return -ENOMEM;
	memset(tmp, 0, row);
	bottom = lut + (uint32_t)(rows - 1) * row;
	for (i = 0; i != (rows >> 1); i++) {
		memcpy(tmp, top, row);
		memmove(top, bottom, row);
		memcpy(bottom, tmp, row);
		top += row;
		bottom -= row;
	}
	vfree(tmp);
	return 0;
}

/* OEM tisp_lsc_lut_mirror_exchange(lut, a, b, sel_a, sel_b): swap the 12-bit
 * value sel_a (0 = bits 0..11, 1 = bits 12..23) of word a with value sel_b of
 * word b; both words keep their other value and are cut to 24 bits.  Both
 * words are loaded before the stores (a == b is possible). */
static void lsc_lit_lut_mirror_exchange(uint32_t *lut, uint32_t a, uint32_t b,
					uint32_t sel_a, uint32_t sel_b)
{
	uint32_t wa = lut[a], wb = lut[b];
	uint32_t sa = (sel_a * 12) & 31, sb = (sel_b * 12) & 31;
	uint32_t va = (wa >> sa) & 0xfff, vb = (wb >> sb) & 0xfff;
	uint32_t keep_a = wa & (0xfffU << (((1 - sel_a) * 12) & 31));
	uint32_t keep_b = wb & (0xfffU << (((1 - sel_b) * 12) & 31));

	lut[a] = ((vb << sa) | keep_a) & 0xffffff;
	lut[b] = ((va << sb) | keep_b) & 0xffffff;
}

/* turns the three tool LUTs of a mesh for width x height upside down and / or mirrors them */
static void lsc_lit_turn_luts(struct lsc_lit_bank *b, uint32_t width, uint32_t height, bool flip, bool mirror)
{
	static const uint32_t lut_off[3] = { LSC_LIT_T_LUT0, LSC_LIT_T_LUT1, LSC_LIT_T_LUT2 };
	int32_t cell_h = lsc_lit_t16(b, LSC_LIT_T_CELL_H), cell_w = lsc_lit_t16(b, LSC_LIT_T_CELL_W);
	int32_t rows = (int32_t)height / cell_h + 1 + ((int32_t)height % cell_h > 0);
	int32_t cols = (int32_t)width / cell_w + 1 + ((int32_t)width % cell_w > 0);
	int32_t stride = (cols + 1) & -2, r, c0, c1, ia, ib;
	uint32_t i;

	if (flip)
		for (i = 0; i < 3; i++)
			lsc_lit_upside_down_lut(b->tool + lut_off[i], rows, stride);
	if (!mirror)
		return;
	for (r = 0; r < rows; r++)
		for (c0 = 0, c1 = cols - 1; c0 < cols >> 1; c0++, c1--) {
			ia = (c0 + r * stride) / 2 * 3;
			ib = (c1 + r * stride) / 2 * 3;
			for (i = 0; i < 3; i++) {
				uint32_t *lut = (uint32_t *)(b->tool + lut_off[i]);

				lsc_lit_lut_mirror_exchange(lut, ia, ib, c0 & 1, c1 & 1);
				lsc_lit_lut_mirror_exchange(lut, ia + 2, ib + 2, c0 & 1, c1 & 1);
				lsc_lit_lut_mirror_exchange(lut, ia + 1, ib + 1, c0 & 1, c1 & 1);
			}
		}
}

/*
 * OEM tisp_lsc_mirror_flip(bank, width, height, flip, mirror) (b311092b
 * 0x37f1c; tisp_lsc_hvflip tail-calls it): bring the three tool LUTs into the
 * requested orientation, then rebuild the real LUT like tisp_lsc_wdr_en.  The
 * OEM hands lsc_ct to interp_by_gain as well (0x38150 lhu a2,0(s0)); the
 * per-frame gain update restores the gain afterwards.  Status bit 1 of
 * (bank + 16) << 2 set: only the layout check runs.
 */
static int regtrace_lsc_lit_mirror_flip(uint32_t bank, uint32_t width,
					uint32_t height, uint32_t flip,
					uint32_t mirror)
{
	struct lsc_lit_bank *b;
	uint32_t cell_w, cell_h, status, ct;
	uint8_t old_flip, old_mirror;
	int judge;

	if (bank > 1)
		return -EINVAL;
	b = &lsc_lit_banks[bank];
	if (!b->alive) {	/* before the first load: that one turns the tables */
		lsc_lit_flip_en[bank] = (uint8_t)flip;
		lsc_lit_mirror_en[bank] = (uint8_t)mirror;
		return 0;
	}
	cell_h = lsc_lit_t16(b, LSC_LIT_T_CELL_H);
	cell_w = lsc_lit_t16(b, LSC_LIT_T_CELL_W);
	old_flip = lsc_lit_flip_en[bank];
	old_mirror = lsc_lit_mirror_en[bank];
	status = (uint32_t)system_reg_read((bank + 16) << 2);
	judge = lsc_lit_valid_judge(height, width, cell_h, cell_w,
				    lsc_lit_t16(b, LSC_LIT_T_COUNT));
	if (status & 2) {
		if (judge < 0) {
			isp_printf(1, "lsc mirror/flip: layout check failed\n");
			return -1;
		}
		return 0;
	}
	if (judge < 0) {
		isp_printf(2, "%s:%d: layout check failed\n", "tisp_lsc_mirror_flip", 838);
		return -1;
	}
	lsc_lit_flip_en[bank] = (uint8_t)flip;
	lsc_lit_mirror_en[bank] = (uint8_t)mirror;
	if (old_flip == (uint8_t)flip && old_mirror == (uint8_t)mirror)
		return 0;
	lsc_lit_turn_luts(b, width, height, old_flip != (uint8_t)flip, old_mirror != (uint8_t)mirror);
	/* tisp_lsc_tool_to_awdr, interp_by_ct / _by_gain (both get lsc_ct,
	 * force 1), write_reg; prepare_write_lut = the lit immediate flush */
	lsc_lit_refresh_nodes(b);
	ct = b->last_ct;
	(void)lsc_lit_interp_by_ct(bank, ct, 1);
	(void)lsc_lit_interp_by_gain(bank, ct, 1);
	lsc_lit_write_reg(bank);
	lsc_lit_real_write_lut(bank);
	return 0;
}

static void regtrace_lsc_lit_cleanup(void)
{
	int bank;

	for (bank = 0; bank < 2; bank++) {
		struct lsc_lit_bank *b = &lsc_lit_banks[bank];

		if (!b->alive)
			continue;
		vfree(b->tool);
		vfree(b->real);
		b->tool = NULL;
		b->real = NULL;
		b->alive = false;
	}
}
