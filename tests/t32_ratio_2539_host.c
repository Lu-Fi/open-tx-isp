/* SPDX-License-Identifier: GPL-2.0 */
/* check_t3x_ratio_2539.sh (openimp #2539), T32: the real ratio glue of tx_isp_t32_tisp.c on the real SDNS / MDNS / DPC
 * blocks with random sections: what a ratio does to the registers, setting it twice, 128, a day / night section. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "kernel.inc"
#include "tx_isp_t32_tp.h"
#include "tx_isp_t32_sdns.h"
#include "tx_isp_t32_mdns.h"
#include "tx_isp_t32_dpc.h"
#include "tx_isp_t32_api_ratio.h"
#include "tx_isp_t32_defog.h"
#include "tx_isp_t32_api_dfg.h"
#include "tx_isp_t32_misc.h"
#include "slots.inc"
enum { T32_PP_SDNS, T32_PP_MDNS, T32_PP_DPC, T32_PP_COUNT };
static struct {
	struct t32_sdns_ctx sdns; struct t32_mdns_ctx mdns; struct t32_dpc_ctx dpc;
	bool have[T32_PP_COUNT], ready;
} pf;
static struct t32_front_write w[4096], *pf_w = w;
static int pf_lock, tmo = -1, defog = -1;
static u32 regs[0x40000 / 4];
static unsigned int writes;
static bool t32_pp_on(int b) { return true; }
static void pf_flush(int n) { int i; for (i = 0; i < n; i++) regs[pf_w[i].reg / 4] = pf_w[i].val; writes += n; }
static void t32_tmo_ratio(u32 r) { tmo = (int)r; }
static void t32_defog_ratio(u32 r) { defog = (int)r; }
#define T32_PP_DEFOG 0
static int defog_mutex;
static bool defog_on = true;
static struct t32_defog_chan defog_c;
static u8 defog_base[45];
#define t32_defog_ratio defog_live
#include "defog.inc"
#undef t32_defog_ratio
#include "body.inc"

static u8 sec[2][3][20000];
static u8 so[256], mo[8192], d_o[4096];

static void attach(int n)	/* a stream on bin n, as t32_pf_attach / t32_pf_attach_mdns leave it, and its first gain */
{
	static u8 s[3][20000];
	unsigned int k;

	memcpy(s, sec[n], sizeof(s));
	memset(&pf, 0, sizeof(pf));
	pf.sdns.sec = s[0]; pf.sdns.param = so; pf.sdns.gain = 0x23456; pf.sdns.ratio = 128;
	pf.mdns.sec = s[1]; pf.mdns.val = mo; pf.mdns.gain = 0x23456; pf.mdns.width = 1920; pf.mdns.height = 1080; pf.mdns.memopt = 1000;
	for (k = 0; k < 5; k++) memcpy(pf.mdns.dn[k], s[1] + pf_mdns_row[k], 11);
	pf.dpc.sec = s[2]; pf.dpc.o = d_o; pf.dpc.gain = pf.dpc.gain1 = 0x23456;
	memcpy(pf.dpc.tbl, s[2] + 6, 22); memcpy(pf.dpc.tbl + 22, s[2] + 270, 22); memcpy(pf.dpc.tbl + 44, s[2] + 28, 22); memcpy(pf.dpc.tbl + 66, s[2] + 292, 22);
	pf.have[0] = pf.have[1] = pf.have[2] = pf.ready = true;
}

static u32 crc(void) { u32 c = 0, i; for (i = 0; i < sizeof(regs) / 4; i++) c = (c ^ regs[i]) * 16777619u; return c; }

static u32 on(int n, int slot, int r)	/* the registers of a fresh stream on bin n with ratio r of one slot */
{
	attach(n); memset(regs, 0, sizeof(regs)); t32_ratio_reset(); t32_ratio_set(slot, r); return crc();
}

static void dn(int n)	/* the day / night refresh of the blocks, then the glue's own step */
{
	static u8 s[3][20000];

	memcpy(s, sec[n], sizeof(s)); memset(regs, 0, sizeof(regs));
	pf_flush(t32_dpc_dn_params_refresh(&pf.dpc, 0, s[2] - 0x59c0, 0, 0, pf_w));
	if (pf_ratio[T32_RATIO_DPC] != 128) pf_ratio_apply(T32_RATIO_DPC);
	pf_flush(t32_mdns_dn_params_refresh(&pf.mdns, 0, s[1] - 0x875c, 0, pf_w));
	if (pf_ratio[T32_RATIO_MDNS] != 128) pf_ratio_apply(T32_RATIO_MDNS);
	pf_flush(t32_sdns_dn_params_refresh(&pf.sdns, 0, s[0] - 0xe588, pf_w));
}

