/* openimp #1161: oimp_flicker_plus of the T40 (driver/t40/tx_isp_t40_band.h) on synthetic rows: a rolling shutter under mains
 * light (depth, integration time, camera clock off by some ppm), and scenes without flicker that must change nothing. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include BAND_H

enum { PLAIN, STANDING, WALK, BLINDS, SUN, TV, STEP, CURTAIN };
struct res { double seen; uint32_t pick, open, found, picks; double shrt; uint32_t bandruns; };

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)
static double rnd(void) { return (rand() + 1.0) / (RAND_MAX + 2.0); }
static double gauss(void) { return sqrt(-2 * log(rnd())) * cos(6.283185307 * rnd()); }

/* hz 0: no mains light; ppm: camera clock; it0: integration time the exposure wants; app: grid of the application */
static struct res run(double hz, double fps, double ppm, double depth, uint32_t it0, uint32_t app, uint32_t mode, int secs, int kind, int seed)
{
	const double pi = 3.14159265358979, lps = 45000 * (1 + ppm * 1e-6), F = 2 * hz;
	double B[15][15], sun = 0, px = -5, tv = 0;
	struct res r = { -1, 0, 0, 0, 0, 0, 0 };
	struct t40_band b;
	uint32_t cur[3][15], pit = 0, last = 0;
	int i, j, k, n = (int)(secs * fps);

	srand((unsigned int)seed);
	memset(&b, 0, sizeof(b));
	for (j = 0; j < 15; j++)
		for (k = 0; k < 15; k++)
			B[j][k] = kind == BLINDS ? (j % 3 ? 60 : 130) + 10 * rnd() : 20 + 110 * rnd();
	for (i = 0; i < n; i++) {
		double t = i / (fps * (1 + ppm * 1e-6));
		uint32_t mains = b.pick ? b.pick : app, step = mains ? 45000 / (2 * mains) : 0, it = it0;

		if (step)
			it = it0 >= step ? it0 / step * step : b.open ? it0 : step;
		r.shrt += it < step;
		memset(cur, 0, sizeof(cur));
		if (kind == WALK) {
			px += 0.12;
			px = px > 40 ? -5 - 20 * rnd() : px;
		}
		sun = 0.5 + 0.5 * sin(t / 20);
		if (rnd() < 0.1)
			tv = 0.3 * gauss();
		for (j = 0; j < 15; j++) {
			double y = (j + 0.5) * 144 / lps, x = pi * F * it / lps, w = pi * F * 144 / lps;
			double m = hz > 0 ? depth * sin(x) / x * sin(w) / w : 0, fl = 1 + m * cos(2 * pi * F * (t + y) + x);

			r.bandruns += j == 0 && it < step && fabs(m) > 0.02;
			for (k = 0; k < 15; k++) {
				double e = B[j][k] * fl * (1 + 0.003 * gauss());

				if (kind == WALK && fabs(k - px) < 2 && j > 4)
					e = B[j][k] * 0.3 + 30;
				if (kind == SUN)
					e *= 1 + sun * (j > 7 && k > 5);
				if (kind == TV)
					e *= 1 + tv * (k < 6 && j > 3 && j < 9);
				if (kind == STEP && (int)(t / 20) & 1)
					e *= 1.8;
				if (kind == CURTAIN)	/* folds that sway: a pattern of rows, not the same across the picture */
					e *= 1 + 0.15 * sin(6.28 * j / 4 + 0.5 * k + sin(t));
				cur[k / 5][j] += (uint32_t)((e > 255 ? 255 : e) * 256 / 5);
			}
		}
		t40_band_run(&b, cur, 45000, 144, it, mains, step, mode, pit == it, 1500);
		pit = it;
		if (b.hz && r.seen < 0)
			r.seen = i / fps;
		r.picks += b.pick != last;
		last = b.pick;
	}
	r.pick = b.pick;
	r.open = b.open;
	r.found = b.found;
	r.shrt /= n;
	return r;
}

