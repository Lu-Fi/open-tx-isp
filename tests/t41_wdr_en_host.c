/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #1137: host check of the readable T41 tisp_s_wdr_en (driver/t41/tx_isp_t41_recovered.c, extracted by
 * t41_wdr_en_host.sh into t41_wdr_en_body.h) against the stock tx-isp-t41.ko (md5 4bf4e6fb) 0x6c850..0x6cd5c.
 * Register file, callees and globals are stubs that record every access; the expected traces are the stock
 * instruction sequence for two inputs (addresses in the comments):
 *   A: vinum 0, enable 1, bayer 0x30001 (code 1, bits 17:16 = 3), day bank
 *   B: vinum 1, enable 0, bayer 7 (RGB-IR pattern), night bank, deir_en[0] = 1
 * Not stock (openimp #2161): the idle poll of 0x204 ends after 100000 reads with a warning (case D).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

static unsigned char top_bypass_global[8], tparamsP_storage[8], deir_en_storage[8], day_night_storage[8];
static unsigned char tparams_day_storage[8], tparams_night_storage[8], global_wdr_en_storage[8];
static unsigned char tisp_par_info_storage[504];
static uint32_t dnw, pos_value, pos_en;
static const char t41_pf_171[] = "tisp_s_wdr_en";
static const char t41_pf_172[] = "[[ %s:%d ]] vinum is %d wdr en is %d top is 0x%x\n";
static const char t41_1139_101[] = "%s:%d::wdr en is %d,top is 0x%x\n";
static const char t41_1139_103[] = "[%s %d] [[ %s:%d ]] Not support this bayer!!!\n";
#define T41_WDR_LA(sym) ((void *)(uintptr_t)&(sym))

static char trace[4096];
static uint32_t regs[0x100];
static void tr(const char *f, ...)
{
	va_list ap;
	size_t n = strlen(trace);

	va_start(ap, f);
	vsnprintf(trace + n, sizeof(trace) - n, f, ap);
	va_end(ap);
}
/* 0x204 bit 0 = ISP idle: set from read number idle_at on, 0 = never */
static uint32_t idle_at = 1, polls;
static int32_t system_reg_read(int32_t r)
{
	if (r != 0x204)
		return (int32_t)regs[r / 4];
	if (++polls > 1000000) {
		printf("0x204 polled without an end\n");
		exit(1);
	}
	return idle_at && polls >= idle_at;
}
#define KERN_WARNING "<4>"
#define printk(...) tr(__VA_ARGS__)
#define cpu_relax() ((void)0)
static int32_t system_reg_write(uint32_t r, uint32_t v) { regs[r / 4] = v; tr("w%x=%x;", r, v); return 0; }
static int isp_printf(int l, const char *f, ...)
{
	va_list ap;
	char b[160];

	va_start(ap, f);
	vsnprintf(b, sizeof(b), f, ap);
	va_end(ap);
	tr("p%d:%s", l, b);
	return 0;
}
static int32_t tisp_params_copy(uint32_t a0, uintptr_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{ tr("pc(%u,%lx,%u,%u,%x);", a0, (unsigned long)a1, a2, a3, a4); return 0; }
#define CB1(n) static int32_t n(uint32_t c) { tr(#n "(%u);", c); return 0; }
#define CB2(n) static int32_t n(uint32_t c, uint32_t e) { tr(#n "(%u,%u);", c, e); return 0; }
CB1(tisp_top_wdr_en) CB2(tisp_lsc_wdr_en) CB1(tisp_ccm_wdr_en) CB2(tisp_bcsh_wdr_en) CB2(tisp_gamma_wdr_en)
/* #1364: tisp_s_wdr_en resets the live defog through t41_dfg_wdr_en (vendor tisp_defog_wdr_en) */
CB2(tisp_mdns_wdr_en) CB2(tisp_lce_wdr_en) CB2(t41_dfg_wdr_en) CB2(tisp_adr_linear_switch) CB2(tisp_dpc_wdr_en)
static int32_t tisp_ipc_triger(void) { tr("ipc;"); return 0; }

#include "t41_wdr_en_body.h"

static uint8_t P0[128], P1[128];

static int check(const char *name, const char *want, const uint32_t *g, const uint32_t *gw, int ng)
{
	int i, bad = strcmp(trace, want) != 0;

	if (bad)
		printf("%s: trace\n got  %s\n want %s\n", name, trace, want);
	for (i = 0; i < ng; i++)
		if (g[i] != gw[i]) {
			printf("%s: global %d = 0x%x, want 0x%x\n", name, i, g[i], gw[i]);
			bad = 1;
		}
	return bad;
}

int main(void)
{
	uint32_t *u = (uint32_t *)(void *)tparamsP_storage;
	int i, bad = 0;

	for (i = 0; i < 32; i++) {
		P0[4 + i] = i & 1;		/* top bits (0x6c9b0 lbu 0(v1)) */
		P0[36 + i] = i % 3 == 0;	/* pos bits (0x6c9d4 lbu 31(v1) after v1++) */
		P0[68 + i] = i == 5;		/* mask bits of channel 0 (0x6c9e8 lbu 68(a3), a3 = tparamsP[0]) */
	}
	u[0] = (uint32_t)(uintptr_t)P0;
	u[1] = (uint32_t)(uintptr_t)P1;
	dnw = 0x44302210;			/* bytes 1 (day) = 0x22, 3 (night) = 0x44 */
	((uint32_t *)(void *)tparams_day_storage)[0] = 0x1111;
	((uint32_t *)(void *)tparams_night_storage)[1] = 0x2222;
	((uint32_t *)(void *)top_bypass_global)[0] = 0xffff0000;
	((uint32_t *)(void *)top_bypass_global)[1] = 0xf;

	/* case A: 0x6c894..0x6c8e4 handshake, 0x6c92c print, 0x6c97c params_copy(day, dnw[1]), bayer 1 -> 0x88 = 1
	 * (0x6cac8), en 1: top &= ~8, 0x88 |= (0x30001 >> 8 & 0x300) | 0x10000 (0x6cb04..0x6cb18), top -> 0x40, pos,
	 * 0x60 = mask, callees, 0x20 sequence, ipc, print */
	regs[0x200 / 4] = 2; regs[0x24 / 4] = 0x10; regs[0x20 / 4] = 0xffffffff;
	trace[0] = 0;
	tisp_s_wdr_en(0, 1, 0x30001);
	{
		const char *want = "w200=3;w24=14;w24=10;p0:[[ tisp_s_wdr_en:570 ]] vinum is 0 wdr en is 1 top is 0xffff0000\n"
			"pc(0,1111,1,1,22);w88=1;w88=10301;w40=aaaaaaa2;w60=20;tisp_top_wdr_en(0);tisp_lsc_wdr_en(0,1);"
			"tisp_ccm_wdr_en(0);tisp_bcsh_wdr_en(0,1);tisp_gamma_wdr_en(0,1);tisp_mdns_wdr_en(0,1);"
			"tisp_lce_wdr_en(0,1);t41_dfg_wdr_en(0,1);w20=c7ff1000;tisp_adr_linear_switch(0,1);"
			"tisp_dpc_wdr_en(0,1);w20=c7ff1000;w20=c7ff1000;w20=c7ff1000;w20=c7ff1000;ipc;"
			"p0:tisp_s_wdr_en:654::wdr en is 1,top is 0xaaaaaaa2\n";
		uint32_t g[] = { ((uint32_t *)(void *)top_bypass_global)[0], ((uint32_t *)(void *)deir_en_storage)[0],
			*(uint32_t *)(void *)(tisp_par_info_storage + 120), pos_value, pos_en & 0xff,
			((uint32_t *)(void *)global_wdr_en_storage)[0] };
		uint32_t w[] = { 0xaaaaaaa2, 0, 1, 0x49249249, 1, 1 };

		bad |= check("A", want, g, w, 6);
	}

	/* case B: night bank + dnw[3] (0x6ca70..0x6ca84), deir_en[0] == 1 -> mask |= 4 (0x6ca0c), bayer 7 -> 0x88 = 11,
	 * deir_en[1] = 1 (0x6ca9c..0x6cab8), en 0: par_info[1] = 0, 0x88 |= (old >> 8) & 0x200 (0x6cd2c..0x6cd58) */
	((uint32_t *)(void *)day_night_storage)[1] = 1;
	((uint32_t *)(void *)deir_en_storage)[0] = 1;
	*(uint32_t *)(void *)(tisp_par_info_storage + 160 + 120) = 7;
	pos_en = 0; regs[0x24 / 4] = 0x10;
	trace[0] = 0;
	tisp_s_wdr_en(1, 0, 7);
	{
		const char *want = "w200=3;w24=14;w24=10;p0:[[ tisp_s_wdr_en:570 ]] vinum is 1 wdr en is 0 top is 0xf\n"
			"pc(1,2222,0,1,44);w88=b;w88=b;w44=0;w60=24;tisp_top_wdr_en(1);tisp_lsc_wdr_en(1,0);"
			"tisp_ccm_wdr_en(1);tisp_bcsh_wdr_en(1,0);tisp_gamma_wdr_en(1,0);tisp_mdns_wdr_en(1,0);"
			"tisp_lce_wdr_en(1,0);t41_dfg_wdr_en(1,0);w20=c7ff1000;tisp_adr_linear_switch(1,0);"
			"tisp_dpc_wdr_en(1,0);w20=c7ff1000;w20=c7ff1000;w20=c7ff1000;w20=c7ff1000;ipc;"
			"p0:tisp_s_wdr_en:654::wdr en is 0,top is 0x0\n";
		uint32_t g[] = { ((uint32_t *)(void *)top_bypass_global)[1], ((uint32_t *)(void *)deir_en_storage)[1],
			*(uint32_t *)(void *)(tisp_par_info_storage + 280), pos_value, pos_en & 0xff,
			((uint32_t *)(void *)global_wdr_en_storage)[1] };
		uint32_t w[] = { 0, 1, 0, 0, 1, 0 };

		bad |= check("B", want, g, w, 6);
	}

	/* case C: bayer code 25 (>= 20): stock prints "Not support this bayer" (0x6ca3c..0x6ca68), no 0x88 bayer write,
	 * deir_en unchanged */
	trace[0] = 0;
	tisp_s_wdr_en(0, 0, 25);
	if (!strstr(trace, "pc(0,1111,0,1,22);p2:[tisp_s_wdr_en 608] [[ tisp_s_wdr_en:608 ]] Not support this bayer!!!\nw88=")) {
		printf("C: no unsupported-bayer print: %s\n", trace);
		bad = 1;
	}
	if (strstr(trace, "w88=19;")) {
		printf("C: bayer 25 must not be written\n");
		bad = 1;
	}

	/* case D (openimp #2161): idle on read 100000 is still waited for without a warning; idle that never comes ends after
	 * 100001 reads with one warning, and the switch goes on with the 0x24 pulse */
	for (i = 0; i < 2; i++) {
		idle_at = i ? 0 : 100000; polls = 0; regs[0x24 / 4] = 0x10; trace[0] = 0;
		tisp_s_wdr_en(0, 0, 1);
		if (polls != (i ? 100001u : 100000u) || !strstr(trace, i ?
		    ";<4>t41: WDR switch: no ISP idle\nw24=14;w24=10;p0:" : ";w24=14;w24=10;p0:") || (!i && strstr(trace, "no ISP idle"))) {
			printf("D%d: idle poll, %u reads: %.120s\n", i, polls, trace);
			bad = 1;
		}
	}
	printf("t41_wdr_en_host: %s (#1137 tisp_s_wdr_en vs stock 0x6c850 traces A/B/C, #2161 bounded poll)\n", bad ? "FAIL" : "ok");
	return bad;
}
