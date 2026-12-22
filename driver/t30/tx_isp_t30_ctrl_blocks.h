/*
 * T30 tuning controls that load an attribute block from userspace into the
 * tuning object and program ISP registers from it (OEM tx-isp-t30.ko
 * apical_isp_core_ops_s_ctrl 0x6128).  The lifted switch lost these arms
 * (-1).  Each arm keeps the OEM order: the block is copied to its tuning
 * offset (a failed copy is ignored, as in the OEM), then the register fields
 * are written read-modify-write.  Included into tx_isp_t30_recovered.c.
 */
#ifndef TX_ISP_T30_CTRL_BLOCKS_H
#define TX_ISP_T30_CTRL_BLOCKS_H

#define CB_U8(t, off)	(*(u8 *)((u8 *)(t) + (off)))
#define CB_U16(t, off)	(*(u16 *)((u8 *)(t) + (off)))
#define CB_U32(t, off)	(*(u32 *)((u8 *)(t) + (off)))

/* register = (register & keep) | value */
static void cb_field(u32 reg, u32 keep, u32 value)
{
	APICAL_WRITE_32(reg, (APICAL_READ_32(reg) & keep) | value);
}

static void cb_copy_in(void *tuning, u32 off, int32_t value, u32 len)
{
	if (copy_from_user((u8 *)tuning + off,
			   (void __user *)(uintptr_t)(u32)value, len))
		return;
}

/* 0x8000060: block 0x14 at +0x3f38, register 0x1c0 enables and 0x1cc..0x1e8 */
static void cb_set_8000060(void *t)
{
	if (CB_U32(t, 0x3f38)) {
		cb_field(0x1c0, 0xffffffbf, (CB_U32(t, 0x3f3c) & 1) << 6);
		cb_field(0x1c0, 0xffffff7f, (CB_U32(t, 0x3f40) & 1) << 7);
		cb_field(0x1cc, 0xfffff000, CB_U8(t, 0x3f44));
		cb_field(0x1d4, 0xfffff000, CB_U8(t, 0x3f45));
		cb_field(0x1e0, 0xfffff000, CB_U16(t, 0x3f46) & 0xfff);
		cb_field(0x1e4, 0xfffff000, CB_U16(t, 0x3f48) & 0xfff);
		cb_field(0x1e8, 0xffffff00, CB_U8(t, 0x3f4a));
	}
	cb_field(0x1c0, 0xfffffffb, (CB_U32(t, 0x3f38) & 1) << 2);
}

/* 0x8000140: block 8 at +0x3f4c, register 0x1c0 bit 0 and 0x1c4..0x1dc */
static void cb_set_8000140(void *t)
{
	if (CB_U32(t, 0x3f4c)) {
		cb_field(0x1c4, 0xffffff00, CB_U8(t, 0x3f50));
		cb_field(0x1d0, 0xfffff000, CB_U8(t, 0x3f51));
		cb_field(0x1d8, 0xfffff000, CB_U8(t, 0x3f52));
		cb_field(0x1dc, 0xffffff00, CB_U8(t, 0x3f53));
	}
	cb_field(0x1c0, 0xfffffffe, CB_U32(t, 0x3f4c) & 1);
}

/* 0x80000a1: block 0x12 at +0xee8, registers 0x244..0x268 */
static void cb_set_80000a1(void *t)
{
	cb_field(0x244, 0xfffff000, CB_U16(t, 0xeea) & 0xfff);
	cb_field(0x248, 0xfffff000, CB_U16(t, 0xeec) & 0xfff);
	cb_field(0x24c, 0xfffff000, CB_U16(t, 0xeee) & 0xfff);
	cb_field(0x250, 0xffffff00, CB_U8(t, 0xee8));
	cb_field(0x254, 0xffff0000, CB_U16(t, 0xef0));
	cb_field(0x258, 0xffff0000, CB_U16(t, 0xef2));
	cb_field(0x260, 0xfffff000, CB_U16(t, 0xef4) & 0xfff);
	cb_field(0x264, 0xfffff000, CB_U16(t, 0xef6) & 0xfff);
	cb_field(0x268, 0xffff0000, CB_U16(t, 0xef8));
}

