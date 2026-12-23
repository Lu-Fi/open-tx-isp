/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-bcshhue": tisp_bcsh_adjust_hue (0x7cce8, with the vendor's own
 * tisp_bcsh_matrix_multi and tisp_bcsh_itp) of the vendor tx-isp-t32.ko vs t32_bcsh_hue
 * (driver/t32/tx_isp_t32_bcsh.h), openimp #539.
 * Vendor calling convention: (hue byte, colour matrix (9 s32), result (9 s32), the colour space block BY VALUE
 * (92 bytes from argument word 3 on: +0 mode, +4 first matrix, +40 six offset bytes, +48 second matrix,
 * +84 six offset bytes)).  The wrapper takes the same struct by value and hands the two matrices to ours.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t32_bcsh.h"

struct bo_csc_ap {
	u32 mode;
	int m1[9];
	u8 aux[8];
	int m2[9];
	u8 aux2[8];
};

void bo_tisp_bcsh_adjust_hue(u32 h, const int *ccm, int *out, struct bo_csc_ap ap)
{
	t32_bcsh_hue(h, ccm, ap.m1, ap.m2, out);
}
