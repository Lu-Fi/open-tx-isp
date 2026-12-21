/* openimp #1582 / #1649: the T33 Plus hooks must work on the data the LIVE AWB frame has (the flat zone records of
 * the statistics bank, t33_awbL_long), not on the parked T32 zone tables that nothing fills on T33.
 *  - t33_awb_dn_vis: the figure of a bank equals the common core on the same zone sums (white quads, sel 2 all quads),
 *    a torn bank (closing tag) and an oversized grid leave the figure alone, zones are valid at all;
 *  - t33_awbL_sat_weight_wb (awb_sat_weight 3 / 4): equals the T32 rule t32_awb_sat_weight_wb on the loaded tables;
 *    with unit gains and small sums it equals the vendor tisp_t33_awb_sat_weight; t33_awbL_sat_wb selects it in
 *    t33_awbL_long's place (0 = vendor). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
#define TX_ISP_T33 1
unsigned int dn_vis;	/* the driver's switch (module parameter); the block below owns the rest */
#define module_param(a, b, c)
#define module_param_named(a, b, c, d)
#define MODULE_PARM_DESC(a, b)
#include "tx_isp_t32_awblong.h"	/* -I driver/t32 */
#include "tx_isp_t33_awbalg.h"
#include "tx_isp_t32_dn_vis.h"
#undef TX_ISP_DN_VIS_MODULE
static struct tx_isp_dn_vis_cfg cfg = { 0, 4, 250, 0, 0 };
static struct tx_isp_dn_vis got;
static unsigned int got_th;
void tx_isp_dn_vis_mod_frame(const unsigned int *r, const unsigned int *g, const unsigned int *b,
			     const unsigned int *pix, unsigned int pix_th, unsigned int n)
{
	struct tx_isp_dn_vis_cfg c = cfg;

	got_th = pix_th;
	if (c.min_pix < pix_th)
		c.min_pix = pix_th;
	tx_isp_dn_vis_frame(&got, &c, r, g, b, pix, n);
}

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)

static u32 rnd_s = 12345;
static u32 rnd(void) { rnd_s = rnd_s * 1664525U + 1013904223U; return rnd_s >> 8; }

static void put32(u8 *p, u32 v) { memcpy(p, &v, 4); }
static void put16(u8 *p, u32 v) { u16 x = (u16)v; memcpy(p, &x, 2); }

/* one bank: zone means around mean (per quad), colour spread on request */
static void bank_fill(u8 *bank, u32 rows, u32 cols, u32 mean, int colour, u32 scale)
{
	u32 r, c;

	memset(bank, 0, 29696);
	put16(bank, 0x1234);
	put16(bank + t33_awb_tag_off(rows, cols), 0x1234);
	for (r = 0; r < rows; r++)
		for (c = 0; c < cols; c++) {
			u8 *p = bank + T33_STAT_HEAD + r * t33_awb_row_bytes(cols) + c * T33_AWB_ZONE_BYTES;
			u32 n = 200 + rnd() % 200, wn = n / 2 + rnd() % 50, g = mean + rnd() % 8;
			u32 rr = colour ? g * (60 + rnd() % 100) / 100 : g * 3 / 4, bb = colour ? g * (30 + rnd() % 120) / 100 : g / 2;

			put32(p, rr * n * scale); put32(p + 4, g * n * scale); put32(p + 8, bb * n * scale);
			put32(p + 12, (g * 3 / 4) * wn * scale); put32(p + 16, g * wn * scale); put32(p + 20, (g / 2) * wn * scale);
			put16(p + 24, n); put16(p + 26, wn);
		}
}

static u32 h_rd(u32 reg) { (void)reg; return 1; }	/* 0x1608c: bank 1 */
static const struct t33_awbL_ops ops = { h_rd, NULL, NULL, NULL, NULL, NULL };

