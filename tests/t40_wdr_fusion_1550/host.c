// SPDX-License-Identifier: GPL-2.0
/*
 * t40_wdr_fusion_1550 host guard: driver/t40/tx_isp_t40_wdr_fusion.h (T40 Tiziano_wdr_fusion_fpga,
 * openimp #1550) against frozen vendor results.  expected.txt holds per case the FNV-1a 64 hash of the
 * vendor outputs (the 13980 byte WDR record and the fusion globals) or "-" for a case where the vendor
 * divides by zero (not run here).  The hashes come from tools/gen_t40_wdr_fusion_1550.py, which ran the
 * unmodified vendor function (tx-isp-t40.ko b311092b 0x3a92c) in Unicorn on the records `host --emit N`
 * writes.  Host stand-ins (copies of the driver's helpers, each proven against the vendor by
 * tools/ko_emu/oracle_t40_wdr_fusion_1550.py, which runs them natively): tisp_wdr_interplate,
 * tisp_wdr_log2, tisp_wdr_exptime_update, tisp_wdr_get_lum_s, tisp_wdr_paixu / _part_0, the three log
 * tables (extracted from the driver source into t40_wdr_tables.h by the test script).
 * Usage: host [EXPECTED]   |   host --emit N > records
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int16_t s16;
#define GFP_ATOMIC 0
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))

#define REC 13980

#include "t40_wdr_tables.h"

static uint64_t h;

static void fnv(const void *p, size_t n)
{
	const uint8_t *b = p;

	while (n--) {
		h ^= *b++;
		h *= 0x100000001b3ULL;
	}
}

static void *private_kmalloc(size_t n, int flags)
{
	u8 *p = malloc(512);

	(void)n;
	(void)flags;
	if (p)
		memset(p, 0xe7, 512);
	return p;
}

static void private_kfree(const void *p)
{
	free((void *)p);
}

static int32_t tisp_wdr_interplate(int32_t xa, int32_t xb, int32_t ya, int32_t yb, int32_t xin)
{
	int32_t dx = (int32_t)((uint32_t)xb - (uint32_t)xa);
	int32_t num = (int32_t)(((uint32_t)yb - (uint32_t)ya) * ((uint32_t)xin - (uint32_t)xa) + (uint32_t)(dx >> 1));

	if (dx == 0)
		return ya;
	return (int32_t)((uint32_t)(num / dx) + (uint32_t)ya);
}

static int32_t tisp_wdr_log2(uint32_t value)
{
	int32_t k;

	for (k = 1; k < 16; k++)
		if (!((int32_t)(1U << k) < (int32_t)value))
			return k;
	return 15;
}

static int32_t tisp_wdr_exptime_update(void *q)
{
	u32 *w = q, d = w[7] < w[1] ? w[1] - w[7] : w[7] - w[1];

	w[7] = w[1];
	return (int32_t)d;
}

static int64_t tisp_wdr_get_lum_s(uintptr_t a0, uintptr_t a1, uintptr_t a2, uintptr_t a3, uintptr_t arg4)
{
	const uint32_t *hh = (const uint32_t *)a0;
	const uint16_t *thr = (const uint16_t *)a1, *lut = (const uint16_t *)arg4;
	uint16_t *lum = (uint16_t *)a2;
	const uint8_t *w = (const uint8_t *)a3;
	uint32_t sum = 0, k, q;
	int i = 160;

	for (k = 0; k < 3; k++) {
		for (i--; i >= 0; i--) {
			sum = (sum + hh[i]) & 0xffff;
			if (sum >= thr[k]) {
				lum[k] = lut[i];
				break;
			}
		}
		if (i < 0)
			break;
	}
	q = ((uint32_t)w[1] * lum[1] + (uint32_t)w[0] * lum[0] + (uint32_t)w[2] * lum[2] + 5) / 10;
	lum[3] = (uint16_t)q;
	return q;
}

static int32_t sel_sort(int16_t *t0, int32_t n, int desc)
{
	uint16_t *t = (uint16_t *)t0, *head = t, a;
	uint32_t i = 0, j;

	while (i != (uint32_t)n) {
		i = (i + 1) & 0xff;
		for (j = i; j < 225; j = (j + 1) & 0xff)
			if (desc ? *head < t[j] : t[j] < *head) {
				a = *head;
				*head = t[j];
				t[j] = a;
			}
		head++;
	}
	return (int32_t)(i + 1);
}

static int32_t tisp_wdr_paixu_part_0(int16_t *a, int32_t n)
{
	return sel_sort(a, n, 1);
}

static int32_t tisp_wdr_paixu(int16_t *a, int32_t n, int32_t mode)
{
	return sel_sort(a, n, mode == 0);
}

int64_t Tiziano_wdr_fusion_fpga(uintptr_t a0);

#include "../../driver/t40/tx_isp_t40_wdr_fusion.h"

/* ---- inputs: xorshift32, structured like real WDR records ---- */
static uint32_t rs;
static uint32_t rnd(void)
{
	rs ^= rs << 13;
	rs ^= rs >> 17;
	rs ^= rs << 5;
	return rs;
}

