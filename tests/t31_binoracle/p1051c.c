/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p1051c": tisp_set_frame_drop / tisp_get_frame_drop (driver/t31/tx_isp_module.c, extracted) vs the
 * vendor module (openimp #1051).  The vendor takes (channel, IMPISPFrameDrop *{u32 enable; u8 lsize + pad; u32 fmark}); ours
 * takes the three values separately: the wrappers translate. */
#include <stdint.h>
typedef uint32_t u32; typedef uint8_t u8;
#define EINVAL 22
extern void system_reg_write(u32 reg, u32 val);
extern u32 system_reg_read(u32 reg);
#include "tx_isp_t31_framedrop.h"
#include "t31_extract.h"
int bo_tisp_set_frame_drop(u32 ch, const u32 *p) { return tisp_set_frame_drop(ch, p[0], (u8)p[1], p[2]); }
int bo_tisp_get_frame_drop(u32 ch, u32 *p)
{
	u32 e = 0, l = 0, f = 0;
	int r = tisp_get_frame_drop(ch, &e, &l, &f);
	p[0] = e; *(u8 *)(p + 1) = (u8)l; p[2] = f;
	return r;
}
