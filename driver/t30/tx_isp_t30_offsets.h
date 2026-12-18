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
#define T30_AEF_TARGET_LOG2	0x10	/* ae_calculate_target result (Q16 log2 step) */
#define T30_AEF_EXPOSURE_LOG2	0x14	/* current exposure, Q16 log2 */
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

/* lookup table header (rows/cols as u16) */
#define T30_LUT_COLS		4
#define T30_LUT_ROWS		6

/* mscaler channel registers (per channel stride 0x100) */
#define T30_MSC_CH_STRIDE	0x100
#define T30_MSC_CH_FIFO_STATE	0x17c
#define T30_MSC_CH_ADDR		0x174
#define T30_MSC_CH_PRIV		0x178
#define T30_MSC_CH_UV_A		0x18c
#define T30_MSC_CH_UV_B		0x190

/* NCU device state used by tx_isp_sync_ncu */
#define T30_NCU_STATE		372
#define T30_NCU_MS_FLAG		416
#define T30_NCU_START_LO	440
#define T30_NCU_START_HI	444
#define T30_NCU_DONE_LO		448
#define T30_NCU_DONE_HI		452
#define T30_NCU_RESET_CNT	456

/* matrix_yuv fsm context */
#define T30_MYUV_CONTRAST_MAT	0x10
#define T30_MYUV_SATURATION_MAT	0x28
#define T30_MYUV_BRIGHTNESS_MAT	0x40
#define T30_MYUV_HUE_SAT_MAT	0x58
#define T30_MYUV_MODE_MAT	0x70
#define T30_MYUV_GRAY_SRC	0x88
#define T30_MYUV_HUE		0xa0
#define T30_MYUV_CONTRAST	0xa2
#define T30_MYUV_SATURATION	0xa3
#define T30_MYUV_BRIGHTNESS	0xa4
#define T30_MYUV_XFORM0_MAT	0xaa
#define T30_MYUV_XFORM0_GAIN	0xa8
#define T30_MYUV_XFORM1_MAT	0xc4
#define T30_MYUV_XFORM1_GAIN	0xc2
#define T30_MYUV_XFORM2_MAT	0xde
#define T30_MYUV_XFORM2_GAIN	0xdc
#define T30_MYUV_SELECTOR	0xf6
#define T30_MYUV_CONTRAST_SRC	0x508	/* offset in v_filter */

/* sensor fsm context */
#define T30_SFSM_COUNT		0xd4
#define T30_SFSM_FLAG		0xd8

/* iridix fsm context and the cmos block */
#define T30_IRFSM_STRENGTH	0x10
#define T30_IRFSM_SUM		0x14
#define T30_ISPC_CMOS		0x100
#define T30_ISPC_EXPO_TARGET	0x11c
#define T30_CMOS_RING		0x1a4

/* complexity test inputs; vic core ops chain (file -> dev -> ops -> ioctl) */
#define T30_CPLX_LO		8
#define T30_CPLX_HI		0x10
#define T30_VCO_DEV		0xe4
#define T30_VCO_OPS		0xc4
#define T30_VCO_IOCTL		4
#define T30_STAB_ATTR_SIZE	0x70

/* AE fsm / ISP core terms used by the exposure calculation */
#define T30_AEF_HIST_CUM	0x42c
#define T30_AEF_RATIO_ACC	0x2c
#define T30_ISPC_AE_TERM0	100
#define T30_ISPC_AE_TERM1	104
#define T30_ISPC_AE_TERM2	740
#define T30_APICAL_AE_STAT		0x40114	/* APICAL register */

/* fw context (apical_fw_init) */
#define T30_FW_CTX_SIZE		0x2fd0
#define T30_FW_MODE		0x10
#define T30_FW_BLOCK_ID		0x115

/* gmv points object and bus callback slots */
#define T30_GMV_COLS		8
#define T30_GMV_ROWS		12
#define T30_GMV_GAUSS		0xfc
#define T30_GMV_LIMIT		0x100
#define T30_SBUS_READ_SAMPLE	0x10
#define T30_SBUS_WRITE_SAMPLE	0x14

/* LDC device state and registers used by tx_isp_sync_ldc */
#define T30_LDC_REGS	184
#define T30_LDC_STATE	376
#define T30_LDC_BUSY	392
#define T30_LDC_CTR_SHADOW	400
#define T30_LDC_SHADOW_JOB0	404
#define T30_LDC_SHADOW_JOB1	408
#define T30_LDC_SHADOW_JOB2	412
#define T30_LDC_SHADOW_JOB3	416
#define T30_LDC_SHADOW_JOB4	420
#define T30_LDC_SHADOW_JOB5	424
#define T30_LDC_SHADOW_JOB6	428
#define T30_LDC_SHADOW_JOB7	432
#define T30_LDC_SHADOW_FILL	436
#define T30_LDC_START_LO	488
#define T30_LDC_START_HI	492
#define T30_LDC_DONE_LO	496
#define T30_LDC_DONE_HI	500
#define T30_LDC_RESET_CNT	504
#define T30_LDC_R_CTR	0
#define T30_LDC_R_JOB0	8
#define T30_LDC_R_JOB1	12
#define T30_LDC_R_JOB2	16
#define T30_LDC_R_JOB3	20
#define T30_LDC_R_JOB4	24
#define T30_LDC_R_JOB5	28
#define T30_LDC_R_JOB6	32
#define T30_LDC_R_JOB7	36
#define T30_LDC_R_KEEP0	44
#define T30_LDC_R_KEEP1	48
#define T30_LDC_R_KEEP2	52
#define T30_LDC_R_KEEP3	56
#define T30_LDC_R_FILL0	60
#define T30_LDC_R_FILL1	64
#define T30_LDC_R_FILL2	68
#define T30_LDC_R_FILL3	72

/* AWB zone table and the NCU seq_file view */
#define T30_AWBF_ZONES	0x10
#define T30_AWBF_TOTAL	0x14
#define T30_AWBF_ZONE_TBL	0x58
#define T30_NCUS_DEV	0x3c
#define T30_NCUS_NCU	0xd4
#define T30_NCUS_REG	0xd0
#define T30_NCUD_STATE	0x174
#define T30_NCUD_INFIFO	0x194
#define T30_NCUD_CUR	0x19c
#define T30_NCUD_MS_FLAG	0x1a0
#define T30_NCUD_LOCK	0x1a8
#define T30_NCUD_START_LO	0x1b8
#define T30_NCUD_START_HI	0x1bc
#define T30_NCUD_DONE_LO	0x1c0
#define T30_NCUD_DONE_HI	0x1c4
#define T30_NCUD_RESET_CNT	0x1c8
#define T30_NCU_ENTRY_ADDR	0x08	/* NCU fifo entry: buffer address after the list link */

/* AWB object: low end of the colour-temperature range (awb_range_low) */
#define T30_AWB_RANGE_LOW_CT100	0xed0	/* u32 colour temperature * 100 */
#define T30_AWB_RANGE_LOW_RGAIN	0xed8	/* u16 0xffff / r/g at that CT */
#define T30_AWB_RANGE_LOW_BGAIN	0xeda	/* u16 0xffff / b/g at that CT */

/* vin module (video_input_cmd_show) */
#define T30_VINM_VIN	0xd8	/* module -> vin object */
#define T30_VIN_STATE	0xf4	/* vin state, >= 4 when streaming */

#endif
