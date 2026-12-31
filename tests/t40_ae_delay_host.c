/* openimp #1127 / #1158: T40 ae_speed=4 when the loop delay is not what the bank says (2..5 runs), at 12.5 / 15 / 25 fps,
 * with 50 Hz rungs, at the gain limit, at night, in mixed light, clipped scenes and ten minutes of noise.  Loop model:
 * t40_ae_loop_model.h.  The numbers of the stock law in the same case are the yardstick. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include AE_TARGET_H
#include AE_API_H
#include AE_FAST_H
#include "t40_ae_loop_model.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; if (fails < 20) { printf("FAIL " __VA_ARGS__); printf("\n"); } } } while (0)

static struct t40_ae_fast f;

static uint32_t stock(uint32_t ev, uint32_t l, const uint32_t *b, struct t40_aet_tune *st)
{
	return t40_aet_tune2(&bank, evl, tgl, st, ev, l, b);
}

static uint32_t fast(uint32_t ev, uint32_t l, const uint32_t *b, struct t40_aet_tune *st)
{
	static const uint32_t clear[T40_AEF_SPAN] = { 1000, 1000, 1, 1000 };
	struct t40_ae_fast g = f;
	struct t40_aet_tune s2 = *st;
	uint32_t r, r2;

	/* a step to a longer exposure keeps the interval, however clear the delay looks */
	memcpy(g.err, clear, sizeof(clear));
	r = t40_ae_fast_step(&f, &bank, evl, tgl, st, ev, l, b, 2);
	if (g.run && !g.cut) {
		r2 = t40_ae_fast_step(&g, &bank, evl, tgl, &s2, ev, l, b, 2);
		CHECK(r2 == r, "a step to a longer exposure uses the measured delay: %u, %u", r, r2);
	}

	CHECK(r >= ev / 2 && r <= (uint64_t)ev + ev / 2 + 1, "step %u -> %u outside 0.5..1.5", ev, r);
	return r;
}

static struct res go(int four, const struct cond *c)
{
	struct res r;

	if (!four)
		return loop(stock, c, 0);
	memset(&f, 0, sizeof(f));
	r = loop(fast, c, 0);
	r.attacks = f.attacks;
	return r;
}

static const char *nm(const struct cond *c)
{
	static char b[160];

	snprintf(b, sizeof(b), "delay %d%+d fps %g hz %d night %d ev %g ratio %g ramp %g sigma %g other %g/%g", c->lat, c->glat, c->fps,
		 c->hz, c->night, c->ev, c->ratio, c->ramp, c->sigma, c->other, c->olevel);
	return b;
}

