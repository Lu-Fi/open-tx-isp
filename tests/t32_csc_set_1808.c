// SPDX-License-Identifier: GPL-2.0
/*
 * openimp #1808 host guard: tisp_set_csc_attr on T32 (steps b and c).
 * 1. Mode-6 CLM limits (tisp_clm_write_csc_para 0x891fc / write_reg 0x8a058):
 *    frozen values of the vendor formula (binary oracle t32_binoracle_clmcsc),
 *    signed division; c == 1.0 gives 0 (beyond vendor, the vendor divides by
 *    zero).  Modes 0..5 the table, 7 and above 0.
 * 2. The chain the driver runs (hw.c / ctup.c): context set up from a section
 *    of mode s, api_set of a set of mode m (0..5), t32_csc_api_image_get,
 *    t32_clm_refresh_by_csc: the CSC registers equal t32_csc_init of mode m
 *    (without the block id) and the CLM matrix / limit words equal those of
 *    t32_clm_init for mode m.  Before any set the image is mode 0 (#1321).
 * 3. Mode 6 through the chain: the user matrices reach CLM unchanged.
 * check_t32_csc_set_1808.sh also runs it on mutated driver headers: every
 * mutant must fail.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "tx_isp_t32_front.h"
#include "tx_isp_t32_clm.h"

static int bad;
#define CHECK(c) do { if (!(c)) { printf("t32_csc_set_1808: FAIL line %d: %s\n", __LINE__, #c); bad++; } } while (0)

static void put32(u8 *p, u32 v)
{
	p[0] = (u8)v;
	p[1] = (u8)(v >> 8);
	p[2] = (u8)(v >> 16);
	p[3] = (u8)(v >> 24);
}

static u32 find(const struct t32_front_write *w, unsigned int n, u32 reg)
{
	unsigned int i;

	for (i = 0; i < n; i++)
		if (w[i].reg == reg)
			return w[i].val;
	return 0xdeadbeef;
}

static void limits(void)
{
	/* c, expected (u32) */
	static const struct { int c; u32 v; } t[] = {
		{ 0x8000, 0x2da }, { 0xffff, 0x2da }, { -0x20000, 0x2da }, { 0, 0x2da },
		{ 0x10000, 0 },			/* beyond vendor */
		{ 0x10001, 0xfc000000 }, { 0x10003, 0xfeaaaaab }, { 0x18000, 0xfffff800 },
		{ 0x20000, 0xfffffc00 }, { 0x7fffffff, 0 }, { 0x1c71c, 0xfffffadc },
	};
	int m1[9] = { 0 };
	u32 lo, hi;
	unsigned int i;

	for (i = 0; i < sizeof(t) / sizeof(t[0]); i++) {
		m1[0] = t[i].c;
		m1[2] = 0x4000;
		t32_clm_sat_limits_m(6, m1, &lo, &hi);
		if (hi != t[i].v || lo != 0x242)
			printf("  c 0x%x: hi 0x%x lo 0x%x, want 0x%x 0x242\n", (unsigned int)t[i].c, hi, lo, t[i].v);
		CHECK(hi == t[i].v && lo == 0x242);
		m1[0] = 0;
		m1[2] = t[i].c;
		t32_clm_sat_limits_m(6, m1, &lo, &hi);
		CHECK(lo == (t[i].v == 0x2da ? 0x242 : t[i].v) && hi == 0x2da);
	}
	m1[0] = m1[2] = 0x18000;
	t32_clm_sat_limits_m(7, m1, &lo, &hi);
	CHECK(lo == 0 && hi == 0);
	t32_clm_sat_limits_m(0x106, m1, &lo, &hi);
	CHECK(lo == 0 && hi == 0);
	t32_clm_sat_limits_m(3, m1, &lo, &hi);
	CHECK(lo == 0x222 && hi == 0x272);
}

