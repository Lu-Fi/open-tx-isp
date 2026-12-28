/* oimp_gamma_plus (openimp #1163): driver/common/tx_isp_gamma_plus.h against the T41 functions
 * t41_gamma_strength / t41_gamma_curve (driver/t41/tx_isp_t41_gamma.h, themselves proven against the stock
 * tisp_gamma_interp_by_ev / tisp_gamma_strength_transform by the 10 000-case OEM oracle), plus the default
 * identity (all strengths 255 -> no write, vendor LUT pointer) and the adapter rules (fixed curve, bad params). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../driver/t41/tx_isp_t41_gamma.h"
#include "../../driver/common/tx_isp_gamma_plus.h"

static uint32_t rs = 0x1163u;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { if (fails++ < 10) { printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

static void put32(unsigned char *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void put16(unsigned char *p, uint32_t v) { p[0] = v; p[1] = v >> 8; }

static void mk_knots(unsigned int *k, int mode)
{
	unsigned int i, v = rnd() % 200;
	for (i = 0; i < 10; ++i) {
		unsigned int step = mode == 0 ? 1 + rnd() % 30 : mode == 1 ? 1 + rnd() % 100000 : 1 + rnd() % 400000000u;
		v += step;
		k[i] = v;
	}
	if (mode == 3 && (rnd() & 1))	/* invalid order */
		k[1 + rnd() % 9] = k[0];
}

