/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "deflick": tiziano_deflicker_expt (driver/t31/tx_isp_tuning.c, extracted) vs the vendor
 * tx-isp-t31.ko 0x530c0 (openimp #1882).  bo_flags stands for the vendor's IspAeFlag[]: only word [6] is written. */
#include <stdint.h>
#include <stddef.h>
typedef uint32_t u32;
#define clamp_t(t, v, lo, hi) ((t)(v) < (t)(lo) ? (t)(lo) : (t)(v) > (t)(hi) ? (t)(hi) : (t)(v))
void *memset(void *p, int c, size_t n)
{
	unsigned char *b = p;

	while (n--)
		*b++ = c;
	return p;
}
#include "tx_isp_t31_fixvendor.h"
struct flicker_t { uint32_t data[6]; } _flicker_t;
uint32_t bo_flags[11], data_a0df8, ae_flicker_mains, ae_flicker_fps_num, ae_flicker_fps_den;
#include "t31_extract.h"
void bo_deflicker(uint32_t hz, uint32_t fps, uint32_t h, uint32_t w, uint32_t *lut, uint32_t *nodes)
{
	data_a0df8 = bo_flags[6];
	tiziano_deflicker_expt(hz, fps, h, w, lut, nodes);
	bo_flags[6] = data_a0df8;
}
