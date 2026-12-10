// SPDX-License-Identifier: GPL-2.0
/*
 * T32 host oracle (openimp #1342): t32_awbct_oracle with the MXU2 flag of the working set on (t32_awb_ct_detect takes
 * t32_awb_ct_detect_refine_mx, lane model of tx_isp_t32_mxu2.h) against the unmodified vendor tisp_awb_ct_detect_simd_3
 * (Matt Davis' recovered C), run to its end.  Same cases and comparison as t32_awbct_oracle.
 */
#include "t32_oracle_env.h"
#include "tx_isp_t32_iq.h"
#include "tx_isp_t32_awbdet.h"

static int t32o_ct_detect_mx(struct t32_awb *a, struct t32_awb_ctd *d, const u32 *tbl, u32 out[2], u32 valid[2])
{
	int r;

	d->mx = T32_AWB_MX_ON;
	d->mx_begin = d->mx_end = NULL;
	r = t32_awb_ct_detect(a, d, tbl, out, valid);
	d->mx = 0;
	return r;
}
#define t32_awb_ct_detect t32o_ct_detect_mx
#include "t32_awbct_oracle.c"