static void p16(u8 *p, u32 off, u32 v)
{
	p[off] = (u8)v;
	p[off + 1] = (u8)(v >> 8);
}

static void p32(u8 *p, u32 off, u32 v)
{
	p16(p, off, v);
	p16(p, off + 2, v >> 16);
}

struct rec {
	u8 p[REC];
	u16 fix_y[5], thr, evc, evl, maxv16;
	u8 fsy, fsum;
	u32 par01[2];
};

/* record layout read by tools/gen_t40_wdr_fusion_1550.py */
_Static_assert(sizeof(struct rec) == 14008 && __builtin_offsetof(struct rec, fix_y) == 13980 &&
	       __builtin_offsetof(struct rec, fsy) == 13998 && __builtin_offsetof(struct rec, par01) == 14000, "record layout");

static void gen(struct rec *r, uint32_t seed)
{
	static const u16 f16[] = { 0x30c0, 0x30c6, 0x31b4, 0x31d6, 0x31ca, 0x30ec, 0x35c4, 0x3292, 0x31ea, 0x321a, 0x324a,
				   0x327a, 0x35b6, 0x32ea };
	static const u16 kn[][2] = { { 0x3192, 4 }, { 0x31aa, 5 }, { 0x31c0, 5 }, { 0x31d8, 4 }, { 0x35c6, 4 }, { 0x3294, 9 },
				     { 0x31ec, 11 }, { 0x321c, 11 }, { 0x324c, 11 }, { 0x327c, 5 }, { 0x3180, 3 }, { 0x359c, 4 },
				     { 0x32fc, 6 }, { 0x35e0, 2 }, { 0x35e4, 2 }, { 0x35e8, 2 }, { 0x32ec, 2 }, { 0x35ac, 5 },
				     { 0x32e4, 3 }, { 0x30e0, 2 }, { 0x30f0, 3 }, { 0x30f6, 3 }, { 0x30fe, 3 }, { 0x3104, 3 },
				     { 0x3112, 2 }, { 0x3126, 2 }, { 0x3130, 2 }, { 0x30c8, 2 }, { 0x30d4, 2 }, { 0x30ba, 2 },
				     { 0x30c2, 2 } };
	static const u16 ek[] = { 0x3154, 0x32d0, 0x32f4, 0x3674 };
	static const u16 sz[][2] = { { 3840, 2160 }, { 2880, 1620 }, { 2560, 1440 }, { 1920, 1080 }, { 1280, 720 } };
	static const u16 nsort[] = { 1, 10, 50, 100, 225, 226, 255 };
	u32 i, k, w, hh, th, tw, rh, rw, g, exp, lexp;
	u8 *p = r->p;

	rs = seed * 2654435761u + 1;
	memset(r, 0, sizeof(*r));
	for (i = 0; i < REC; i++)
		p[i] = (u8)rnd();
	if (rnd() % 2)
		for (i = 0x30ba; i < REC; i += 2)
			if (rnd() % 10 < 7)
				p16(p, i, rnd() % 4201);
	k = rnd() % 6;
	p[0] = (u8)(k == 0 ? 0 : k < 4 ? 1 : rnd());
	for (i = 0; i < ARRAY_SIZE(f16); i++) {
		k = rnd() % 20;
		p16(p, f16[i], k < 11 ? 1 : k < 17 ? 0 : 2);
	}
	k = rnd() % 10;
	p[0x367c] = (u8)(k < 7 ? 1 : k < 9 ? 0 : rnd());
	p32(p, 0x3684, rnd() % 5 < 2 ? 0 : rnd() % 3 ? 1 : rnd() % 3);
	p[0x3142] = (u8)(rnd() % 4 ? 3 : 1);
	k = rnd() % 4;	/* up to 69: the vendor-order table block (openimp #1561) */
	p[0x310c] = (u8)((k == 0 ? rnd() % 16 : k == 1 ? 16 + rnd() % 54 : k == 2 ? 14 : 69) | (rnd() % 2 ? 0x80 : 0));
	for (i = 0; i < ARRAY_SIZE(kn); i++) {
		u16 x[11];

		if (rnd() % 5 == 0)
			continue;
		for (k = 0; k < kn[i][1]; k++) {
			u16 v = (u16)(rnd() % (rnd() % 2 ? 4200 : 65536)), j = (u16)k;

			while (j && x[j - 1] > v) {
				x[j] = x[j - 1];
				j--;
			}
			x[j] = v;
		}
		for (k = 0; k < kn[i][1]; k++)
			p16(p, kn[i][0] + 2 * k, x[rnd() % 7 ? k : kn[i][1] - 1 - k]);
	}
	exp = 1 + rnd() % (rnd() % 2 ? 60000 : 4000000);
	for (i = 0; i < ARRAY_SIZE(ek); i++) {
		u32 e0, e1;

		k = rnd() % 10;
		if (k < 3) {
			e0 = exp + 1 + rnd() % 5000;
			e1 = e0 + 1 + rnd() % 5000;
		} else if (k < 6) {
			e0 = exp > 5000 ? exp - 1 - rnd() % 5000 : 0;
			e1 = exp + 1 + rnd() % 5000;
		} else if (k < 9) {
			e1 = exp > 2 ? exp - 1 - rnd() % (exp - 1) : 1;
			e0 = e1 > 1 ? e1 - 1 - rnd() % (e1 - 1) : 0;
		} else {
			e0 = rnd();
			e1 = e0 + rnd() % 3;
		}
		p32(p, ek[i], e0);
		p32(p, ek[i] + 4, e1);
	}
	p32(p, 0x3688, rnd() % 40);
	p32(p, 0x368c, rnd() % 300);
	lexp = exp >> (rnd() % 7);
	p32(p, 0xc, lexp ? lexp : 1);
	p32(p, 0x10, exp);
	p16(p, 0x3140, nsort[rnd() % ARRAY_SIZE(nsort)]);
	k = rnd() % ARRAY_SIZE(sz);
	w = sz[k][0];
	hh = sz[k][1];
	th = (hh - 1) / 15 + 1;
	tw = (w - 1) / 15 + 1;
	rh = (hh - th * 14) & 0xffff;
	rw = (w - tw * 14) & 0xffff;
	p16(p, 0x314a, th * rw);
	p16(p, 0x314c, tw * rh);
	p16(p, 0x314e, rh * rw);
	p16(p, 0x3150, th * tw);
	p16(p, 0x3152, (w * hh + 5000) / 10000);
	g = th * tw;
	for (i = 0; i < 225; i++) {
		p32(p, 0x24c0 + 4 * i, rnd() % (g * 4095 / 16 + 1));
		p32(p, 0x2844 + 4 * i, rnd() % (g * 4095 / 16 + 1));
	}
	for (i = 0; i < 160; i++)
		p32(p, 0x2bc8 + 4 * i, rnd() % (rnd() % 8 ? 600 : 65536));
	for (i = 0; i < 4; i++)
		p32(p, 0x24a8 + 4 * i, rnd() % (rnd() % 2 ? 65536 : 0x40000));
	p32(p, 0x24bc, rnd() % 2 ? rnd() % 0x30000 : rnd());
	for (i = 0; i < 5; i++)
		r->fix_y[i] = (u16)(p[0x35b8 + 2 * i] | p[0x35b9 + 2 * i] << 8) + (u16)(rnd() % 5) - 2;
	r->thr = (u16)rnd();
	r->evc = (u16)(rnd() % 2 ? rnd() % 400 : rnd());
	r->evl = (u16)(exp + rnd() % 400 - 200);
	r->maxv16 = (u16)(rnd() % 2 ? 0xfff : rnd());
	r->fsy = (u8)(rnd() % 3 ? 0 : rnd() % 25);
	r->fsum = (u8)(rnd() % 4 ? rnd() % 40 : 0);
	r->par01[0] = rnd() % 2 ? 0xffd : rnd();
	r->par01[1] = rnd() % 2 ? 0xfff : rnd();
}

