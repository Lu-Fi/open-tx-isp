/* openimp #1164 / #1133 / #1162: T41 OIMP Plus host test (awb_mix, awb_sat_weight, dn_vis input).
 * Part 1 (always): t41_awb_plus_enter/leave restore every patched word for random parameter blocks;
 *   mix = sat = 0 touches nothing.
 * Part 2 (needs a T41 sensor bin, T41_AWB_BIN=path, else SKIP): 3000 random statistics frames through
 *   t41_awb_frame (vendor path) and t41_awb_frame_plus(.., 0, 0) on two copies of the same owned state:
 *   state, parameter block, report, register words and return code byte-identical every frame; with the
 *   switches on, the four patched words of the parameter block are restored after every frame.
 * Part 3 (same bin): a two-illuminant scene (left half warm, right half cold) against the single-illuminant
 *   scenes: prints the CT and gains per awb_mix setting; checks that mode 2 ran (detector diag) and that
 *   the answers differ from the vendor average where the policy says they should.
 * Part 4: dn_vis on the T41 sums (s+0 / 0x708 / 0xe10 / 0x1518, stride 15) of a frame gives the same figure
 *   as the core on hand-made means. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../driver/t41/tx_isp_t41_awb_plus.h"
#include "../driver/common/tx_isp_dn_vis.h"

static struct t41_awb_owned A, B, C;
static unsigned char bin[T41_AWB_PARAM_BYTES], dma[32768];
static uint32_t seed = 0x1164;
static unsigned int rng(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); ++fails; } } while (0)

/* inverse of the t41_awb_statistics unpack: five 22/22/22/22/14-bit planes in four words */
static void pack(unsigned char *dst, const unsigned int v[5])
{
	unsigned int w0 = (v[0] & 0x3fffff) | (v[1] << 22);
	unsigned int w1 = ((v[1] & 0x3fffff) >> 10) | (v[2] << 12);
	unsigned int w2 = ((v[2] & 0x3fffff) >> 20) | ((v[3] & 0x3fffff) << 2) | ((v[4] & 0xff) << 24);
	unsigned int w3 = (v[4] >> 8) & 0x3f;
	t41_ae_put32(dst, w0); t41_ae_put32(dst + 4, w1); t41_ae_put32(dst + 8, w2); t41_ae_put32(dst + 12, w3);
}

/* one zone, every bin and both kinds: 8-bit means r / g / b over n pixels */
static void zone(unsigned int z, unsigned int r, unsigned int g, unsigned int b, unsigned int n)
{
	unsigned int bin_i, kind, v[5] = { r * n, g * n, b * n, g * n, n };
	for (bin_i = 0; bin_i < 4; ++bin_i)
		for (kind = 0; kind < 2; ++kind)
			pack(dma + z * 128 + bin_i * 32 + kind * 16, v);
}

static int load_bin(const char *path)
{
	FILE *f = fopen(path, "rb");
	if (!f) return -1;
	if (fseek(f, 64 + 0xd18, SEEK_SET) || fread(bin, 1, sizeof(bin), f) != sizeof(bin)) { fclose(f); return -1; }
	fclose(f);
	return 0;
}

static int cold(struct t41_awb_owned *o)
{
	struct t41_awb_register w[T41_AWB_HARDWARE_WORDS];
	unsigned int n;
	if (t41_awb_cold(o, bin, sizeof(bin), 2560, 1920) || t41_awb_hardware(o, 1, w, &n) ||
	    t41_awb_yweight_owned(o)) return -1;
	return 0;
}

/* run frames of one scene, return the CT word and the published gains */
static int scene(struct t41_awb_owned *o, unsigned int mix, unsigned int frames, unsigned int *ct,
		 unsigned int gains[2], unsigned int *mode_seen)
{
	struct t41_awb_frame_buffers b = t41_awb_buffers(o);
	struct t41_awb_register w[T41_AWB_FRAME_WORDS];
	unsigned int f, n, rgb[3] = { 0, 0, 0 };
	for (f = 0; f < frames; ++f)
		if (t41_awb_frame_plus(&b, o->red, o->blue, dma, sizeof(dma), rgb, w, &n, mix, 0, 0, 0)) return -1;
	*ct = t41_tmo_le32(o->p + 0x28);
	gains[0] = gains[1] = 0;
	for (f = 0; f < n; ++f) {
		if (w[f].address == 0x4004) gains[0] = w[f].value;
		if (w[f].address == 0x4008) gains[1] = w[f].value;
	}
	*mode_seen = t41_awb_detect_diag[6];
	return 0;
}

