/* openimp #1164 / #1133 / #1271: T41 AWB replay bench (OIMP Plus P1).
 *
 * Replays AWB statistics frames through the driver's own per-frame AWB code (t41_awb_frame_plus) on the host,
 * so every switch variant is judged on IDENTICAL statistics: no lamp, AE, JPEG or sampler noise.
 * A "scene" is what /proc/t41_awb_dump gives: [dma 32768][s 0xf54c][p 0x12e4] = the statistics bank and the
 * algorithm state / parameter block AFTER that frame.  Replaying a scene = running further frames on the same
 * statistics (a static scene), starting from any state.
 *
 * Inputs:  T41_AWB_BIN=<sensor bin> (synthetic scenes from the bin's own locus, always run in make check)
 *          T41_AWB_DUMPS="a.dump b.dump ..." (optional, real captures: awb_dump_req=1, cat /proc/t41_awb_dump)
 *          T41_AWB_REPLAY_TABLE=1 prints every number (default: summary lines + checks)
 *          T41_AWB_SAVE_DIR=<dir> also writes every synthetic scene as <name>.dump (same layout as the proc dump)
 * OFF (awb_mix = awb_sat_weight = 0) is t41_awb_frame byte for byte (t41_awb_plus_host part 2), and
 * t41_awb_frame is oracle-checked against the vendor tisp_awb_* chain: OFF = vendor-equivalent on this bench.
 *
 * Checks (synthetic scenes; real dumps print only):
 *  A  replay is deterministic (same start, same frames -> same gains)
 *  B  awb_mix 1 / 2 / 5 (frame-local scratch): the answer on a scene does not depend on the scene before it
 *     (after 120 frames the applied gains agree from every prehistory); the retired legacy mode-2 path
 *     (no clear) is printed for comparison
 *  C  awb_sat_weight 3 / 4 (white-balanced space): converges (no gain oscillation in the last 60 frames) and
 *     moves the grey point less than OFF when a saturated card fills 40 % of the frame
 *  D  awb_dim (P3) on the dim scenes, see the dim section
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../driver/t41/tx_isp_t41_awb_plus.h"

#define DMA_BYTES 32768U
#define S_BYTES T41_AWB_STATE_BYTES
#define P_BYTES T41_AWB_PARAM_BYTES
#define MAX_SCENES 24
#define WARM 60U
#define RUN 120U

struct scene {
	char name[40];
	unsigned char dma[DMA_BYTES];
	unsigned char s[S_BYTES] __attribute__((aligned(4)));
	unsigned char p[P_BYTES];
	unsigned int synthetic;
};

struct result {
	unsigned int ct, rg, bg;	/* final CT (p+0x28), applied gains p+0x14 / p+0x18 (Q8) */
	unsigned int er, eb;		/* estimator answer of the last frame as gains (Q8): 2^24 / detector ratio */
	unsigned int spread;		/* max - min of rg + bg over the last 60 frames */
	unsigned int settle;		/* first frame after which rg / bg stay within 1 of the final value */
	int ret;
};

static struct scene sc[MAX_SCENES];
static unsigned int nsc;
static unsigned char bin[P_BYTES];
static struct t41_awb_owned O;
static int fails, table;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); ++fails; } } while (0)

static void pack(unsigned char *dst, const unsigned int v[5])
{
	unsigned int w0 = (v[0] & 0x3fffff) | (v[1] << 22);
	unsigned int w1 = ((v[1] & 0x3fffff) >> 10) | (v[2] << 12);
	unsigned int w2 = ((v[2] & 0x3fffff) >> 20) | ((v[3] & 0x3fffff) << 2) | ((v[4] & 0xff) << 24);
	unsigned int w3 = (v[4] >> 8) & 0x3f;
	t41_ae_put32(dst, w0); t41_ae_put32(dst + 4, w1); t41_ae_put32(dst + 8, w2); t41_ae_put32(dst + 12, w3);
}

/* one zone: 8-bit means r / g / b over n pixels, every luminance class and both kinds */
static void zone(unsigned char *dma, unsigned int z, unsigned int r, unsigned int g, unsigned int b, unsigned int n)
{
	unsigned int i, kind, v[5] = { r * n, g * n, b * n, g * n, n };
	for (i = 0; i < 4; ++i)
		for (kind = 0; kind < 2; ++kind)
			pack(dma + z * 128 + i * 32 + kind * 16, v);
}

