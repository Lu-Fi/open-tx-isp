/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) BCSH block init (openimp #99): vendor tisp_bcsh_init.
 *
 * Registers list 18, allocates the block state (bcsh_para[ch], 656 bytes)
 * and bcshInfo[ch] (178 bytes), fills the state from the module defaults
 * (bcsh_ip / bcsh_cp / bcsh_sp / bcsh_ap) and the init parameters, clears
 * ten flags of the IQ section (tparamsP[ch] + 0x8b78), runs the interpolation
 * callees and writes the register list (tisp_reg_write_t33) when the list DMA
 * is idle, else only flags a refresh.  The callees are ported elsewhere; the
 * register writes are t33_bcshk_write_all (tx_isp_t33_bcshK.h).
 */
#ifndef TX_ISP_T33_BCSHN_H
#define TX_ISP_T33_BCSHN_H

#include "tx_isp_t33_bcshK.h"

#define T33_BCSHN_ID	0x01350181U

/* module data */
extern u8 *tparamsP[];
extern u8 bcsh_ip[40];
extern u8 bcsh_cp[300];
extern u8 bcsh_sp[112];
extern u8 bcsh_ap[144];

/* callees (vendor names) */
extern u32 tisp_rcfg_bcsh_reg_init(u32 *e);
extern int tisp_rcfg_module_register(u32 ch, u32 id, u32 (*fn)(u32 *));
extern void *private_vmalloc(unsigned long size);
extern void *private_kmalloc(unsigned long size, unsigned int flags);
extern void private_spin_lock_init(void *lock);
extern int isp_printf(int level, const char *fmt, ...);
extern int tisp_csc_get(u32 ch, u8 *out);
extern int tisp_bcsh_get_new_para(u8 *sec);
extern int tisp_bcsh_interp_by_ct(u32 ch, u32 a1, u32 a2, u32 a3, u32 force);
extern int tisp_bcsh_irq_frame_down(void);
extern int system_irq_func_set(u32 ch, u32 id, int (*fn)(void));
#ifndef __KERNEL__
extern int printk(const char *fmt, ...);
#endif

static inline void t33_bcshN_put32(u8 *p, u32 off, u32 v)
{
	p[off] = (u8)v;
	p[off + 1] = (u8)(v >> 8);
	p[off + 2] = (u8)(v >> 16);
	p[off + 3] = (u8)(v >> 24);
}

/*
 * bcsh_para block state (tx_isp_t33_bcsh.h layout): section pointer, the
 * bcsh_ip / bcsh_cp / bcsh_sp / bcsh_ap copies, the get_new_para table and
 * the spin lock; bcshInfo is the u16 block tisp_params_transform fills.
 */
#define T33_BCSHN_ST_BYTES	656
#define T33_BCSHN_INFO_BYTES	178
#define T33_BCSHN_SEC_TP_OFF	0x8b78

/* state byte offsets the init fills (the EV / CT words overlap the ip copy) */
enum {
	T33_BCSHN_ST_EV_LO = 8,		/* kept EV, low word (and ip copy start) */
	T33_BCSHN_ST_EV_HI = 12,	/* kept EV, high word */
	T33_BCSHN_ST_INIT_W18 = 24,	/* first-frame default word 16 */
	T33_BCSHN_ST_INIT_W1C = 28,	/* first-frame default word 17 */
	T33_BCSHN_ST_CT = 32,		/* colour temperature */
	T33_BCSHN_ST_CT_SEG = 36,	/* CT segment, 255: none yet */
	T33_BCSHN_ST_EV_COUNT = 40,	/* EV update frame counter */
	T33_BCSHN_ST_CT_COUNT = 41,	/* CT update frame counter */
	T33_BCSHN_ST_RGB_OFFSET_FLAG = 43,	/* API RGB offset wins */
	T33_BCSHN_ST_CP = 48,		/* bcsh_cp copy, 300 bytes */
	T33_BCSHN_ST_SP = 348,		/* bcsh_sp copy, 112 bytes */
	T33_BCSHN_ST_AP = 460,		/* bcsh_ap copy, 144 bytes */
	T33_BCSHN_ST_CSC_SET = 504,	/* csc set inside the ap copy */
	T33_BCSHN_ST_NEW_PARA = 604,	/* get_new_para table */
	T33_BCSHN_ST_LOCK = 652,	/* spin lock at the end of the state */
};

/* init parameter block words (stIspInitPar first-frame defaults) */
enum {
	T33_BCSHN_PAR_EV_LO = 920,	/* fstframe_defaultp EV, low word */
	T33_BCSHN_PAR_EV_HI = 924,	/* fstframe_defaultp EV, high word */
	T33_BCSHN_PAR_CT = 976,		/* initial colour temperature */
	T33_BCSHN_PAR_W16 = 984,	/* first-frame default word 16 */
	T33_BCSHN_PAR_W17 = 988,	/* first-frame default word 17 */
};

/* IQ section 19 flag / API-set byte pairs cleared at init */
enum {
	T33_BCSHN_SEC_BRIGHTNESS_FLAG = 1198,
	T33_BCSHN_SEC_BRIGHTNESS_SET = 1199,
	T33_BCSHN_SEC_CONTRAST_FLAG = 1143,
	T33_BCSHN_SEC_CONTRAST_SET = 1144,
	T33_BCSHN_SEC_SAT_FLAG = 1137,
	T33_BCSHN_SEC_SAT_SET = 1138,
	T33_BCSHN_SEC_HUE_FLAG = 1192,
	T33_BCSHN_SEC_HUE_SET = 1193,
	T33_BCSHN_SEC_MATRIX_FLAG = 1187,
	T33_BCSHN_SEC_MATRIX_SET = 1188,
};

/*
 * tisp_bcsh_init(ch, par): par is the init parameter block (EV, CT and the
 * first-frame default words), sec the channel's writable section 19 copy.
 */
static inline int t33_bcshN_init(u32 ch_arg, const u8 *par)
{
	u32 ch = ch_arg & 0xff, ev_lo, ev_hi, new_para_tab;
	u8 *st, *sec;
	int r;

	r = tisp_rcfg_module_register(ch, 18, tisp_rcfg_bcsh_reg_init);
	if (r < 0)
		printk("tisp_bcsh_init: module register failed %d\n", r);

	st = (u8 *)private_vmalloc(T33_BCSHN_ST_BYTES);
	bcsh_para[ch] = st;
	memset(st, 0, T33_BCSHN_ST_BYTES);
	bcshInfo[ch] = private_kmalloc(T33_BCSHN_INFO_BYTES, 208);
	if (!bcshInfo[ch])
		isp_printf(2, "tisp_bcsh_init: no info %s %d\n", __func__, 1828);
	memset(bcshInfo[ch], 0, 178);

	sec = tparamsP[ch] + T33_BCSHN_SEC_TP_OFF;
	*(u8 **)st = sec;
	if (t33_le32(sec) != T33_BCSHN_ID)
		isp_printf(1, "tisp_bcsh_init: bad version %s %d %x %x\n", __func__, 1834, T33_BCSHN_ID,
			   t33_le32(sec));

	memcpy(st + T33_BCSHN_ST_EV_LO, bcsh_ip, 40);
	memcpy(st + T33_BCSHN_ST_CP, bcsh_cp, 300);
	memcpy(st + T33_BCSHN_ST_SP, bcsh_sp, 112);
	memcpy(st + T33_BCSHN_ST_AP, bcsh_ap, 144);
	t33_bcshN_put32(st, T33_BCSHN_ST_INIT_W18, t33_le32(par + T33_BCSHN_PAR_W16));
	t33_bcshN_put32(st, T33_BCSHN_ST_INIT_W1C, t33_le32(par + T33_BCSHN_PAR_W17));
	private_spin_lock_init(st + T33_BCSHN_ST_LOCK);
	tisp_csc_get(ch, st + 504);

	sec[1198] = 0;
	sec[T33_BCSHN_SEC_BRIGHTNESS_SET] = 0;
	sec[T33_BCSHN_SEC_CONTRAST_FLAG] = 0;
	sec[T33_BCSHN_SEC_CONTRAST_SET] = 0;
	sec[T33_BCSHN_SEC_SAT_FLAG] = 0;
	sec[T33_BCSHN_SEC_SAT_SET] = 0;
	sec[T33_BCSHN_SEC_HUE_FLAG] = 0;
	sec[T33_BCSHN_SEC_HUE_SET] = 0;
	sec[T33_BCSHN_SEC_MATRIX_FLAG] = 0;
	sec[1188] = 0;

	ev_lo = t33_le32(par + T33_BCSHN_PAR_EV_LO);
	ev_hi = t33_le32(par + T33_BCSHN_PAR_EV_HI);
	t33_bcshN_put32(st, T33_BCSHN_ST_EV_LO, ev_lo >> 10 | ev_hi << 22);
	t33_bcshN_put32(st, 12, ev_hi >> 10);
	t33_bcshN_put32(st, T33_BCSHN_ST_CT, t33_le32(par + 976));
	t33_bcshN_put32(st, T33_BCSHN_ST_CT_SEG, 255);
	st[T33_BCSHN_ST_EV_COUNT] = 0;
	st[T33_BCSHN_ST_CT_COUNT] = 0;
	st[T33_BCSHN_ST_RGB_OFFSET_FLAG] = 0;

	tisp_bcsh_get_new_para(sec);
	/* the vendor keeps the get_new_para table pointer in the second argument register */
	new_para_tab = (u32)(unsigned long)(st + 604);
	tisp_bcsh_interp_by_ev(ch, new_para_tab, t33_le32(st + T33_BCSHN_ST_EV_LO),
			       t33_le32(st + T33_BCSHN_ST_EV_HI), 1);
	tisp_bcsh_interp_by_ct(ch, new_para_tab, t33_le32(st + T33_BCSHN_ST_CT), 0, 1);
	tisp_bcsh_calc_para_refresh(ch, 0);
	tisp_params_transform(ch);

	if (tisp_rcfg_get_dma_state(18)) {
		tispBcshRefresh = 2;
	} else {
		t33_bcshk_write_all(ch);
		tispBcshRefresh = 1;
	}
	system_irq_func_set(ch, 52, tisp_bcsh_irq_frame_down);
	isp_printf(0, "tisp_bcsh_init: version %x\n", T33_BCSHN_ID);
	return 0;
}

#endif /* TX_ISP_T33_BCSHN_H */