/* 0x80000c0: block 0x10 at +0x3f78, byte +0x3f7c into 0x504 / 0x624 / 0x724 */
static void cb_set_80000c0(void *t)
{
	cb_field(0x504, 0xffffff00, CB_U8(t, 0x3f7c));
	cb_field(0x624, 0xffffff00, CB_U8(t, 0x3f7c));
	cb_field(0x724, 0xffffff00, CB_U8(t, 0x3f7c));
}

/* 0x80000c1: block 0x1a at +0x3f54, registers 0x400..0x438 and 0x44c */
static void cb_set_80000c1(void *t)
{
	u32 i;

	for (i = 0; i < 5; i++)
		cb_field(0x400 + 4 * i, 0xffffff00, CB_U8(t, 0x3f54 + i));
	for (i = 0; i < 10; i++)
		cb_field(0x414 + 4 * i, 0xfffff000,
			 CB_U16(t, 0x3f5a + 2 * i) & 0xfff);
	cb_field(0x44c, 0xffffff00, CB_U8(t, 0x3f59));
}

/* 0x8000120: block 0x3028 at +0xf0c: mode fields, then the 0x3000-byte LUT into 0x4000..0x6ffc */
static void cb_set_8000120(void *t)
{
	u32 reg;

	cb_field(0x390, 0xfffffffc, CB_U32(t, 0xf14) & 3);
	cb_field(0x380, 0xffffffe3, (CB_U32(t, 0xf10) & 7) << 2);
	cb_field(0x380, 0xfffffcff, (CB_U32(t, 0xf18) & 3) << 8);
	cb_field(0x380, 0xfffff3ff, (CB_U32(t, 0xf1c) & 3) << 10);
	cb_field(0x380, 0xffffcfff, (CB_U32(t, 0xf20) & 3) << 12);
	cb_field(0x394, 0xfffffff8, CB_U32(t, 0xf24) & 7);
	cb_field(0x394, 0xfffff8ff, (CB_U32(t, 0xf28) & 7) << 8);
	cb_field(0x394, 0xfff8ffff, (CB_U32(t, 0xf2c) & 7) << 16);
	cb_field(0x398, 0xffffff00, CB_U8(t, 0xf30));
	cb_field(0x398, 0xffff00ff, (u32)CB_U8(t, 0xf31) << 8);
	cb_field(0x398, 0xff00ffff, (u32)CB_U8(t, 0xf32) << 16);
	if (!CB_U8(t, 0xf33))
		return;
	for (reg = 0x4000; reg != 0x7000; reg += 4)
		APICAL_WRITE_32(reg, CB_U32(t, reg - 0x30cc));
	cb_field(0x384, 0xffffffff, 1);
}

/*
 * Returns TCTL_UNHANDLED for the ids it does not serve.  0x8000061 and
 * 0x8000080 only keep their block (no register), 0x8000082 and 0x80000c2
 * are no-ops that return 0.
 */
