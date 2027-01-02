/*
 * openimp #1133: scenes in which the stock T31 colour temperature detection fails or runs on hardly any evidence, and
 * what awb_gw_fallback 2 (hold) and 4 (hold and follow) make of them.  The detector is the driver's own code (same
 * extraction as t31_awb_simd_host_test), the zone statistics come from a small scene model: zone colour = light point x
 * material ratio, 64 samples per zone with +-8 % scatter, samples outside the hardware colour window are not counted
 * (registers 0xb028 / 0xb02c), zones with too few samples are cleared as in Tiziano_awb_fpga.
 * Error = distance from the point the stock detector gives for the same room without the object in the same light: an
 * object must not change the colours of the picture.  The stock answer to a failure is the calibration point (near
 * 4700 K here), so 5000 K light hides the fault; 3000 K and 6500 K show it.
 * Argument: a T31 sensor file (real calibration); without one a synthetic calibration is used.  -v prints the table.
 */
#define main simd_main
#include "t31_awb_simd_host_test.c"
#undef main
#include "../driver/t31/tx_isp_t31_awb_gwfb.h"

static u32 c_rg[15], c_bg[15], c_mesh[225], c_ct[225], c_sp[225], c_lut[514], c_ls[20], c_lsn, c_q = 10;
static u32 c_th[4] = { 3000, 2500, 10500, 12000 }, c_para[2] = { 0, 8 }, c_dis[3] = { 1, 2048, 1536 };
static u32 win_r[2] = { 160, 410 }, win_b[2] = { 122, 413 };
/* light points in axis units: 2700, 3000, 4000, 5000, 6500 K */
static const int lights[5][2] = { { 343, 178 }, { 319, 188 }, { 270, 228 }, { 246, 256 }, { 216, 325 } };
enum { L27, L30, L40, L50, L65 };
struct mat { const char *name; double r, b; };
static const struct mat mats[] = { { "grey", 1, 1 }, { "wood", 1.30, .68 }, { "skin", 1.25, .75 }, { "foliage", .85, .55 },
	{ "green card", .62, .62 }, { "red card", 2.1, .75 }, { "blue card", .62, 1.55 }, { "orange card", 1.75, .45 },
	{ "magenta card", 1.45, 1.40 }, { "cyan card", .60, 1.15 } };
enum { GREY, WOOD, SKIN, FOLI, GREEN, RED, BLUE, ORANGE, MAGENTA, CYAN };

static u32 u32at(const unsigned char *p, unsigned o) { u32 v; memcpy(&v, p + 24 + o, 4); return v; }

static int calib(const char *path)
{
	static unsigned char b[400000];
	unsigned i, j;
	FILE *f;

	if (path) {
		f = fopen(path, "rb");
		if (!f || fread(b, 1, sizeof(b), f) < 0x3000)
			return -1;
		fclose(f);
		for (i = 0; i < 15; i++) { c_rg[i] = u32at(b, 0x1168 + 4 * i); c_bg[i] = u32at(b, 0x11a4 + 4 * i); }
		for (i = 0; i < 225; i++) { c_mesh[i] = u32at(b, 0x122c + 4 * i); c_ct[i] = u32at(b, 0x15b0 + 4 * i); c_sp[i] = u32at(b, 0x1934 + 4 * i); }
		for (i = 0; i < 20; i++) c_ls[i] = u32at(b, 0x1114 + 4 * i);
		for (i = 0; i < 514; i++) c_lut[i] = u32at(b, 0x203c + 4 * i);
		c_lsn = u32at(b, 0x1164); c_q = u32at(b, 0x10d0) & 31;
		return 0;
	}
	for (i = 0; i < 15; i++) { c_rg[i] = 194 + i * 13; c_bg[i] = 166 + i * 15; }
	for (i = 0; i < 15; i++) for (j = 0; j < 15; j++) {
		double best = 1e9, ct = 0; int k, t;
		for (k = 0; k < 4; k++) for (t = 0; t <= 20; t++) {
			double x = lights[k][0] + (lights[k + 1][0] - lights[k][0]) * t / 20., y = lights[k][1] + (lights[k + 1][1] - lights[k][1]) * t / 20.;
			static const double mired[5] = { 370, 333, 250, 200, 154 };
			double d = ((double)c_rg[j] - x) * ((double)c_rg[j] - x) + ((double)c_bg[i] - y) * ((double)c_bg[i] - y);
			if (d < best) { best = d; ct = mired[k] + (mired[k + 1] - mired[k]) * t / 20.; }
		}
		c_mesh[i * 15 + j] = best < 200 ? 256 : best < 500 ? 128 : best < 900 ? 30 : best < 1400 ? 4 : 0;
		c_ct[i * 15 + j] = (u32)ct; c_sp[i * 15 + j] = 1;
	}
	for (i = 0; i < 514; i++) c_lut[i] = i < 50 ? 256 : 256 * 50 / i;
	c_ls[0] = 263; c_ls[1] = 232; c_lsn = 1;
	return 0;
}

