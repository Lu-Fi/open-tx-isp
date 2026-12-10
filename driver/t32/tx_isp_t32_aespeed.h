/*
 * oimp_ae_plus ae_speed for the T32 / T33 AE (openimp #1335, parity with T41 #1104 / #1127).
 *
 * Beyond vendor, default 0 = the bin words (vendor).  Same module parameters as T21 .. T41; the words are rewritten
 * by driver/common/tx_isp_ae_speed.h tx_isp_ae_speed_apply_mixed before each tisp_ae_tune pass.
 * Bank T = e15a8[ch][0] (t32_ae_tune / t33_ae_tune): the T41 tisp_ae_tune words at a shifted offset
 *   fall coefficient u16 T+2852 (T41 +0x75c), rise +2854, min step +2856 (+0x760), rise knee +2858, fall knee +2860 (+0x764),
 *   boost u16 T+1644 while T+2920 == 1 else T+1648 (T41 +0x664 / +0x668), Q (EV fixed-point shift) u16 T+1736 (T41 +0x6c0).
 * The offsets are the ones the ported t32_ae_tune / t33_ae_tune read (oracle-checked against the vendor tisp_ae_tune
 * 0x2e938, T33 0x2ea64 chain).  No luma history word (as T41); set 2 runs as set 1 and set 4 as set 1 (as T41).
 * Included by the AE units before tx_isp_t32_aechain.h / tx_isp_t33_aealg.h; without it the hook is empty (host tests).
 */
#ifndef TX_ISP_T32_AESPEED_H
#define TX_ISP_T32_AESPEED_H

#include <linux/module.h>
#include <linux/kernel.h>
/* state and presets in sections of their own: the checked object keeps its static string pool order (check-soc) */
#define T32AES __attribute__((section(".t32aes")))
#define TX_ISP_AE_SPEED_RO __attribute__((section(".t32aesro")))
#include "../common/tx_isp_ae_speed.h"

static int t32_ae_speed_mode T32AES;
module_param_named(ae_speed, t32_ae_speed_mode, int, 0644);
MODULE_PARM_DESC(ae_speed, "oimp_ae_plus: AE fall speed after a brightness rise: 0 = vendor bin (default), 1 = T40-equal, 2 = runs as 1 (#1157), 3 = custom (ae_speed_dn/_dnk/_min/_boost; _hist has no word here), 4 = runs as 1 here, other values = 0");
static unsigned int t32_ae_speed_custom[5] T32AES;
module_param_named(ae_speed_dn, t32_ae_speed_custom[0], uint, 0644);
MODULE_PARM_DESC(ae_speed_dn, "ae_speed=3: fall coefficient, Q10, 0 = bin");
module_param_named(ae_speed_dnk, t32_ae_speed_custom[1], uint, 0644);
MODULE_PARM_DESC(ae_speed_dnk, "ae_speed=3: linear/quadratic knee, Q10, 0 = bin");
module_param_named(ae_speed_min, t32_ae_speed_custom[2], uint, 0644);
MODULE_PARM_DESC(ae_speed_min, "ae_speed=3: minimum step, Q10, 0 = bin");
module_param_named(ae_speed_boost, t32_ae_speed_custom[3], uint, 0644);
MODULE_PARM_DESC(ae_speed_boost, "ae_speed=3: over-exposed share boost (T + 1644 / 1648), 0 = bin");
module_param_named(ae_speed_hist, t32_ae_speed_custom[4], uint, 0644);
MODULE_PARM_DESC(ae_speed_hist, "ae_speed=3: luma history length - no word here, ignored");
static struct tx_isp_ae_speed_state t32_ae_speed_st[4] T32AES;

static noinline void t32_ae_speed_update(u32 ch, u8 *T)
{
	void *const p[TX_ISP_AE_SPEED_N] = { T + 2852, T + 2860, T + 2856, T + 1644, T + 1648, NULL };
	static const uint8_t sz[TX_ISP_AE_SPEED_N] TX_ISP_AE_SPEED_RO = { 2, 2, 2, 2, 2, 2 };	/* static: no anonymous $LC (check-soc numbering) */
	int mode = READ_ONCE(t32_ae_speed_mode);
	u32 q = T[1736] | (T[1737] << 8);

	/* set 2 is not wired into the ported law (its boost would also act on the rise step, #1126): as set 1 */
	if (mode == TX_ISP_AE_SPEED_FAST)
		mode = 1;
	if (ch >= ARRAY_SIZE(t32_ae_speed_st) || (mode == 0 && !t32_ae_speed_st[ch].active) || !q || q > 16)
		return;
	tx_isp_ae_speed_apply_mixed(p, sz, q, mode, t32_ae_speed_custom, &t32_ae_speed_st[ch]);
}
#define T32_AE_SPEED_UPDATE(ch, T) t32_ae_speed_update((ch), (T))

#endif /* TX_ISP_T32_AESPEED_H */
