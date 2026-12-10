/* oimp_gamma_plus on T10 / T20 / T30 (openimp #1337): driver/common/tx_isp_gamma_plus_apical.h.  Default identity (all
 * strengths 255: no rewrite, NULL = vendor table), EV mapping of the linear exposure, the transformed curve against an
 * independent model of the T41 blend, linear-mode / length / range / fixed-curve rules. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_gamma_plus_apical.h"

static uint32_t rs = 0x1337u;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { if (fails++ < 10) { printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

int main(void)
{
	static const unsigned int knot[10] = TX_ISP_GAMMA_PLUS_KNOT_INIT;
	unsigned int def[10] = TX_ISP_GAMMA_PLUS_STR_INIT, str[10], n, i;
	unsigned short lut[129], buf[129];
	struct tx_isp_gamma_plus st;

	/* 1) default: never a rewrite, never a replacement table */
	memset(&st, 0, sizeof(st));
	for (n = 0; n < 5000; ++n) {
		unsigned int ev = rnd() >> (rnd() % 32);

		CHECK(!tx_isp_gamma_plus_apical_ev(&st, knot, def, ev), "default asked for a rewrite ev=%u", ev);
		for (i = 0; i < 129; ++i)
			lut[i] = rnd() & 0xfff;
		CHECK(!tx_isp_gamma_plus_apical_lut(&st, lut, 129, 0, buf), "default replaced the table");
	}
	CHECK(st.updates == 0 && !st.set, "default touched the state");

	/* 2) EV mapping: the state sees the linear exposure back, over the full 32 bit range */
	for (i = 0; i < 10; ++i)
		str[i] = i * 28;
	for (n = 0; n < 5000; ++n) {
		unsigned int ev = n < 64 ? n : rnd() >> (rnd() % 32);

		memset(&st, 0, sizeof(st));
		tx_isp_gamma_plus_apical_ev(&st, knot, str, ev);
		CHECK(st.ev == ev, "ev %u -> %u", ev, st.ev);
	}

	/* 3) transformed curve against the T41 blend written out independently */
	for (n = 0; n < 3000; ++n) {
		unsigned int s = n < 256 ? n : rnd() % 256, sp = s + (s >> 7);

		memset(&st, 0, sizeof(st));
		st.set = 1;
		st.cur = s;
		for (i = 0; i < 129; ++i)
			lut[i] = rnd() & 0xfff;
		const unsigned short *o = tx_isp_gamma_plus_apical_lut(&st, lut, 129, 0, buf);

		if (s >= 255) {
			CHECK(!o, "strength %u replaced the table", s);
			continue;
		}
		CHECK(o == buf, "strength %u: no table", s);
		for (i = 0; o && i < 128; ++i) {
			unsigned int want = (lut[i] * sp + i * 32U * (256 - sp) + 128U) >> 8;

			CHECK(o[i] == want, "s=%u i=%u %u != %u", s, i, o[i], want);
		}
		CHECK(!o || o[128] == 4095, "last point %u", o ? o[128] : 0);
		if (o && s == 0)
			for (i = 0; i < 128; ++i)
				CHECK(o[i] == (i * 32U * 256U + 128U) >> 8, "linear ramp i=%u", i);
	}

	/* 4) rules: WDR mode, length, range, fixed curve, rewrite only on a change */
	memset(&st, 0, sizeof(st));
	st.set = 1;
	st.cur = 100;
	for (i = 0; i < 129; ++i)
		lut[i] = i * 31;
	CHECK(tx_isp_gamma_plus_apical_lut(&st, lut, 129, 0, buf) == buf, "linear mode must transform");
	for (i = 1; i < 4; ++i)
		CHECK(!tx_isp_gamma_plus_apical_lut(&st, lut, 129, i, buf), "WDR mode %u transformed", i);
	CHECK(!tx_isp_gamma_plus_apical_lut(&st, lut, 128, 0, buf), "length 128 transformed");
	CHECK(!tx_isp_gamma_plus_apical_lut(&st, 0, 129, 0, buf), "NULL table transformed");
	lut[5] = 4096;
	CHECK(!tx_isp_gamma_plus_apical_lut(&st, lut, 129, 0, buf), "out of range point transformed");
	lut[5] = 155;
	memset(&st, 0, sizeof(st));
	CHECK(tx_isp_gamma_plus_apical_ev(&st, knot, str, 1000000) == 1, "first change must rewrite");
	CHECK(tx_isp_gamma_plus_apical_ev(&st, knot, str, 1000000) == 0, "same strength rewrote again");
	tx_isp_gamma_plus_fix(&st);
	CHECK(tx_isp_gamma_plus_apical_ev(&st, knot, str, 50) == 0, "fixed curve still rewrote");
	CHECK(!tx_isp_gamma_plus_apical_lut(&st, lut, 129, 0, buf), "fixed curve transformed");
	st.fixed = 0;
	CHECK(tx_isp_gamma_plus_apical_ev(&st, knot, str, 50) == 1, "resume did not rewrite");

	if (fails) {
		printf("gamma_plus_apical_host: %d FAIL\n", fails);
		return 1;
	}
	printf("gamma_plus_apical_host: PASS\n");
	return 0;
}