static int load_bin(const char *path)
{
	FILE *f = fopen(path, "rb");
	if (!f) return -1;
	if (fseek(f, 64 + 0xd18, SEEK_SET) || fread(bin, 1, sizeof(bin), f) != sizeof(bin)) { fclose(f); return -1; }
	fclose(f);
	return 0;
}

static int cold(void)
{
	struct t41_awb_register w[T41_AWB_HARDWARE_WORDS];
	unsigned int n;
	memset(&O, 0, sizeof(O));
	if (t41_awb_cold(&O, bin, sizeof(bin), 2560, 1920) || t41_awb_hardware(&O, 1, w, &n) ||
	    t41_awb_yweight_owned(&O)) return -1;
	return 0;
}

/* legacy (2026-12-07 next) awb_mix mapping without the scratch clear: the old t41_awb_plus_enter + t41_awb_frame */
static int frame_legacy(struct t41_awb_owned *o, const unsigned char *dma, unsigned int mix)
{
	struct t41_awb_frame_buffers b = t41_awb_buffers(o);
	struct t41_awb_register w[T41_AWB_FRAME_WORDS];
	unsigned int n, rgb[3] = { 0, 0, 0 }, save[3] = { t41_tmo_le32(o->p + 0x120), t41_tmo_le32(o->p + 0x138),
		t41_tmo_le32(o->p + 0x13c) };
	int ret;
	t41_ae_put32(o->p + 0x120, 2);
	if (mix == 2) { t41_ae_put32(o->p + 0x138, 2); t41_ae_put32(o->p + 0x13c, 1); }
	else if (mix >= 3) { t41_ae_put32(o->p + 0x138, mix - 3); t41_ae_put32(o->p + 0x13c, 0); }
	ret = t41_awb_frame(&b, o->red, o->blue, dma, DMA_BYTES, rgb, w, &n);
	t41_ae_put32(o->p + 0x120, save[0]); t41_ae_put32(o->p + 0x138, save[1]); t41_ae_put32(o->p + 0x13c, save[2]);
	return ret;
}

/* Run `frames` frames of scene `x` starting from the state of scene `from` (s and p), with the switches. */
static unsigned int g_dim;	/* awb_dim for replay() */
static unsigned int g_band;	/* awb_band_freeze for replay() (#1273) */
static struct result replay(unsigned int from, unsigned int x, unsigned int mix, unsigned int sat,
		unsigned int frames, int legacy)
{
	struct result r = { 0, 0, 0, 0, 0, 0, 0, 0 };
	static unsigned int rg[1024], bg[1024];
	unsigned int f, lo = ~0U, hi = 0;
	memset(&O, 0, sizeof(O));
	memcpy(O.s, sc[from].s, S_BYTES);
	memcpy(O.p, sc[from].p, P_BYTES);
	for (f = 0; f < frames && f < 1024; ++f) {
		struct t41_awb_frame_buffers b = t41_awb_buffers(&O);
		struct t41_awb_register w[T41_AWB_FRAME_WORDS];
		unsigned int n, rgb[3] = { 0, 0, 0 };
		r.ret = legacy ? frame_legacy(&O, sc[x].dma, mix) :
			t41_awb_frame_plus(&b, O.red, O.blue, sc[x].dma, DMA_BYTES, rgb, w, &n, mix, sat, g_dim, g_band);
		if (r.ret) return r;
		rg[f] = t41_tmo_le32(O.p + 0x14); bg[f] = t41_tmo_le32(O.p + 0x18);
	}
	r.ct = t41_tmo_le32(O.p + 0x28); r.rg = rg[frames - 1]; r.bg = bg[frames - 1];
	r.er = t41_awb_long_diag[1] ? (unsigned int)(((1ULL << 24) + t41_awb_long_diag[1] / 2) / t41_awb_long_diag[1]) : 0;
	r.eb = t41_awb_long_diag[2] ? (unsigned int)(((1ULL << 24) + t41_awb_long_diag[2] / 2) / t41_awb_long_diag[2]) : 0;
	for (f = frames > 60 ? frames - 60 : 0; f < frames; ++f) {
		if (rg[f] + bg[f] < lo) lo = rg[f] + bg[f];
		if (rg[f] + bg[f] > hi) hi = rg[f] + bg[f];
	}
	r.spread = hi - lo;
	r.settle = frames;
	for (f = frames; f-- > 0;) {
		if (rg[f] + 1 < r.rg || rg[f] > r.rg + 1 || bg[f] + 1 < r.bg || bg[f] > r.bg + 1) break;
		r.settle = f;
	}
	return r;
}

