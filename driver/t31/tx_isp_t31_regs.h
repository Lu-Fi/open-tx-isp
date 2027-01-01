/* T31 register offsets and field masks named for readability (openimp #539). */
#ifndef TX_ISP_T31_REGS_H
#define TX_ISP_T31_REGS_H

#define VIC_MDMA_BANK_REG(i) (((i) + 0xc6) << 2)	/* per-bank DMA address register */
#define VIC_DMA_CONTROL 0x300
#define VIC_DMA_CUR_ADDR 0x380
#define VIC_DMA_CTRL_SUBGET_CLR 0xfff0ffff

#define CSI_REG_000 0x0
#define CSI_REG_004 0x4
#define CSI_REG_008 0x8
#define CSI_REG_00C 0xc
#define CSI_REG_010 0x10
#define CSI_REG_014 0x14
#define CSI_REG_128 0x128
#define CSI_REG_200 0x200
#define CSI_REG_204 0x204
#define CSI_REG_210 0x210
#define CSI_REG_230 0x230
#define CSI_REG_250 0x250
#define CSI_REG_254 0x254
#define CSI_REG_2F4 0x2f4
#define ISPCSI_REG_000 0x0
#define ISPCSI_REG_00C 0xc
#define ISPCSI_REG_080 0x80
#define ISPCSI_REG_128 0x128
#define ISPCSI_REG_160 0x160
#define ISPCSI_REG_1E0 0x1e0
#define ISPCSI_REG_260 0x260
#define ISPCSI_REG_2CC 0x2cc

#define VIC_REG_104 0x104
#define VIC_REG_108 0x108
/* VIC interrupt banks: status, mask (bit=1 masked), acknowledge (write 1 to clear) */
#define VIC_IRQ_STATUS1 0x1e0
#define VIC_IRQ_STATUS2 0x1e4
#define VIC_IRQ_MASK1 0x1e8
#define VIC_IRQ_MASK2 0x1ec
#define VIC_IRQ_CLEAR1 0x1f0
#define VIC_IRQ_CLEAR2 0x1f4
#define VIC_REG_3A8 0x3a8

#define ISP_REG_010 0x10
#define ISP_REG_020 0x20
#define ISP_REG_024 0x24
#define ISP_REG_028 0x28
/* core interrupt banks: legacy at 0xb0, second bank at 0x98b0 (enable, pending, clear, mask) */
#define ISP_IRQ_EN 0xb0
#define ISP_IRQ_PEND 0xb4
#define ISP_IRQ_CLR 0xb8
#define ISP_IRQ_MASK 0xbc
#define ISP_IRQ2_EN 0x98b0
#define ISP_IRQ2_PEND 0x98b4
#define ISP_IRQ2_CLR 0x98b8
#define ISP_IRQ2_MASK 0x98bc
#define ISP_REG_01C 0x1c
#define ISP_REG_030 0x30
#define ISP_REG_800 0x800
#define ISP_REG_804 0x804
#define ISP_REG_9804 0x9804
#define ISP_REG_9818 0x9818
#define ISP_REG_9900 0x9900
#define ISP_REG_9904 0x9904
#define ISP_REG_9968 0x9968
#define ISP_REG_996C 0x996c
#define ISP_REG_9974 0x9974
#define ISP_REG_997C 0x997c
#define ISP_REG_9984 0x9984
#define ISP_REG_9A74 0x9a74
#define ISP_REG_9A7C 0x9a7c
#define ISP_REG_9B74 0x9b74
#define ISP_REG_9B7C 0x9b7c
#define VIC_REG_84C 0x84c

#define VIC_REG_010 0x10
#define VIC_REG_014 0x14
#define VIC_REG_018 0x18
#define VIC_REG_01C 0x1c
#define VIC_REG_030 0x30
#define VIC_REG_034 0x34
#define VIC_REG_038 0x38
#define VIC_REG_03C 0x3c
#define VIC_REG_100 0x100
#define VIC_REG_10C 0x10c
#define VIC_REG_110 0x110
#define VIC_REG_114 0x114
#define VIC_REG_118 0x118
#define VIC_REG_11C 0x11c
#define VIC_REG_1A0 0x1a0
#define VIC_REG_1A4 0x1a4
#define VIC_REG_1A8 0x1a8
#define VIC_REG_1AC 0x1ac
#define VIC_REG_1B0 0x1b0
#define VIC_REG_1B4 0x1b4
#define VIC_REG_1D0 0x1d0
#define VIC_REG_1D4 0x1d4