static int tx_isp_t30_ctrl_set_blocks(void *t, const struct v4l2_control *c)
{
	switch (c->id) {
	case 0x08000060:
		cb_copy_in(t, 0x3f38, c->value, 0x14);
		cb_set_8000060(t);
		return 0;
	case 0x08000061:
		cb_copy_in(t, 0x3f34, c->value, 4);
		return 0;
	case 0x08000080:
		cb_copy_in(t, 0x3f88, c->value, 0x106);
		return 0;
	case 0x08000082:
	case 0x080000c2:
		return 0;
	case 0x080000a1:
		cb_copy_in(t, 0xee8, c->value, 0x12);
		cb_set_80000a1(t);
		return 0;
	case 0x080000c0:
		cb_copy_in(t, 0x3f78, c->value, 0x10);
		cb_set_80000c0(t);
		return 0;
	case 0x080000c1:
		cb_copy_in(t, 0x3f54, c->value, 0x1a);
		cb_set_80000c1(t);
		return 0;
	case 0x08000120:
		cb_copy_in(t, 0xf0c, c->value, 0x3028);
		cb_set_8000120(t);
		return 0;
	case 0x08000140:
		cb_copy_in(t, 0x3f4c, c->value, 8);
		cb_set_8000140(t);
		return 0;
	}
	return TCTL_UNHANDLED;
}

/*
 * Private arms of OEM apical_isp_core_ops_s_ctrl that do not load a block
 * through cb_set_*: WB (apical_isp_wb_s_control 0x3620, tail call of s_ctrl
 * 0x686c), 2DNS (0x693c), temper mode (0x69f0), WDR (0x715c, 0x6e48).
 */
#define CB_CORE(t)	((*(struct tx_isp_t30_subdev **)(t))->dev_priv)

/* OEM CSWTCH.192: V4L2 WB preset 0..9 -> APICAL awb_mode (7 = -22, no mode) */
static const s8 cb_wb_preset[10] = {
	0x33, 0x32, 0x36, 0x37, 0x3a, 0x38, 0x34, -22, 0x35, 0x39,
};

/* temper frame size: 0x2c0 bit 7, 0xa10 / 0xa14 low halves, line stride 0xa24 */
static void cb_temper_regs(void *core)
{
	cb_field(0x2c0, 0xffffffff, 0x80);
	cb_field(0xa10, 0xffff0000, CB_U16(core, 0x144));
	cb_field(0xa14, 0xffff0000, CB_U16(core, 0x146));
	APICAL_WRITE_32(0xa24, (u32)CB_U16(core, 0x144) << 2);
}

/* temper enable: 0xa28 bit 0, bypass 0x40 bit 10 = (mode == 0), 0x2c0 bit 0 = (mode != 0) */
static void cb_temper_tail(u32 mode)
{
	cb_field(0xa28, 0xffffffff, 1);
	cb_field(0x40, 0xfffffbff, (mode == 0) << 10);
	cb_field(0x2c0, 0xfffffffe, mode != 0);
}

/*
 * IMAGE_TUNING_CID_TEMPER_ATTR set (OEM s_ctrl 0x6b58, inlined
 * apical_isp_temper_dns_s_attr): the 8-byte block goes to tuning + 0xecc, its
 * mode also to + 0xec0; temper limits at + 0xec4 / + 0xec8.  A failed copy
 * returns -EFAULT (the OEM goes on with the old block, user decision
 * 2026-12-14, BEYOND_VENDOR.md).
 */
static long cb_temper_attr_set(void *t, int32_t value)
{
	struct tx_isp_t30_temper_attr temper_attr;

	BUILD_BUG_ON(sizeof(temper_attr) != 8);
	if (copy_from_user(&temper_attr, (void __user *)(uintptr_t)(u32)value,
			   sizeof(temper_attr)))
		return -EFAULT;
	memcpy((u8 *)t + 0xecc, &temper_attr, sizeof(temper_attr));
	CB_U32(t, 0xec0) = temper_attr.mode;
	if (temper_attr.mode < 0 || temper_attr.mode > 2) {
		printk("%s:%d: Cant not support this mode!!!\n",
		       "apical_isp_temper_dns_s_attr", 406);
		return -1;
	}
	if (temper_attr.mode)
		cb_temper_regs(CB_CORE(t));
	/* SDK apical_isp_temper_dns_s_attr: system-table items */
	t30_temper_s_attr_stab(stab, temper_attr.mode,
			       temper_attr.manual_strength,
			       CB_U32(t, 0xec4), CB_U32(t, 0xec8));
	cb_temper_tail(temper_attr.mode);
	return 0;
}

