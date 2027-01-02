/*
 * openimp #1163: gamma_ev_toe (tx_isp_gamma_plus_lut_toe).  toe 0 = the T41 law; a toe keeps every point from the toe
 * on, rises, and takes amplification only from the dark tones.  Noise model: what a linear scatter of +-d round a tone
 * becomes behind the curve.  The curve is a plain power law with the slope limit usual for these sensors.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_gamma_plus.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
static double at(const unsigned short *l, double x) { int i = (int)(x * 128); double f = x * 128 - i;
	if (i > 127) { i = 127; f = 1; }
	return (l[i] + (l[i + 1] - l[i]) * f) / 16; }

int main(void)
{
	unsigned short c[129], a[129], b[129];
	struct tx_isp_gamma_plus st;
	unsigned i, s, toe;
	double nv, nt, n4;

	for (i = 0; i < 129; i++) { double x = i / 128., p = 4095 * pow(x, 0.5), q = x * 128 * 144; c[i] = (unsigned short)(p < q ? p : q); }
	memset(&st, 0, sizeof(st)); st.set = 1;
	for (s = 0; s < 256; s++) {
		const unsigned short *x, *y;

		st.cur = s;
		x = tx_isp_gamma_plus_lut(&st, c, 0, 1, a); y = tx_isp_gamma_plus_lut_toe(&st, c, 0, 1, 0, b);
		CHECK(!x == !y && (!x || !memcmp(a, b, sizeof(a))), "toe 0 differs from the T41 law at strength %u", s);
		for (toe = 1; toe <= 128; toe++) {
			y = tx_isp_gamma_plus_lut_toe(&st, c, 0, 1, toe, b);
			CHECK(!(s == 255 && y), "strength 255 must be the vendor curve");
			if (!y) continue;
			for (i = 0; i < 129; i++) {
				CHECK(i < toe || b[i] == c[i], "toe %u strength %u point %u moved", toe, s, i);
				CHECK(!i || b[i] >= b[i - 1], "toe %u strength %u falls at %u", toe, s, i);
			}
		}
	}
	st.cur = 128; st.fixed = 1; CHECK(!tx_isp_gamma_plus_lut_toe(&st, c, 0, 1, 24, b), "a user curve stays"); st.fixed = 0;
	CHECK(!tx_isp_gamma_plus_lut_toe(&st, c, 0, 0, 24, b), "the WDR curve stays");
	CHECK(!tx_isp_gamma_plus_lut_toe(&st, c, 0, 1, 129, b), "toe out of range");
	tx_isp_gamma_plus_lut(&st, c, 0, 1, a); CHECK(tx_isp_gamma_plus_lut_toe(&st, c, 0, 1, 24, b) != 0, "toe 24 refused");
	nv = at(c, .06) - at(c, .0); nt = at(b, .06) - at(b, .0); n4 = at(c, .33) - at(a, .33);
	CHECK(nt < .85 * nv, "dark tones: swing %.1f -> %.1f", nv, nt);
	CHECK(n4 > 10 && fabs(at(c, .33) - at(b, .33)) < .01, "mid tone: T41 law %.1f darker, toe %.2f", n4, at(c, .33) - at(b, .33));
	printf("t31_gamma_toe_1163: %s (dark swing %.1f -> %.1f, mid tone T41 law -%.0f, toe 0)\n", fails ? "FAIL" : "PASS", nv, nt, n4);
	return fails != 0;
}