int main(void)
{
	unsigned int i, k, f, rows = 15, cols = 15;
	const char *path = getenv("T41_AWB_BIN");
	static unsigned char p[T41_AWB_PARAM_BYTES], q[T41_AWB_PARAM_BYTES];

	/* part 1 */
	for (i = 0; i < 20000; ++i) {
		struct t41_awb_plus_save sv;
		unsigned int mix = rng() % 8, sat = rng() % 7;
		for (k = 0; k < 0x140; ++k) p[k] = rng();
		for (k = 0xd50; k < 0xd60; ++k) p[k] = rng();
		memcpy(q, p, sizeof(p));
		k = t41_awb_plus_enter(p, mix, sat, &sv);
		mix = t41_awb_plus_mix(mix);
		if (sat > T41_AWB_SAT_MAX) sat = 0;
		CHECK(k == (mix || sat), "enter result mix %u sat %u", mix, sat);
		if (mix) CHECK(t41_tmo_le32(p + 0x120) == 2, "mode word not 2");
		if (sat) CHECK(t41_tmo_le16(p + 0xd56) == (sat > 2 ? sat - 2 : sat) && sv.sat_wb == (sat > 2), "sat word");
		CHECK(sv.clear == !!mix, "scratch clear flag mix %u", mix);
		if (!mix && !sat) CHECK(!memcmp(p, q, sizeof(p)), "switch 0 touched the block");
		t41_awb_plus_leave(p, &sv);
		CHECK(!memcmp(p, q, sizeof(p)), "leave did not restore (mix %u sat %u)", mix, sat);
		if (fails) return 1;
	}
	printf("part 1: 20000 enter/leave cases restore the parameter block, switch 0 touches nothing\n");

	if (!path || load_bin(path)) {
		printf("part 2-3: SKIP (set T41_AWB_BIN to a T41 sensor bin)\n");
		goto part4;
	}
	rows = t41_tmo_le16(bin + 0xc6e); cols = t41_tmo_le16(bin + 0xc72);
	printf("bin %s: estimator mode %u policy %u pair %u sat %u grid %ux%u\n", path, t41_tmo_le32(bin + 0x120),
	       t41_tmo_le32(bin + 0x138), t41_tmo_le32(bin + 0x13c), t41_tmo_le16(bin + 0xd56), rows, cols);

	/* part 2: default off = vendor path, byte for byte; switches on restore the block words */
	CHECK(!cold(&A), "cold A");
	memcpy(&B, &A, sizeof(A));
	memcpy(&C, &A, sizeof(A));
	for (f = 0; f < 3000; ++f) {
		struct t41_awb_frame_buffers ba = t41_awb_buffers(&A), bb = t41_awb_buffers(&B), bc = t41_awb_buffers(&C);
		struct t41_awb_register wa[T41_AWB_FRAME_WORDS], wb[T41_AWB_FRAME_WORDS], wc[T41_AWB_FRAME_WORDS];
		unsigned int na = 0, nb = 0, nc = 0, rgb[3] = { rng() & 0xfff, rng() & 0xfff, rng() & 0xfff };
		unsigned int mode = f / 300, base_r = 40 + rng() % 160, base_b = 40 + rng() % 160;
		int ra, rb, rc;
		for (i = 0; i < rows * cols; ++i) {
			unsigned int g = 20 + rng() % 200;
			if (mode & 1) zone(i, rng() & 0xff, rng() & 0xff, rng() & 0xff, rng() % 16000);
			else zone(i, g * base_r / 128 + rng() % 8, g, g * base_b / 128 + rng() % 8, 300 + rng() % 8000);
		}
		if (f % 97 == 0) for (i = 0; i < 64; ++i) dma[rng() % sizeof(dma)] = rng();
		ra = t41_awb_frame(&ba, A.red, A.blue, dma, sizeof(dma), rgb, wa, &na);
		rb = t41_awb_frame_plus(&bb, B.red, B.blue, dma, sizeof(dma), rgb, wb, &nb, 0, 0, 0, 0);
		memcpy(q, C.p, sizeof(q));
		rc = t41_awb_frame_plus(&bc, C.red, C.blue, dma, sizeof(dma), rgb, wc, &nc, 1 + f % 5, f % 5, f % 2, 0);
		CHECK(ra == rb && na == nb && !memcmp(wa, wb, na * sizeof(wa[0])) && !memcmp(&A, &B, sizeof(A)),
		      "frame %u: switch 0 differs from the vendor path", f);
		CHECK(t41_tmo_le32(C.p + 0x120) == t41_tmo_le32(q + 0x120) &&
		      t41_tmo_le32(C.p + 0x138) == t41_tmo_le32(q + 0x138) &&
		      t41_tmo_le32(C.p + 0x13c) == t41_tmo_le32(q + 0x13c) &&
		      t41_tmo_le16(C.p + 0xd56) == t41_tmo_le16(q + 0xd56), "frame %u: patched words leaked", f);
		(void)rc; (void)wc;
		if (fails) return 1;
	}
	printf("part 2: 3000 frames, awb_mix=0 awb_sat_weight=0 byte-identical to t41_awb_frame (state, params, report, words); switches on: words restored\n");

	/* part 3: mixed light, warm columns on the left (ratios picked on the sc5336 locus: ~2800 K / ~6400 K) */
	{
		static const char *name[6] = { "bin (vendor)", "mode2 bin policy", "pair blend", "retired (=0)", "retired (=0)", "all-light blend" };
		static const unsigned int warm_cols[6] = { 15, 0, 3, 6, 9, 12 };	/* 100 / 0 / 20 / 40 / 60 / 80 % warm */
		unsigned int ct[6][6], g[6][6][2], seen[6][6], sc, mix;
		for (sc = 0; sc < 6; ++sc) for (mix = 0; mix <= T41_AWB_MIX_MAX; ++mix) {
			CHECK(!cold(&A), "cold");
			for (i = 0; i < rows * cols; ++i) {
				unsigned int gg = 80 + (i * 7) % 60;
				if (i % cols < warm_cols[sc] * cols / 15) zone(i, gg * 108 / 128, gg, gg * 48 / 128, 4000);
				else zone(i, gg * 84 / 128, gg, gg * 78 / 128, 4000);
			}
			if (scene(&A, mix, 40, &ct[sc][mix], g[sc][mix], &seen[sc][mix])) { CHECK(0, "scene %u mix %u failed", sc, mix); continue; }
		}
		printf("part 3: CT after 40 frames; warm share:  100 %%    0 %%   20 %%   40 %%   60 %%   80 %%\n");
		for (mix = 0; mix <= T41_AWB_MIX_MAX; ++mix)
			printf("part 3: awb_mix=%u %-17s %5u %5u %5u %5u %5u %5u  (detector mode %u)\n", mix, name[mix],
			       ct[0][mix], ct[1][mix], ct[2][mix], ct[3][mix], ct[4][mix], ct[5][mix], seen[4][mix]);
		CHECK(seen[4][0] == t41_tmo_le32(bin + 0x120), "vendor run not in the bin mode");
		for (mix = 1; mix <= T41_AWB_MIX_MAX; ++mix)
			CHECK(seen[4][mix] == (t41_awb_plus_mix(mix) ? 2 : t41_tmo_le32(bin + 0x120)), "awb_mix=%u: detector mode %u", mix, seen[4][mix]);
		if (ct[1][0] < ct[0][0] + 3000) {
			printf("part 3: the two synthetic lights (sc5336 locus) are not both detected with this bin: blend checks SKIP\n");
			goto part4;
		}
		/* single illuminant: mode 2 lands on the same light (within 2 %) */
		for (mix = 1; mix <= T41_AWB_MIX_MAX; ++mix)
			for (sc = 0; sc < 2; ++sc)
				CHECK(ct[sc][mix] * 50 >= ct[sc][0] * 49 && ct[sc][mix] * 50 <= ct[sc][0] * 51,
				      "awb_mix=%u single light %u: CT %u vs vendor %u", mix, sc, ct[sc][mix], ct[sc][0]);
		/* pair blend: strictly between the two lights when both are present with >= 40 % */
		for (sc = 3; sc <= 4; ++sc)
			CHECK(ct[sc][2] > ct[0][0] + 300 && ct[sc][2] + 300 < ct[1][0], "pair blend not between the lights (scene %u: %u)", sc, ct[sc][2]);
	}

part4:
	/* part 4: the dn_vis adapter input on T41: sums + counts at stride 15 */
	{
		static unsigned int r[225], gg[225], bb[225], pix[225];
		struct tx_isp_dn_vis st1, st2;
		struct tx_isp_dn_vis_cfg cfg = { 250, 4, 250, 0, 0 }, cfg2 = { 0, 4, 250, 0, 0 };
		unsigned int n1, n2;
		memset(&st1, 0, sizeof(st1)); memset(&st2, 0, sizeof(st2));
		for (i = 0; i < 225; ++i) {
			unsigned int c = i % 15, row = i / 15, gm = 30 + (i * 13) % 180, cnt = 1000 + i * 7;
			if (c >= 13 || row >= 14) { r[i] = gg[i] = bb[i] = pix[i] = 0; continue; }
			r[i] = (gm + c * 3) * cnt; gg[i] = gm * cnt; bb[i] = (gm + row * 2) * cnt; pix[i] = cnt;
		}
		n1 = tx_isp_dn_vis_frame(&st1, &cfg, r, gg, bb, pix, 225);
		for (i = 0; i < 225; ++i) if (pix[i]) { r[i] /= pix[i]; gg[i] /= pix[i]; bb[i] /= pix[i]; }
		for (i = 0; i < 225; ++i) if (!pix[i]) gg[i] = 0;
		n2 = tx_isp_dn_vis_frame(&st2, &cfg2, r, gg, bb, NULL, 225);
		CHECK(n1 == 13 * 14 && n1 == n2, "dn_vis zones %u / %u", n1, n2);
		CHECK(st1.figure == st2.figure && st1.spread == st2.spread, "dn_vis figure %u / %u", st1.figure, st2.figure);
		printf("part 4: dn_vis on T41-layout sums: %u zones (padding columns skipped), figure %u = means path\n", n1, st1.figure);
	}
	if (fails) { printf("t41_awb_plus_host: %d FAILED\n", fails); return 1; }
	printf("t41_awb_plus_host: PASS\n");
	return 0;
}