/* frame description: cover = share of zones behind the object (0..1), obj / obj2 = material(s), light */
struct fr { double cover; int obj, light; double rest; /* share of the remaining zones that are grey */ int lit; };
static u32 z_rg[225], z_bg[225], z_pix[225];
static double lx, ly;

static void frame(const struct fr *s, double mix, int light_to, u32 seed)
{
	u32 i, k;

	lx = lights[s->light][0] + (lights[light_to][0] - lights[s->light][0]) * mix;
	ly = lights[s->light][1] + (lights[light_to][1] - lights[s->light][1]) * mix;
	rng = seed;
	for (i = 0; i < 225; i++) {
		u32 h = (i * 2654435761u) >> 8, n = 0;
		const struct mat *m = &mats[GREY];
		double sr = 0, sb = 0;

		if (((i % 15) + .5) / 15. < s->cover) m = &mats[s->obj];
		else if ((h % 1000) / 1000. >= s->rest) m = &mats[(h >> 10) % 2 ? WOOD : SKIN];
		for (k = 0; k < 64 && s->lit; k++) {
			double r = lx * m->r * (1 + ((int)(rnd() % 161) - 80) / 1000.), b = ly * m->b * (1 + ((int)(rnd() % 161) - 80) / 1000.);
			if (r < win_r[0] || r > win_r[1] || b < win_b[0] || b > win_b[1]) continue;
			sr += r; sb += b; n++;
		}
		z_pix[i] = n > 2 ? n * 8 : 0;
		z_rg[i] = n > 2 ? (u32)(sr / n * (1 << c_q)) : 0;
		z_bg[i] = n > 2 ? (u32)(sb / n * (1 << c_q)) : 0;
	}
}

static struct tx_isp_awb_follow fo;
static struct t31_awb_gwfb_ws ws;
static struct t31_awb_gwfb_stat gs;
static u32 last_status, last_ev;

static double ref_r[5], ref_b[5], want_r, want_b;
static u32 pub[2];

static double one(int mode)	/* error of the published light point, % (worse axis) */
{
	u32 tmp[450], out[2] = { 256, 256 }, ct = 5000, st = 0, cl[6] = { 0, 300, 300, 300, 2, 10 }, q = c_q;
	const struct t31_awb_gwfb_in gi = { tmp, z_pix, c_rg, c_bg, c_ct, c_sp, c_lut, c_q, 1 };
	const struct tx_isp_awb_follow_in fi = { z_rg, z_bg, z_pix, c_sp, c_rg, c_bg, c_mesh, c_q };
	double a, b;

	memcpy(tmp, z_rg, sizeof(z_rg)); memcpy(tmp + 225, z_bg, sizeof(z_bg));
	Tiziano_Awb_Ct_Detect(tmp, z_pix, c_ls, c_lsn, c_th, c_para, c_mesh, 15, 15, c_rg, c_bg, c_ct, c_sp, c_dis, &ct,
			      c_lut, &q, cl, out, &st);
	last_status = st; last_ev = tx_isp_awb_follow_evidence(&fi);
	t31_awb_gwfb_apply(mode, &gi, &st, out, &ct, &gs, &ws);
	if (mode == 4) t31_awb_follow_apply(&fo, &fi, c_ct, &st, out, &ct);
	pub[0] = out[0]; pub[1] = out[1];
	a = (out[0] / want_r - 1) * 100; b = (out[1] / want_b - 1) * 100;
	a = a < 0 ? -a : a; b = b < 0 ? -b : b;
	return a > b ? a : b;
}

/* 60 frames without the object, 30 frames sliding in, 60 standing, light change to l2 over 10 frames, 60 standing, away, 30 */
struct scene { const char *name; double cover, rest; int obj, l1, l2, kind; };
enum { ORD, FAIL, WEAK, LIMIT };	/* ordinary scene / detection fails / hardly any evidence / looks like a lamp: not solved */
static const struct scene scenes[] = {
	{ "room, no object, 5000 K", 0, .4, GREY, L50, L50, ORD }, { "room, 5000 -> 3000 K", 0, .4, GREY, L50, L30, ORD },
	{ "room, 3000 -> 6500 K", 0, .4, GREY, L30, L65, ORD }, { "half green, 5000 K", .5, .4, GREEN, L50, L50, ORD },
	{ "half red, 3000 K", .5, .4, RED, L30, L30, ORD },
	{ "full green card, 3000 K", 1, .4, GREEN, L30, L30, FAIL }, { "full green card, 6500 K", 1, .4, GREEN, L65, L65, FAIL },
	{ "full red card, 3000 K", 1, .4, RED, L30, L30, FAIL }, { "full blue card, 5000 K", 1, .4, BLUE, L50, L50, LIMIT },
	{ "full magenta card, 5000 K", 1, .4, MAGENTA, L50, L50, FAIL },
	{ "foliage 100 %, 6500 K", 1, .4, FOLI, L65, L65, WEAK }, { "foliage 100 %, 3000 K", 1, .4, FOLI, L30, L30, FAIL },
	{ "full cyan card, 3000 K", 1, .4, CYAN, L30, L30, WEAK },
	{ "full green card, 3000 -> 5000 K", 1, .4, GREEN, L30, L50, FAIL }, { "foliage, 6500 -> 3000 K", 1, .4, FOLI, L65, L30, WEAK },
	{ "full magenta card, 5000 -> 3000 K", 1, .4, MAGENTA, L50, L30, FAIL }, { "full cyan, 5000 -> 3000 K", 1, .4, CYAN, L50, L30, WEAK },
	{ "full orange card, 5000 K", 1, .4, ORANGE, L50, L50, LIMIT },
};

