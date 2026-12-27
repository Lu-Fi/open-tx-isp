/* SPDX-License-Identifier: GPL-2.0 */
/* check_t3x_ratio_2539.sh (openimp #2539), T33: the real ratio glue of tx_isp_t32_hw.c with recording block refreshes:
 * the rows each refresh sees, setting twice, 128, a day / night switch; and the ratio cache of tx_isp_t32_tunctl.c. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "kernel.inc"
#define local_irq_save(f) ((f) = 0)
#define local_irq_restore(f) ((void)(f))
#include "tx_isp_t32_tp.h"
#include "tx_isp_t32_tmocurve.h"
#include "tx_isp_t33_ratio.h"
#include "slots.inc"
enum { T33_MOD_DPC = 2, T33_MOD_MDNS = 15, T33_BST_DPC = 0, T33_DPC_SEC_WORD = 0xaa, T33_DPC_GAIN_WORD = 0xab, T33_DPF_I_EV = 6, T33_DPF_I_EV2 = 7,
       T33_SEC_DPC = 5, T33_SEC_DEFOG = 14, T33_DPC_SEC_BYTES = 604, T33_DEFOG_SEC_BYTES = 660 };
static int t33_gr_lock, live = 1;
static u64 t33_mod_built = 1u << 2 | 1u << 15;
static u32 t33_mdnsg_info[4] = { 1 }, t33_mdns_v[2200], t33_dpc_v[0xac], t33_swg_defog_blk[14], t33_swg_tmo_info[2720];
static u8 t33_swg_mdns_g[5][44], t33_mdns_sec[9844], t33_dpc_sec[604], t33_defog_sec[660], t33_tmo_fd_refresh;
static struct { u8 b[3948]; } t33_dpf_p;
static u8 seen_m[55], seen_d[88];
static int n_m, n_d, n_t, n_i;
static bool t33_tmo_live(void) { return live; }
static bool t33_dpf_active(void) { return live; }
static void t33_bst_hold(int b) { }
static void t33_mdnsg_par_refresh(u32 c, u32 g, u32 thr) { int k; if (g != 0x34567 || thr) { printf("FAIL MDNS gain\n"); exit(1); } n_m++; for (k = 0; k < 5; k++) memcpy(seen_m + 11 * k, t33_mdns_sec + t33_ratio_mdns_off[k], 11); }
static void t33_dpc_l_gain_update(u32 c, u32 g) { int k; if (g != 0x45678) { printf("FAIL DPC gain\n"); exit(1); } n_d++; for (k = 0; k < 4; k++) memcpy(seen_d + 22 * k, t33_dpc_sec + t33_ratio_dpc_off[k], 22); }
static void t33_g16_tmo_lum(u32 ch) { int i; for (i = 0; i < 201; i++) ((u16 *)t33_swg_tmo_info)[1368 + i] = 1000 + i; }
static void t33_dpf_interp_trans_k(const u8 *s, u32 ev, u32 ev2, const u8 *thr, const u8 *ta, const u8 *tb, const u8 *tc, const u8 *td, const u8 *te, u8 *out)
{ n_i++; out[0] = ta[0]; out[1] = tb[1]; out[2] = tc[2]; out[3] = td[3]; out[4] = te[4]; }
static u32 t33_g16_runs[4];
static const u8 *bin_sec[2]; static const u8 *cur_bin;
static u32 t32_iq_section(const u8 *bin, u32 bytes, unsigned int idx, u32 *len) { *len = idx == T33_SEC_DPC ? 604 : 660; return idx == T33_SEC_DPC ? 16 : 1000; }
#include "drc.inc"
static void t33_g16_tmo_ramy(u32 ch) { t33_g16_tmo_drc(ch); n_t++; }
#include "body33.inc"
#define T32_TC_CH 4
static struct { u8 ratio[128]; } t32_tc[T32_TC_CH];
#include "tx_isp_t32_api_attr.h"
#include "tx_isp_t32_api_get.h"
#include "tc.inc"

static u8 bin[2][4000], mrow[2][5][11];

static void load(int n)		/* what the init / the switch copies from a bin, then the glue */
{
	int k;

	memcpy(t33_dpc_sec, bin[n] + 16, 604); memcpy(t33_defog_sec, bin[n] + 1000, 660);
	for (k = 0; k < 5; k++) { memcpy(t33_swg_mdns_g[k], mrow[n][k], 11); memcpy(t33_mdns_sec + t33_ratio_mdns_off[k], mrow[n][k], 11); }
	t33_ratio_replay(bin[n], 4000);
}

static int expect(const char *what, int n, int m, int d, int f)	/* the rows of bin n at the ratios m, d, f */
{
	u8 s[9844] = { 0 }, ds[604], t[45];
	const u8 *g[5];
	int k, bad = 0;

	for (k = 0; k < 5; k++) { g[k] = mrow[n][k]; memcpy(s + t33_ratio_mdns_off[k], g[k], 11); }
	if (m != 128) t33_mdns_ratio_rows(s, g, m);
	for (k = 0; k < 5; k++) bad |= memcmp(s + t33_ratio_mdns_off[k], t33_mdns_sec + t33_ratio_mdns_off[k], 11) ? 1 : 0;
	memcpy(ds, bin[n] + 16, 604);
	if (d != 128) { u8 b[88]; for (k = 0; k < 4; k++) memcpy(b + 22 * k, bin[n] + 16 + t33_ratio_dpc_off[k], 22); t33_dpc_ratio_rows(ds, b, d); }
	bad |= memcmp(ds, t33_dpc_sec, 604) ? 2 : 0;
	t33_defog_ratio_tables(t, bin[n] + 1614, f);
	bad |= memcmp(t, t33_defog_sec + 614, 45) ? 4 : 0;
	if (bad) printf("FAIL %s: rows %x\n", what, bad);
	return bad;
}

