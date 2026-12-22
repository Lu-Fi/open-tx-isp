/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "intpsra": the gain split of six interpolators (driver/t31/tx_isp_tuning.c, extracted)
 * vs the vendor module (openimp #1770): stock uses sra, so a gain word >= 0x80000000 gives a negative integer part.
 * tisp_simple_intp is trapped (first two arguments recorded), the curve state is dummy (intpsra_decls.h). */
#include <stdint.h>
typedef uint32_t u32;
extern uint32_t tisp_simple_intp(int gain_hi, int gain_lo, const uint32_t *array);
#include "intpsra_decls.h"
#include "t31_extract.h"
void bo_sharpen(u32 g) { tisp_sharpen_intp(g); }
void bo_sdns(u32 g) { tisp_sdns_intp(g); }
void bo_dpc(u32 g) { tisp_dpc_intp(g); }
void bo_ydns(u32 g) { tisp_ydns_intp(g); }
void bo_rdns(u32 g) { tisp_rdns_intp(g); }
void bo_mdns(u32 g) { tisp_mdns_intp(g); }
