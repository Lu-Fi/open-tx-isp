/* oimp_dn_plus (openimp #1162): driver/common/tx_isp_dn_vis.h on synthetic 15 x 15 AWB zone sums.
 * IR only (all zones at the sensor IR point, any brightness) -> spread ~0; visible light on a coloured scene,
 * mixed IR + one visible lamp, grey scene under a warm lamp with the IR point set -> figure clearly up;
 * dark and clipped zones ignored; empty frames keep the figures; ratio helper exact / clamped. */
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_dn_vis.h"

#define NZ 225
static unsigned int R[NZ], G[NZ], B[NZ], P[NZ];
static unsigned int rs = 0x1162u;
static unsigned int rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* zone with green mean gm (8-bit unit), ratios rg / bg (Q10), +-noise permille, 1000 pixels */
static void zone(int i, unsigned int gm, unsigned int rg, unsigned int bg, unsigned int noise)
{
	unsigned int p = 1000, g = gm * p;
	int nr = noise ? (int)(rnd() % (2 * noise + 1)) - (int)noise : 0;
	int nb = noise ? (int)(rnd() % (2 * noise + 1)) - (int)noise : 0;
	P[i] = p; G[i] = g;
	R[i] = (unsigned int)((unsigned long long)g * rg / 1024 * (1000 + nr) / 1000);
	B[i] = (unsigned int)((unsigned long long)g * bg / 1024 * (1000 + nb) / 1000);
}

static struct tx_isp_dn_vis run(const struct tx_isp_dn_vis_cfg *cfg)
{
	struct tx_isp_dn_vis st; memset(&st, 0, sizeof(st));
	tx_isp_dn_vis_frame(&st, cfg, R, G, B, P, NZ);
	return st;
}

int main(void)
{
	struct tx_isp_dn_vis_cfg cfg = { 0, 4, 250, 0, 0 }, cfgir = { 0, 4, 250, 1045, 970 };
	struct tx_isp_dn_vis a, b, c, d, e;
	unsigned int i, ir_max = 0, k;

	/* ratio helper */
	CHECK(tx_isp_dn_vis_ratio(1024, 1024) == 1024, "ratio 1");
	CHECK(tx_isp_dn_vis_ratio(1, 3) == 341, "ratio 1/3 = %u", tx_isp_dn_vis_ratio(1, 3));
	CHECK(tx_isp_dn_vis_ratio(4000000000u, 3000000000u) == 1365, "ratio big = %u", tx_isp_dn_vis_ratio(4000000000u, 3000000000u));
	CHECK(tx_isp_dn_vis_ratio(1000, 1) == TX_ISP_DN_VIS_RATIO_MAX, "clamp");

	/* 1) IR only, 20 random scenes: brightness varies per zone, ratios at the IR point +-1 % noise */
	for (k = 0; k < 20; ++k) {
		for (i = 0; i < NZ; ++i)
			zone(i, 6 + rnd() % 200, 1045, 970, 10);
		a = run(&cfgir);
		if (a.figure > ir_max) ir_max = a.figure;
		CHECK(a.zones == NZ, "IR zones %u", a.zones);
	}
	CHECK(ir_max < 25, "IR-only figure %u (want < 25 = 2.4 %%)", ir_max);

	/* 2) daylight, coloured scene (raw ratios of real materials ~0.3..1.2) */
	for (i = 0; i < NZ; ++i)
		zone(i, 20 + rnd() % 200, 300 + rnd() % 900, 300 + rnd() % 900, 10);
	b = run(&cfg);
	CHECK(b.spread > 150, "daylight spread %u", b.spread);

	/* 3) night, IR on, one visible lamp lights a quarter of the scene (warm: R/G 0.8, B/G 0.4 on those zones) */
	for (i = 0; i < NZ; ++i)
		if (i % 4 == 0) zone(i, 60, 800, 400, 10); else zone(i, 30 + rnd() % 60, 1045, 970, 10);
	c = run(&cfg);
	CHECK(c.spread > 4 * ir_max && c.spread > 100, "IR + lamp spread %u (IR max %u)", c.spread, ir_max);

	/* 4) grey scene under a warm visible lamp: no spread, but the IR point offset shows it */
	for (i = 0; i < NZ; ++i)
		zone(i, 20 + rnd() % 200, 620, 450, 10);
	d = run(&cfgir);
	CHECK(d.spread < 25 && d.offset > 500 && d.figure == d.offset, "grey warm spread %u offset %u", d.spread, d.offset);
	e = run(&cfg);
	CHECK(e.offset == 0, "offset without IR point %u", e.offset);

	/* 5) dark and clipped zones are ignored: a coloured patch that is too dark / clipped adds nothing */
	for (i = 0; i < NZ; ++i)
		zone(i, 100, 1045, 970, 0);
	for (i = 0; i < 40; ++i) zone(i, 2, 300, 1500, 0);	/* below min_g 4 */
	for (i = 40; i < 80; ++i) zone(i, 252, 300, 1500, 0);	/* above sat_g 250 */
	P[100] = 0;						/* empty zone */
	a = run(&cfg);
	CHECK(a.zones == NZ - 81 && a.spread == 0, "gating zones %u spread %u", a.zones, a.spread);

	/* 6) a frame without valid zones keeps the figures and counts it */
	{
		struct tx_isp_dn_vis st; memset(&st, 0, sizeof(st));
		for (i = 0; i < NZ; ++i) zone(i, 100, 600, 600, 0);
		tx_isp_dn_vis_frame(&st, &cfgir, R, G, B, P, NZ);
		k = st.figure;
		for (i = 0; i < NZ; ++i) G[i] = 0;
		CHECK(tx_isp_dn_vis_frame(&st, &cfgir, R, G, B, P, NZ) == 0 && st.figure == k && st.empty == 1 &&
		      st.frames == 2, "empty frame");
	}
	/* review 2 D1 / D2: seq even after a frame, consistent copy; odd seq (writer inside) = busy */
	{
		struct tx_isp_dn_vis cp;

		CHECK((c.seq & 1) == 0 && c.seq >= 2, "seq even after frames (%u)", c.seq);
		CHECK(tx_isp_dn_vis_read(&c, &cp) == 0 && cp.figure == c.figure && cp.zones == c.zones &&
		      cp.frames == c.frames && cp.empty == c.empty, "consistent copy");
		c.seq++;
		CHECK(tx_isp_dn_vis_read(&c, &cp) == -1, "busy while a frame writes");
		c.seq++;
	}
	printf("dn_vis_host: IR-only max %u, daylight %u, IR+lamp %u, grey-warm offset %u: %s\n",
	       ir_max, b.spread, c.spread, d.offset, fails ? "FAIL" : "PASS");
	return fails != 0;
}