/* ---- synthetic scenes from the bin's locus (part 3 of t41_awb_plus_host: ~2800 K and ~6400 K) ---- */
struct light { const char *name; unsigned int rr, bb; };	/* raw R/G, B/G of a grey, x128 */
static const struct light L[3] = { { "2800K", 108, 48 }, { "4100K", 96, 63 }, { "6400K", 84, 78 } };
/* object reflectance relative to grey, x128 (applied to raw R / B of the light) */
struct object { const char *name; unsigned int kr, kb; };
/* near-locus colours (they pass the grey gate and pull the estimate): skin / wood, sky blue, olive */
static const struct object OBJ[3] = { { "skin", 160, 85 }, { "sky", 100, 170 }, { "olive", 105, 70 } };

static unsigned int clamp255(unsigned int v) { return v > 250 ? 250 : v; }

/* grey scene with an optional saturated card covering `share` % of the zones (left columns) */
static void synth(struct scene *z, const struct light *l, const struct object *o, unsigned int share,
		unsigned int level, unsigned int offset)
{
	unsigned int rows = t41_tmo_le16(bin + 0xc6e), cols = t41_tmo_le16(bin + 0xc72), i;
	memset(z->dma, 0, sizeof(z->dma));
	for (i = 0; i < rows * cols; ++i) {
		unsigned int g = (90 + (i * 7) % 60) * level / 100, r = g * l->rr / 128, b = g * l->bb / 128;
		if (o && (i % cols) < share * cols / 100) {
			r = r * o->kr / 128; b = b * o->kb / 128;
		}
		zone(z->dma, i, clamp255(r + offset), clamp255(g + offset), clamp255(b + offset), 4000);
	}
}

static int add_synth(const char *name, const struct light *l, const struct object *o, unsigned int share,
		unsigned int level, unsigned int offset)
{
	struct scene *z = &sc[nsc];
	unsigned int f;
	snprintf(z->name, sizeof(z->name), "%s", name);
	synth(z, l, o, share, level, offset);
	if (cold()) return -1;
	for (f = 0; f < WARM; ++f) {	/* vendor (OFF) frames until the state is what a dump of this scene holds */
		struct t41_awb_frame_buffers b = t41_awb_buffers(&O);
		struct t41_awb_register w[T41_AWB_FRAME_WORDS];
		unsigned int n, rgb[3] = { 0, 0, 0 };
		if (t41_awb_frame(&b, O.red, O.blue, z->dma, DMA_BYTES, rgb, w, &n)) return -1;
	}
	memcpy(z->s, O.s, S_BYTES); memcpy(z->p, O.p, P_BYTES);
	z->synthetic = 1;
	if (getenv("T41_AWB_SAVE_DIR")) {	/* write the scene in the /proc/t41_awb_dump layout (tool checks) */
		char path[512];
		FILE *f;
		snprintf(path, sizeof(path), "%s/%s.dump", getenv("T41_AWB_SAVE_DIR"), name);
		f = fopen(path, "wb");
		if (f) { fwrite(z->dma, 1, DMA_BYTES, f); fwrite(z->s, 1, S_BYTES, f); fwrite(z->p, 1, P_BYTES, f); fclose(f); }
	}
	++nsc;
	return 0;
}

static int add_dump(const char *path)
{
	struct scene *z = &sc[nsc];
	FILE *f = fopen(path, "rb");
	const char *base = strrchr(path, '/');
	if (!f) return -1;
	if (fread(z->dma, 1, DMA_BYTES, f) != DMA_BYTES || fread(z->s, 1, S_BYTES, f) != S_BYTES ||
	    fread(z->p, 1, P_BYTES, f) != P_BYTES) { fclose(f); return -1; }
	fclose(f);
	snprintf(z->name, sizeof(z->name), "%s", base ? base + 1 : path);
	z->synthetic = 0;
	++nsc;
	return 0;
}

static int find(const char *name)
{
	unsigned int i;
	for (i = 0; i < nsc; ++i) if (!strcmp(sc[i].name, name)) return (int)i;
	return -1;
}

