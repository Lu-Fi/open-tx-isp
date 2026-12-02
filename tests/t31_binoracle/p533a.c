/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p533a": the fixed-point / log2 / min-max helpers of driver/t31/tx_isp_tuning.c (extracted) vs
 * the vendor tx-isp-t31.ko (openimp #533).  Calling conventions are the vendor's: log2 (value, u8 precision, u8 shift),
 * the 64-bit variants take the value in a0:a1. */
#include <stdint.h>
#include "../../driver/include/tx_isp/tx_isp_math.h"
#define pr_debug(...) do { } while (0)
#include "t31_extract.h"
int32_t bo_tisp_log2_int_to_fixed(uint32_t v, uint32_t p, uint32_t s) { return tisp_log2_int_to_fixed(v, (char)p, (char)s); }
int32_t bo_tisp_log2_fixed_to_fixed(uint32_t v, int32_t ip, uint32_t op) { return tisp_log2_fixed_to_fixed(v, ip, (char)op); }
int32_t bo_tisp_log2_int_to_fixed_64(uint32_t lo, uint32_t hi, uint32_t p, uint32_t s) { return tisp_log2_int_to_fixed_64(lo, hi, (char)p, (char)s); }
int32_t bo_tisp_log2_fixed_to_fixed_64(uint32_t lo, uint32_t hi, int32_t ip, uint32_t op) { return tisp_log2_fixed_to_fixed_64(lo, hi, ip, (char)op); }
int32_t bo_absFun(int32_t a, int32_t b) { return absFun(a, b); }
int32_t bo_minFun(int32_t a, int32_t b) { return minFun(a, b); }
int32_t bo_maxFun(int32_t a, int32_t b) { return maxFun(a, b); }
int32_t bo_Log2(int32_t a) { return Log2(a); }
int32_t bo_fix_point_intp(int32_t pos, int32_t x0, int32_t x1, int32_t y0, int32_t y1) { return fix_point_intp(pos, x0, x1, y0, y1); }
int32_t bo_table_intp(int32_t pos, int32_t *t, int32_t n, int32_t x) { return table_intp(pos, t, n, x); }
