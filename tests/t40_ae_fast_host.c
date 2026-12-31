/* openimp #1127 / #1158: T40 ae_speed=4 (driver/t40/tx_isp_t40_ae_fast.h) in a closed loop with the stock law
 * t40_aet_tune2 and the sc830ai day words: lamp steps, a wrong loop delay, noise, a mains beat, television light.
 * The model has the vendor metering and three runs loop delay at 20 fps; it reproduces the light box for the stock words
 * and for ae_speed=1 (see main). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include AE_TARGET_H
#include AE_FAST_H

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)

static struct t40_aet_bank bank;
static uint32_t evl[10], tgl[10];
#define NP 3000
static double pix[NP];

static double rnd(void) { return (rand() + 1.0) / (RAND_MAX + 2.0); }
static double gauss(void) { double u = rnd(), v = rnd(); return sqrt(-2 * log(u)) * cos(6.283185307 * v); }

/* tisp_ae_long_weight_mean2 + highlight term with the sc830ai words p3 1, p4 6, p10 3, bright from 230 */
static uint32_t meter(double ev, double k, uint32_t *band)
{
	static uint32_t hist[256];
	double s = 0, sb = 0, y, den;
	int i, b = 0, d = 0;
	uint32_t l;

	memset(hist, 0, sizeof(hist));
	for (i = 0; i < NP; i++) {
		y = k * pix[i] * ev;
		y = y > 255 ? 255 : y;
		hist[(int)y]++;
		b += y >= 230;
		sb += y >= 230 ? y : 0;
		d += y < 30;
		s += y;
	}
	den = NP + 5.0 * b / 3;
	l = (uint32_t)((s + 5.0 * sb / 3) / den);
	band[0] = (uint32_t)(1024 * (b + 5.0 * b / 3) / den);
	band[1] = (uint32_t)(1024.0 * d / den);
	l = t40_aet_hl_boost(l ? l : 1, hist, 230, 6, 3, NP);
	return l ? l : 1;
}

static double balance(double k)	/* EV on the target */
{
	double lo = 50, hi = 400000, m;
	uint32_t bd[3];
	int i;

	for (i = 0; i < 40; i++) {
		m = sqrt(lo * hi);
		if (meter(m, k, bd) < t40_ae_long_target((uint32_t)(m * 1024), evl, tgl, 10))
			lo = m;
		else
			hi = m;
	}
	return lo;
}

struct res { double t90, s5, beyond, tail; uint32_t attacks; uint64_t hash; };

/* mode 0 = stock law, 1 = stock law with the ae_speed=1 words, 4 = attack law; ratio > 1: lamp on */
static struct res loop(int mode, int lat, int lag, double ratio, double sigma, double noise, double flk, double hz, int secs)
{
	enum { FPS = 20, OFF = 20 };
	static uint32_t cmd[4096];
	static double lg[4096];
	struct t40_ae_fast f;
	struct t40_aet_tune st;
	struct res r = { -1, 0, 0, 0, 0, 1469598103934665603ULL };
	double kb = 1, lo = 1e-9, hi = 10, k0, k1, fin = 0, ini, tv = 1, mx = -1e9, mn = 1e9;
	uint32_t bd[3];
	int i, n = secs * FPS + OFF;

	srand(7);
	for (i = 0; i < NP; i++)
		pix[i] = exp(sigma * 0.6931 * gauss());
	for (i = 0; i < 60; i++) {
		kb = sqrt(lo * hi);
		if (balance(kb) > 4490) lo = kb; else hi = kb;
	}
	k0 = ratio >= 1 ? kb / ratio : kb;
	k1 = ratio >= 1 ? kb : kb * ratio;
	memset(&f, 0, sizeof(f));
	memset(&st, 0, sizeof(st));
	st.stable = 1;
	ini = balance(k0);
	st.tgt = t40_ae_long_target((uint32_t)(ini * 1024), evl, tgl, 10);
	for (i = 0; i < 15; i++)
		st.lh[i] = meter(ini, k0, bd);
	for (i = 0; i < n; i++) {
		uint32_t cur = i ? cmd[i - 1] : (uint32_t)(ini * 1024), eff = i >= lat ? cmd[i - lat] : (uint32_t)(ini * 1024), l;
		double k = i < OFF ? k0 : k1;

		if (hz > 0)
			k *= 1 + flk * sin(6.283185307 * hz * i / FPS);
		else if (hz < 0) {
			if (rnd() < -hz / FPS)
				tv = exp(flk * gauss());
			k *= tv;
		}
		l = meter(eff / 1024.0 * (1 + noise * gauss()), k, bd);
		cmd[i] = mode == 4 ? t40_ae_fast_step(&f, &bank, evl, tgl, &st, cur, l, bd, lag) :
				     t40_aet_tune2(&bank, evl, tgl, &st, cur, l, bd);
		lg[i] = log(cmd[i] / 1024.0);
		r.hash = (r.hash ^ cmd[i]) * 1099511628211ULL;
		CHECK(mode != 4 || (cmd[i] >= cur / 2 && cmd[i] <= (uint64_t)cur + cur / 2 + 1), "step %u -> %u outside 0.5..1.5", cur, cmd[i]);
	}
	for (i = n - 2 * FPS; i < n; i++)
		fin += lg[i] / (2 * FPS);
	ini = lg[OFF - 1];
	for (i = OFF; i < n; i++) {
		double o = (lg[i] - fin) * (fin > ini ? 1 : -1);

		if (r.t90 < 0 && (lg[i] - ini) / (fin - ini) >= 0.9)
			r.t90 = (i - OFF) / (double)FPS;
		if (fabs(lg[i] - fin) > 0.05)
			r.s5 = (i - OFF + 1) / (double)FPS;
		if (o > r.beyond)
			r.beyond = o;
	}
	for (i = n / 2; i < n; i++) {
		mx = fmax(mx, lg[i]);
		mn = fmin(mn, lg[i]);
	}
	r.tail = mx - mn;
	r.attacks = f.attacks;
	return r;
}

