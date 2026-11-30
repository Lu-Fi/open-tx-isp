/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p539ta": mbus_to_bayer_write (driver/t31/tx_isp_core.c, extracted) vs the vendor module (openimp #539). */
#include <stdint.h>
typedef uint32_t u32;
#define EINVAL 22
#define pr_err(...) ((void)0)
extern void system_reg_write(u32 reg, u32 val);
#include "t31_extract.h"
int bo_mbus_to_bayer_write(u32 c) { return mbus_to_bayer_write(c); }
