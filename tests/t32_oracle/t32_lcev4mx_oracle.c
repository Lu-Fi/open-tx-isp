// SPDX-License-Identifier: GPL-2.0
/* end to end with the 16 tile groups in MXU2 (t32_lce_v4_mx_grp, lane model; openimp #1322): the whole
 * Tisp_lce_soft_simd_v4 against t32_lce_v4.  See t32_lcev4_common.inc (cases with random ramp tables run scalar). */
#define ORACLE_NAME "t32_lcev4mx_oracle"
#define T32O_V4_MX 1
#include "t32_lcev4_common.inc"
static void gen_phase(u8 *par)
{
	(void)par;
}
static int port_phase(struct t32_lce_v4_st *st)
{
	return t32_lce_v4(st->par, st->w, st->mode, st->band, st->ops, st);
}