int main(void)
{
	static const uint32_t ev[10] = { 50, 200, 1500, 6000, 8500, 15000, 35000, 80000, 140000, 320000 };
	static const uint16_t tgt[10] = { 72, 68, 64, 60, 58, 55, 50, 45, 44, 40 };
	static const double steps[] = { 26.4, 60, 3, 0.038, 0.33 };
	struct res a, b;
	unsigned int i, j;

	for (i = 0; i < 10; i++) {
		bank.ev[i] = ev[i];
		bank.tgt[i] = tgt[i];
		bank.scw[i] = 128;
	}
	bank.stab[0] = 1150; bank.stab[1] = 950; bank.stab[2] = bank.stab[3] = 1;
	bank.mp48[2] = 1; bank.mp48[7] = bank.mp48[8] = 2; bank.mp48[10] = 2;
	bank.spd[0] = 154; bank.spd[1] = 51; bank.spd[2] = 4; bank.spd[3] = 1024; bank.spd[4] = 512;
	bank.af[0] = 1; bank.afreq = 60;
	bank.sc[0] = 0; bank.sc[1] = bank.sc[2] = 128;
	t40_aet_lists(&bank, 128, evl, tgl);

	/* the model is the light box (15 -> 88 %, 2026-12-31): stock 1.3-1.4 s to 90 %, steady after 3 s, no dip; ae_speed=1
	 * 0.54 s, 10-12 % dip, steady after 1.4 s */
	a = loop(0, 3, 2, 26.4, 0.7, 0, 0, 0, 10);
	CHECK(a.t90 > 0.9 && a.t90 < 1.6 && a.s5 > 2.4 && a.beyond < 0.01, "stock model t90 %.2f s5 %.2f", a.t90, a.s5);
	bank.spd[0] = 0x133; bank.spd[4] = 0x100; bank.spd[2] = 8;
	a = loop(1, 3, 2, 26.4, 0.7, 0, 0, 0, 10);
	CHECK(a.t90 > 0.35 && a.t90 < 0.7 && a.beyond > 0.08 && a.beyond < 0.17, "set 1 model t90 %.2f dip %.2f", a.t90, a.beyond);
	bank.spd[0] = 154; bank.spd[4] = 512; bank.spd[2] = 4;
	/* large steps, both directions, flat and contrasty scenes: at least twice as fast, no dip, one attack */
	for (j = 0; j < 3; j++)
		for (i = 0; i < 5; i++) {
			double sg = j == 0 ? 0.3 : j == 1 ? 1.0 : 2.0;

			a = loop(0, 3, 2, steps[i], sg, 0, 0, 0, 10);
			b = loop(4, 3, 2, steps[i], sg, 0, 0, 0, 10);
			CHECK(b.s5 * 2 < a.s5, "step %g sigma %g: settled %.2f s, stock %.2f s", steps[i], sg, b.s5, a.s5);
			CHECK(b.beyond < 0.04, "step %g sigma %g: %.1f %% past the end", steps[i], sg, 100 * b.beyond);
			CHECK(b.tail == 0 && b.attacks == 1, "step %g sigma %g: tail %g attacks %u", steps[i], sg, b.tail, b.attacks);
		}
	/* the statistics are one run fresher or older than the bank says: no dip (more in t40_ae_delay_host.c) */
	b = loop(4, 2, 2, 26.4, 1.2, 0, 0, 0, 10);
	CHECK(b.beyond < 0.03 && b.s5 < 1.4, "delay 2 with lag 2: beyond %.2f s5 %.2f", b.beyond, b.s5);
	b = loop(4, 4, 2, 26.4, 1.2, 0, 0, 0, 10);
	CHECK(b.beyond < 0.04 && b.s5 < 1.4 && b.tail == 0, "delay 4 with lag 2: beyond %.2f s5 %.2f tail %g", b.beyond, b.s5, b.tail);
	/* small steps, noise and a mains beat never start an attack: bit for bit the stock law */
	{
		static const double q[][4] = { { 1.15, 0.03, 0, 0 }, { 0.87, 0.03, 0, 0 }, { 1.01, 0.05, 0, 0 },
					       { 1.01, 0.01, 0.08, 0.5 }, { 1.01, 0.01, 0.08, 6 } };

		for (i = 0; i < 5; i++) {
			a = loop(0, 3, 2, q[i][0], 1.2, q[i][1], q[i][2], q[i][3], 30);
			b = loop(4, 3, 2, q[i][0], 1.2, q[i][1], q[i][2], q[i][3], 30);
			CHECK(b.attacks == 0 && a.hash == b.hash, "quiet case %u: %u attacks, stock %s", i, b.attacks,
			      a.hash == b.hash ? "same" : "different");
		}
	}
	/* television light, two minutes: the budget limits the attacks to three and one more per 100 runs */
	b = loop(4, 3, 2, 1.01, 1.2, 0.01, 0.8, -2, 120);
	CHECK(b.attacks > 3 && b.attacks <= 3 + 2400 / 100, "television: %u attacks in 2400 runs", b.attacks);
	/* a refresh (new bank, new AE target) and a run without history are the stock step */
	{
		struct t40_ae_fast f;
		struct t40_aet_tune s1, s2;
		uint32_t bd[3] = { 0, 0, 0 }, x, y;

		memset(&f, 0, sizeof(f));
		memset(&s1, 0, sizeof(s1));
		s1.refresh = s1.refresh_t = 1;
		s2 = s1;
		x = t40_aet_tune2(&bank, evl, tgl, &s1, 5000 << 10, 200, bd);
		y = t40_ae_fast_step(&f, &bank, evl, tgl, &s2, 5000 << 10, 200, bd, 2);
		CHECK(x == y && !memcmp(&s1, &s2, sizeof(s1)), "refresh run is not the stock step");
		/* the same in the middle of an attack */
		for (i = 0; i < 6; i++)
			t40_ae_fast_step(&f, &bank, evl, tgl, &s2, 5000 << 10, 250, bd, 2);
		s2.refresh = 0;
		for (i = 0, x = 90000 << 10; i < 6; i++)
			x = t40_ae_fast_step(&f, &bank, evl, tgl, &s2, x, 250, bd, 2);
		CHECK(f.run > 0, "no attack on a luma of 4 x the target");
		s2.refresh = 1;
		s1 = s2;
		x = t40_aet_tune2(&bank, evl, tgl, &s1, 5000 << 10, 200, bd);
		y = t40_ae_fast_step(&f, &bank, evl, tgl, &s2, 5000 << 10, 200, bd, 2);
		CHECK(x == y && !f.run && !memcmp(&s1, &s2, sizeof(s1)), "refresh inside an attack is not the stock step");
		/* arrived: the hold state of the stock law with the target it holds on */
		s2.refresh = 0;
		for (i = 0, x = 90000 << 10; i < 6; i++)
			x = t40_ae_fast_step(&f, &bank, evl, tgl, &s2, x, 250, bd, 2);
		f.want = 5000 << 10;
		for (i = 0; i < T40_AEF_HIST; i++)
			f.ev[i] = 5000 << 10;
		x = t40_ae_long_target(5000 << 10, evl, tgl, 10);
		y = t40_ae_fast_step(&f, &bank, evl, tgl, &s2, 5000 << 10, x, bd, 2);
		CHECK(y == 5000 << 10 && s2.stable == 1 && s2.tgt == x && !f.run, "arrived: ev %u stable %u target %u (%u)", y, s2.stable, s2.tgt, x);
		y = t40_ae_fast_step(&f, &bank, evl, tgl, &s2, 0xffffffffU, 1, bd, 7);
		y = t40_ae_fast_step(&f, &bank, evl, tgl, &s2, 0, 0, bd, 99);
		(void)y;
	}
	printf("t40_ae_fast_host: %s (%d fails)\n", fails ? "FAIL" : "PASS", fails);
	return fails != 0;
}
