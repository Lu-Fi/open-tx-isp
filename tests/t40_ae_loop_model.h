/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Closed AE loop of the Eufy T40XP for the host (openimp #1127): the driver's metering, step law and allocation
 * (t40_ae_oem_alloc: 50 Hz rungs, analog gain ladder, ISP dgain, limits) with a scene of two light groups.
 * One run = one frame.  The statistics of run n show the exposure decided at run n - lat; calibrated on the light box
 * run of 2026-12-31 (15 -> 88 %, stock and ae_speed=1) with lat 3 at 20 fps.
 */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NP 700
#define MAXN 16384

struct cond {
	double fps;		/* AE runs per second */
	int lat;		/* true loop delay, runs */
	int glat;		/* gain delay minus IT delay (0 = aligned) */
	int hz;			/* antiflicker 0 / 50 / 60 */
	int night;		/* night bank */
	double ev;		/* EV of the brighter state (lines x gain) */
	double ratio;		/* > 1: lamp on by this factor, < 1: lamp off */
	double ramp;		/* s */
	double sigma;		/* scene contrast, stops */
	double other;		/* share of pixels with constant other light */
	double olevel;		/* level of that light against the final lamp level */
	double noise;		/* relative frame noise of the light */
	double flk, fhz;	/* modulation; fhz < 0: random level, -fhz times a second */
	double cut;		/* > 0: the change goes back after this time, s */
	int secs, seed;
};

struct res {
	double t90, s5, beyond, tail, ini, fin;
	int rev;
	uint32_t attacks;
	uint64_t hash;
};

static struct t40_aet_bank bank;
static uint32_t evl[10], tgl[10];
static double pa[NP], pb[NP];

static double rnd(void) { return (rand() + 1.0) / (RAND_MAX + 2.0); }
static double gauss(void) { double u = rnd(), v = rnd(); return sqrt(-2 * log(u)) * cos(6.283185307 * v); }

static void bank_set(int night, int hz)
{
	/* sc830ai-t40.bin, both banks */
	static const uint32_t ev[2][10] = { { 50, 200, 1500, 6000, 8500, 15000, 35000, 80000, 140000, 320000 },
					    { 10, 200, 400, 1000, 3000, 10000, 25000, 50000, 100000, 162000 } };
	static const uint16_t tg[2][10] = { { 72, 68, 64, 60, 58, 55, 50, 45, 44, 40 }, { 50, 48, 45, 42, 40, 40, 40, 40, 38, 34 } };
	int i;

	memset(&bank, 0, sizeof(bank));
	for (i = 0; i < 10; i++) {
		bank.ev[i] = ev[night][i];
		bank.tgt[i] = tg[night][i];
		bank.scw[i] = 128;
	}
	bank.stab[0] = 1150; bank.stab[1] = 950; bank.stab[2] = bank.stab[3] = 1;
	bank.mp48[2] = 1; bank.mp48[7] = bank.mp48[8] = 2; bank.mp48[10] = 2;
	bank.spd[0] = night ? 350 : 154; bank.spd[1] = 51; bank.spd[2] = 4; bank.spd[3] = 1024; bank.spd[4] = 512;
	bank.af[0] = hz != 0; bank.afreq = (uint16_t)hz;
	bank.sc[0] = 1; bank.sc[1] = bank.sc[2] = 128;
	bank.mp[5] = night ? 8 : 6;
	t40_aet_lists(&bank, 128, evl, tgl);
}

/* tisp_ae_long_weight_mean2 + highlight term, bright from 230, p3 1, p10 3 */
static uint32_t meter(double ev, double ka, double kb, uint32_t *band)
{
	static uint32_t hist[256];
	double s = 0, sb = 0, y, den, w = (bank.mp[5] - 1) / 3.0;
	int i, b = 0, d = 0;
	uint32_t l;

	memset(hist, 0, sizeof(hist));
	for (i = 0; i < NP; i++) {
		y = (ka * pa[i] + kb * pb[i]) * ev;
		y = y > 255 ? 255 : y;
		hist[(int)y]++;
		if (y >= 230) {
			b++;
			sb += y;
		} else if (y < 30) {
			d++;
		}
		s += y;
	}
	den = NP + w * b;
	l = (uint32_t)((s + w * sb) / den);
	band[0] = (uint32_t)(1024 * (b + w * b) / den);
	band[1] = (uint32_t)(1024.0 * d / den);
	band[2] = 0;
	l = t40_aet_hl_boost(l ? l : 1, hist, 230, bank.mp[5], 3, NP);
	return l ? l : 1;
}

static double balance(double ka, double kb)
{
	double lo = 1, hi = 4e6, m;
	uint32_t bd[3];
	int i;

	for (i = 0; i < 44; i++) {
		m = sqrt(lo * hi);
		if (meter(m, ka, kb, bd) < t40_ae_long_target((uint32_t)(m * 1024 > 4.29e9 ? 4.29e9 : m * 1024), evl, tgl, 10))
			lo = m;
		else
			hi = m;
	}
	return lo;
}

static u32 lg2(u32 idx) { return idx * 989U; }

struct expo { u32 it, ag, dg; };

static double gain(const struct expo *e) { return pow(2, lg2(e->ag) / 65536.0) * e->dg / 1024.0; }
static uint32_t ev_of(const struct expo *e)
{
	return t40_aet_ev_q10(e->it, (uint32_t)(pow(2, lg2(e->ag) / 65536.0) * 1024), e->dg);
}

struct key { double sigma, other, olevel, ev; int night, seed; };
static struct key key;	/* the last calibrated scene */
static double keyk;

typedef uint32_t (*step_fn)(uint32_t ev, uint32_t luma, const uint32_t *band, struct t40_aet_tune *st);

static struct res loop(step_fn step, const struct cond *c, int verbose)
{
	static struct expo cmd[MAXN];
	static double lg[MAXN];
	struct t40_ae_alloc_lim al = { .it_floor = 2, .lo = 0, .hi = 397, .dgain_max = 4096 };	/* 64x analog, 4x digital */
	struct t40_aet_tune st;
	struct res r = { -1, 0, 0, 0, 0, 0, 0, 0, 1469598103934665603ULL };
	int off = 20, n = (int)(c->secs * c->fps) + off, i, last = 0;
	double kb = 1, lo = 1e-9, hi = 100, k0, k1, tv = 1, mx = -1e9, mn = 1e9, fin = 0, ini, lps = 45000;
	uint32_t bd[3];
	struct expo e0 = { 0, 0, 1024 };

	bank_set(c->night, c->hz);
	al.af_step = c->hz ? (u32)(lps / (2 * c->hz)) : 0;
	al.it_cap = (u32)(lps / c->fps) - 9;
	if (c->hz) {
		al.it_floor = al.af_step;
		al.it_cap = t40_ae_af_it_cap(al.it_cap, al.af_step);
	}
	srand((unsigned int)c->seed + 7);
	for (i = 0; i < NP; i++) {
		double v = exp(c->sigma * 0.6931 * gauss());

		pa[i] = i < NP * c->other ? v * c->olevel : 0;
		pb[i] = i < NP * c->other ? 0 : v;
	}
	if (memcmp(&key, &(struct key){ c->sigma, c->other, c->olevel, c->ev, c->night, c->seed }, sizeof(key))) {
		for (i = 0; i < 40; i++) {
			kb = sqrt(lo * hi);
			if (balance(kb, kb) > c->ev) lo = kb; else hi = kb;
		}
		key = (struct key){ c->sigma, c->other, c->olevel, c->ev, c->night, c->seed };
		keyk = kb;
	}
	kb = keyk;
	k0 = c->ratio >= 1 ? kb / c->ratio : kb;
	k1 = c->ratio >= 1 ? kb : kb * c->ratio;
	memset(&st, 0, sizeof(st));
	st.stable = 1;
	ini = balance(kb, k0);
	t40_ae_oem_alloc((uint32_t)(ini * 1024 > 4.29e9 ? 4.29e9 : ini * 1024), &e0.it, &e0.ag, &e0.dg, &al, lg2);
	st.tgt = t40_ae_long_target(ev_of(&e0), evl, tgl, 10);
	for (i = 0; i < 15; i++)
		st.lh[i] = meter(ev_of(&e0) / 1024.0, kb, k0, bd);
	for (i = 0; i < n && i < MAXN; i++) {
		struct expo cur = i ? cmd[i - 1] : e0, a, g;
		double t = (i - off) / c->fps, k, x, m = 1;
		uint32_t l, ev0, ev1;
		int gi = i - c->lat - c->glat;

		a = i >= c->lat ? cmd[i - c->lat] : e0;
		g = gi >= 0 ? cmd[gi >= i ? i - 1 : gi] : e0;
		x = t < 0 ? 0 : c->ramp > 0 && t < c->ramp ? t / c->ramp : 1;
		if (c->cut > 0 && t >= c->cut)
			x = 0;
		k = k0 + (k1 - k0) * x;
		if (c->fhz > 0) {
			m = 1 + c->flk * sin(6.283185307 * c->fhz * i / c->fps);
		} else if (c->fhz < 0) {
			if (rnd() < -c->fhz / c->fps)
				tv = exp(c->flk * gauss());
			m = tv;
		}
		m *= 1 + c->noise * gauss();
		l = meter(a.it * gain(&g), kb * m, k * m, bd);
		ev0 = ev_of(&cur);
		ev1 = step(ev0, l, bd, &st);
		if (ev1 != ev0)
			t40_ae_oem_alloc(ev1, &cur.it, &cur.ag, &cur.dg, &al, lg2);
		cmd[i] = cur;
		lg[i] = log(ev_of(&cur) / 1024.0);
		r.hash = (r.hash ^ ev_of(&cur)) * 1099511628211ULL;
		if (verbose)
			printf("%4d %6.2f luma %3u hi %4u ev %9.0f -> %9.0f (it %u ag %u dg %u) st %u\n", i - off, t, l, bd[0], ev0 / 1024.0,
			       exp(lg[i]), cur.it, cur.ag, cur.dg, st.stable);
	}
	for (i = n - (int)(2 * c->fps); i < n; i++)
		fin += lg[i] / (int)(2 * c->fps);
	ini = lg[off - 1];
	r.ini = exp(ini);
	r.fin = exp(fin);
	for (i = off; i < n; i++) {
		double o = (lg[i] - fin) * (fin > ini ? 1 : -1), d = lg[i] - lg[i - 1];

		if (r.t90 < 0 && (lg[i] - ini) / (fin - ini) >= 0.9)
			r.t90 = (i - off) / c->fps;
		if (fabs(lg[i] - fin) > 0.05)
			r.s5 = (i - off + 1) / c->fps;
		if (o > r.beyond)
			r.beyond = o;
		if (d != 0) {
			if (d * last < 0)
				r.rev++;
			last = d > 0 ? 1 : -1;
		}
	}
	r.beyond = c->ratio > 1 ? 1 - exp(-r.beyond) : exp(r.beyond) - 1;	/* dip / flash against the final exposure */
	for (i = n / 2; i < n; i++) {
		mx = fmax(mx, lg[i]);
		mn = fmin(mn, lg[i]);
	}
	r.tail = mx - mn;
	return r;
}
