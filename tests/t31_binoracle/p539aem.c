/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p539aem": tisp_ae_manual_set (driver/t31/tx_isp_tuning.c, extracted) vs the vendor
 * tx-isp-t31.ko 0x546d4 (openimp #539).  The vendor takes the 0x98-byte AE attribute by value (o32: four words in
 * $a0..$a3, 34 on the stack); ours takes a pointer, so the wrapper has the vendor's signature. */
#include <stdint.h>
#define pr_debug(...) do { } while (0)
uint32_t tisp_ae_ctrls[38];
uint32_t data_a0dfc;
#include "t31_extract.h"
struct bo_ae_attr { uint32_t w[38]; };
int bo_tisp_ae_manual_set(struct bo_ae_attr a) { return tisp_ae_manual_set(a.w); }
