/* AWB study 2026-12-02 (#1133, items A' / B / C): host proof of the shared AWB leaves and the tiziano-1 adapter.
 *  1. B leaf: tx_isp_awb_prior_t23 thresholds (+ floor on the indoor-enabled path) bit-exact against the T41 port
 *     t41_awb_prior_prepare (oracle-checked against tx-isp-t41.ko) on random tables / spans / EVs, outdoor-enable 1,
 *     indoor enable 0 / 1; tx_isp_awb_prior_mix == the T41 knot formula.
 *  2. C leaf: tx_isp_awb_satw_zone bit-exact against the T32 port t32_awb_sat_weight (tisp_awb_sat_weight 0x3d6f4, oracle
 *     t32_awbs_oracle), sat_mode 1 / 2, random shifts / gains / thresholds; tx_isp_awb_satw_scale against the T41
 *     fixed-point helpers (t41_ae_fixed_mul / _div) in the T41 detect form.
 *  3. A' leaf: tx_isp_awb_hold_point held targets == t41_awb_long_history targets (T41 long tail: no new ramp while
 *     failed == 1) on random good / failed frame sequences.
 *  4. tiziano-1 adapter, switches off: tx_isp_awb_t1x_pre / _post leave every table, para pair, mesh and zone weight
 *     byte-identical (5000 random frames); switches on: every overwritten word is restored after post, the values the
 *     stock code sees equal the leaves, a refresh between pre and post is not undone (restore_skip).
 * "prior-cli" mode: reads "ev m0 m1 hi[4] lo[4] in[4] ot[2] in[2] wgt[2] th[4]" lines, prints "th[4] wgt[2]" (used by
 * tools/ko_emu/oracle_t23_awb_prior.py against the vendor tx-isp-t23.ko). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "t32_oracle_env.h"
#include "tx_isp_t32_awb.h"
#include "../../driver/t41/tx_isp_t41_awb_prior.h"
#include "../../driver/t41/tx_isp_t41_awb_long.h"
#include "../../driver/common/tx_isp_awb_t1x.h"
#define TX_ISP_AWB_HOLD_N 1	/* the T41 / T32 rule (last good point); drivers use the default 4 (#1133 M5) */
#include "../../driver/common/tx_isp_awb_hold.h"
#include "../../driver/t23/tx_isp_t23_awb_x.h"

unsigned int awb_ev_blend, awb_sat_weight;
struct t23_awb_x_state t23_awb_x;

static int fails;
#define CHECK(c, ...) do { if (!(c)) { if (fails < 10) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } fails++; } } while (0)

