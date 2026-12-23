/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p1878": tisp_ae_algo_init (driver/t31/tx_isp_tuning.c, extracted) vs the vendor
 * tx-isp-t31.ko 0x564ec (openimp #1878): the IMPISPAeInitAttr a custom AE library gets when it opens.  The AE
 * control table tisp_ae_ctrls and the on / off flag ta_custom_en are compared globals; the scratch buffer comes
 * from the recorded allocator and is filled by the recorded tisp_ae_get_hist_custome (same bytes on both sides). */
#include <stdint.h>
#include <stddef.h>
#define GFP_KERNEL 208
extern void *kmalloc(size_t size, unsigned int flags);
extern void kfree(const void *p);
extern int tisp_ae_get_hist_custome(void *buffer);
uint32_t tisp_ae_ctrls[38];
uint32_t ta_custom_en;
#include "t31_extract.h"
int bo_tisp_ae_algo_init(int enable, void *attr) { return tisp_ae_algo_init(enable, attr); }
