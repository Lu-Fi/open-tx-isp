/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p533a": the log2 / fix_point_intp helpers of driver/t31/tx_isp_tuning.c (extracted) vs
 * the vendor tx-isp-t31.ko (openimp #533).  Calling conventions are the vendor's: log2 (value, u8 precision, u8 shift),
 * fix_point_intp (point_pos, x0, x1, y0, y1). */
#include <stdint.h>
#include "../../driver/include/tx_isp/tx_isp_math.h"
#define pr_debug(...) do { } while (0)
#include "t31_extract.h"
int32_t bo_tisp_log2_fixed_to_fixed(uint32_t v, int32_t ip, uint32_t op) { return tisp_log2_fixed_to_fixed(v, ip, (char)op); }
int32_t bo_fix_point_intp(int32_t pos, int32_t x0, int32_t x1, int32_t y0, int32_t y1) { return fix_point_intp(pos, x0, x1, y0, y1); }