/* B: history independence */
static void part_b(void)
{
	static const unsigned int mixes[4] = { 0, 1, 2, 5 };
	unsigned int x, y, m, legacy;
	printf("B: awb_mix history: max spread of the estimator answer (gains R+B, Q8) over every prehistory, %u frames\n", RUN);
	for (legacy = 0; legacy < 2; ++legacy) for (m = 0; m < 4; ++m) {
		unsigned int worst = 0, worst_ct = 0, mix = mixes[m];
		char line[512];
		int at = 0;
		if (legacy && !mix) continue;
		at += snprintf(line + at, sizeof(line) - at, "B: %s awb_mix=%u:", legacy ? "legacy (no clear)" : "new              ", mix);
		for (x = 0; x < nsc; ++x) {
			unsigned int lo = ~0U, hi = 0, clo = ~0U, chi = 0;
			if (!sc[x].synthetic) continue;
			for (y = 0; y < nsc; ++y) {
				struct result r;
				if (!sc[y].synthetic) continue;
				r = replay(y, x, mix, 0, RUN, legacy);
				CHECK(!r.ret, "B replay %s after %s mix %u", sc[x].name, sc[y].name, mix);
				if (r.er + r.eb < lo) lo = r.er + r.eb;
				if (r.er + r.eb > hi) hi = r.er + r.eb;
				if (r.ct < clo) clo = r.ct;
				if (r.ct > chi) chi = r.ct;
			}
			if (hi - lo > worst) worst = hi - lo;
			if (chi - clo > worst_ct) worst_ct = chi - clo;
			if (table) printf("B:   %-18s %s mix %u: gains spread %u, CT %u..%u K\n", sc[x].name,
					  legacy ? "legacy" : "new", mix, hi - lo, clo, chi);
		}
		printf("%s worst gain spread %u, worst CT spread %u K\n", line, worst, worst_ct);
		if (!legacy && mix) CHECK(worst <= 1, "awb_mix=%u depends on the scene history (gain spread %u)", mix, worst);
	}
}

/* E (info): applied gains vs the estimator answer after RUN frames, OFF, every prehistory: the vendor long path
 * re-targets only when one frame's averaged target moves more than p+0xcd8 / 0xcda and freezes once the raw
 * history repeats, so a slow approach can stop short of the answer (vendor-equal, t41_awb_long_history) */
static void part_e(void)
{
	unsigned int band;
	for (band = 0; band <= 1; ++band) {
		unsigned int x, y, worst = 0, n = 0, wx = 0, wy = 0;
		g_band = band;
		for (x = 0; x < nsc; ++x) for (y = 0; y < nsc; ++y) {
			struct result r;
			unsigned int gap;
			if (!sc[x].synthetic || !sc[y].synthetic) continue;
			r = replay(y, x, 0, 0, RUN, 0);
			gap = (r.rg > r.er ? r.rg - r.er : r.er - r.rg) + (r.bg > r.eb ? r.bg - r.eb : r.eb - r.bg);
			if (gap > 2) ++n;
			if (gap > worst) { worst = gap; wx = x; wy = y; }
		}
		printf("E: %s: applied gains short of the estimator answer by > 2 (Q8, R+B) in %u scene pairs, worst %u (%s after %s)\n",
		       band ? "awb_band_freeze=1" : "OFF", n, worst, sc[wx].name, sc[wy].name);
		g_band = 0;
		if (band) {
			unsigned int dead = t41_tmo_le16(sc[0].p + 0xcd8);
			if (t41_tmo_le16(sc[0].p + 0xcda) > dead) dead = t41_tmo_le16(sc[0].p + 0xcda);
			CHECK(worst <= dead, "awb_band_freeze=1 leaves gains %u short (> dead band %u, #1273)", worst, dead);
		}
	}
}