int main(int argc, char **argv)
{
	static const int slot[3] = { T32_RATIO_SDNS, T32_RATIO_MDNS, T32_RATIO_DPC };
	int i, k, n, j;

	for (n = 0; n < 2; n++) {
		for (k = 0; k < 3; k++) for (i = 0; i < 20000; i++) sec[n][k][i] = rand() & 0x7f;
		for (i = 0; i < 11; i++) for (k = 0; k < 4; k++) { static const int o[4] = { 6, 270, 28, 292 }; sec[n][2][o[k] + 2 * i + 1] = rand() & 3; }
	}
	sec[0][1][0x13d + 3] = 200;	/* outside the vendor's range: 128 must not clear it */
	for (k = 0; k < 3; k++) {
		u32 base = on(0, slot[k], 128), lo = on(0, slot[k], 0), hi = on(0, slot[k], 255), c;

		if (base == lo || base == hi || lo == hi) { printf("FAIL slot %d: a ratio changes nothing\n", slot[k]); return 1; }
		if (memcmp(pf.mdns.sec + 0x13d, sec[0][1] + 0x13d, 11) && k != 1) { printf("FAIL slot %d: MDNS rows touched\n", slot[k]); return 1; }
		for (j = 0; j < 2; j++) {	/* twice, and after another value */
			on(0, slot[k], j ? 40 : 255); t32_ratio_set(slot[k], 255); c = crc();
			if (c != hi) { printf("FAIL slot %d: set twice is not set once\n", slot[k]); return 1; }
		}
		on(0, slot[k], 200); t32_ratio_set(slot[k], 128);
		if (crc() != base) { printf("FAIL slot %d: 128 does not give the bin back\n", slot[k]); return 1; }
		for (j = 0; j < 256; j += 85) {	/* day -> night -> day keeps the value */
			u32 day, night;

			on(0, slot[k], 128); dn(0); on(0, slot[k], j); dn(1); night = crc(); dn(0); day = crc();
			on(1, slot[k], j); dn(1); if (crc() != night) { printf("FAIL slot %d ratio %d: night\n", slot[k], j); return 1; }
			on(0, slot[k], j); dn(0); if (crc() != day) { printf("FAIL slot %d ratio %d: day\n", slot[k], j); return 1; }
			on(0, slot[k], 128); dn(1); if (j != 128 && crc() == night) { printf("FAIL slot %d ratio %d: lost at night\n", slot[k], j); return 1; }
		}
	}
	on(0, T32_RATIO_MDNS, 128);
	for (k = 0; k < 5; k++) if (memcmp(pf.mdns.sec + pf_mdns_row[k], sec[0][1] + pf_mdns_row[k], 11)) { printf("FAIL MDNS row %d at 128\n", k); return 1; }
	on(0, T32_RATIO_MDNS, 64);
	for (k = 0; k < 5; k++) for (i = 0; i < 11; i++) {	/* all valid (1..127) or 0, but the 200 */
		int v = sec[0][1][pf_mdns_row[k] + i];

		if (pf.mdns.sec[pf_mdns_row[k] + i] != (v == 200 ? 0 : v / 2)) { printf("FAIL MDNS row %d at 64\n", k); return 1; }
	}
	/* before the first gain of a stream and without a stream: kept, no registers */
	attach(0); pf.mdns.gain = pf.sdns.gain = (u32)-1; t32_ratio_reset(); writes = 0; t32_ratio_set(T32_RATIO_MDNS, 0); t32_ratio_set(T32_RATIO_SDNS, 9);
	if (writes || pf.mdns.sec[0x13d] || pf.sdns.ratio != 9) { printf("FAIL before the first gain\n"); return 1; }
	pf.ready = false; t32_ratio_set(T32_RATIO_DPC, 7); t32_ratio_set(T32_RATIO_TMO, 7);
	if (writes || pf_ratio[T32_RATIO_DPC] != 7 || tmo != -1) { printf("FAIL without a stream\n"); return 1; }
	pf.ready = true; t32_ratio_set(T32_RATIO_TMO, 33); t32_ratio_set(T32_RATIO_DEFOG, 44); t32_ratio_set(T32_RATIO_SLOTS, 1);
	if (tmo != 33 || defog != 44) { printf("FAIL TMO / defog slot\n"); return 1; }
	{	/* defog: always from the bin's tables, the nibbles only on new strengths, frozen = tables only */
		static struct t32_defog_par par;
		static struct t32_defog_ctx x;
		static u8 dsec[656], want[45], o1[5];
		u32 m;

		defog_c.ctx = &x; x.sec = dsec; x.par = &par; x.ev = 5000;
		for (i = 0; i < 45; i++) defog_base[i] = 40 + i;
		for (i = 0; i < 9; i++) dsec[8 + 4 * i + 1] = 4 * i;	/* ascending thresholds */
		memset(par.b, 0xff, sizeof(par.b));
		for (j = 0; j < 256; j += 51) {
			defog_live(77); defog_live(j);
			for (m = 0; m < 5; m++) t32_defog_strength_itp(j, defog_base + 9 * m, want + 9 * m);
			if (memcmp(want, dsec + 610, 45) || t32_front_le32(dsec + 4) != 5000) { printf("FAIL defog ratio %d\n", j); return 1; }
		}
		defog_live(128);
		if (memcmp(defog_base, dsec + 610, 45) || par.b[3178] != 0xf || par.b[3177] != 0xff || par.b[3434] != 0xff) { printf("FAIL defog 128\n"); return 1; }
		memcpy(o1, dsec + 256, 5); dsec[590] = 1; defog_live(0);
		if (dsec[610] || memcmp(o1, dsec + 256, 5)) { printf("FAIL defog frozen\n"); return 1; }
	}
	t32_ratio_reset();
	for (k = 0; k < T32_RATIO_SLOTS; k++) if (pf_ratio[k] != 128) { printf("FAIL reset\n"); return 1; }
	return 0;
}