int main(void)
{
	static u8 banks[4 * 29696];
	static struct t32_awb_par par;
	static u32 r[1024], g[1024], b[1024], n[1024], wv[1024], wref[1024], wt[2];
	struct t32_awb_state *st = calloc(1, sizeof(*st));
	struct t32_awb a = { 0 };
	struct tx_isp_dn_vis ref;
	struct t33_awb_zone zn;
	u8 *bank = banks + 29696;
	u32 rows, cols, i, k, sel, mode, same = 0, diff = 0;

	a.par = &par;
	a.st = st;
	for (k = 0; k < 40; k++) {
		rows = 1 + rnd() % 32;
		cols = 1 + rnd() % 32;
		par.zones_h = (u16)rows;
		par.zones_w = (u16)cols;
		par.sat_thr = 0; par.lg_dim_a = 40; par.lg_dim_b = 20;	/* threshold 50 quads, the banks have 100 or more */
		bank_fill(bank, rows, cols, 20 + rnd() % 150, k & 1, 1);
		for (sel = 1; sel <= 2; sel++) {
			memset(r, 0, sizeof(r)); memset(g, 0, sizeof(g)); memset(b, 0, sizeof(b)); memset(n, 0, sizeof(n));
			for (i = 0; i < rows * cols; i++) {
				u32 z = (i / cols) * 32 + i % cols;

				t33_awb_zone_get(bank, cols, i / cols, i % cols, &zn);
				r[z] = sel == 2 ? zn.r : zn.wr; g[z] = sel == 2 ? zn.g : zn.wg;
				b[z] = sel == 2 ? zn.b : zn.wb; n[z] = sel == 2 ? zn.n : zn.wn;
			}
			memset(&ref, 0, sizeof(ref));
			memset(&got, 0, sizeof(got));
			tx_isp_dn_vis_frame(&ref, &cfg, r, g, b, n, rows * 32);
			t33_awb_dn_vis(&a, bank, sel);
			CHECK(!memcmp(&ref, &got, sizeof(ref)), "t33_awb_dn_vis == core on the bank's zone sums");
			CHECK(got.zones == rows * cols && got.frames == 1 && !got.empty, "every lit zone is valid (the parked tables gave 0)");
			if (sel == 2 && (k & 1))
				CHECK(got.figure > 50, "coloured zones give a figure (all quads)");
			if (sel == 1)
				CHECK(got.figure < 30, "white quads of one colour: small figure");
		}
		/* the parked tables alone (what t32_awb_dn_vis read on T33 before): no zone when nothing filled them */
		if (k == 0) {
			struct t32_awb_state *z0 = calloc(1, sizeof(*z0));
			struct t32_awb a0 = { 0 };

			a0.par = &par; a0.st = z0;
			memset(&got, 0, sizeof(got));
			t32_awb_dn_vis(&a0);
			CHECK(got.zones == 0 && got.empty == 1, "parked tables: empty frame (the #1582 defect)");
			free(z0);
		}
		/* torn bank: skipped */
		memset(&got, 0, sizeof(got));
		put16(bank + t33_awb_tag_off(rows, cols), 0x4321);
		t33_awb_dn_vis(&a, bank, 1);
		CHECK(got.frames == 0, "torn bank skipped");
		put16(bank + t33_awb_tag_off(rows, cols), 0x1234);
		/* grid shrink: stale columns must not count */
		if (cols > 1) {
			par.zones_w = (u16)(cols - 1);
			bank_fill(bank, rows, cols - 1, 100, 0, 1);
			memset(&got, 0, sizeof(got));
			t33_awb_dn_vis(&a, bank, 1);
			CHECK(got.zones == rows * (cols - 1), "smaller grid: no stale zone");
			par.zones_w = (u16)cols;
		}

		/* awb_sat_weight 3 / 4 */
		bank_fill(bank, rows, cols, 20 + rnd() % 150, 1, 1 + rnd() % 300);
		par.sat_thr = rnd() % 300;
		par.fp_shift = (u16)(10 + rnd() % 6);
		for (mode = 1; mode <= 2; mode++) {
			u32 gain[2];

			gain[0] = 256 + rnd() % 900;
			gain[1] = 256 + rnd() % 900;
			par.sat_mode = (u16)mode;
			t33_awb_load(st, bank, rows, cols);
			memset(wref, 0, sizeof(wref)); memset(wv, 0, sizeof(wv));
			t32_awb_sat_weight_wb(&par, st->g0_n_r, st->g0_den, st->g0_n_b, st->g0_w, wref, gain[0], gain[1]);
			t33_awbL_sat_weight_wb(&ops, par.raw, banks, (u8 *)wv, gain);
			for (i = 0; i < rows * cols; i++) {
				u32 z = (i / cols) * 32 + i % cols;

				if (wv[z] != wref[z]) {
					diff++;
					break;
				}
			}
			same++;
			/* unit gains, small sums (no 32 bit wrap): the vendor function */
			bank_fill(bank, rows, cols, 20 + rnd() % 60, 1, 1);
			gain[0] = gain[1] = 256;
			wt[0] = wt[1] = 1U << (par.fp_shift & 31);
			memset(wref, 0, sizeof(wref)); memset(wv, 0, sizeof(wv));
			t33_awbL_sat_weight(&ops, par.raw, banks, (u8 *)wref, wt);
			t33_awbL_sat_weight_wb(&ops, par.raw, banks, (u8 *)wv, gain);
			CHECK(!memcmp(wref, wv, sizeof(wv)), "unit gains: the vendor weights");
		}
	}
	/* dark frame: a few noise quads per zone (cv2005: 6 / 29 such zones gave figure 320 / 824 with the lamps off) */
	par.zones_h = par.zones_w = 15; par.sat_thr = 25; par.lg_dim_a = 64; par.lg_dim_b = 36;
	memset(bank, 0, 29696);
	for (i = 0; i < 225; i += 7) {
		u8 *p = bank + T33_STAT_HEAD + (i / 15) * t33_awb_row_bytes(15) + (i % 15) * T33_AWB_ZONE_BYTES;
		u32 q = 1 + rnd() % 143;

		put32(p, (5 + rnd() % 60) * q); put32(p + 4, 20 * q); put32(p + 8, (5 + rnd() % 60) * q);
		put32(p + 12, (5 + rnd() % 60) * q); put32(p + 16, 20 * q); put32(p + 20, (5 + rnd() % 60) * q);
		put16(p + 24, q); put16(p + 26, q);
	}
	for (sel = 1; sel <= 2; sel++) {
		memset(&got, 0, sizeof(got));
		t33_awb_dn_vis(&a, bank, sel);
		CHECK(got_th == 144 && got.zones == 0 && got.empty == 1 && got.figure == 0, "dark frame: noise quads are no zone");
	}
	par.sat_thr = 300;
	t33_awb_dn_vis(&a, bank, 1);
	CHECK(got_th == 300, "the vendor zone threshold when it is the larger one");
	CHECK(!diff, "t33_awbL_sat_weight_wb == t32_awb_sat_weight_wb");
	CHECK(t33_awbL_sat_wb[0] == 0 && t33_awbL_sat_wb[1] == 0, "t33_awbL_sat_wb defaults to the vendor path");
	/* a neutral grey under warm light: RAW weighting scores it as colour, the balanced one as neutral */
	{
		u32 gain[2] = { 512, 768 }, wraw, wwb;	/* R/G 0.5, B/G 0.333 raw */

		par.zones_h = par.zones_w = 1; par.sat_thr = 0; par.fp_shift = 10; par.sat_mode = 1;
		memset(bank, 0, 29696);
		put32(bank + 8 + 12, 500 * 100); put32(bank + 8 + 16, 1000 * 100); put32(bank + 8 + 20, 333 * 100);
		put16(bank + 8 + 26, 100);
		wt[0] = wt[1] = 1024;
		t33_awbL_sat_weight(&ops, par.raw, banks, (u8 *)&wraw, wt);
		t33_awbL_sat_weight_wb(&ops, par.raw, banks, (u8 *)&wwb, gain);
		CHECK(wraw < 400 && wwb > 1000, "grey under warm light: RAW weight low, balanced weight ~1.0");
		printf("t33_plus_live_1582_host: grey zone weight RAW %u, white-balanced %u (1024 = neutral)\n", wraw, wwb);
	}
	printf("t33_plus_live_1582_host: %s (%d fails, %u sat cases)\n", fails ? "FAIL" : "PASS", fails, same);
	free(st);
	return fails ? 1 : 0;
}
