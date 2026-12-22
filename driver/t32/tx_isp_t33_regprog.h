/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) register programs: a register value packed from fields of a
 * block's word array (the vendor's xxxInfo[ch]).  Used by the YSP and DMSC
 * stores (tx_isp_t33_yspprog.h, tx_isp_t33_dmscprog.h).
 */
#ifndef TX_ISP_T33_REGPROG_H
#define TX_ISP_T33_REGPROG_H

#include "tx_isp_t33_blk.h"

/* one register field: block word, width, lowest bit (width 0 = unused) */
struct t33_rfld {
	u16 word;
	u8 bits;
	u8 shift;
};

#define T33_F(w, b, s)	{ w, b, s }

static inline u32 t33_rpack(const u32 *v, const struct t33_rfld *f, unsigned int n)
{
	u32 val = 0;
	unsigned int k;

	for (k = 0; k < n && f[k].bits; k++)
		val |= (v[f[k].word] & ((1U << f[k].bits) - 1)) << f[k].shift;
	return val;
}

#endif /* TX_ISP_T33_REGPROG_H */
