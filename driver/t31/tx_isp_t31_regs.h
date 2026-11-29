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
#define VIC_REG_1E0 0x1e0
#define VIC_REG_1E4 0x1e4
#define VIC_REG_1E8 0x1e8
#define VIC_REG_1EC 0x1ec
#define VIC_REG_1F0 0x1f0
#define VIC_REG_1F4 0x1f4
#define VIC_REG_3A8 0x3a8

#define ISP_REG_010 0x10
#define ISP_REG_020 0x20
#define ISP_REG_024 0x24
#define ISP_REG_028 0x28
#define ISP_REG_0B0 0xb0
#define ISP_REG_0B4 0xb4
#define ISP_REG_0B8 0xb8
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

#endif
