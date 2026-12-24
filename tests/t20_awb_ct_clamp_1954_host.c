/* openimp #1954: T10/T20 compact AWB t20_awb_ct_update (real text, FN_FILE): points outside the RG / BG axes
 * give the CT of the axis end (stock AWB_mesh.isra.1 clamps); points inside are unchanged (reference = the
 * formula before the fix, kept here). */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

typedef uint16_t u16; typedef uint32_t u32; typedef int32_t s32; typedef uint8_t u8;
#define max_t(t, a, b) ((t)(a) > (t)(b) ? (t)(a) : (t)(b))
#define min_t(t, a, b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
static u32 t20_simple_awb_color_temperature;
static u32 ls_ct; static int ls_calls;
static void tx_isp_t20_awb_light_source(int32_t *fsm, u32 ct) { (void)fsm; ls_ct = ct; ls_calls++; }

#include FN_FILE

/* the bilinear formula as it was (valid inside the axes) */
static u32 ref_ct(const u16 *rg, const u16 *bg, const u16 *m, u32 arg, u32 abg, u32 prev)
{
	u32 xi = 13, yi = 13, xf, yf, r0, r1, mired, i;

	for (i = 0; i < 14; i++) if (arg <= rg[i + 1]) { xi = i; break; }
	for (i = 0; i < 14; i++) if (abg <= bg[i + 1]) { yi = i; break; }
	xf = ((arg - rg[xi]) << 8) / max_t(u32, 1, rg[xi + 1] - rg[xi]);
	yf = ((abg - bg[yi]) << 8) / max_t(u32, 1, bg[yi + 1] - bg[yi]);
	r0 = (m[yi * 15 + xi] * (256 - xf) + m[yi * 15 + xi + 1] * xf + 128) >> 8;
	r1 = (m[(yi + 1) * 15 + xi] * (256 - xf) + m[(yi + 1) * 15 + xi + 1] * xf + 128) >> 8;
	mired = (r0 * (256 - yf) + r1 * yf + 128) >> 8;
	return mired ? min_t(u32, 1000000U / mired, 0xffff) : prev;
}

static u32 run(const u16 *rg, const u16 *bg, const u16 *m, u32 arg, u32 abg)
{
	t20_simple_awb_color_temperature = 5000;
	t20_awb_ct_update(NULL, rg, bg, m, arg, abg);
	return t20_simple_awb_color_temperature;
}

int main(void)
{
	u16 rg[15], bg[15], m[225];
	u32 i, j, bad = 0, seed = 12345, n = 0;
#define RND() (seed = seed * 1103515245u + 12345u, (seed >> 8) & 0xffff)

	for (i = 0; i < 15; i++) { rg[i] = 120 + 17 * i + (i * i) / 3; bg[i] = 90 + 23 * i; }
	for (i = 0; i < 15; i++) for (j = 0; j < 15; j++) m[i * 15 + j] = 90 + 14 * j + 9 * i + ((i * j) & 3);	/* mired */

	/* inside the axes (ends included): unchanged */
	for (i = 0; i < 20000; i++) {
		u32 a = rg[0] + RND() % (rg[14] - rg[0] + 1), b = bg[0] + RND() % (bg[14] - bg[0] + 1);
		u32 got = run(rg, bg, m, a, b), want = ref_ct(rg, bg, m, a, b, 5000);
		if (got != want && n++ < 5) { printf("FAIL: inside (%u,%u): CT %u, want %u\n", a, b, got, want); bad = 1; }
	}
	/* outside: the CT of the axis end */
	for (i = 0; i < 20000; i++) {
		u32 a = RND() % 4 == 0 ? rg[0] + RND() % (rg[14] - rg[0] + 1) : (RND() & 1 ? RND() % rg[0] : rg[14] + 1 + RND() % 2000);
		u32 b = RND() % 4 == 0 ? bg[0] + RND() % (bg[14] - bg[0] + 1) : (RND() & 1 ? RND() % bg[0] : bg[14] + 1 + RND() % 2000);
		u32 ca = a < rg[0] ? rg[0] : a > rg[14] ? rg[14] : a, cb = b < bg[0] ? bg[0] : b > bg[14] ? bg[14] : b;
		u32 got = run(rg, bg, m, a, b), want = ref_ct(rg, bg, m, ca, cb, 5000);
		if (got != want && n++ < 10) { printf("FAIL: outside (%u,%u): CT %u, want %u (axis end %u,%u)\n", a, b, got, want, ca, cb); bad = 1; }
	}
	/* the corner cases of the issue: 1 below the first and 1 above the last axis value */
	{
		static const int d[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
		for (i = 0; i < 4; i++) {
			u32 a = d[i][0] < 0 ? rg[0] - 1 : d[i][0] > 0 ? rg[14] + 1 : rg[7];
			u32 b = d[i][1] < 0 ? bg[0] - 1 : d[i][1] > 0 ? bg[14] + 1 : bg[7];
			u32 ca = a < rg[0] ? rg[0] : a > rg[14] ? rg[14] : a, cb = b < bg[0] ? bg[0] : b > bg[14] ? bg[14] : b;
			u32 got = run(rg, bg, m, a, b), want = ref_ct(rg, bg, m, ca, cb, 5000);
			if (got != want || got < 2000 || got > 12000) { printf("FAIL: edge (%u,%u): CT %u, want %u\n", a, b, got, want); bad = 1; }
		}
	}
	if (ls_calls != 40004 ) { printf("FAIL: light source calls %d\n", ls_calls); bad = 1; }
	if (!bad) printf("t20_awb_ct_clamp_1954: ok\n");
	return bad;
}