/* C: saturation weight */
static void part_c(void)
{
	static const char *lights[2] = { "2800K", "6400K" };
	unsigned int sat, li, oi, off_total = 0;
	printf("C: awb_sat_weight: grey-point shift |estimate(card 40 %%) - estimate(no card)| gains R+B (Q8); applied-gain spread / settle frames\n");
	for (sat = 0; sat <= T41_AWB_SAT_MAX; ++sat) {
		unsigned int total = 0, worst_spread = 0, worst_settle = 0;
		char line[256];
		int at = snprintf(line, sizeof(line), "C: sat=%u", sat);
		for (li = 0; li < 2; ++li) {
			char nm[40];
			int plain, card;
			struct result rp, rc;
			snprintf(nm, sizeof(nm), "grey-%s", lights[li]);
			plain = find(nm);
			rp = replay(plain, plain, 0, sat, RUN, 0);
			CHECK(!rp.ret, "C plain %s", nm);
			for (oi = 0; oi < 3; ++oi) {
				unsigned int d;
				snprintf(nm, sizeof(nm), "%s-%s-40", OBJ[oi].name, lights[li]);
				card = find(nm);
				rc = replay(plain, card, 0, sat, RUN, 0);
				CHECK(!rc.ret, "C card %s", nm);
				d = (rc.er > rp.er ? rc.er - rp.er : rp.er - rc.er) + (rc.eb > rp.eb ? rc.eb - rp.eb : rp.eb - rc.eb);
				total += d;
				if (rc.spread > worst_spread) worst_spread = rc.spread;
				if (rc.settle > worst_settle) worst_settle = rc.settle;
				at += snprintf(line + at, sizeof(line) - at, " %s/%s %u", OBJ[oi].name, lights[li], d);
			}
		}
		printf("%s | sum %u, spread %u, settle %u\n", line, total, worst_spread, worst_settle);
		if (!sat) off_total = total;
		if (sat >= 3) {
			CHECK(worst_spread <= 2, "awb_sat_weight=%u oscillates (spread %u)", sat, worst_spread);
			CHECK(total <= off_total, "awb_sat_weight=%u moves the grey point more than OFF (%u > %u)", sat, total, off_total);
		}
	}
}

/* CT step: settle frames from the 6400 K state into 2800 K and back, per switch */
static void part_step(void)
{
	static const unsigned int mix[7] = { 0, 1, 2, 5, 0, 0, 0 }, sat[7] = { 0, 0, 0, 0, 2, 3, 4 };
	int c = find("grey-2800K"), w = find("grey-6400K");
	unsigned int i;
	for (i = 0; i < 7; ++i) {
		struct result a = replay((unsigned int)w, (unsigned int)c, mix[i], sat[i], RUN, 0);
		struct result b = replay((unsigned int)c, (unsigned int)w, mix[i], sat[i], RUN, 0);
		printf("step: mix=%u sat=%u: 6400->2800 K settle %u frames (CT %u), 2800->6400 K settle %u frames (CT %u)\n",
		       mix[i], sat[i], a.settle, a.ct, b.settle, b.ct);
	}
}

/* D: awb_dim on a synthetic high-gain scene: the darker half of the zones drifts towards the noise floor
 * (R/G x0.90, B/G x1.12, like the 15 % box dump), sensor gain index 6; reference = the same scene without drift */
static void part_d(void)
{
	int ref = find("grey-2800K"), drift = find("dimdrift-2800K");
	struct result o, d, r, o0, d0;
	unsigned int eo, ed;
	g_dim = 0; o = replay((unsigned int)drift, (unsigned int)drift, 0, 0, RUN, 0);
	g_dim = 1; d = replay((unsigned int)drift, (unsigned int)drift, 0, 0, RUN, 0);
	g_dim = 0; r = replay((unsigned int)ref, (unsigned int)ref, 0, 0, RUN, 0);
	g_dim = 1; d0 = replay((unsigned int)ref, (unsigned int)ref, 0, 0, RUN, 0);	/* low gain: must equal OFF */
	g_dim = 0; o0 = r;
	eo = (o.er > r.er ? o.er - r.er : r.er - o.er) + (o.eb > r.eb ? o.eb - r.eb : r.eb - o.eb);
	ed = (d.er > r.er ? d.er - r.er : r.er - d.er) + (d.eb > r.eb ? d.eb - r.eb : r.eb - d.eb);
	printf("D: awb_dim high-gain drift scene: error of the estimate vs the no-drift answer (R+B, Q8): OFF %u (%u K), awb_dim=1 %u (%u K), reference %u K\n",
	       eo, o.ct, ed, d.ct, r.ct);
	CHECK(ed * 2 <= eo, "awb_dim does not halve the dim-light drift (%u vs OFF %u)", ed, eo);
	CHECK(d0.er == o0.er && d0.eb == o0.eb && d0.ct == o0.ct, "awb_dim changes the answer at low gain");
}

/* real dumps: OFF vs every switch on the dump itself (start = the dump's own state); CT and the estimator answer
 * as gains (Q8), not the applied gains (those can freeze short of it, #1273) */
