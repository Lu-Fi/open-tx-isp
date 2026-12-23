/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) RDNS register program (list 3): each list slot and the fields
 * of the RDNS block words (rdnsInfo[ch], word array) its value is packed
 * from, in the order tisp_rdns_par_refresh stores them; the trigger (slot 1,
 * value 1) is the last store.
 */
#ifndef TX_ISP_T33_RDNSPROG_H
#define TX_ISP_T33_RDNSPROG_H

#include "tx_isp_t33_regprog.h"

#define T33_RDNS_TRIG_SLOT	1	/* last store: value 1 */

struct t33_rdns_reg {
	u8 slot;
	struct t33_rfld f[4];
};

#define F	T33_F

static const struct t33_rdns_reg t33_rdns_prog[] = {
	{  8, { F(0xc4, 8, 0), F(0xc5, 8, 16) } },
	{  9, { F(0xc6, 4, 0), F(0xc7, 4, 16) } },
	{ 10, { F(0xc9, 8, 0), F(0xca, 8, 16) } },
	{ 11, { F(0xcb, 5, 0), F(0xcc, 5, 16) } },
	{ 12, { F(0xc8, 5, 0), F(0xcd, 6, 16) } },
	{ 13, { F(0xce, 4, 0), F(0xcf, 4, 16) } },
	{  4, { F(0x64, 3, 0), F(0x65, 3, 8), F(0x66, 2, 16), F(0x67, 2, 24) } },
	/* slots 15..22 and 24..31: four 6 bit fields each, words 0x68 on */
	{ 15, { F(0x68, 6, 0), F(0x69, 6, 8), F(0x6a, 6, 16), F(0x6b, 6, 24) } },
	{ 16, { F(0x6c, 6, 0), F(0x6d, 6, 8), F(0x6e, 6, 16), F(0x6f, 6, 24) } },
	{ 17, { F(0x70, 6, 0), F(0x71, 6, 8), F(0x72, 6, 16), F(0x73, 6, 24) } },
	{ 18, { F(0x74, 6, 0), F(0x75, 6, 8), F(0x76, 6, 16), F(0x77, 6, 24) } },
	{ 19, { F(0x78, 6, 0), F(0x79, 6, 8), F(0x7a, 6, 16), F(0x7b, 6, 24) } },
	{ 20, { F(0x7c, 6, 0), F(0x7d, 6, 8), F(0x7e, 6, 16), F(0x7f, 6, 24) } },
	{ 21, { F(0x80, 6, 0), F(0x81, 6, 8), F(0x82, 6, 16), F(0x83, 6, 24) } },
	{ 22, { F(0x84, 6, 0), F(0x85, 6, 8), F(0x86, 6, 16), F(0x87, 6, 24) } },
	{ 24, { F(0x88, 6, 0), F(0x89, 6, 8), F(0x8a, 6, 16), F(0x8b, 6, 24) } },
	{ 25, { F(0x8c, 6, 0), F(0x8d, 6, 8), F(0x8e, 6, 16), F(0x8f, 6, 24) } },
	{ 26, { F(0x90, 6, 0), F(0x91, 6, 8), F(0x92, 6, 16), F(0x93, 6, 24) } },
	{ 27, { F(0x94, 6, 0), F(0x95, 6, 8), F(0x96, 6, 16), F(0x97, 6, 24) } },
	{ 28, { F(0x98, 6, 0), F(0x99, 6, 8), F(0x9a, 6, 16), F(0x9b, 6, 24) } },
	{ 29, { F(0x9c, 6, 0), F(0x9d, 6, 8), F(0x9e, 6, 16), F(0x9f, 6, 24) } },
	{ 30, { F(0xa0, 6, 0), F(0xa1, 6, 8), F(0xa2, 6, 16), F(0xa3, 6, 24) } },
	{ 31, { F(0xa4, 6, 0), F(0xa5, 6, 8), F(0xa6, 6, 16), F(0xa7, 6, 24) } },
	/* slots 33..38: two 12 bit fields each, words 0xa8 on */
	{ 33, { F(0xa8, 12, 0), F(0xa9, 12, 16) } },
	{ 34, { F(0xaa, 12, 0), F(0xab, 12, 16) } },
	{ 35, { F(0xac, 12, 0), F(0xad, 12, 16) } },
	{ 36, { F(0xae, 12, 0), F(0xaf, 12, 16) } },
	{ 37, { F(0xb0, 12, 0), F(0xb1, 12, 16) } },
	{ 38, { F(0xb2, 12, 0), F(0xb3, 12, 16) } },
	{  3, { F(0x62, 3, 0), F(0x63, 2, 16), F(0xb4, 1, 24) } },
	{  6, { F(0xb5, 9, 0), F(0xb6, 13, 16) } },
	{ 40, { F(0xb7, 8, 0), F(0xb8, 8, 8), F(0xb9, 8, 16), F(0xba, 8, 24) } },
	{ 41, { F(0xbb, 8, 0), F(0xbc, 8, 8), F(0xbd, 8, 16), F(0xbe, 8, 24) } },
	{ 42, { F(0xbf, 8, 0), F(0xc0, 8, 8), F(0xc1, 8, 16), F(0xc2, 8, 24) } },
	{ 43, { F(0xc3, 8, 0) } },
};

#undef F

#endif /* TX_ISP_T33_RDNSPROG_H */
