/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p1051f": tisp_ae_g_at_list, tisp_set_user_csc (driver/t31/tx_isp_tuning.c, extracted) vs the vendor
 * module (openimp #1051).  Names of the vendor state: ae_at_list = _at_list (40 bytes), tisp_csc_user_preset = csc_manual (60
 * bytes); tisp_set_csc_version is a callee on both sides; the UP spin lock is empty. */
#include <stdint.h>
#include <string.h>
#define EINVAL 22
#define spin_lock_irqsave(l, f) ((void)(f))
#define spin_unlock_irqrestore(l, f) ((void)(f))
struct { uint32_t data[10]; } _at_list;
uint8_t csc_manual[60];
extern int tisp_set_csc_version(int ver);
#define ae_at_list _at_list
#define tisp_csc_user_preset csc_manual
#define tisp_csc_lock 0
#define TISP_CSC_VERSION_USER 4
#include "t31_extract.h"
int bo_tisp_ae_g_at_list(uint32_t *out) { return tisp_ae_g_at_list(out); }
int bo_tisp_set_user_csc(void *buf) { unsigned long flags = 0; (void)flags; return tisp_set_user_csc(buf); }