int main(int argc, char **argv)
{
	int verbose = argc > 1 && !strcmp(argv[argc - 1], "-v"), i, k, m, worse = 0, better = 0;
	const char *bin = argc > 1 && strcmp(argv[1], "-v") ? argv[1] : NULL;
	static const int modes[4] = { 0, 2, 3, 4 };
	/* after a lamp change the reference itself is bent by the warm surfaces, by another amount per lamp */
	static const double lim[2] = { 2, 12 };

	if (calib(bin)) { printf("calibration not readable\n"); return 2; }
	want_r = want_b = 1;
	for (i = 0; i < 5; i++) {
		struct fr f = { 0, GREY, i, .4, 1 };

		frame(&f, 0, i, 1); one(0); ref_r[i] = pub[0]; ref_b[i] = pub[1];
		if (verbose) printf("light %d: lamp %.0f/%.0f, room without object %u/%u\n", i, lx, ly, pub[0], pub[1]);
	}
	if (verbose) printf("%-40s %9s %5s  %s\n", "scene (error of the light point, %)", "fail", "evid", "stock: still / after lamp | hold 2 | 3 | follow 4");
	for (i = 0; i < (int)(sizeof(scenes) / sizeof(scenes[0])); i++) {
		const struct scene *s = &scenes[i];
		double e[4][2] = { { 0 } }; u32 nfail = 0, ev = 0;

		for (m = 0; m < 4; m++) {
			memset(&fo, 0, sizeof(fo)); memset(&ws, 0, sizeof(ws)); memset(&gs, 0, sizeof(gs));
			nfail = ev = 0;
			for (k = 0; k < 250; k++) {
				double cov = k < 60 ? 0 : k < 90 ? s->cover * (k - 60) / 30. : k < 220 ? s->cover : 0;
				double mix = k < 150 ? 0 : k < 160 ? (k - 150) / 10. : 1, x;
				struct fr f = { cov, s->obj, s->l1, s->rest, 1 };

				frame(&f, mix, s->l2, 1000 + k); want_r = ref_r[k < 155 ? s->l1 : s->l2]; want_b = ref_b[k < 155 ? s->l1 : s->l2]; x = one(modes[m]);
				if (k >= 110 && k < 150 && x > e[m][0]) e[m][0] = x;
				if (k >= 180 && k < 220 && x > e[m][1]) e[m][1] = x;
				if (k >= 110 && k < 150) { nfail += last_status; ev += last_ev; }
				if (k >= 230 && m == 3) { memset(&ws, 0, sizeof(ws)); CHECK(!fo.weak, "%s: still holding after the object left", s->name); }
			}
		}
		if (verbose) printf("%-40s %5u/40 %5u  %5.1f /%5.1f | %5.1f /%5.1f | %5.1f /%5.1f | %5.1f /%5.1f\n", s->name, nfail, ev / 40,
			e[0][0], e[0][1], e[1][0], e[1][1], e[2][0], e[2][1], e[3][0], e[3][1]);
		for (k = 0; k < 2; k++) {
			if (s->kind != LIMIT && e[3][k] > e[0][k] + 1.0) { worse++; CHECK(0, "%s: follow %.1f worse than stock %.1f", s->name, e[3][k], e[0][k]); }
			if (e[3][k] < e[0][k] - 3.0) better++;
			if (s->kind == ORD) CHECK(e[3][k] == e[0][k], "%s: an ordinary scene must stay stock", s->name);
			if (s->kind == FAIL) CHECK(e[3][k] < lim[k], "%s: follow error %.1f (limit %.0f)", s->name, e[3][k], lim[k]);
		}
		if (s->kind == FAIL) CHECK(nfail > 20, "%s: the stock detection did not fail", s->name);
	}
	/* dark: every zone cleared, the point is held, nothing else moves */
	{ want_r = ref_r[L30]; want_b = ref_b[L30]; struct fr a = { 0, GREY, L30, .4, 1 }, d = { 0, GREY, L30, .4, 0 }; double x = 0;
	  memset(&fo, 0, sizeof(fo));
	  for (k = 0; k < 120; k++) { frame(k < 60 ? &a : &d, 0, L30, 7 + k); x = one(4); }
	  CHECK(x < 6 && fo.weak && !fo.moved, "dark frame: error %.1f", x);
	  memset(&fo, 0, sizeof(fo)); frame(&d, 0, L30, 9); one(4); CHECK(!fo.frames, "dark from the start must stay stock"); }
	printf("t31_awb_follow_1133: %d rows better, %d worse, %d faults\n", better, worse, fails);
	return fails ? 1 : 0;
}
