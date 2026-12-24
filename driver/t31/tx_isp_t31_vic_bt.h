/* SPDX-License-Identifier: GPL-2.0 */
/*
 * BT601 / BT656 / BT1120 start of tx_isp_vic_start: the VIC register writes in the order of the stock
 * tx-isp-t31.ko (tx_isp_vic_start 0x270; BT656 / BT1120 end at 0x698-0x6bc, BT601 at 0x7f0-0x814 with
 * VIC control = 2, then 1).  Proven by tests/t31_vic_bt_2010_oracle.sh (openimp #2010).
 * The includer supplies writel() and u32.
 */
#ifndef TX_ISP_T31_VIC_BT_H
#define TX_ISP_T31_VIC_BT_H

/* kind: 601, 656 or 1120.  gpio: the bus attribute word (sensor attribute + 0x18).
 * Returns 0, or -1 ("not support the gpio mode") like the stock; the writes done before the check stay. */
static inline int t31_vic_bt_start(void *regs, int kind, u32 gpio, u32 width, u32 height)
{
	u8 *r = regs;

	if (kind == 601) {
		writel(1, r + 0xc);
		if (gpio > 1)
			return -1;
		writel((width << 16) | height, r + 0x4);
		writel(1, r + 0xc);
		writel(gpio == 0 ? 0x800c8000 : 0x88060820, r + 0x10);
		writel((width << 1) | 0x100000, r + 0x18);
		writel(0x30, r + 0x3c);
		writel(0x1b8, r + 0x1c);
		writel(0x1402d0, r + 0x30);
		writel(0x50014, r + 0x34);
		writel(0x2d00014, r + 0x38);
		writel(0, r + 0x1a0);
		writel(0x100010, r + 0x1a4);
		writel(0x4440, r + 0x1ac);
	} else {
		writel(kind == 656 ? 0 : 4, r + 0xc);
		if (gpio != 0)
			return -1;
		writel((width << 16) | height, r + 0x4);
		if (kind == 656)
			writel(0, r + 0xc);
		writel(0x800c0000, r + 0x10);
		writel(width << 1, r + 0x18);
		writel(0x100010, r + 0x1a4);
		writel(0x4440, r + 0x1ac);
		if (kind == 656) {
			writel(0x200, r + 0x1d0);
			writel(0x200, r + 0x1d4);
		}
	}
	writel(2, r + 0x0);
	writel(1, r + 0x0);
	return 0;
}

#endif
