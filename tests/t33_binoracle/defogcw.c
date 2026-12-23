/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 binary oracle, block "defogcw": defog_count_weight35abc with the vendor calling convention (spec:
 * defogcw.conf).  The vendor takes the seven weight tables of section 14 as pointers and keeps its scratch in
 * defog_weight[idx] (grown to 13 maps of the cells, size in defog_weight_cal_max_size[idx]); ours works on
 * the section and a scratch block: the wrapper lays the tables into a section image and takes the scratch
 * the way the vendor does, so the 13 maps are compared too.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t33_defog.h"

extern void *private_vmalloc(u32 n);
extern void private_vfree(void *p);

u8 *defog_weight[4];
u32 defog_weight_cal_max_size[4];

int bo_defog_count_weight35abc(u32 idx, u32 h, u32 w, u32 zoom, u8 *w24, u8 *dist31, u8 *t0, u8 *t1, u8 *t2,
			       u8 *t3, u8 *t4)
{
	static u8 sec[T33_DEFOG_SEC_BYTES];
	u8 *tab[5] = { t0, t1, t2, t3, t4 };
	u32 need = t33_defog_scratch_bytes(w, h), k;

	idx &= 0xff;
	if (defog_weight_cal_max_size[idx] < need) {
		defog_weight_cal_max_size[idx] = need;
		private_vfree(defog_weight[idx]);
		defog_weight[idx] = private_vmalloc(need);
	}
	memset(defog_weight[idx], 0, defog_weight_cal_max_size[idx]);
	memset(sec, 0, sizeof(sec));
	t33_defog_weights(sec, w, h, zoom, defog_weight[idx]);
	memcpy(w24, sec + T33_DEFOG_S_W24, 2 * 24);
	memcpy(dist31, sec + T33_DEFOG_S_DIST, 2 * 31);
	for (k = 0; k < 5; k++)
		memcpy(tab[k], sec + T33_DEFOG_S_WTAB + 32 * k, 32);
	return 0;
}
