/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p2005": tisp_param_operate_process_locked (driver/t31/tx_isp_tuning.c, extracted) vs the
 * vendor tx-isp-t31.ko tisp_param_operate_process 0x119fc (openimp #2005), message types 0 / 1 and unknown types.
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
/* types 2 / 3 (not run here) */
#define S1(n) extern int n(void *)
S1(tisp_blc_set_par_cfg); S1(tisp_wdr_set_par_cfg); S1(tisp_dpc_set_par_cfg); S1(tisp_gib_set_par_cfg);
S1(tisp_rdns_set_par_cfg); S1(tisp_adr_set_par_cfg); S1(tisp_dmsc_set_par_cfg); S1(tisp_ccm_set_par_cfg);
S1(tisp_gamma_set_par_cfg); S1(tisp_defog_set_par_cfg); S1(tisp_mdns_set_par_cfg); S1(tisp_ydns_set_par_cfg);
S1(tisp_bcsh_set_par_cfg); S1(tisp_clm_set_par_cfg); S1(tisp_ysp_set_par_cfg);
extern int tisp_lsc_set_par_cfg(int, void *);
extern int tisp_blc_get_par_cfg(void *, void *), tisp_dmsc_get_par_cfg(void *, void *), tisp_mdns_get_par_cfg(void *, void *);
#include "t31_extract.h"
int bo_param_operate(int *req)
{
	return tisp_param_operate_process_locked(req, 0x80);
}