int main(void)
{
	static const double fps[] = { 12.5, 15, 25 }, ratio[] = { 26.4, 60, 3, 0.038, 0.12, 0.33 };
	double ts = 0, tf = 0, worst = 0;
	struct res a, b;
	int lat, i, j, k, m, n = 0;

	/* delays, rates, rungs, scenes, a lamp that needs 0.3 s: no dip, no hunting, faster than stock */
	for (m = 0; m < 6; m++)		/* flat, normal, contrasty; + 30 % of the picture in dim or in bright other light */
		for (lat = 2; lat <= 5; lat++)
			for (i = 0; i < 3; i++)
				for (j = 0; j < 6; j++)
					for (k = 0; k < 4; k++) {
						struct cond c = { .fps = fps[i], .lat = lat, .hz = k & 1 ? 50 : 0, .ev = 4490, .ratio = ratio[j],
								  .ramp = k & 2 ? 0.3 : 0, .sigma = m % 3 == 0 ? 0.3 : m % 3 == 1 ? 1 : 2,
								  .other = m < 3 ? 0 : 0.3, .olevel = m == 4 ? 4 : 0.2, .secs = 8 };

						b = go(1, &c);
						if (fabs(log(b.fin / b.ini)) < 0.7)
							continue;	/* the other light rules the exposure: a small change */
						a = go(0, &c);
						n++;
						ts += a.s5;
						tf += b.s5;
						worst = fmax(worst, b.beyond);
						CHECK(b.beyond < (lat < 5 ? 0.065 : 0.16), "%s: %.1f %% past the end", nm(&c), 100 * b.beyond);
						CHECK(b.s5 < 3 && b.s5 <= a.s5 + (lat == 3 ? 0.01 : 5.5 / c.fps), "%s: settled %.2f s, stock %.2f s", nm(&c), b.s5, a.s5);
						CHECK(b.tail < 0.05 && b.attacks <= 2, "%s: tail %.3f attacks %u", nm(&c), b.tail, b.attacks);
						CHECK(!f.delay || f.delay == (uint32_t)lat, "%s: measured delay %u", nm(&c), f.delay);
					}
	CHECK(n > 300 && tf * 2.2 < ts, "%d cases: mean settle %.2f s, stock %.2f s", n, tf / n, ts / n);
	printf("  %d cases, delay 2..5: settled after %.2f s (stock %.2f s), worst %.1f %% past the end\n", n, tf / n, ts / n, 100 * worst);

	/* the vote: clear winner or none, and nothing before the others have a real error */
	{
		static const uint32_t e[4][T40_AEF_SPAN] = { { 100, 90, 95, 99 }, { 100, 10, 99, 98 }, { 50, 1, 55, 58 }, { 100, 40, 99, 98 } };

		CHECK(!t40_aef_measure(e[0], 1, 0) && !t40_aef_measure(e[0], 1, 60), "a vote without a winner");
		CHECK(t40_aef_measure(e[1], 1, 0) == 2 && t40_aef_measure(e[1], 1, 60) == 2, "a clear winner is not taken");
		CHECK(!t40_aef_measure(e[2], 1, 60) && t40_aef_measure(e[3], 1, 60) == 2, "the vote inside an attack");
	}
	/* a lamp goes on: the attack does not wait for delays it has ruled out */
	for (lat = 2, a.s5 = 0; lat <= 4; lat++) {
		struct cond c = { .fps = 20, .lat = lat, .hz = 50, .ev = 4490, .ratio = 26.4, .sigma = 1, .secs = 8 };

		a.s5 += go(1, &c).s5 / 3;
	}
	CHECK(a.s5 < 0.82, "lamp on, delay 2..4: settled after %.2f s", a.s5);

	/* gain one run earlier or later than the integration time */
	for (k = -1; k <= 1; k += 2)
		for (j = 0; j < 6; j++) {
			struct cond c = { .fps = 20, .lat = 3, .glat = k, .hz = 50, .ev = 9000, .ratio = ratio[j], .sigma = 1, .secs = 8 };

			b = go(1, &c);
			CHECK(b.beyond < 0.08 && b.s5 < 2.5 && b.tail < 0.05, "%s: beyond %.3f s5 %.2f tail %.3f", nm(&c), b.beyond, b.s5, b.tail);
		}

	/* the measured delay is information: the next change of the light, up or down, runs exactly as without it */
	for (lat = 2; lat <= 4; lat++) {
		struct cond c = { .fps = 20, .lat = lat, .hz = 50, .ev = 4490, .ratio = 0.038, .sigma = 1, .noise = 0.005, .secs = 8 };

		b = go(1, &c);
		CHECK(f.delay == (uint32_t)lat, "delay %d measured as %u", lat, f.delay);
		for (k = 0; k < 2; k++) {
			c.ratio = k ? 26.4 : 0.038;
			a = go(1, &c);
			memset(&f, 0, sizeof(f));
			f.delay = 7U - (uint32_t)lat;	/* and a wrong one */
			b = loop(fast, &c, 0);
			CHECK(b.s5 == a.s5 && b.beyond == a.beyond, "%s: the measured delay changes the step", nm(&c));
		}
	}

	/* noise and a mains beat during the change: the delay is measured right or not at all */
	for (i = 0; i < 120; i++) {
		struct cond c = { .fps = 20, .lat = 2 + i % 4, .ev = 4490, .ratio = ratio[i % 6], .sigma = 1, .ramp = i % 5 * 0.15,
				  .noise = 0.02 + i % 3 * 0.02, .flk = i & 1 ? 0.06 : 0, .fhz = 1.7, .secs = 5, .seed = i };

		go(1, &c);
		CHECK(!f.delay || f.delay == (uint32_t)c.lat, "%s noise %g: measured delay %u", nm(&c), c.noise, f.delay);
	}

	/* night bank with the IR light at the exposure limit: no attack at the limit, the budget stays, light on is still fast */
	{
		struct cond c = { .fps = 20, .lat = 3, .hz = 0, .night = 1, .ev = 700000, .ratio = 0.3, .sigma = 1, .noise = 0.02, .secs = 60 };

		b = go(1, &c);
		CHECK(b.attacks <= 2 && f.used == 0, "at the limit: %u attacks, budget used %u", b.attacks, f.used);
		c.secs = 3;
		go(1, &c);
		CHECK(f.attacks && f.used == 0, "an attack that hits the limit costs %u of the budget", f.used);
		c = (struct cond){ .fps = 20, .lat = 3, .night = 1, .ev = 8000, .ratio = 300, .sigma = 1, .noise = 0.02, .secs = 10 };
		a = go(0, &c);
		b = go(1, &c);
		CHECK(b.attacks <= 2 && b.s5 < 0.7 * a.s5 && b.beyond < 0.08, "light on at the limit: %u attacks, %.2f s (stock %.2f s), %.3f past the end", b.attacks, b.s5, a.s5, b.beyond);
		c = (struct cond){ .fps = 20, .lat = 3, .hz = 50, .ev = 460, .ratio = 40, .sigma = 1, .secs = 20 };
		c.ev = 200;	/* below the first 50 Hz rung */
		b = go(1, &c);
		CHECK(b.attacks <= 1 && b.tail == 0 && f.used == 0, "at the first rung: %u attacks, tail %g, used %u", b.attacks, b.tail, f.used);
	}

	/* ten minutes each: noise, a slow beat, a person (10 % light, 4 x a minute): bit for bit stock, no attack */
	{
		static const struct cond q[] = {
			{ .fps = 20, .noise = 0.02 }, { .fps = 20, .noise = 0.06, .night = 1, .ev = 60000 }, { .fps = 25, .hz = 50, .noise = 0.03 },
			{ .fps = 12.5, .hz = 50, .noise = 0.01, .flk = 0.08, .fhz = 0.5 }, { .fps = 20, .noise = 0.01, .flk = 0.1, .fhz = 3 },
			{ .fps = 20, .hz = 50, .noise = 0.01, .flk = 0.08, .fhz = -0.066 }, { .fps = 20, .noise = 0.01, .flk = 0.12, .fhz = 0.02 },
		};

		for (i = 0; i < 7; i++)
			for (lat = 2; lat <= 4; lat++) {
				struct cond c = q[i];

				c.lat = lat;
				c.sigma = 1.2;
				c.ratio = 1.01;
				c.ev = c.ev > 0 ? c.ev : 4490;
				c.secs = 600;
				a = go(0, &c);
				b = go(1, &c);
				CHECK(b.attacks == 0 && a.hash == b.hash, "quiet case %d delay %d: %u attacks, %s", i, lat, b.attacks,
				      a.hash == b.hash ? "stock" : "not stock");
			}
	}

	/* a cloud or a door: the light goes and comes back after 0.2..2 s: ends where it began, no hunting */
	for (i = 0; i < 4; i++)
		for (j = 0; j < 2; j++) {
			struct cond c = { .fps = 20, .lat = 3, .hz = 50, .ev = 4490, .ratio = j ? 0.2 : 6, .sigma = 1, .secs = 12 };

			c.cut = i == 0 ? 0.2 : i == 1 ? 0.5 : i == 2 ? 1 : 2;
			b = go(1, &c);
			CHECK(fabs(b.fin / b.ini - 1) < 0.08 && b.tail < 0.02 && b.attacks <= 2, "back after %g s: %.0f -> %.0f tail %.3f attacks %u",
			      c.cut, b.ini, b.fin, b.tail, b.attacks);
		}
	printf("t40_ae_delay_host: %s (%d fails)\n", fails ? "FAIL" : "PASS", fails);
	return fails != 0;
}
