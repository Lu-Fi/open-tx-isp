// SPDX-License-Identifier: MIT
/*
 * oimp_ae_plus on the Apical SoCs (T10 / T20 / T30, openimp #1188): driver/common/tx_isp_ae_speed_apical.h.
 *  1. ae_speed 0 returns every step unchanged (vendor law byte-identical), also with custom words set.
 *  2. Sets 1..3: a rise (step >= 0) is never changed; a fall is never weaker than the vendor step and never
 *     stronger than one stop per run (|step'| <= k x 2^15) unless the vendor step itself is; set 1 without
 *     clipped pixels is the vendor step; set 3 clamps its words.
 *  3. Closed loop: the Apical PI law of ae_calculate_exposure (acc += step, exposure = (step + acc) / k, as
 *     driver/t30/tx_isp_t30_recovered.c) on a clipping sensor model with a 2-frame exposure latency: after a
 *     +5 stop brightness rise sets 1 / 2 settle faster than the vendor, the rise after a -5 stop drop is
 *     unchanged, and the fall undershoots the target by no more than the vendor + 0.1 stop.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../driver/common/tx_isp_ae_speed_apical.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t rnd(void)
{
	static uint32_t s = 0x1188;
	s = s * 1103515245u + 12345u;
	return s >> 1;
}

/* histogram of a scene of 64 reflectances spread over 4 stops, brightness lum x 2^ev */
static double mkhist(uint32_t *h, double lum, double ev)
{
	double e = pow(2.0, ev), sum = 0;
	int i;

	memset(h, 0, 256 * sizeof(*h));
	for (i = 0; i < 64; i++) {
		double v = lum * e * pow(2.0, 4.0 * i / 63.0 - 2.0);
		int b = v >= 255.0 ? 255 : (int)v;
		h[b] += 1000;
	}
	for (i = 0; i < 256; i++)
		sum += (2.0 * i + 1) * h[i];
	return sum / (2.0 * 64000);
}

/* frames until |log2(mean / level)| < 0.15 for 10 frames; worst undershoot in stops */
static int loop(int mode, double lum0, double lum1, double *under)
{
	const int32_t k = 16;
	const double level = 60;
	struct tx_isp_ae_apical st;
	uint32_t h[256];
	int64_t acc = 0;
	int32_t expo = 0, pipe[3] = {0, 0, 0};
	double lum = lum0, m;
	int f, ok = 0, settled = -1;

	memset(&st, 0, sizeof(st));
	*under = 0;
	for (f = -400; f < 400; f++) {
		int32_t step, s2;

		if (f == 0)
			lum = lum1;
		m = mkhist(h, lum, pipe[0] / 65536.0);
		step = (int32_t)((log2(level) - log2(m < 0.5 ? 0.5 : m)) * 65536.0);
		s2 = tx_isp_ae_apical_step(f < 0 ? 0 : mode, 0, 0, step, h, 64000, k, &st);
		acc += s2;
		if (acc < 0)
			acc = 0;
		if (acc > (int64_t)k * (20 << 16))
			acc = (int64_t)k * (20 << 16);
		expo = (int32_t)((s2 + acc) / k);
		if (expo < 0)
			expo = 0;
		pipe[0] = pipe[1];
		pipe[1] = pipe[2];
		pipe[2] = expo;
		if (f >= 0) {
			double d = log2(m / level);

			if (d < -*under && lum1 > lum0)
				*under = -d;
			ok = fabs(d) < 0.15 ? ok + 1 : 0;
			if (ok == 10 && settled < 0)
				settled = f - 9;
		}
	}
	return settled;
}

