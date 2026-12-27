/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "defogsz": tisp_defog_build_boundaries (driver/t31/tx_isp_tuning.c, extracted) vs the block
 * borders the vendor tiziano_defog_init (tx-isp-t31.ko) computes (openimp #2038). */
#include <stdint.h>
#include <string.h>
uint32_t defog_block_sizem_work[11], defog_block_sizen_work[19], defog_frame_w, defog_frame_h;
#include "t31_extract.h"
void bo_split(uint32_t w, uint32_t h) { defog_frame_w = w; defog_frame_h = h; tisp_defog_build_boundaries(); }