#define TPARAMS_OFF_AE_PARAMETER 0x80
#define TPARAMS_OFF_AE_EXP_TH 0x128
#define TPARAMS_OFF_AEPOINTPOS 0x178
#define TPARAMS_OFF_EXP_PARAMETER 0x180
#define TPARAMS_OFF_AE_EV_STEP 0x1ac
#define TPARAMS_OFF_AE_STABLE_TOL 0x1c0
#define TPARAMS_OFF_AE0_EV_LIST 0x1d0
#define TPARAMS_OFF_LUM_LIST 0x1f8
#define TPARAMS_OFF_DEFLICKER_PARA 0x248
#define TPARAMS_OFF_FLICKER_T 0x254
#define TPARAMS_OFF_SCENE_PARA 0x26c
#define TPARAMS_OFF_AE_SCENE_MODE_TH 0x298
#define TPARAMS_OFF_LOG2_LUT 0x2a8
#define TPARAMS_OFF_WEIGHT_LUT 0x2f8
#define TPARAMS_OFF_AE_ZONE_WEIGHT 0x348
#define TPARAMS_OFF_SCENE_ROUI_WEIGHT 0x6cc
#define TPARAMS_OFF_SCENE_ROI_WEIGHT 0xa50
#define TPARAMS_OFF_AE_RESULT 0xdd4
#define TPARAMS_OFF_AE_STAT 0xdec
#define TPARAMS_OFF_AE_WM_Q 0xe00
#define TPARAMS_OFF_AE_COMP_PARAM 0xe3c
#define TPARAMS_OFF_AE_COMP_EV_LIST 0xe54
#define TPARAMS_OFF_AE_COMP_AT_LIST 0xe7c
#define TPARAMS_OFF_AE_EXTRA_AT_LIST 0xea4
#define TPARAMS_OFF_AE1_EV_LIST 0xecc
#define TPARAMS_OFF_AE0_EV_LIST_WDR 0xef4
#define TPARAMS_OFF_LUM_LIST_WDR 0xf1c
#define TPARAMS_OFF_SCENE_PARA_WDR 0xf6c
#define TPARAMS_OFF_AE_SCENE_MODE_TH_WDR 0xf98
#define TPARAMS_OFF_AE_COMP_PARAM_WDR 0xfa8
#define TPARAMS_OFF_AE_EXTRA_AT_LIST_WDR 0xfc0
#define TPARAMS_OFF_AE1_COMP_EV_LIST 0xfe8

#define TISP_AE_PAGE1 0x1000
#define TISP_AE_PAGE2 0x2000
#define TISP_AE_PAGE3 0x3000
#define TISP_AE_PAGE4 0x4000
#define TISP_AE_PAGE5 0x4800
#define TISP_AE_PAGE6 0x5000
#define TISP_AE_PAGE7 0x5800
#define TISP_AE_PAGE1 0x1000
#define TISP_AE_PAGE2 0x2000
#define TISP_AE_PAGE3 0x3000
#define TISP_AE_PAGE4 0x4000
#define TISP_AE_PAGE5 0x4800
#define TISP_AE_PAGE6 0x5000
#define TISP_AE_PAGE7 0x5800
#define TISP_AWB_PAGE1 0x1000
#define TISP_AWB_PAGE2 0x2000
#define TISP_AWB_PAGE3 0x3000
#define TISP_ADR_PAGE1 0x1000
#define TISP_ADR_PAGE2 0x2000
#define TISP_ADR_PAGE3 0x3000
#define TISP_DEFOG_PAGE1 0x1000
#define TISP_DEFOG_PAGE2 0x2000
#define TISP_DEFOG_PAGE3 0x3000
#define TISP_DPC_PAGE1 0x1000
#define TISP_DPC_PAGE2 0x2000
#define TISP_DPC_PAGE3 0x3000
#define TISP_BUF6_PAGE1 0x1000
#define TISP_BUF6_PAGE2 0x2000
#define TISP_BUF6_PAGE3 0x3000
#define TISP_LUT_PAGE1 0x2000
#define TISP_LUT_PAGE2 0x4000
#define TISP_LUT_PAGE3 0x6000
#define TISP_AE_HIST_HALF 0x4000

