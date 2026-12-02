/* AWB study 2026-12-02 (C2): host proof of the shared gray-world core driver/common/tx_isp_awb_grayworld.h and of the T31
 * adapter driver/t31/tx_isp_t31_awb_gwfb.h.
 *  1. leaf oracle: tx_isp_awb_gw_mean (+ tx_isp_awb_gw_ct) bit-exact against the T41 port t41_awb_grayworld_mode (itself
 *     checked against the vendor tx-isp-t41.ko by the T41 AWB oracles) on random grids, precisions, windows, refine on/off;
 *  2. CT leaf: tx_isp_awb_gw_ct bit-exact against t41_awb_ct_calculate;
 *  3. distance LUT: the generated table equals t41_awb_distance_lut_init (and, when T31_BIN is set, the bin's _ls_w_lut);
 *  4. T31 switch off: t31_awb_gwfb_apply(0, ...) leaves status, ratios, CT and the caller's buffers byte-identical on every
 *     replayed frame (random statistics, both detector states), and status != 1 frames are never changed in any mode;
 *  5. T31 switch on: a frame without white zone gets the gray-world estimate (status 0), mode 2 holds the last good one,
 *     a frame without any valid zone keeps the vendor result.
 * A mutation (window weight 4 -> 3 in the core) must be caught by part 1 (run by the Makefile target). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../driver/t41/tx_isp_t41_awb_gray.h"
#include "../driver/t31/tx_isp_t31_awb_gwfb.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { if (fails < 10) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } fails++; } } while (0)

static uint32_t rng = 0x1202u;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static uint32_t rr(uint32_t lo, uint32_t hi) { return lo + rnd() % (hi - lo + 1); }

static void put16(unsigned char *p, uint32_t v) { p[0] = v; p[1] = v >> 8; }
static void put32(unsigned char *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

static unsigned char P[0x1400], Sx[T41_AWB_STATE_BYTES] __attribute__((aligned(4)));
static unsigned int lut[514];

static void rising(uint32_t *ax, uint32_t start)
{
	uint32_t i;

	ax[0] = start;
	for (i = 1; i < 15; i++)
		ax[i] = ax[i - 1] + rr(1, 30);
}

int main(void)
{
	unsigned int ratios[4 * 225], ar[15], ab[15], mesh[225], sp[225], scr[225];
	unsigned int i, n, k;
	unsigned char lutb[1028];

	/* 3. LUT */
	if (t41_awb_distance_lut_init(lutb, sizeof(lutb))) { printf("FAIL: lut init\n"); return 1; }
	for (i = 0; i < 514; i++)
		lut[i] = lutb[2 * i] | lutb[2 * i + 1] << 8;
	CHECK(lut[0] == 256 && lut[513] == 6, "lut ends %u %u", lut[0], lut[513]);
	if (getenv("T31_BIN")) {
		FILE *f = fopen(getenv("T31_BIN"), "rb");
		unsigned int binlut[514];

		CHECK(f && !fseek(f, 0x18 + 0x203c, SEEK_SET) && fread(binlut, 4, 514, f) == 514, "read T31_BIN");
		if (f) fclose(f);
		CHECK(!memcmp(binlut, lut, sizeof(lut)), "T31 bin _ls_w_lut differs from the T41 formula");
	}

	/* 1 + 2: leaf vs T41 */
	for (n = 0; n < 20000; n++) {
		uint32_t rows = rr(1, 15), cols = rr(1, 15), cnt = rows * cols, prec = rr(6, 14), frac = rr(3, 12);
		uint32_t refine = rnd() & 1, sparse = rr(0, 9), t41o[2] = { 0, 0 }, t41f = 1, ct41, out[2] = { 0, 0 }, fl = 1, ct = 0, r41;
		struct tx_isp_awb_gw_cfg c;
		int rc;

		memset(P, 0, sizeof(P));
		memset(Sx, 0, sizeof(Sx));
		rising(ar, rr(80, 250));
		rising(ab, rr(80, 250));
		for (i = 0; i < 225; i++)
			mesh[i] = rr(0, 400) + (n & 1 ? 100 : 0);
		put16(P + 0xd60, 1); put16(P + 0xd62, 0); put16(P + 0xd64, refine);
		put16(P + 0xc6e, rows); put16(P + 0xc72, cols); put16(P + 0xcd2, prec); put16(P + 0xcd4, frac);
		for (i = 0; i < 15; i++) { put32(P + 0x38 + 4 * i, ar[i]); put32(P + 0x74 + 4 * i, ab[i]); }
		for (i = 0; i < 225; i++) put32(P + 0x870 + 4 * i, mesh[i]);
		memcpy(Sx + 0x3520, lutb, sizeof(lutb));
		for (i = 0; i < cnt; i++) {
			uint32_t inwin = rnd() % 3;

			ratios[i] = (inwin ? rr(ar[0], ar[14]) : rr(20, 600)) << frac | (rnd() & ((1u << frac) - 1));
			ratios[cnt + i] = (inwin ? rr(ab[0], ab[14]) : rr(20, 600)) << frac | (rnd() & ((1u << frac) - 1));
			sp[i] = sparse == 0 ? 0 : (rnd() % 10 < sparse ? rr(0, 15) : 0);
			P[0x1200 + i] = sp[i];
		}
		r41 = t41_awb_grayworld_mode(P, sizeof(P), Sx, sizeof(Sx), ratios, 4 * cnt, 0, t41o, &t41f);
		ct41 = t41_tmo_le32(P + 0x28);
		c.rows = rows; c.cols = cols; c.precision = prec; c.fraction = frac;
		c.win_r[0] = ar[0]; c.win_r[1] = ar[14]; c.win_b[0] = ab[0]; c.win_b[1] = ab[14];
		c.refine = refine; c.lut = lut;
		rc = tx_isp_awb_gw_mean(&c, ratios, ratios + cnt, sp, scr, out, &fl);
		if (rc == 1)
			ct = 5000;
		else
			CHECK(!tx_isp_awb_gw_ct(ar, ab, mesh, prec, frac, out[0], out[1], &ct), "ct leaf refused case %u", n);
		CHECK(r41 == 0 && rc >= 0, "case %u: rc t41 %u core %d", n, r41, rc);
		CHECK(out[0] == t41o[0] && out[1] == t41o[1] && fl == t41f && ct == ct41,
		      "case %u (rows %u cols %u prec %u frac %u refine %u): core %u/%u f%u ct%u vs t41 %u/%u f%u ct%u",
		      n, rows, cols, prec, frac, refine, out[0], out[1], fl, ct, t41o[0], t41o[1], t41f, ct41);
		/* 2: CT leaf alone at random points */
		{
			uint32_t x = rr(10, 700) << frac, y = rr(10, 700) << frac, a = 0, b = 0;

			CHECK(!t41_awb_ct_calculate(P, sizeof(P), x, y, &a) && !tx_isp_awb_gw_ct(ar, ab, mesh, prec, frac, x, y, &b) &&
			      a == b, "ct case %u: %u vs %u", n, b, a);
		}
	}
	printf("awb_grayworld_host: leaf = T41 on 20000 cases (%d fails)\n", fails);

	/* 4 + 5: T31 adapter */
	{
		static struct t31_awb_gwfb_ws ws, ws0;
		struct t31_awb_gwfb_stat st;
		struct t31_awb_gwfb_in in;
		unsigned int rgbg[450], pix[225], w[225], st_in, o[2], ct, mode;
		/* sc4336p-t31.bin day bank (tparams + 0x1168 / 0x11a4) */
		static const unsigned int rg_pos[15] = { 194, 209, 221, 233, 246, 256, 270, 282, 295, 307, 319, 331, 343, 356, 387 };
		static const unsigned int bg_pos[15] = { 166, 186, 200, 214, 228, 242, 256, 269, 283, 297, 311, 325, 339, 353, 381 };
		unsigned int changed_off = 0, frames = 0;

		for (i = 0; i < 225; i++) { mesh[i] = 150 + (i % 15) * 5 + (i / 15) * 3; w[i] = 1; }
		in.rgbg = rgbg; in.pix_cnt = pix; in.rg_pos = rg_pos; in.bg_pos = bg_pos; in.ct_mesh = mesh; in.wght = w;
		in.lut = lut; in.q = 10; in.refine = 1;
		memset(&st, 0, sizeof(st));
		for (n = 0; n < 5000; n++) {
			unsigned int before[4], buf_before[450];

			for (i = 0; i < 225; i++) {
				pix[i] = rnd() % 8 ? rr(1, 5000) : 0;
				rgbg[i] = pix[i] ? rr(100, 500) << 10 | (rnd() & 1023) : 0;
				rgbg[225 + i] = pix[i] ? rr(100, 500) << 10 | (rnd() & 1023) : 0;
			}
			st_in = rnd() & 1;
			o[0] = rr(150, 400); o[1] = rr(150, 400); ct = rr(2000, 9000);
			before[0] = st_in; before[1] = o[0]; before[2] = o[1]; before[3] = ct;
			memcpy(buf_before, rgbg, sizeof(rgbg));
			k = t31_awb_gwfb_apply(0, &in, &st_in, o, &ct, &st, &ws0);
			frames++;
			if (k || st_in != before[0] || o[0] != before[1] || o[1] != before[2] || ct != before[3] ||
			    memcmp(buf_before, rgbg, sizeof(rgbg)))
				changed_off++;
			/* status 0 frames: no mode changes anything */
			for (mode = 1; mode <= 3; mode++) {
				unsigned int s0 = 0, oo[2] = { o[0], o[1] }, cc = ct;

				CHECK(t31_awb_gwfb_apply(mode, &in, &s0, oo, &cc, NULL, &ws) == 0 && s0 == 0 && oo[0] == o[0] &&
				      oo[1] == o[1] && cc == ct, "status 0 changed in mode %u", mode);
			}
		}
		CHECK(changed_off == 0, "switch off changed %u of %u frames", changed_off, frames);
		CHECK(st.detect_fail > 0, "no detector-failure frame replayed");
		printf("awb_grayworld_host: T31 switch off: %u frames, %u changed (byte-identical), %u detector failures counted\n",
		       frames, changed_off, st.detect_fail);

		/* 5: a frame filled by one colour off the locus: ratios R/G 450, B/G 140 (axis units) */
		for (i = 0; i < 225; i++) { pix[i] = 1000; rgbg[i] = 450 << 10; rgbg[225 + i] = 140 << 10; }
		memset(&ws, 0, sizeof(ws));
		st_in = 1; o[0] = o[1] = 0x100; ct = 5000;
		k = t31_awb_gwfb_apply(1, &in, &st_in, o, &ct, &st, &ws);
		CHECK(k == 1 && st_in == 0 && o[0] == 450 && o[1] == 140, "gray world on a uniform frame: k %u st %u %u/%u", k, st_in, o[0], o[1]);
		/* mode 2: last good detection held */
		st_in = 0; o[0] = 300; o[1] = 250; ct = 4200;
		t31_awb_gwfb_apply(2, &in, &st_in, o, &ct, &st, &ws);
		st_in = 1; o[0] = o[1] = 0x100; ct = 5000;
		k = t31_awb_gwfb_apply(2, &in, &st_in, o, &ct, &st, &ws);
		CHECK(k == 1 && st_in == 0 && o[0] == 300 && o[1] == 250 && ct == 4200, "hold: k %u %u/%u ct %u", k, o[0], o[1], ct);
		/* no valid zone at all: mode 1 keeps the vendor result, mode 3 holds */
		for (i = 0; i < 225; i++) { pix[i] = 0; rgbg[i] = rgbg[225 + i] = 0; }
		st_in = 1; o[0] = o[1] = 0x100; ct = 5000;
		k = t31_awb_gwfb_apply(1, &in, &st_in, o, &ct, &st, &ws);
		CHECK(k == 0 && st_in == 1 && o[0] == 0x100 && ct == 5000, "empty frame mode 1 changed the vendor result");
		k = t31_awb_gwfb_apply(3, &in, &st_in, o, &ct, &st, &ws);
		CHECK(k == 1 && st_in == 0 && o[0] == 300 && ct == 4200, "empty frame mode 3 did not hold");
	}
	printf("awb_grayworld_host: %s (%d fails)\n", fails ? "FAIL" : "PASS", fails);
	return fails ? 1 : 0;
}
