/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 binary oracle, block "lscinit" (openimp #539): the driver's LSC init builder t33_lsc_init
 * (driver/t32/tx_isp_t33_lsc.h: mesh, strengths, CT blend, strength / distance, the packed mesh table,
 * register words, list 6 slots), built for mipsel (tests/t33_binoracle/build_emu.sh) and run against the
 * vendor tisp_lsc_init of tx-isp-t33.ko with all its callees by tools/ko_emu/diff_t33_lscinit.py.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t33_lsc.h"

struct t33_lsc emu_m;		/* mesh state and planes */
u32 emu_v[T33_LSC_WORDS];	/* the register words (the vendor's lsc_para words 7..48) */

/* par: table bytes, sensor height, width, gain 16.16, CT, physical address of the mesh table */
int emu_init(const u8 *sec, const u8 *tab, const u32 *par, u8 *lut, u32 *l)
{
	memset(&emu_m, 0, sizeof(emu_m));
	memset(emu_v, 0xa5, sizeof(emu_v));
	return t33_lsc_init(sec, tab, par[0], par[1], par[2], par[3], par[4], emu_v, &emu_m, lut, par[5], l, 0x400);
}
