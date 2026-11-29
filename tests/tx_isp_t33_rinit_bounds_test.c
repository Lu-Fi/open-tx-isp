/* Host test (openimp #1035): every T33 tisp_rcfg_*_reg_init skeleton stays inside the list buffer the
 * driver allocates for it: one page (T33_SLOT_WORDS), the TMO list T33_TMO_LIST_WORDS (vendor 1701,
 * its reg_init writes word 1700). A one-page TMO list let word 1700 land in the next physical page
 * (module text: oops at the 2nd stream-on on T33L). */
#define TX_ISP_T33
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/t32/tx_isp_t32_rcfg33.h"
#include "../driver/t32/tx_isp_t33_rcfg1.h"
#include "../driver/t32/tx_isp_t33_rcfg2.h"
#include "../driver/t32/tx_isp_t33_rcfg3.h"
#include "../driver/t32/tx_isp_t33_rcfg4.h"
#include "../driver/t32/tx_isp_t33_rcfg5.h"
#include "../driver/t32/tx_isp_t33_rcfg6.h"
#include "../driver/t32/tx_isp_t33_rcfg7.h"
#include "../driver/t32/tx_isp_t33_rcfg8.h"
#include "../driver/t32/tx_isp_t33_rcfg9.h"

u32 t33_st_isp_init_par_mode[0x400];
#define CAP 8192
static u32 e[CAP];
static int fail;

static void t(const char *name, u32 (*fn)(u32 *), unsigned int cap)
{
	int i, max = -1;

	for (i = 0; i < CAP; i++)
		e[i] = 0xdeadbeefU;
	fn(e);
	for (i = 0; i < CAP; i++)
		if (e[i] != 0xdeadbeefU)
			max = i;
	if (max >= (int)cap) {
		printf("FAIL %s writes word %d, buffer %u words\n", name, max, cap);
		fail = 1;
	}
}

int main(void)
{
	if (T33_TMO_LIST_WORDS != 1701) {
		printf("FAIL T33_TMO_LIST_WORDS %u, vendor tisp_tmo_init 1701\n", T33_TMO_LIST_WORDS);
		fail = 1;
	}
	t("t33_rcfg_csccr_init", t33_rcfg_csccr_init, T33_SLOT_WORDS);
	t("t33_rcfg_defog_init", t33_rcfg_defog_init, T33_SLOT_WORDS);
	t("t33_rcfg_dg_init", t33_rcfg_dg_init, T33_SLOT_WORDS);
	t("t33_rcfg_ae_init", t33_rcfg_ae_init, T33_SLOT_WORDS);
	t("t33_rcfg_af_init", t33_rcfg_af_init, T33_SLOT_WORDS);
	t("t33_rcfg_awb_init", t33_rcfg_awb_init, T33_SLOT_WORDS);
	t("t33_rcfg_cdns_init", t33_rcfg_cdns_init, T33_SLOT_WORDS);
	t("t33_rcfg_clm_init", t33_rcfg_clm_init, T33_SLOT_WORDS);
	t("t33_rcfg_csc_init", t33_rcfg_csc_init, T33_SLOT_WORDS);
	t("t33_rcfg_tmo_init", t33_rcfg_tmo_init, T33_TMO_LIST_WORDS);
	t("t33_rcfg_ydns_init", t33_rcfg_ydns_init, T33_SLOT_WORDS);
	t("t33_rcfg_ysp_init", t33_rcfg_ysp_init, T33_SLOT_WORDS);
	t("t33_rcfg_dmsc_init", t33_rcfg_dmsc_init, T33_SLOT_WORDS);
	t("t33_rcfg_dpc_init", t33_rcfg_dpc_init, T33_SLOT_WORDS);
	t("t33_rcfg_gamma_init", t33_rcfg_gamma_init, T33_SLOT_WORDS);
	t("t33_rcfg_bcsh_init", t33_rcfg_bcsh_init, T33_SLOT_WORDS);
	t("t33_rcfg_ldc_init", t33_rcfg_ldc_init, T33_SLOT_WORDS);
	t("t33_rcfg_lsf_init", t33_rcfg_lsf_init, T33_SLOT_WORDS);
	t("t33_rcfg_ipc_init", t33_rcfg_ipc_init, T33_SLOT_WORDS);
	t("t33_rcfg_lce_init", t33_rcfg_lce_init, T33_SLOT_WORDS);
	t("t33_rcfg_lsc_init", t33_rcfg_lsc_init, T33_SLOT_WORDS);
	t("t33_rcfg_awbg_init", t33_rcfg_awbg_init, T33_SLOT_WORDS);
	t("t33_rcfg_blc_init", t33_rcfg_blc_init, T33_SLOT_WORDS);
	t("t33_rcfg_ccm_init", t33_rcfg_ccm_init, T33_SLOT_WORDS);
	t("t33_rcfg_mdns_init", t33_rcfg_mdns_init, T33_SLOT_WORDS);
	t("t33_rcfg_rdns_init", t33_rcfg_rdns_init, T33_SLOT_WORDS);
	t("t33_rcfg_sdns_init", t33_rcfg_sdns_init, T33_SLOT_WORDS);
	if (!fail)
		printf("tx_isp_t33_rinit_bounds_test: ok\n");
	return fail;
}
