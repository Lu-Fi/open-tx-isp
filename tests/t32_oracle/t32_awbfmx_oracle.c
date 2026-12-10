// SPDX-License-Identifier: GPL-2.0
/*
 * T32 host oracle (openimp #1342): t32_awbf_oracle with phase 5 in MXU2 (t32_awb_ct_detect_refine_mx, lane model of
 * tx_isp_t32_mxu2.h) against the vendor tisp_awb_ct_detect_simd_3 phases 0 .. 5 (Matt Davis' recovered C, stopped
 * at L_22184 by trunc_ct3.sh).  Same cases and comparison as t32_awbf_oracle.
 */
#include "t32_oracle_env.h"
#include "tx_isp_t32_iq.h"
#include "tx_isp_t32_awbdet.h"
#define t32_awb_ct_detect_refine t32_awb_ct_detect_refine_mx
#include "t32_awbf_oracle.c"
