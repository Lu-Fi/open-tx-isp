/* SPDX-License-Identifier: GPL-2.0 */
#ifndef TX_ISP_T31_BYPASS_H
#define TX_ISP_T31_BYPASS_H

/*
 * ISP bypass control 0x8000164 (IMP_ISP_Tuning_SetISPProcess, SetISPBypass).
 * With the flag set the core interrupt handler returns early and QBUF drops
 * the buffers, so only the bypass graph (module parameter isp_bypass_graph)
 * can deliver frames.  Without it the request is accepted and ISP
 * processing stays on; the stock ko stops the frame flow (openimp #2517).
 */
int tx_isp_bypass_graph_on(void);

static inline int t31_bypass_request(int value, int graph)
{
	return value != 1 && graph;
}

#endif