int main(void)
{
	static const double fps[] = { 12.5, 15, 20, 25 };
	struct res r;
	double worst = 0;
	int i, k, n = 0;

	/* the look itself: a sine is a band, a shadow edge across the whole picture is not */
	{
		uint32_t ref[3][15], cur[3][15], lv;
		int c, j, v;

		for (i = 0; i < 3; i++) {
			for (c = 0; c < 3; c++)
				for (j = 0; j < 15; j++) {
					ref[c][j] = 100 << 8;
					cur[c][j] = (uint32_t)(25600 * (i == 2 ? (j > 7 ? 1.3 : 1) : 1 + 0.05 * sin(2 * M_PI * (i ? 120 : 100) * 144 * j / 45000.0 + 1)));
				}
			v = t40_band_look((const uint32_t(*)[15])ref, (const uint32_t(*)[15])cur, 45000, 144, &lv);
			CHECK(v == (i == 2 ? -2 : i) && (i == 2 || (lv > 180 && lv < 230)), "look %d: %d level %u", i, v, lv);
		}
	}
	/* light of the other mains: the grid follows it once, also where the stock detector is blind (20 fps) */
	for (i = 0; i < 4; i++)
		for (k = 0; k < 6; k++) {
			double ppm = k % 3 == 0 ? 50 : k % 3 == 1 ? -80 : 200;
			int us = k >= 3;

			r = run(us ? 60 : 50, fps[i], ppm, 0.4, us ? 1400 : 1200, us ? 50 : 60, 2, 90, PLAIN, k);
			CHECK(r.pick == (us ? 60U : 50U) && r.picks == 1, "%d Hz light, %g fps, %g ppm: chose %u (%u changes)", us ? 60 : 50, fps[i], ppm, r.pick, r.picks);
			worst = fmax(worst, r.seen);
			n++;
		}
	r = run(50, 20, 100, 0.6, 1200, 60, 2, 120, WALK, 1);
	CHECK(r.pick == 50 && r.picks == 1, "with a person: chose %u", r.pick);
	printf("  %d cases of the wrong mains: bands seen after %.1f s at most\n", n, worst);
	/* only on order, and never without antiflicker */
	r = run(50, 20, 100, 0.6, 1200, 60, 0, 60, PLAIN, 1);
	CHECK(!r.pick && !r.shrt && r.seen > 0, "observer: pick %u short %.2f seen %.1f", r.pick, r.shrt, r.seen);
	r = run(50, 20, 100, 0.6, 1200, 60, 1, 60, PLAIN, 1);
	CHECK(!r.pick, "mode 1 chose %u", r.pick);
	r = run(50, 20, 100, 0.6, 300, 0, 3, 60, PLAIN, 1);
	CHECK(!r.pick && !r.open, "antiflicker off: pick %u open %u", r.pick, r.open);
	/* no flicker, or the right grid: ten minutes of every scene, both grids, no change */
	for (k = PLAIN; k <= CURTAIN; k++)
		for (i = 0; i < 4; i++) {
			r = run(k == STANDING ? 50 : 0, i & 1 ? 25 : 20, 70, 0.6, 1200, k == STANDING || i & 2 ? 50 : 60, 3, 600, k, 100 * k + i);
			CHECK(!r.pick && !r.shrt && !r.found, "scene %d seed %d: pick %u, bands %u", k, i, r.pick, r.found);
		}
	/* daylight too bright for one mains period: below it without bands */
	for (i = 0; i < 2; i++) {
		r = run(0, 20, 70, 0, 200, 50, 1, 120, i ? BLINDS : PLAIN, i);
		CHECK(r.shrt > 0.95, "daylight: short %.2f", r.shrt);
	}
	/* mains light that bright: standing bands too are seen at once, then the grid holds */
	for (i = 0; i < 8; i++) {
		r = run(50, i & 1 ? 25 : 20, i & 2 ? 0 : 100, i & 4 ? 0.1 : 0.6, 200, 50, 1, 300, PLAIN, i);
		CHECK(r.bandruns && r.bandruns <= 16 && !r.open, "mains light: %u runs with bands in 5 minutes", r.bandruns);
	}
	printf("t40_band_host: %s (%d fails)\n", fails ? "FAIL" : "PASS", fails);
	return fails != 0;
}