static uint64_t run(struct rec *r)
{
	memcpy(fix_y_tmp, r->fix_y, sizeof(fix_y_tmp));
	thr_maxvalue_tmp = r->thr;
	ev_change_switch = r->evc;
	ev_last_switch = r->evl;
	maxvalue_16bit_tmp = r->maxv16;
	frameSum_fix_y = r->fsy;
	frameSum = r->fsum;
	memcpy(wdr_fus_par01_tmp, r->par01, sizeof(wdr_fus_par01_tmp));
	Tiziano_wdr_fusion_fpga((uintptr_t)r->p);
	h = 0xcbf29ce484222325ULL;
	fnv(r->p, REC);
	fnv(fix_y_tmp, 10);
	fnv(&frameSum_fix_y, 1);
	fnv(&thr_maxvalue_tmp, 2);
	fnv(&ev_change_switch, 2);
	fnv(&ev_last_switch, 2);
	fnv(&frameSum, 1);
	fnv(wdr_fus_par01_tmp, 8);
	fnv(&maxvalue_16bit_tmp, 2);
	return h;
}

int main(int argc, char **argv)
{
	static struct rec r;
	char line[64];
	unsigned int n = 0, bad = 0, skip = 0;
	FILE *f;

	if (argc == 3 && !strcmp(argv[1], "--emit")) {
		unsigned int k, cnt = (unsigned int)atoi(argv[2]);

		for (k = 0; k < cnt; k++) {
			gen(&r, k);
			fwrite(&r, sizeof(r), 1, stdout);
		}
		return 0;
	}
	f = fopen(argc > 1 ? argv[1] : "expected.txt", "r");
	if (!f) {
		perror("expected");
		return 2;
	}
	while (fgets(line, sizeof(line), f)) {
		if (line[0] == '-') {
			skip++;
		} else {
			uint64_t want = strtoull(line, NULL, 16), got;

			gen(&r, n);
			got = run(&r);
			if (got != want && bad++ < 5)
				printf("case %u: %016llx want %016llx\n", n, (unsigned long long)got, (unsigned long long)want);
		}
		n++;
	}
	fclose(f);
	printf("t40_wdr_fusion_1550: %u cases, %u vendor-undefined skipped, %u mismatches\n", n, skip, bad);
	return bad || n < 1000 ? 1 : 0;
}