/* get (OEM g_ctrl 0x8cb0): mode and strength land in the tuning block at + 0xecc, which is copied out */
static long cb_temper_attr_get(void *t, int32_t value)
{
	int tmode;
	uint8_t tstr;

	t30_temper_g_attr(stab, APICAL_READ_32(0x0040), &tmode, &tstr);
	CB_U32(t, 0xecc) = tmode;
	CB_U8(t, 0xed0) = tstr;
	return copy_to_user((void __user *)(uintptr_t)(u32)value,
			    (u8 *)t + 0xecc, 8) ? -EFAULT : 0;
}

static int tx_isp_t30_ctrl_set_arms(void *t, const struct v4l2_control *c)
{
	void *core = CB_CORE(t);
	u32 v = c->value;
	u32 r = 0;
	int ret;

	switch (c->id) {
	case 0x009a0914:	/* AUTO_N_PRESET_WHITE_BALANCE */
		apical_command(3, 0x60, v < 10 ? cb_wb_preset[v] : -22, 0, &r);
		CB_U32(t, 4) = v;
		return 0;
	case 0x08000002:	/* WB manual gains: u16 red, u16 blue at + 0xf4, used while + 4 == 0 */
		cb_copy_in(t, 0xf4, c->value, 4);
		if (!CB_U32(t, 4)) {
			apical_command(3, 0x63, CB_U16(t, 0xf4), 0, &r);
			apical_command(3, 0x64, CB_U16(t, 0xf6), 0, &r);
		}
		return 0;
	case 0x08000081:	/* 2DNS attr: 12 bytes at + 0xeb4 */
		cb_copy_in(t, 0xeb4, c->value, 12);
		ret = apical_command(3, 0x6c, CB_U32(t, 0xeb8) ? 59 : 64, 0, &r);
		if (CB_U32(t, 0xeb8) == 1)
			ret = apical_command(3, 0x6d, CB_U8(t, 0xebc), 0, &r);
		return ret ? -2 : 0;
	case 0x08000166:	/* WDR enable: 0x380 bit 0, 0x40 bit 14 = disabled */
		CB_U32(t, 0xf08) = v;
		cb_field(0x380, 0xfffffffe, v & 1);
		cb_field(0x40, 0xffffbfff, (v == 0) << 14);
		return 0;
	case 0x08000167:	/* temper mode 0 off, 1 auto, 2 manual */
		CB_U32(t, 0xec0) = v;
		if (v == 0) {
			ret = apical_command(1, 0x19, 3, 0, &r);
		} else if (v - 1 >= 2) {
			return -2;
		} else {
			cb_temper_regs(core);
			ret = apical_command(1, 0x19, v != 1, 0, &r);
		}
		if (ret)
			printk("##[%s %d] failed to temper set command(status = %d)\n",
			       "apical_isp_temper_dns_s_control", 324, ret);
		cb_temper_tail(v);
		return 0;
	case 0x08000169:	/* WDR mode: only after the WDR setup (+ 0x40bc) */
		if (!CB_U32(t, 0x40bc))
			return -1;
		CB_U32(t, 0xee4) = v;
		if (v)
			APICAL_WRITE_32(0xa64, (u32)CB_U16(core, 0x144) << 2);
		ret = apical_command(2, 0x45, v ? 15 : 14, 0, &r);
		cb_field(0x40, 0xffffffef, (v == 0) << 4);
		cb_field(0xa68, 0xfffffffe, v != 0);
		cb_field(0x40, 0xffffff7f, (v == 0) << 7);
		cb_field(0x40, 0xfffffeff, (v != 0) << 8);
		cb_field(0x104, 0xf7ffffff, (v != 0) << 27);
		return ret ? -2 : 0;
	}
	return TCTL_UNHANDLED;
}

#endif