static uint32_t rng = 0x1133u;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static uint32_t rr(uint32_t lo, uint32_t hi) { return lo + rnd() % (hi - lo + 1); }
static void put16(unsigned char *p, uint32_t v) { p[0] = v; p[1] = v >> 8; }
static void put32(unsigned char *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static uint32_t get32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static unsigned char P[0x12e4] __attribute__((aligned(4))), Sx[T41_AWB_STATE_BYTES] __attribute__((aligned(4)));

static int prior_cli(void)
{
	unsigned int v[25], th[4], wgt[2], i;
	unsigned int mode[3] = { 0, 0, 0 };

	while (1) {
		for (i = 0; i < 25; i++)
			if (scanf("%u", &v[i]) != 1)
				return 0;
		mode[0] = v[1]; mode[1] = v[2];
		wgt[0] = v[19]; wgt[1] = v[20];
		for (i = 0; i < 4; i++)
			th[i] = v[21 + i];
		tx_isp_awb_prior_t23(v[0], mode, v + 3, v + 7, v + 11, v + 15, v + 17, th, wgt);
		printf("%u %u %u %u %u %u\n", th[0], th[1], th[2], th[3], wgt[0], wgt[1]);
	}
}

static void test_prior(void)
{
	unsigned int k, i, n = 0;

	for (k = 0; k < 20000; k++) {
		unsigned int m0 = rr(1, 200), m1 = m0 + rr(3, 300), st = (m1 - m0) / 3, u, ev;
		unsigned int hi[4], lo[4], in[4], ot[2], pin[2], mode[3] = { m0, m1, 0 }, th[4], wgt[2], night = rnd() & 1;
		void *slots[45];
		unsigned short cr[6], cb[6];

		switch (rnd() % 6) {	/* hit every region and both edges of each span */
		case 0: u = rr(0, m0 - 1 + (m0 == 0)); break;
		case 1: u = m0 + rr(0, st ? st - 1 : 0); break;
		case 2: u = rr(m0 + st, m1 - 1); break;
		case 3: u = m1 + rr(0, st ? st - 1 : 0); break;
		case 4: u = m1 + st + rr(0, 50); break;
		default: u = rr(0, m1 + st + 10); break;
		}
		ev = u << 10 | rr(0, 1023);
		for (i = 0; i < 4; i++) {
			hi[i] = rr(0, 20000); lo[i] = rr(0, 20000); in[i] = rr(0, 20000);
		}
		ot[0] = 1; ot[1] = rr(0, 0x100); pin[0] = night; pin[1] = rr(0, 0x100);
		/* T41: knot sets 0xb0 / 0xc0 / 0xd0, low / high, day 1, night, floors (shift 0) */
		memset(P, 0, sizeof(P)); memset(Sx, 0, sizeof(Sx));
		put32(P + 0x1c, m0); put32(P + 0x20, m1); put32(Sx + 0xea98, u);
		put32(P + 0xe0, 1); put32(P + 0xe8, night); put32(P + 0xe4, ot[1]); put32(P + 0xec, pin[1]);
		for (i = 0; i < 4; i++) {
			put32(P + 0xb0 + i * 4, hi[i]); put32(P + 0xc0 + i * 4, lo[i]); put32(P + 0xd0 + i * 4, in[i]);
		}
		if (t41_awb_prior_prepare(P, sizeof(P), Sx, sizeof(Sx), slots, cr, cb)) {
			CHECK(0, "t41_awb_prior_prepare rejected m0 %u m1 %u", m0, m1);
			continue;
		}
		/* ours, started from the stock pick as the adapter does */
		{
			const unsigned int *pick = ev < m0 << 10 ? hi : ev < m1 << 10 ? lo : in;
			const unsigned int *ppick = ev < m1 << 10 ? ot : pin;

			memcpy(th, pick, sizeof(th));
			wgt[0] = ppick[0]; wgt[1] = ppick[1];
		}
		tx_isp_awb_prior_t23(ev, mode, hi, lo, in, ot, pin, th, wgt);
		for (i = 0; i < 4; i++)
			CHECK(th[i] == get32(Sx + 0x392c + i * 4), "prior th[%u] u %u m0 %u m1 %u night %u: ours %u T41 %u",
			      i, u, m0, m1, night, th[i], get32(Sx + 0x392c + i * 4));
		if (night) {	/* floor: T41 s+0x3940 (shift 0) on the indoor-enabled path */
			CHECK(wgt[1] == get32(Sx + 0x3940), "prior floor u %u m0 %u m1 %u: ours %u T41 %u", u, m0, m1, wgt[1],
			      get32(Sx + 0x3940));
			n++;
		}
		CHECK(tx_isp_awb_prior_mix(hi[0], lo[0], u % (st + 1), st + 1) ==
		      (hi[0] * (st + 1) + (lo[0] - hi[0]) * (u % (st + 1))) / (st + 1), "mix");
	}
	printf("awb_ext_host: B prior leaf vs T41 t41_awb_prior_prepare: 20000 cases (%u with floor)\n", n);
}

static void test_satw(void)
{
	static struct t32_awb_par par;
	static u32 sa[15 * 32], sb[15 * 32], lim[15 * 32], ref[15 * 32], w32[15 * 32];
	unsigned int k, r, c, cases = 0;

	for (k = 0; k < 400; k++) {
		u32 gain[2] = { rr(1, 0x400), rr(1, 0x400) };
		unsigned int ggain[2] = { gain[0], gain[1] };

		memset(&par, 0, sizeof(par));
		par.fp_shift = rr(0, 12); par.zones_h = rr(1, 15); par.zones_w = rr(1, 15);
		par.sat_thr = rr(0, 50); par.sat_mode = rr(0, 3);
		for (r = 0; r < 15 * 32; r++) {
			sa[r] = rr(0, 0x3fff); sb[r] = rr(0, 0x3fff); lim[r] = rnd() % 9 ? rr(0, 0x3fff) : 0; ref[r] = rr(0, 100);
		}
		t32_awb_sat_weight(&par, sa, lim, sb, ref, w32, gain);
		for (r = 0; r < par.zones_h; r++)
			for (c = 0; c < par.zones_w; c++) {
				unsigned int z = r * 32 + c;
				unsigned int ours = tx_isp_awb_satw_zone(par.sat_mode, par.fp_shift, par.sat_thr, sa[z], sb[z],
									 lim[z], ref[z], ggain);

				CHECK(ours == w32[z], "satw zone %u mode %u sh %u: ours %u T32 %u", z, par.sat_mode,
				      par.fp_shift, ours, w32[z]);
				cases++;
			}
	}
	for (k = 0; k < 20000; k++) {
		unsigned int prec = rr(0, 16), w = rnd() >> rr(0, 31), s = rnd() >> rr(0, 31), m = rnd() >> rr(0, 31);
		unsigned int ref_v;

		if (m < 2) {
			CHECK(tx_isp_awb_satw_scale(prec, w, s, m) == w, "satw scale gate");
			continue;
		}
		ref_v = t41_ae_fixed_div(prec, t41_ae_fixed_mul(prec, w, s), m);
		CHECK(tx_isp_awb_satw_scale(prec, w, s, m) == ref_v, "satw scale prec %u w %u s %u m %u", prec, w, s, m);
	}
	printf("awb_ext_host: C sat leaf vs T32 t32_awb_sat_weight: %u zones; scale vs T41 fixed helpers: 20000 cases\n", cases);
}

static void test_hold(void)
{
	unsigned int seq, f, frames = 0;

	for (seq = 0; seq < 300; seq++) {
		struct tx_isp_awb_hold h;
		unsigned int prec = 16, fraction = 4;

		memset(&h, 0, sizeof(h)); memset(P, 0, sizeof(P)); memset(Sx, 0, sizeof(Sx));
		put16(P + 0xcd6, 1); put16(P + 0xcd8, 0); put16(P + 0xcda, 0);
		for (f = 0; f < 40; f++) {
			unsigned int ratio[2] = { rr(0x4000, 0x30000), rr(0x4000, 0x30000) };
			unsigned int failed = f && rnd() % 3 == 0, r = ratio[0], b = ratio[1], t[2], i;

			if (t41_awb_long_history(P, Sx, ratio, failed, prec, fraction, 0)) {
				CHECK(0, "t41_awb_long_history rejected");
				break;
			}
			tx_isp_awb_hold_point(1, failed, &r, &b, &h);
			for (i = 0; i < 2; i++) {
				unsigned int x = i ? b : r;
				unsigned int inv = (unsigned int)((((unsigned long long)1 << prec) << prec) / x);

				t[i] = (inv + (1U << (fraction - 1))) >> fraction;
			}
			CHECK(get32(P + 0xc) == t[0] && get32(P + 0x10) == t[1],
			      "hold seq %u frame %u failed %u: T41 target %u %u, held %u %u", seq, f, failed, get32(P + 0xc),
			      get32(P + 0x10), t[0], t[1]);
			frames++;
		}
		CHECK(h.held <= h.fallback, "hold counters");
	}
	{	/* enable 0: never changes the point */
		struct tx_isp_awb_hold h;
		unsigned int r = 5, b = 6;

		memset(&h, 0, sizeof(h));
		tx_isp_awb_hold_point(0, 0, &r, &b, &h);
		r = 7; b = 8;
		CHECK(!tx_isp_awb_hold_point(0, 1, &r, &b, &h) && r == 7 && b == 8 && h.fallback == 1, "hold off");
	}
	printf("awb_ext_host: A' hold leaf vs T41 t41_awb_long_history: %u frames\n", frames);
}

/* tiziano-1 adapter */
static unsigned int th_hi[4], th_lo[4], th_in[4], para_ot[2], para_in[2], mesh_ot[225], mesh_in[225], wght[225];
static unsigned int mode3[3], st_r[225], st_g[225], st_b[225], st_p[225], mf[6], wbs[2], ppos[2];

static void fill_tables(void)
{
	unsigned int i, m0 = rr(1, 100);

	for (i = 0; i < 4; i++) { th_hi[i] = rr(0, 9000); th_lo[i] = rr(0, 9000); th_in[i] = rr(0, 9000); }
	para_ot[0] = rr(0, 2); para_ot[1] = rr(0, 0x100); para_in[0] = rr(0, 1); para_in[1] = rr(0, 0x100);
	for (i = 0; i < 225; i++) { mesh_ot[i] = rr(0, 1024); mesh_in[i] = rr(0, 1024); wght[i] = rr(0, 8); }
	mode3[0] = m0; mode3[1] = m0 + rr(0, 200); mode3[2] = rr(0, 400);
	mf[4] = rr(0x40, 0x300); mf[5] = rr(0x40, 0x300); wbs[0] = rr(0x300, 0x900); wbs[1] = rr(0x300, 0x900);
	ppos[0] = 10;
}

static void fill_stats(void)
{
	unsigned int i, gm;

	for (i = 0; i < 225; i++) {
		gm = rr(1, 4000);
		st_p[i] = rnd() % 20 ? rr(0, 4000) : 0;
		st_g[i] = rnd() % 30 ? gm * 8 : 0;
		st_r[i] = gm * rr(2, 20); st_b[i] = gm * rr(2, 20);
	}
}

static void test_adapter(void)
{
	static struct tx_isp_awb_t1x_state s;
	static unsigned int snap[4 * 3 + 4 + 225 * 3], snap2[sizeof(snap) / 4];
	struct tx_isp_awb_t1x_tab t = { th_hi, th_lo, th_in, para_ot, para_in, mesh_ot, mesh_in, wght, mode3,
					st_r, st_g, st_b, st_p, mf, wbs, ppos, 50, 0, 0 };
	unsigned int k, blended = 0, weighted = 0, meshed = 0, i;

#define SNAP(d) do { unsigned int *o = d; memcpy(o, th_hi, 16); memcpy(o + 4, th_lo, 16); memcpy(o + 8, th_in, 16); \
		memcpy(o + 12, para_ot, 8); memcpy(o + 14, para_in, 8); memcpy(o + 16, mesh_ot, 900); \
		memcpy(o + 16 + 225, mesh_in, 900); memcpy(o + 16 + 450, wght, 900); } while (0)
	memset(&s, 0, sizeof(s));
	for (k = 0; k < 5000; k++) {
		unsigned int b = k % 4 == 0 ? 0 : rr(0, 1), c = k % 4 == 0 ? 0 : rr(0, 2);

		if (k % 50 == 0)
			fill_tables();
		fill_stats();
		t.ev = rr(0, (mode3[1] + (mode3[1] - mode3[0]) / 3 + 20) << 10);
		t.t23 = rnd() % 5 == 0;
		SNAP(snap);
		tx_isp_awb_t1x_pre(b, c, &t, &s);
		if (!b && !c) {
			SNAP(snap2);
			CHECK(!memcmp(snap, snap2, sizeof(snap)) && !s.written, "switch off wrote frame %u", k);
		}
		if (s.written & 1) {	/* the stock pick holds the leaf output */
			unsigned int th[4], wgt[2];
			const unsigned int *pick = t.ev < mode3[0] << 10 ? snap : t.ev < mode3[1] << 10 ? snap + 4 : snap + 8;
			const unsigned int *pp = t.ev < mode3[1] << 10 ? snap + 12 : snap + 14;
			unsigned int *dst = t.ev < mode3[0] << 10 ? th_hi : t.ev < mode3[1] << 10 ? th_lo : th_in;
			unsigned int *pdst = t.ev < mode3[1] << 10 ? para_ot : para_in;

			memcpy(th, pick, 16); wgt[0] = pp[0]; wgt[1] = pp[1];
			tx_isp_awb_prior_t23(t.ev, mode3, snap, snap + 4, snap + 8, snap + 12, snap + 14, th, wgt);
			CHECK(!memcmp(dst, th, 16) && pdst[0] == wgt[0] && pdst[1] == wgt[1], "adapter B pick frame %u", k);
			blended++;
		}
		if (s.written & 2) {	/* mesh blend (our step) over [mode1, mode1 + span) */
			unsigned int st3 = (unsigned int)((int)(mode3[1] - mode3[0]) / 3), n3 = (t.ev >> 10) - mode3[1];

			CHECK(t.ev >> 10 >= mode3[1] && n3 < st3, "mesh blend outside its span frame %u", k);
			for (i = 0; i < 225; i++)
				CHECK(mesh_in[i] == tx_isp_awb_prior_mix(snap[16 + i], snap[16 + 225 + i], n3, st3),
				      "mesh blend zone %u frame %u", i, k);
			meshed++;
		}
		if (s.written & 4)
			weighted++;
		if (k % 97 == 5 && (s.written & 4)) {	/* a refresh between pre and post wins */
			wght[3] ^= 1;
			snap[16 + 450 + 3] = wght[3];
			for (i = 0; i < 225; i++)
				if (i != 3)
					snap[16 + 450 + i] = wght[i];
			tx_isp_awb_t1x_post(&t, &s);
			SNAP(snap2);
			CHECK(!memcmp(snap + 16 + 450, snap2 + 16 + 450, 900), "refresh undone frame %u", k);
			fill_tables();
			continue;
		}
		tx_isp_awb_t1x_post(&t, &s);
		SNAP(snap2);
		CHECK(!memcmp(snap, snap2, sizeof(snap)), "post did not restore frame %u (b %u c %u written)", k, b, c);
	}
	CHECK(blended > 500 && weighted > 500 && meshed > 50 && s.restore_skip > 0,
	      "adapter coverage: blended %u weighted %u meshed %u skip %u", blended, weighted, meshed, s.restore_skip);
	printf("awb_ext_host: tiziano-1 adapter: 5000 frames (switch off byte-identical, %u blended, %u mesh, %u weighted, restore ok)\n",
	       blended, meshed, weighted);
	{	/* C: a grey zone at the gains in effect keeps the full weight, a saturated one loses it */
		struct tx_isp_awb_t1x_state *ss = &s;

		fill_tables();
		mf[4] = 0x100; mf[5] = 0x100; wbs[0] = 0x400; wbs[1] = 0x400; ppos[0] = 10;	/* wb_static 1.0 (Q10): neutral ratio 0x100 << q */
		for (i = 0; i < 225; i++) {
			st_g[i] = 1000 * 64; st_r[i] = 1000 * 64; st_b[i] = 1000 * 64; st_p[i] = 1000; wght[i] = 4;
		}
		st_r[7] = 1000 * 200; st_b[7] = 1000 * 10;	/* strongly red zone */
		t.pix_th = 50;
		tx_isp_awb_t1x_pre(0, 1, &t, ss);
		CHECK(wght[0] == 4 * TX_ISP_AWB_T1X_SATW_K && wght[7] < wght[0] / 4, "satw effect grey %u red %u", wght[0], wght[7]);
		tx_isp_awb_t1x_post(&t, ss);
		CHECK(wght[0] == 4 && wght[7] == 4, "satw restore");
	}
}

