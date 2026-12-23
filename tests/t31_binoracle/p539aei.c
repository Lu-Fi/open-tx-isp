/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p539aei": tisp_get_ae_info / tisp_set_ae_info (driver/t31/tx_isp_tuning.c, extracted)
 * vs the vendor tx-isp-t31.ko 0x128a4 / 0x128e0 (openimp #539): the tuning tool's read and write of the AE control
 * table tisp_ae_ctrls (0x98 bytes behind the 12-byte parameter header, size word at +4). */
#include <stdint.h>
#include <stddef.h>
#define EINVAL 22
typedef uint8_t u8;
extern void *memcpy(void *d, const void *s, size_t n);
uint32_t tisp_ae_ctrls[38];
#include "t31_extract.h"
int bo_tisp_get_ae_info(void *buf) { return tisp_get_ae_info(buf); }
int bo_tisp_set_ae_info(void *buf) { return tisp_set_ae_info(buf); }