#define IMPISP_AE_HIST_SIZE 0x10
#define IMPISP_AF_WEIGHT_SIZE 0xe1
#define IMPISP_PARAM_BLOB_SIZE 0x106
#define IMPISP_MASK_ATTR_SIZE 0xac

#define DEFOG_PARA_AIR_R_OFF 0x0c
#define DEFOG_PARA_AIR_G_OFF 0x10
#define DEFOG_PARA_AIR_B_OFF 0x14
#define DEFOG_PARA_AIR_T_LO_OFF 0x18
#define DEFOG_PARA_AIR_T_HI_OFF 0x1c

#define ISP_CH_BANK(ch) (((ch) + 0x99) << 8)	/* per-channel scaler register bank */
#define ISP_CH_CROP_POS 0x28
#define ISP_CH_CROP_SIZE 0x2c
#define ISP_CH_STRIDE0 0x80
#define ISP_CH_STRIDE1 0x98

#define VIC_REG_304 0x304
#define VIC_REG_310 0x310
#define VIC_REG_314 0x314
#define VIC_REG_7800 0x7800
#define VIC_REG_7804 0x7804
#define VIC_REG_7810 0x7810
#define VIC_REG_7814 0x7814
#define VIC_REG_7820 0x7820
#define VIC_REG_7824 0x7824
#define VIC_REG_7828 0x7828
#define VIC_BASE_PRI_REG_7800 0x7800
#define VIC_BASE_PRI_REG_7804 0x7804
#define VIC_BASE_PRI_REG_7814 0x7814
#define VIC_BASE_PRI_REG_7820 0x7820
#define VIC_BASE_PRI_REG_7824 0x7824
#define VIC_BASE_PRI_REG_7828 0x7828


/* T31 CPM (clock/power, 0x10000000) words read by the early bring-up log */
#define T31_CPM_CLKGR0 0x20
#define T31_CPM_CLKGR1 0x28
#define T31_CPM_VPUCDR 0x30
#define T31_CPM_CPPSR 0x34
#define T31_CPM_CPSPPR 0x38
#define T31_CPM_ISPCDR 0x80
#define T31_CPM_SRBC 0xc4
/* mscaler channel block at 0x9800 + ch * 0x100 */
#define MSCA_CH_OUT 0x100
#define MSCA_CH_STEP 0x104
#define MSCA_CH_FIFO_CLR0 0x19c
#define MSCA_CH_FIFO_CLR1 0x1a0
#define MSCA_CH_FIFO_CLR2 0x1a4
#define MSCA_CH_FIFO_CLR3 0x1a8
#define MSCA_CH_LEVEL0 0x1c0	/* scaler filter-level registers 0..3 */
#define MSCA_CH_LEVEL1 0x1c4
#define MSCA_CH_LEVEL2 0x1c8
#define MSCA_CH_LEVEL3 0x1cc
/* sparse halfwords of the OEM EV attribute buffer */
#define T31_EV_ATTR_IT_MIN 0x6c	/* u16 minimum integration time */
#define T31_EV_ATTR_IT_MAX 0x6e	/* u16 maximum integration time */
#define T31_EV_ATTR_LINE_US 0x7c	/* u16 line time, us */
#define GB_BLC_CH_BYTES 0x24 /* 9 u32 per BLC channel */
/* AWB info block returned to user space (TX_ISP_AWB_INFO_SIZE bytes) */
#define TX_ISP_AWB_INFO_R_GAIN 0x08	/* first word after the header */
#define TX_ISP_AWB_INFO_B_GAIN 0x0c
#define TX_ISP_AWB_INFO_STATIS 0x10	/* r/b gain statis, r/b weighted statis */
#define TX_ISP_AWB_INFO_ZONE 0x20
#endif
