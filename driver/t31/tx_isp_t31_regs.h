/* T31 register offsets and field masks named for readability (openimp #539). */
#ifndef TX_ISP_T31_REGS_H
#define TX_ISP_T31_REGS_H

#define VIC_MDMA_BANK_REG(i) (((i) + 0xc6) << 2)	/* per-bank DMA address register */
#define VIC_DMA_CONTROL 0x300
#define VIC_DMA_CUR_ADDR 0x380
#define VIC_DMA_CTRL_SUBGET_CLR 0xfff0ffff

#endif
