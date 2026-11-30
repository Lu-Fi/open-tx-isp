/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p539tb": tisp_top_read (driver/t31/tx_isp_tuning.c, extracted) vs the vendor module (openimp #539). */
#include <stdint.h>
extern int system_reg_read(uint32_t reg);
#include "t31_extract.h"
int bo_tisp_top_read(int reg) { return tisp_top_read(reg); }
