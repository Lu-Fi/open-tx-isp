/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_flicker_plus on the T32 / T33 AE (openimp #1341, parity with T41 / T31 #1161; beyond vendor, default 0 = vendor).
 *
 * ae_flicker_detect: the T41 mains-flicker detector (driver/common/tx_isp_flicker.h) on the 15 x 15 AE zone means the
 * vendor tisp_ae_weight_mean leaves at D + 10856 (mean << 4, the sample the vendor flicker detect gets), observer only.
 * antiflicker_auto: with the antiflicker on, the vendor split of t32_aev_core (tisp_ae_ev_alloc_calc, antiflicker enable
 * word T + 2920 == 1) holds the integration time at the first flicker node while the AF mode word (T + 2922, API mode 1)
 * is nonzero; the vendor "auto" word 0 (API mode 2) takes whole lines below the first node.  AUTO runs the word-0 path
 * only while no flicker is known (tx_isp_flicker_auto_short) and not at a blind frame rate; otherwise the word is the
 * bin's.  Off (both 0): nothing runs, no word is touched.
 * The parameters and the detector live in tx_isp_t32_flkplus.c (own unit: the AE units' code does not move, check-soc shows only the
 * hooked callers); the AE units (tx_isp_t32_ae.c, tx_isp_t33_aec.c) include this header before the aechain / aealg headers.
 * Without it the hooks are empty (host tests).
 */
#ifndef TX_ISP_T32_FLKPLUS_H
#define TX_ISP_T32_FLKPLUS_H

#include <linux/types.h>
extern int t32_ae_flicker_detect, t32_antiflicker_auto, t32_flk_auto_run;
extern unsigned int t32_flk_on;
void t32_flk_frame(const u32 *smp, u32 nz, u32 hz, u32 fps);
#define T32_FLK_FRAME(ch, T, D) do { \
		if ((ch) == 0 && (ACCESS_ONCE(t32_ae_flicker_detect) || ACCESS_ONCE(t32_antiflicker_auto) || t32_flk_on)) \
			t32_flk_frame((const u32 *)((D) + 10856), t32_st16((T), 2770) * t32_st16((T), 2774), \
				      t32_ld32((T), 1660), t32_core_sensor_fps()); \
	} while (0)
/* AF mode word of the split: 0 (whole lines below the first node) while AUTO is short, else the bin word */
#define T32_FLK_AFMODE(m) (ACCESS_ONCE(t32_flk_auto_run) ? 0U : (u32)(m))

#endif
