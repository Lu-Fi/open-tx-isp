/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p1051b": tisp_ae_state_get (driver/t31/tx_isp_tuning.c, extracted) vs the vendor module (openimp #1051).
 * _ae_stat is the same-named .bss/.data block on both sides. */
#include <stdint.h>
struct ae_stat { uint32_t data[5]; };
struct ae_stat _ae_stat;
#include "t31_extract.h"
void bo_tisp_ae_state_get(uint32_t *out) { tisp_ae_state_get(out); }
