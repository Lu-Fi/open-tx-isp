/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p2005": tisp_param_operate_process_locked (driver/t31/tx_isp_tuning.c, extracted) vs the
 * vendor tx-isp-t31.ko tisp_param_operate_process 0x119fc (openimp #2005), message types 0..3 and unknown types.
 * The array handlers and netlink_send_msg are recorded calls. */
#include <stdint.h>
#include <stddef.h>
typedef uint32_t u32;
#define pr_info(...) do { } while (0)
#define pr_err(...) do { } while (0)
#define TISP_OPMSG_SIZE 0x10018
void *tisp_opmsg;
extern int netlink_send_msg(const void *data, size_t len);
extern int tisp_ae_param_array_get(int, void *, int *), tisp_ae_param_array_set(int, void *, int *);
extern int tisp_awb_param_array_get(int, void *, int *), tisp_awb_param_array_set(int, void *, int *);
extern int tisp_gamma_param_array_get(int, void *, int *), tisp_gamma_param_array_set(int, void *, int *);
extern int tisp_gib_param_array_get(int, void *, int *), tisp_gib_param_array_set(int, void *, int *);
extern int tisp_lsc_param_array_get(int, void *, int *), tisp_lsc_param_array_set(int, void *, int *);
extern int tisp_dmsc_param_array_get(int, void *, int *), tisp_dmsc_param_array_set(int, void *, int *);
extern int tisp_ccm_param_array_get(int, void *, int *), tisp_ccm_param_array_set(int, void *, int *);
extern int tisp_sharpen_param_array_get(int, void *, int *), tisp_sharpen_param_array_set(int, void *, int *);
extern int tisp_dpc_param_array_get(int, void *, int *), tisp_dpc_param_array_set(int, void *, int *);
extern int tisp_sdns_param_array_get(int, void *, int *), tisp_sdns_param_array_set(int, void *, int *);
extern int tisp_mdns_param_array_get(int, void *, int *), tisp_mdns_param_array_set(int, void *, int *);
extern int tisp_clm_param_array_get(int, void *, int *), tisp_clm_param_array_set(int, void *, int *);
extern int tisp_defog_param_array_get(int, void *, int *), tisp_defog_param_array_set(int, void *, int *);
extern int tisp_adr_param_array_get(int, void *, int *), tisp_adr_param_array_set(int, void *, int *);
extern int tisp_hldc_param_array_get(int, void *, int *), tisp_hldc_param_array_set(int, void *, int *);
extern int tisp_af_param_array_get(int, void *, int *), tisp_af_param_array_set(int, void *, int *);
extern int tisp_bcsh_param_array_get(int, void *, int *), tisp_bcsh_param_array_set(int, void *, int *);
extern int tisp_ydns_param_array_get(int, void *, int *), tisp_ydns_param_array_set(int, void *, int *);
extern int tisp_gb_param_array_get(int, void *, int *), tisp_gb_param_array_set(int, void *, int *);
extern int tisp_wdr_param_array_get(int, void *, int *), tisp_wdr_param_array_set(int, void *, int *);
extern int tisp_rdns_param_array_get(int, void *, int *), tisp_rdns_param_array_set(int, void *, int *);
/* types 2 / 3 */
#include <string.h>
#define pr_err_ratelimited(...) do { } while (0)
uint32_t tisp_ae_ctrls[38], sensor_info[24];
/* the stock takes the 38 control words by value (4 in registers) */
extern int tisp_ae_manual_set_v(uint32_t, uint32_t, uint32_t, uint32_t) __asm__("tisp_ae_manual_set");
static int tisp_ae_manual_set_p(const uint32_t *w) { return tisp_ae_manual_set_v(w[0], w[1], w[2], w[3]); }
#define tisp_ae_manual_set tisp_ae_manual_set_p
extern int tisp_day_or_night_s_ctrl(uint32_t), tisp_dmsc_sharpness_set(u32), tisp_set_saturation(int), tisp_set_contrast(int);
extern int tisp_set_brightness(int), tisp_s_Hilightdepress(int), tisp_s_wdr_en(int), tisp_s_fcrop_control(int, int, int, int, int);
extern int tisp_s_wb_attr(int, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
extern uint32_t system_reg_read(u32), tisp_day_or_night_g_ctrl(void);
extern int tisp_g_wb_attr(void *), tisp_g_Hilightdepress(uint32_t *), tisp_g_wdr_en(void *);
#include "t31_extract.h"
int bo_param_operate(int *req)
{
	return tisp_param_operate_process_locked(req, 0xc0);
}