int main(void)
{
	struct tx_isp_ae_apical st;
	uint32_t h[256];
	int i, mode;

	/* 1. ae_speed 0 = vendor */
	memset(&st, 0, sizeof(st));
	for (i = 0; i < 200000; i++) {
		int32_t step = (int32_t)rnd() - (int32_t)(rnd() & 0x7fffffff);
		int j;

		for (j = 0; j < 256; j++)
			h[j] = rnd() & 0xfff;
		CHECK(tx_isp_ae_apical_step(0, rnd() & 0xfff, rnd() & 0xffff, step, h, 1 + (rnd() & 0xfffff),
					    (int32_t)(rnd() & 0xff), &st) == step, "mode 0 changed the step");
	}
	CHECK(st.runs == 0 && st.boosted == 0, "mode 0 touched the state");

	/* 2. bounds of sets 1..3 */
	for (mode = 1; mode <= 3; mode++) {
		for (i = 0; i < 200000; i++) {
			int32_t step = -(int32_t)(rnd() & 0x3fffff), k = 1 + (int32_t)(rnd() & 0x3f), s;
			int64_t floor = -((int64_t)k << 15);
			uint32_t tot = 0;
			int j;

			for (j = 0; j < 256; j++)
				tot += (h[j] = rnd() & 0xff);
			s = tx_isp_ae_apical_step(mode, rnd() & 0xfff, rnd() & 0xffff, step, h, tot, k, &st);
			CHECK(s <= step, "mode %d: fall weaker than vendor (%d > %d)", mode, s, step);
			CHECK(s >= (step < floor ? step : floor), "mode %d: fall beyond one stop (%d, k %d)", mode, s, k);
			step = (int32_t)(rnd() & 0x3fffff);
			CHECK(tx_isp_ae_apical_step(mode, 0, 0, step, h, tot, k, &st) == step, "mode %d: rise changed", mode);
		}
	}
	memset(h, 0, sizeof(h));
	h[100] = 1000;
	CHECK(tx_isp_ae_apical_step(1, 0, 0, -20000, h, 1000, 16, &st) == -20000, "set 1 without clipping changed");
	CHECK(tx_isp_ae_apical_step(2, 0, 0, -20000, h, 1000, 16, &st) == -40000, "set 2 base 2.0");
	CHECK(tx_isp_ae_apical_step(3, 100, 0, -20000, h, 1000, 16, &st) == -20000, "set 3 base below 256 not clamped");
	CHECK(tx_isp_ae_apical_step(3, 9999, 0, -20000, h, 1000, 64, &st) == -160000, "set 3 base above 2048 not clamped");
	h[255] = 1000;
	h[100] = 0;
	CHECK(tx_isp_ae_apical_step(1, 0, 0, -20000, h, 1000, 64, &st) == -60000, "set 1 full clip = 3.0");
	CHECK(tx_isp_ae_apical_step(1, 0, 0, -400000, h, 1000, 16, &st) == -(16 << 15), "one-stop clamp");
	CHECK(tx_isp_ae_apical_step(1, 0, 0, -900000, h, 1000, 16, &st) == -900000, "vendor step reduced");

	/* 3. closed loop */
	{
		double u0, u1, u2, r0, r1, r2;
		int f0 = loop(0, 0.25, 8, &u0), f1 = loop(1, 0.25, 8, &u1), f2 = loop(2, 0.25, 8, &u2);
		int g0 = loop(0, 8, 0.25, &r0), g1 = loop(1, 8, 0.25, &r1), g2 = loop(2, 8, 0.25, &r2);

		printf("ae_speed_apical: +5 stops settle vendor %d, set1 %d, set2 %d frames; undershoot %.2f / %.2f / %.2f stop; -5 stops %d / %d / %d\n",
		       f0, f1, f2, u0, u1, u2, g0, g1, g2);
		CHECK(f0 > 0 && f1 > 0 && f2 > 0, "did not settle");
		CHECK(f1 < f0 && f2 < f1, "sets not faster (%d %d %d)", f0, f1, f2);
		CHECK(u1 <= u0 + 0.1 && u2 <= u0 + 0.1, "undershoot grew");
		CHECK(g1 == g0, "rise changed by set 1 (%d vs %d)", g1, g0);
		(void)g2;
	}
	if (fails) {
		printf("ae_speed_apical_host: %d FAIL\n", fails);
		return 1;
	}
	printf("ae_speed_apical_host: OK\n");
	return 0;
}