/* T23 runtime hooks: switch off = stock pointer / no write; blend over [m1, m1 + span) */
static void test_t23(void)
{
	static unsigned int ot[225], in[225], ratio[450], pw[225], pw0[225];
	unsigned int k, i, blends = 0, weighted = 0;

	for (k = 0; k < 3000; k++) {
		unsigned int m0 = rr(1, 100), m1 = m0 + rr(0, 200), st = (m1 - m0) / 3, ev = rr(0, (m1 + st + 20) << 10);
		int indoor = ev >= m1 << 10;
		const unsigned int *m;

		for (i = 0; i < 225; i++) {
			ot[i] = rr(0, 1024); in[i] = rr(0, 1024);
			ratio[i] = rr(0x40, 0x300) << 10; ratio[225 + i] = rr(0x40, 0x300) << 10;
			pw0[i] = pw[i] = rnd() % 10 ? rr(1, 1024) : 0;
		}
		m = t23_awb_mesh_pick(0, indoor, ev, m0, m1, ot, in, &t23_awb_x);
		CHECK(m == (indoor ? in : ot), "t23 mesh pick off");
		m = t23_awb_mesh_pick(1, indoor, ev, m0, m1, ot, in, &t23_awb_x);
		if (indoor && st && (ev >> 10) < m1 + st) {
			for (i = 0; i < 225; i++)
				CHECK(m[i] == tx_isp_awb_prior_mix(ot[i], in[i], (ev >> 10) - m1, st), "t23 mesh blend");
			blends++;
		} else {
			CHECK(m == (indoor ? in : ot), "t23 mesh pick outside the span");
		}
		t23_awb_x.ref[0] = rr(0x80, 0x200); t23_awb_x.ref[1] = rr(0x80, 0x200);
		t23_awb_satw_hook(0, ratio, pw, 10, &t23_awb_x);
		CHECK(!memcmp(pw, pw0, sizeof(pw)), "t23 satw off wrote");
		t23_awb_satw_hook(1 + k % 2, ratio, pw, 10, &t23_awb_x);
		for (i = 0; i < 225; i++)
			CHECK(pw[i] <= pw0[i], "t23 satw raised a weight");
		weighted += !!memcmp(pw, pw0, sizeof(pw));
	}
	CHECK(blends > 100 && weighted > 1000, "t23 coverage %u %u", blends, weighted);
	printf("awb_ext_host: T23 runtime hooks: 3000 frames (off = stock, %u mesh blends, %u weighted)\n", blends, weighted);
}

