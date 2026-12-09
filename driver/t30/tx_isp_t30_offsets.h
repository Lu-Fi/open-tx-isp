/* Named offsets of the T30 ISP state and the VIC block (OEM tx-isp-t30.ko layout). */
#ifndef TX_ISP_T30_OFFSETS_H
#define TX_ISP_T30_OFFSETS_H

/* ISP core state (the pointer in word 0 of the AE/AWB/sensor fsm contexts) */
#define T30_ISPC_BLACK_LEVEL	0xe6
#define T30_ISPC_EXPO_SUM0	0x2cc
#define T30_ISPC_EXPO_SUM1	0x2d0
#define T30_ISPC_EXPO_SUM2	0x2d4
#define T30_ISPC_AE_HIST	0x308
#define T30_ISPC_AE_HIST_BIAS	0x34	/* added to T30_ISPC_AE_HIST for the running sum */
#define T30_ISPC_AE_OFFSET	0x338
#define T30_ISPC_AE_DIVISOR	0x738
#define T30_ISPC_AWB_CT		0x778
#define T30_ISPC_AWB_SRC	0x77d
#define T30_ISPC_WDR_MODE	0x1524

/* AWB fsm context */
#define T30_AWBF_RED_SCALE	0x18
#define T30_AWBF_BLUE_SCALE	0x1a
#define T30_AWBF_SEED		0x770

/* AE fsm context */
#define T30_AEF_HIST_WORDS	0x30
#define T30_AEF_HIST_SUM	0x430
#define T30_AEF_HIST_REQ	0x438

/* sensor/cmos context */
#define T30_CMOS_LINES		0x50
#define T30_IRIDIX_STRENGTH	0x10

/* VIC register block */
#define T30_VIC_CTRL		0x0
#define T30_VIC_LFB_CTRL	0x200
#define T30_VIC_LFB_RES		0x214
#define T30_VIC_LFB_RES_UV	0x234
#define T30_VIC_SNAP_CTRL	0x10000
#define T30_VIC_IRQ_CLR		0x20004
#define T30_VIC_IRQ_STATE	0x2000c
#define T30_VIC_IRQ_ENABLE	0x20014
#define T30_VIC_IRQ_MASK	0x2001c

/* VIC device (dump_vsd target) */
#define T30_VICD_BASE		0xb8
#define T30_VICD_LOCK		0x12c
#define T30_VICD_IRQ_ON		0x138
#define T30_VICD_IRQ_DEV	0x80
#define T30_VICD_IRQ_DISABLE	0x88

#endif
