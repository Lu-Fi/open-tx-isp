/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 /proc/tisp: the vendor tisp debug view (openimp #589).
 *
 * Vendor reference (tx-isp-t33.ko md5 3028d4ac, Ghidra t33): tisp_write_proc
 * (0x2ecf4: "help" or a level 0..4, other numbers ignored, no number -EINVAL),
 * tisp_show_debug_info (0x2eb30: level 0 tisp_isp_par_in_info, 1 VIC + ISP
 * error / interrupt tables + LDC, 2 nothing, 3 tisp_isp_top_debug_info,
 * 4 lib_tisp_vic_debug_info + lib_tisp_debug_info; default level 1).
 * The counters are the ones lib_tisp_intp_handler (0x104e24),
 * lib_tisp_intp_process (0x105114: g_staticIntpCont, bits < 32 with a
 * handler) and lib_tisp_vic_intp_handle (0x10710c) keep; the text layout is
 * the vendor's (QEMU capture of the vendor ko, audit issue589/q33/v1).
 */
#ifndef TX_ISP_T33_TISP_H
#define TX_ISP_T33_TISP_H

#include <linux/types.h>

struct t33_tisp_cnt {
	u32 err_num, err_value, err[32];	/* g_ispErrorNum, g_ispErrorvalue, g_ispError (0x30068) */
	u32 comm1[32];				/* g_intpComm1: 0x30038 (channel done) */
	u32 back0[32];				/* g_intpBack0: 0x300a8 (module done) */
	u32 rcfg0[32];				/* g_intpRcfg0: 0x300c8 */
	u32 rcfg1[32];				/* g_intpRcfg1: 0x300d8 */
	u32 stat[32];				/* g_staticIntpCont: 0x30028 bits with a handler */
	u32 frame_num;				/* g_frameNum: 0x30028 bit 0 */
	u32 dma[2];				/* g_dmaInfo: 0x300b8 bit 4 (wdma) / 5 (rdma) */
	u32 trig[4];				/* g_rcfg_trig_start_cnt (lib_tisp_rcfg_cfg_trig) */
	u32 vic_err[2];				/* vic_error_count: status bits 9..27 */
	u32 vic[2][29];				/* stVicCacheAttr counters: status bits 0..5, the DMA done bits, bits 9..23 */
};

extern struct t33_tisp_cnt t33_tisp_cnt;

/* the 0x30028 bits our ISR handles (the vendor's registered system irqs 0, 3, 4, 5, 8, 30) */
#define T33_TISP_STAT_BITS	0x40000139U

static inline void t33_tisp_bits(u32 *c, u32 v)
{
	while (v) {
		unsigned int b = __builtin_ctz(v);

		c[b]++;
		v &= v - 1;
	}
}

/* the status bits whose events the counters below take */
#define T33_TISP_STA_FRAME	0x1U		/* frame end */
#define T33_TISP_DMA_WDMA	0x10U		/* int3 status: write DMA done */
#define T33_TISP_DMA_RDMA	0x20U		/* int3 status: read DMA done */

/*
 * lib_tisp_intp_handler + lib_tisp_intp_process counting, from the words our
 * ISR read: sta / done = the frame / channel done status, err = the error
 * status, msca = the MSCA done status, dma_info = the int3 status (g_dmaInfo),
 * rcfg0 / rcfg1 = the int5 / int4 status (g_intpRcfg0 / g_intpRcfg1).
 */
static inline void t33_tisp_count_isp(u32 sta, u32 done, u32 err, u32 msca,
				      u32 dma_info, u32 rcfg0, u32 rcfg1)
{
	struct t33_tisp_cnt *c = &t33_tisp_cnt;

	if (err) {
		c->err_num++;
		c->err_value = err;
		t33_tisp_bits(c->err, err);
	}
	t33_tisp_bits(c->rcfg0, rcfg0);
	t33_tisp_bits(c->rcfg1, rcfg1);
	t33_tisp_bits(c->back0, msca);
	t33_tisp_bits(c->comm1, done);
	if (sta & T33_TISP_STA_FRAME)
		c->frame_num++;
	if (dma_info & T33_TISP_DMA_WDMA)
		c->dma[0]++;
	if (dma_info & T33_TISP_DMA_RDMA)
		c->dma[1]++;
	t33_tisp_bits(c->stat, sta & T33_TISP_STAT_BITS);
}

/*
 * t33_tisp_cnt.vic[] slots: the six status bits 0..5 start at slot 0, the four
 * DMA done bits of the second status word at slot 8, the fifteen error
 * sources (status bits 9..23) at slot 12.
 */
enum {
	T33_VIC_CNT_DMA = 8,
	T33_VIC_CNT_ERR = 12,
};

/* lib_tisp_vic_intp_handle counting of one VIC (status 0x1e0 / 0x1e4) */
static inline void t33_tisp_count_vic(unsigned int vic, u32 st, u32 dma)
{
	u32 *cnt = t33_tisp_cnt.vic[vic];
	unsigned int b;

	if (st & 0x1ff)
		for (b = 0; b < 6; b++)
			if (st & (1U << b))
				cnt[b]++;
	if (st & 0xfffffe00U)
		for (b = 0; b < 15; b++)
			if (st & (1U << (9 + b)))
				cnt[T33_VIC_CNT_ERR + b]++;
	if (st & 0x0ffffe00U)
		t33_tisp_cnt.vic_err[vic]++;
	for (b = 0; b < 4; b++)
		if (dma & (1U << b))
			cnt[T33_VIC_CNT_DMA + b]++;
}

/* the picture data of the debug view, set at the front end init (tisp_isp_par_in_info / VIC info) */
void t33_tisp_set_par(u32 width, u32 height, u32 order, u32 depth, u32 direct, u32 dbus);
int t33_tisp_proc_init(void);
void t33_tisp_proc_exit(void);

/* providers in tx_isp_t32_hw.c / tx_isp_t32_snapldc.c */
const u8 *t33_tisp_top_par(void);	/* stTopPar of sensor 0 (bypass bytes at +0xc..+0x23), NULL before the bin */
void t33_tisp_ldc_info(u32 *done, u32 *err);	/* ldcIntpInfo */
u32 t33_core_sensor_dbus(void);			/* tx_isp_t32_core.c */

#endif