static void part_dumps(void)
{
	static const unsigned int mix[8] = { 0, 1, 2, 5, 0, 0, 0, 0 }, sat[8] = { 0, 0, 0, 0, 2, 3, 4, 0 };
	unsigned int x, i;
	for (x = 0; x < nsc; ++x) {
		if (sc[x].synthetic) continue;
		printf("dump %-24s", sc[x].name);
		for (i = 0; i < 8; ++i) {
			struct result r;
			g_dim = i == 7;
			r = replay(x, x, mix[i], sat[i], RUN, 0);
			printf(" %s%u s%u: %u K est %u/%u", g_dim ? "dim1 m" : "m", mix[i], sat[i], r.ct, r.er, r.eb);
		}
		g_dim = 0;
		printf("\n");
	}
}

int main(void)
{
	const char *path = getenv("T41_AWB_BIN"), *dumps = getenv("T41_AWB_DUMPS");
	unsigned int li, oi;
	table = getenv("T41_AWB_REPLAY_TABLE") != NULL;
	if (!path || load_bin(path)) {
		printf("t41_awb_replay_host: SKIP (set T41_AWB_BIN to a T41 sensor bin)\n");
		return 0;
	}
	for (li = 0; li < 3; ++li) {
		char nm[40];
		snprintf(nm, sizeof(nm), "grey-%s", L[li].name);
		CHECK(!add_synth(nm, &L[li], NULL, 0, 100, 0), "synth %s", nm);
	}
	for (li = 0; li < 3; li += 2) for (oi = 0; oi < 3; ++oi) {
		char nm[40];
		snprintf(nm, sizeof(nm), "%s-%s-40", OBJ[oi].name, L[li].name);
		CHECK(!add_synth(nm, &L[li], &OBJ[oi], 40, 100, 0), "synth %s", nm);
	}
	/* dim drift scene: grey 2800 K, darker half of the zones drift, high sensor gain */
	{
		struct scene *z = &sc[nsc];
		unsigned int rows = t41_tmo_le16(bin + 0xc6e), cols = t41_tmo_le16(bin + 0xc72), i, f;
		snprintf(z->name, sizeof(z->name), "dimdrift-2800K");
		memset(z->dma, 0, sizeof(z->dma));
		for (i = 0; i < rows * cols; ++i) {
			unsigned int g = (i & 1) ? 70 : 32, rr = L[0].rr, bb = L[0].bb;
			if (!(i & 1)) { rr = rr * 90 / 100; bb = bb * 112 / 100; }
			zone(z->dma, i, g * rr / 128, g, g * bb / 128, 4000);
		}
		CHECK(!cold(), "cold");
		t41_ae_put32(O.s + 0xea9c, 6U << 16);
		for (f = 0; f < WARM; ++f) {
			struct t41_awb_frame_buffers b = t41_awb_buffers(&O);
			struct t41_awb_register w[T41_AWB_FRAME_WORDS];
			unsigned int n, rgb[3] = { 0, 0, 0 };
			CHECK(!t41_awb_frame(&b, O.red, O.blue, z->dma, DMA_BYTES, rgb, w, &n), "dim warm");
		}
		memcpy(z->s, O.s, S_BYTES); memcpy(z->p, O.p, P_BYTES); z->synthetic = 2; ++nsc;
	}
	if (fails) return 1;
	/* A: determinism */
	{
		struct result a = replay(0, 3, 5, 4, RUN, 0), b = replay(0, 3, 5, 4, RUN, 0);
		CHECK(a.ct == b.ct && a.rg == b.rg && a.bg == b.bg && a.settle == b.settle, "A: replay not deterministic");
		printf("A: replay deterministic (%u scenes from the bin)\n", nsc);
	}
	part_b();
	part_e();
	part_c();
	part_step();
	part_d();
	if (dumps && *dumps) {
		char list[4096], *tok;
		snprintf(list, sizeof(list), "%s", dumps);
		for (tok = strtok(list, " "); tok && nsc < MAX_SCENES; tok = strtok(NULL, " "))
			CHECK(!add_dump(tok), "dump %s", tok);
		part_dumps();
	}
	if (fails) { printf("t41_awb_replay_host: %d FAILED\n", fails); return 1; }
	printf("t41_awb_replay_host: PASS\n");
	return 0;
}
