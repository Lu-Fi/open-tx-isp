/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-lcepar": tisp_lce_par (0x5709c) of the vendor tx-isp-t32.ko vs t32_lce_par
 * (driver/t32/tx_isp_t32_blkrest.h) with the vendor calling convention (openimp #539).
 * Vendor state: lce_info[ch] -> LCE state: statistics +164 (0x9000 B) and +0x90a4 (2304 B), their work copy
 * +0x99a4 / +0x129a4, path byte +0x22737, update flag +0x22830, frame counter +0x22834, lock +0x2284d.
 * The lock, the MXU bracket, the two soft paths and the curve writer are recorded calls on both sides (the
 * vendor's lock wrapper takes the address of a flags word on its stack: the wrapper does the same).
 */
#include <stdint.h>
#include <string.h>
#ifndef T32_HOST_U64
#define T32_HOST_U64
typedef uint64_t u64;	/* the header takes u64 from the kernel / its includer */
#endif
#include "tx_isp_t32_blkrest.h"

extern void __private_spin_lock_irqsave(void *lock, u32 *flags);
extern void private_spin_unlock_irqrestore(void *lock, u32 flags);
extern void kernel_mxu_begin_partial(u32 zero);
extern void kernel_mxu_end(void);
extern void Tisp_lce_soft_simd_v4(u32 ch, u8 *params, u8 *work, u32 update);
extern void Tisp_lce_soft_t41_simd(u32 ch, u8 *params, u8 *work, u32 update);
extern void tisp_lce_write_curve(u32 ch);

u32 lce_info[4];

static u32 op_lock(void *lock)
{
	u32 flags = 0;

	__private_spin_lock_irqsave(lock, &flags);
	return flags;
}

int bo_tisp_lce_par(u32 ch)
{
	struct t32_lcep_ops o;

	/* filled at run time (no data relocations) */
	o.lock = op_lock;
	o.unlock = private_spin_unlock_irqrestore;
	o.mxu_begin = kernel_mxu_begin_partial;
	o.mxu_end = kernel_mxu_end;
	o.soft_v4 = Tisp_lce_soft_simd_v4;
	o.soft_t41 = Tisp_lce_soft_t41_simd;
	o.write_curve = tisp_lce_write_curve;
	return t32_lce_par(&o, lce_info, ch);
}
