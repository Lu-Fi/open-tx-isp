/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p539tc": tisp_cust_mode_g_ctrl (driver/t31/tx_isp_tuning.c, extracted) vs the vendor module (openimp #539). */
#include <stdint.h>
void *tparams_cust;
int cust_mode;
#include "t31_extract.h"
int bo_tisp_cust_mode_g_ctrl(void) { return tisp_cust_mode_g_ctrl(); }