int main(void)
{
	u32 b[32] = { 0 }, o[32] = { 0 };
	int i, k, n;

	for (n = 0; n < 2; n++) { for (i = 0; i < 4000; i++) bin[n][i] = rand(); for (i = 0; i < 55; i++) mrow[n][i / 11][i % 11] = rand(); bin[n][1594] = 0; }
	t33_mdns_v[2181] = 0x34567; t33_dpc_v[0xaa] = 1; t33_dpc_v[0xab] = 0x45678; t33_swg_defog_blk[6] = 777;
	memset(t33_dpf_p.b, 0xff, sizeof(t33_dpf_p.b));
	t32_tc_ratio_default(0);
	load(0);
	if (n_m | n_d | n_t | n_i || expect("start", 0, 128, 128, 128)) return printf("FAIL: a neutral start refreshes\n"), 1;
	t32_tx_os_tisp_g_module_ratio(0, o);
	for (k = 0; k < 5; k++) if (o[2 * k] || (o[2 * k + 1] & 255) != 128) return printf("FAIL: default is not 0 / 128\n"), 1;
	for (i = 0; i < 256; i += 15) {
		for (k = 0; k < 5; k++) { b[2 * k] = 1; b[2 * k + 1] = 255 - i; } t32_tx_os_tisp_s_module_ratio(0, b);
		for (k = 0; k < 5; k++) b[2 * k + 1] = i;
		n_m = n_d = n_t = n_i = t33_tmo_fd_refresh = 0;
		t32_tx_os_tisp_s_module_ratio(0, b);
		if (n_m != 1 || n_d != 1 || n_t != 1 || n_i != 1 || !t33_tmo_fd_refresh) return printf("FAIL: refreshes %d %d %d %d\n", n_m, n_d, n_t, n_i), 1;
		if (expect("set", 0, i, i, i)) return 1;
		for (k = 0; k < 5; k++) if (memcmp(seen_m + 11 * k, t33_mdns_sec + t33_ratio_mdns_off[k], 11)) return printf("FAIL: MDNS refreshed before the rows\n"), 1;
		for (k = 0; k < 4; k++) if (memcmp(seen_d + 22 * k, t33_dpc_sec + t33_ratio_dpc_off[k], 22)) return printf("FAIL: DPC refreshed before the rows\n"), 1;
		if (((u16 *)t33_swg_tmo_info)[5420] != 1 || ((u16 *)t33_swg_tmo_info)[5421] != i) return printf("FAIL: TMO words\n"), 1;
		if ((i < 128) != (((u16 *)t33_swg_tmo_info)[1368 + 100] > 1100) && i < 120) return printf("FAIL: TMO curve\n"), 1;
		if (memcmp(t33_defog_sec + 4, &t33_swg_defog_blk[6], 4)) return printf("FAIL: defog EV\n"), 1;
		t32_tx_os_tisp_s_module_ratio(0, b);
		if (n_m != 1) return printf("FAIL: the same value again refreshes\n"), 1;
		load(1); if (expect("night", 1, i, i, i)) return 1;
		load(0); if (expect("day", 0, i, i, i)) return 1;
		t32_tx_os_tisp_g_module_ratio(0, o); if (memcmp(b, o, 40)) return printf("FAIL: get\n"), 1;
	}
	if (t33_dpf_p.b[3178] != 0xf || t33_dpf_p.b[3177] != 0xff || t33_dpf_p.b[3434] != 0xff) return printf("FAIL: defog nibbles\n"), 1;
	memset(b, 0, sizeof(b)); for (k = 0; k < 5; k++) b[2 * k + 1] = 7;	/* mode 0: neutral whatever the ratio byte says */
	t32_tx_os_tisp_s_module_ratio(0, b); if (expect("off", 0, 128, 128, 128)) return 1;
	b[2] = 1; b[3] = 9; n_m = 0; t32_tx_os_tisp_s_module_ratio(1, b); if (n_m) return printf("FAIL: channel 1 reached the blocks\n"), 1;
	live = 0; t33_mdnsg_info[0] = 0; t33_mod_built = 0; n_m = n_d = n_t = n_i = 0;	/* no stream: kept for the next one */
	for (k = 0; k < 5; k++) { b[2 * k] = 1; b[2 * k + 1] = 60; } t32_tx_os_tisp_s_module_ratio(0, b);
	if (n_m | n_d | n_t | n_i) return printf("FAIL: refresh without a stream\n"), 1;
	live = 1; t33_mdnsg_info[0] = 1; t33_mod_built = 1u << 2 | 1u << 15; load(1); if (expect("next stream", 1, 60, 60, 60) || n_t != 1) return 1;
	t32_tc_ratio_default(0); load(0); return expect("new session", 0, 128, 128, 128);
}