/* #1136 "zone-cli": per line "q floor th[4] rp[15] bp[15] ctm[225] n (rg bg w) x n" (rg / bg clamped, Q q), prints the
 * n weights after the T23 vendor CT prior (tools/ko_emu/oracle_t23_awb_ctdet.py vs Tiziano_Awb_Ct_Detect) */
static int zone_cli(void)
{
	unsigned int q, fl, th[4], rp[15], bp[15], ctm[225], n, k, rg, bg, w, hi, lo;

	while (scanf("%u %u", &q, &fl) == 2) {
		for (k = 0; k < 4; k++)
			if (scanf("%u", &th[k]) != 1)
				return 2;
		for (k = 0; k < 15; k++)
			if (scanf("%u", &rp[k]) != 1)
				return 2;
		for (k = 0; k < 15; k++)
			if (scanf("%u", &bp[k]) != 1)
				return 2;
		for (k = 0; k < 225; k++)
			if (scanf("%u", &ctm[k]) != 1)
				return 2;
		if (scanf("%u", &n) != 1)
			return 2;
		tx_isp_awb_prior_t23_slopes(q, th, fl, &hi, &lo);
		for (k = 0; k < n; k++) {
			if (scanf("%u %u %u", &rg, &bg, &w) != 3)
				return 2;
			printf("%s%u", k ? " " : "", tx_isp_awb_prior_t23_zone(q, rg, bg, rp, bp, ctm, w, th, fl, hi, lo));
		}
		printf("\n");
	}
	return 0;
}

int main(int argc, char **argv)
{
	if (argc > 1 && !strcmp(argv[1], "prior-cli"))
		return prior_cli();
	if (argc > 1 && !strcmp(argv[1], "zone-cli"))
		return zone_cli();
	test_prior();
	test_satw();
	test_hold();
	test_adapter();
	test_t23();
	if (fails) {
		printf("awb_ext_host: %d failures\n", fails);
		return 1;
	}
	printf("awb_ext_host: all checks passed\n");
	return 0;
}
