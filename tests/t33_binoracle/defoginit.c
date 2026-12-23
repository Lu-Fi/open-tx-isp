/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 binary oracle, block "defoginit" (openimp #539): the driver's defog init builder t33_defog_init
 * (driver/t32/tx_isp_t33_defog.h: block geometry, statistics areas, t33_defog_para1 / _para2 / _para3),
 * built for mipsel (tests/t33_binoracle/build_emu.sh) and run against the vendor tisp_defog_init of
 * tx-isp-t33.ko with its register callees by tools/ko_emu/diff_t33_defoginit.py.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t33_defog.h"

/* par: sensor width, height, physical address of the statistics area */
int emu_init(const u8 *sec, const u32 *par, u32 *l)
{
	return t33_defog_init(sec, par[0], par[1], par[2], l, 0x400);
}