static void chain(void)
{
	u8 sec[T32_CSC_BYTES], s[T32_CSC_BYTES], full[40], api[T32_CSC_API_BYTES], buf[T32_CSC_API_BYTES];
	u8 ap[T32_CSC_API_BYTES], clmsec[64];
	struct t32_csc_ctx ctx = { s, full, api };
	static struct t32_clm_ctx clm;
	struct t32_front_write a[T32_FRONT_MAX_WRITES], b[T32_FRONT_MAX_WRITES];
	static struct t32_front_write d[64];
	int m1[9], ref[9];
	unsigned int sm, m, i, na, nb, nd;
	u32 lo, hi;

	for (i = 0; i < sizeof(sec); i++)
		sec[i] = (u8)(i * 37 + 11);
	for (i = 0; i < sizeof(clmsec); i++)
		clmsec[i] = (u8)(i * 53 + 7);
	for (sm = 0; sm < 6; sm++) {
		sec[91] = (u8)sm;
		t32_csc_ctx_setup(&ctx, sec);
		CHECK(t32_csc_api_image_get(&ctx, ap) == 0);
		CHECK(t32_front_le32(ap) == 0);	/* #1321: the image before a set is mode 0 */
		for (m = 0; m < 6; m++) {
			memset(buf, 0x5a, sizeof(buf));
			put32(buf, m);
			na = (unsigned int)t32_csc_api_set(&ctx, buf, a);
			sec[91] = (u8)m;
			nb = t32_csc_init(sec, b);
			sec[91] = (u8)sm;
			/* the API path takes 0xb054 bits 0..7 from the set's range byte +40 (0x10 limited), init 0 */
			CHECK(na + 1 == nb && a[5].reg == 0xb054 && a[5].val == ((b[5].val & ~0xffu) | t32_csc_tab[m][40]));
			a[5].val = b[5].val;
			CHECK(!memcmp(a, b, na * sizeof(a[0])));
			CHECK(t32_csc_api_image_get(&ctx, ap) == 0 && t32_front_le32(ap) == m);
			memset(&clm, 0, sizeof(clm));
			clm.sec = clmsec;
			nd = 0;
			t32_clm_refresh_by_csc(&clm, ap, m1, d, &nd);
			CHECK(clm.mode == m && !memcmp(m1, t32_csc_modes[m].m, sizeof(m1)));
			CHECK(t32_csc_inverse(m, ref) == 0 && !memcmp(clm.csc, ref, sizeof(ref)));
			/* t32_clm_init's csc_para words for mode m (it refuses the dummy tables: compare by hand) */
			CHECK(t32_clm_sat_limits(m, &lo, &hi) == 0);
			CHECK(find(d, nd, 0x10054) == ((hi & 0x3ff) << 16 | (lo & 0x3ff)));
			CHECK(find(d, nd, 0x10044) == ((t32_clm_abs6(ref[7]) & 0x7ff) << 16 | (t32_clm_abs6(ref[2]) & 0x7ff)));
			CHECK(find(d, nd, 0x1004c) == ((t32_clm_abs6(t32_csc_modes[m].m[1]) & 0x3ff) << 16 |
						       (t32_clm_abs6(t32_csc_modes[m].m[0]) & 0x1ff)));
			CHECK(nd == 6 + 15);	/* write_csc_para 6, write_reg 15 */
		}
	}
	/* mode 6: the user's matrices pass through api_set, the image and CLM */
	for (i = 0; i < sizeof(buf); i++)
		buf[i] = (u8)(i * 29 + 3);
	put32(buf, 6);
	put32(buf + 4, 0x18000);		/* m1[0] = 1.5 */
	put32(buf + 12, 0x8000);		/* m1[2] = 0.5 */
	na = (unsigned int)t32_csc_api_set(&ctx, buf, a);
	CHECK(na == 8);
	CHECK(t32_csc_api_image_get(&ctx, ap) == 0 && !memcmp(ap, buf, sizeof(buf)));
	memset(&clm, 0, sizeof(clm));
	clm.sec = clmsec;
	nd = 0;
	t32_clm_refresh_by_csc(&clm, ap, m1, d, &nd);
	CHECK(clm.mode == 6 && m1[0] == 0x18000 && m1[2] == 0x8000);
	CHECK(clm.csc[4] == (int)t32_front_le32(buf + 48 + 16));
	CHECK(find(d, nd, 0x10054) == ((0xfffff800u & 0x3ff) << 16 | 0x242));
	CHECK(t32_csc_api_image_get(NULL, ap) == -1);
}

int main(void)
{
	limits();
	chain();
	if (bad)
		return 1;
	printf("t32_csc_set_1808: PASS\n");
	return 0;
}
