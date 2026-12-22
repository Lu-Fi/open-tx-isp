/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 binary oracle, block "yspreg": tisp_ysp_reg_data_refresh (driver/t32/tx_isp_t33_ysp.h t33_ysp_reg_data) on the
 * YSP block state (the vendor's yspInfo[0] block, T33_YSP_WORDS words).
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t33_ysp.h"

void bo_ysp_reg(u32 *v) { t33_ysp_reg_data(v); }