int main(void)
{
	unsigned char blk[T41_GAMMA_PARAM_BYTES];
	unsigned int k[10], s[10], i, n, cases = 0;
	unsigned short c16[129], o41[129], oup[129];
	unsigned int c32[129];

	/* 1) strength: 12 000 random cases incl. exact knots, wrap-range EVs, invalid knot order */
	for (n = 0; n < 12000; ++n) {
		unsigned int ev, hi = (n % 17) == 0, a, b; int ra, rb;
		memset(blk, 0, sizeof(blk));
		mk_knots(k, n % 4);
		for (i = 0; i < 10; ++i) {
			s[i] = rnd() & 0xff;
			put32(blk + 0x104 + i * 4, k[i]);
			blk[0x22e + i] = s[i];
		}
		switch (n % 5) {
		case 0: ev = k[rnd() % 10]; break;
		case 1: ev = k[rnd() % 10] + (rnd() % 3) - 1; break;
		case 2: ev = rnd(); break;
		default: ev = rnd() % (k[9] + 1000); break;
		}
		a = b = 0xdeadbeef;
		ra = t41_gamma_strength(blk, sizeof(blk), ev, hi, &a);
		rb = tx_isp_gamma_plus_strength(k, s, ev, hi, &b);
		for (i = 1; i < 10 && k[i] > k[i - 1]; ++i) ;
		if (i < 10) {	/* knots that do not rise: T41 stock uses them as they are (openimp #1906), the common core refuses them */
			CHECK(!ra && rb == -1 && b == 0xdeadbeef, "bad knots n=%u ret %d/%d", n, ra, rb);
			continue;
		}
		CHECK(ra == rb && a == b, "strength n=%u ev=%u ret %d/%d val %u/%u", n, ev, ra, rb, a, b);
		cases++;
	}
	/* strengths above 255 are refused by the core (T41 stores bytes: cannot happen there) */
	mk_knots(k, 1); for (i = 0; i < 10; ++i) s[i] = 255; s[4] = 256;
	{ unsigned int v = 7; CHECK(tx_isp_gamma_plus_strength(k, s, 100, 0, &v) == -1 && v == 7, "str>255 accepted"); }

	/* 2) curve: 10 000 random curves x strengths, 16- and 32-bit LUT input */
	for (n = 0; n < 10000; ++n) {
		unsigned int st = (n % 7) == 0 ? 255 : (n % 11) == 0 ? 0 : rnd() & 0xff, v = rnd() % 64; int ra, rb, rc;
		memset(blk, 0, sizeof(blk));
		for (i = 0; i < 129; ++i) {
			v += rnd() % 64; if (v > 4095) v = 4095;
			if ((n % 97) == 0 && i == 50) v = 4096 + rnd() % 100;	/* invalid sample */
			c16[i] = v; c32[i] = v;
			if (i < 128) put16(blk + 0x12c + i * 2, v);
			if (v > 4095) v = 4095;
		}
		memset(o41, 0xa5, sizeof(o41)); memset(oup, 0x5a, sizeof(oup));
		ra = t41_gamma_curve(blk, sizeof(blk), st, o41);
		rb = tx_isp_gamma_plus_curve(c16, 0, st, oup);
		/* a sample above 12 bits: T41 stock takes it as it is (openimp #1906), the common core refuses it */
		if ((n % 97) == 0) {
			CHECK(!ra && rb == -1 && tx_isp_gamma_plus_curve(c32, 1, st, oup) == -1, "invalid sample n=%u", n);
			continue;
		}
		CHECK(ra == rb && (ra || !memcmp(o41, oup, sizeof(o41))), "curve16 n=%u st=%u", n, st);
		memset(oup, 0x5a, sizeof(oup));
		rc = tx_isp_gamma_plus_curve(c32, 1, st, oup);
		CHECK(ra == rc && (ra || !memcmp(o41, oup, sizeof(o41))), "curve32 n=%u st=%u", n, st);
		/* strength 255 = the calibration curve (points 0..127) */
		if (!ra && st == 255)
			CHECK(!memcmp(oup, c16, 128 * 2), "255 not identity n=%u", n);
		cases++;
	}

	/* 3) default identity: all strengths 255 -> never a write, writer gets NULL (= vendor LUT) */
	{
		struct tx_isp_gamma_plus st; unsigned int kk[10] = TX_ISP_GAMMA_PLUS_KNOT_INIT, ss[10] = TX_ISP_GAMMA_PLUS_STR_INIT;
		memset(&st, 0, sizeof(st));
		for (n = 0; n < 5000; ++n)
			CHECK(!tx_isp_gamma_plus_ev(&st, kk, ss, rnd(), rnd() & 3), "default asked for a write");
		CHECK(st.updates == 0 && st.set == 0, "default touched state");
		CHECK(!tx_isp_gamma_plus_lut(&st, c16, 0, 1, oup), "default LUT not vendor");
		/* on -> strength below 255 at high EV, back to 255 -> exactly one rewrite to the vendor LUT */
		ss[9] = 100; ss[8] = 200;
		CHECK(!tx_isp_gamma_plus_ev(&st, kk, ss, 10 << 10, 0), "low EV wrote");
		CHECK(tx_isp_gamma_plus_ev(&st, kk, ss, 90000u << 10, 0) && st.cur == 100, "high EV no write (cur %u)", st.cur);
		CHECK(!tx_isp_gamma_plus_ev(&st, kk, ss, 90001u << 10, 0), "same strength wrote");
		CHECK(tx_isp_gamma_plus_lut(&st, c16, 0, 1, oup) == oup, "active LUT not transformed");
		CHECK(!tx_isp_gamma_plus_lut(&st, c16, 0, 0, oup), "WDR LUT transformed");
		CHECK(tx_isp_gamma_plus_ev(&st, kk, ss, 10000u << 10, 0) && st.cur == 255, "back to 255 no write");
		CHECK(!tx_isp_gamma_plus_lut(&st, c16, 0, 1, oup), "255 LUT not vendor");
		ss[8] = ss[9] = 255;
		st.cur = 120;	/* switching off while active: one rewrite to the vendor LUT */
		CHECK(tx_isp_gamma_plus_ev(&st, kk, ss, 90000u << 10, 0) && st.cur == 255, "off no rewrite");
		CHECK(!tx_isp_gamma_plus_ev(&st, kk, ss, 95000u << 10, 0), "off rewrote twice");
		/* aux word = EV high bits (vendor ADR / defog form) */
		ss[9] = 10;
		CHECK(tx_isp_gamma_plus_ev(&st, kk, ss, 0, 1) && st.ev == (1u << 22) && st.cur == 10, "aux EV");
		/* fixed user curve: law stands down, writer gets the vendor (user) LUT */
		tx_isp_gamma_plus_fix(&st);
		CHECK(!tx_isp_gamma_plus_lut(&st, c16, 0, 1, oup), "fixed LUT transformed");
		CHECK(!tx_isp_gamma_plus_ev(&st, kk, ss, 99999u << 10, 0), "fixed wrote");
		st.fixed = 0;
		CHECK(tx_isp_gamma_plus_ev(&st, kk, ss, 99999u << 10, 0) && st.cur == 10, "resume after fixed");
		/* invalid knots: no change, counted */
		kk[3] = kk[2];
		{ unsigned int b = st.bad, c = st.cur;
		  CHECK(!tx_isp_gamma_plus_ev(&st, kk, ss, 1, 0) && st.bad == b + 1 && st.cur == c, "bad knots"); }
	}
	/* openimp #1163: user curve written while the law never ran (default strengths): nothing visible changes, the LUT
	 * stays the user curve, the all-255 law still writes nothing */
	{
		struct tx_isp_gamma_plus st0;
		unsigned int kk[10], sd[10];
		for (i = 0; i < 10; ++i) { kk[i] = 1000u * (i + 1); sd[i] = 255; }
		memset(&st0, 0, sizeof(st0));
		for (i = 0; i < 129; ++i) c16[i] = (unsigned short)(i * 31);
		CHECK(!tx_isp_gamma_plus_lut(&st0, c16, 0, 1, oup), "never-run LUT before fix");
		tx_isp_gamma_plus_fix(&st0);
		CHECK(!tx_isp_gamma_plus_lut(&st0, c16, 0, 1, oup), "never-run LUT after fix");
		CHECK(!tx_isp_gamma_plus_ev(&st0, kk, sd, 5000u << 10, 0), "never-run ev wrote after fix");
		CHECK(st0.fixed == 1 && st0.cur == 255 && st0.stops == 1, "never-run fix state");
		tx_isp_gamma_plus_fix(&st0);
		CHECK(st0.stops == 1, "stop counted twice");
	}
	printf("gamma_plus_oracle: %u cases, %d mismatches: %s\n", cases, fails, fails ? "FAIL" : "PASS");
	return fails != 0;
}
