// SPDX-License-Identifier: GPL-2.0
/*
 * t40_wdr_deghost_1554 host guard: driver/t40/tx_isp_t40_wdr_deghost.h (T40 Tiziano_wdr_deghost_fpga,
 * tisp_wdr_degweight_ev, tisp_wdr_getVar, openimp #1554) against frozen vendor results.  expected.txt holds
 * per case the FNV-1a 64 hash of the 13980 byte WDR record after the vendor call, or "-" for a case where
 * the vendor divides by zero (not run here).  The hashes come from tools/gen_t40_wdr_deghost_1554.py, which
 * ran the unmodified vendor functions (tx-isp-t40.ko b311092b 0x3d64c) in Unicorn on the records
 * `host --emit N` writes.  Host stand-ins (copies of the driver's helpers, proven against the vendor by
 * tools/ko_emu/oracle_t40_wdr_deghost_1554.py, which runs them natively): tisp_wdr_interplate,
 * tisp_wdr_exptime_update.
 * Usage: host [EXPECTED]   |   host --emit N > records
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define GFP_ATOMIC 0

#define REC 13980

static void *private_kmalloc(size_t n, int flags)
{
	u8 *p = malloc(1024);

	(void)n;
	(void)flags;
	if (p)
		memset(p, 0xe7, 1024);
	return p;
}

static void private_kfree(const void *p)
{
	free((void *)p);
}

/* driver tisp_wdr_interplate (x0 == x1 returns y0: such a case is vendor-undefined, never compared) */
static int32_t tisp_wdr_interplate(int32_t xa, int32_t xb, int32_t ya, int32_t yb, int32_t xin)
{
	int32_t dx = (int32_t)((uint32_t)xb - (uint32_t)xa);
	int32_t num = (int32_t)(((uint32_t)yb - (uint32_t)ya) * ((uint32_t)xin - (uint32_t)xa) + (uint32_t)(dx >> 1));

	if (dx == 0)
		return ya;
	return (int32_t)((uint32_t)(num / dx) + (uint32_t)ya);
}

/* driver tisp_wdr_exptime_update: |new - old| of the long exposure, old := new */
static int32_t tisp_wdr_exptime_update(void *q)
{
	u32 *x = q, n = x[1], o = x[7];

	x[7] = n;
	return (int32_t)(o < n ? n - o : o - n);
}

u32 tisp_wdr_degweight_ev(const u16 *cfg, const u32 *xs, const u16 *ys, u32 d, const u32 *ext);
u32 tisp_wdr_getVar(const u16 *idx);
int32_t Tiziano_wdr_deghost_fpga(uintptr_t a0);

#include "../../driver/t40/tx_isp_t40_wdr_deghost.h"

/* ---- inputs: xorshift32, structured like real WDR records ---- */
static uint32_t rs;

static uint32_t rnd(void)
{
	rs ^= rs << 13;
	rs ^= rs >> 17;
	rs ^= rs << 5;
	return rs;
}

static u32 pick(const u32 *v, u32 n)
{
	return v[rnd() % n];
}

/* the list entries X..W are drawn before the list is built (no unsequenced rnd() in an initializer) */
static u32 X, Y, Z, W;
#define PK(n, ...) (X = rnd(), Y = rnd(), Z = rnd(), W = rnd(), pick((const u32[]){ __VA_ARGS__ }, (n)))

static void p16(u8 *p, u32 o, u32 v)
{
	*(u16 *)(p + o) = (u16)v;
}

static void p32(u8 *p, u32 o, u32 v)
{
	*(u32 *)(p + o) = v;
}

static u32 flag(void)
{
	u32 k = rnd() % 20;

	return k < 12 ? 1 : k < 17 ? 0 : PK(3, 2, 0xffff, 0x101);
}

static int cmpu(const void *a, const void *b)
{
	u32 x = *(const u32 *)a, y = *(const u32 *)b;

	return x < y ? -1 : x > y;
}

struct rec {
	u8 b[REC];
};

static void gen(struct rec *r, u32 k)
{
	u8 *p = r->b;
	u32 i, j, exp, sexp, ratio, v[8], tot, base[256];

	rs = 0x9e3779b9u ^ (k * 0x85ebca6bu) ^ 0x1554;
	if (!rs)
		rs = 1;
	for (i = 0; i < 8; i++)
		rnd();
	for (i = 0; i < REC; i++)
		p[i] = (u8)rnd();
	p[0] = (u8)PK(7, 0, 1, 1, 1, 1, 2, X & 0xff);
	i = rnd() % 20;
	p16(p, 0x30, i < 11 ? 1 : i < 17 ? 0 : PK(3, 2, 0xffff, X));
	for (j = 0x32; j <= 0x3c; j += 0x0a) {
		u32 lo = PK(8, 0, 0, 10, 100, 500, 2000, (X & 0xffff) >> 4, Y & 0xffff);

		p16(p, j, lo);
		p16(p, j + 2, rnd() % 10 ? lo + PK(6, 0, 1, 50, 500, 3000, (X & 0xffff) >> 2) :
				PK(2, 0, X));
	}
	p16(p, 0x36, PK(6, 0, 4, 8, 16, X & 0x1f, Y));
	p16(p, 0x38, PK(6, 0, 8, 12, 16, X & 0x1f, Y));
	p16(p, 0x3a, flag());
	p16(p, 0x40, PK(4, 0, 50, 128, X));
	p16(p, 0x42, PK(4, 0, 100, 255, X));
	p16(p, 0x46, flag());
	p16(p, 0x48, flag());
	i = PK(4, 0, 10, 100, (X & 0xffff) >> 4);
	p16(p, 0x4c, i);
	p16(p, 0x4a, rnd() % 10 ? i + PK(5, 0, 1, 20, 400, (X & 0xffff) >> 4) : rnd());
	p16(p, 0x4e, PK(4, 0, 0xffff, X, 1000));
	exp = PK(8, 1, 100, 1000, 30000, X & 0xffff, Y, Z >> 8, W >> 16);
	for (i = 0; i < 8; i++)
		v[i] = rnd() % 2 ? rnd() % (2 * (exp % 0x7fffffff) + 11) : rnd() >> (rnd() % 3 * 8);
	qsort(v, 8, 4, cmpu);
	if (rnd() % 10 == 0)
		v[3] = v[4];
	for (i = 0; i < 8; i++)
		p32(p, 0x64 + 4 * i, rnd() % 20 ? v[i] : v[7 - i]);
	for (i = 0; i < 8; i++)
		p16(p, 0x84 + 2 * i, PK(5, 0, 16, 32, X & 0xff, Y));
	p32(p, 0x100, PK(8, 0, 1, 2, 4, 8, 16, X & 0xff, Y));
	for (i = 0; i < 4 * 27; i++)
		p16(p, 0x3a0 + 2 * i, rnd() % 33 ? PK(7, 0, 1, 16, 64, 255, (X & 0xffff) >> 4, Y) : 0);
	for (i = 0; i < 4; i++)
		v[i] = rnd() % 2 ? rnd() % (2 * (exp % 0x7fffffff) + 11) : rnd();
	qsort(v, 4, 4, cmpu);
	if (rnd() % 10 == 0)
		v[1] = v[2];
	for (i = 0; i < 4; i++)
		p32(p, 0x478 + 4 * i, rnd() % 20 ? v[i] : v[3 - i]);
	for (i = 0; i < 6; i++) {
		u32 a = PK(3, X & 0xffff, Y, 1000);

		p32(p, 0x488 + 4 * i, a);
		p32(p, 0x4a4 + 4 * i, PK(4, a, a + X % 601 - 300, Y, a ^ 0x80000000u));
	}
	p32(p, 0x4a0, PK(8, 0, 0, 1, 50, 200, 1000, X, 0x80000000u));
	ratio = PK(8, 1, 2, 4, 8, 16, 32, 64, 1 + X % 300);
	sexp = rnd() % 50 ? (exp / ratio ? exp / ratio : 1) : 0;
	p32(p, 0x0c, sexp);
	p32(p, 0x10, exp);
	p32(p, 0x28, PK(3, exp, exp + X % 4001 - 2000, Y));
	p32(p, 0x2c, PK(5, 0, 100, 1000, X & 0xffff, Y));
	/* 6 histograms of one shape (shifted, scaled), so the matching is meaningful */
	tot = PK(3, 10000, 100000, 2000000);
	for (j = 0; j < 256; j++) {
		u32 x = rnd() % 1000;

		base[j] = rnd() % 2 ? x : x * x / 1000 * x / 1000;
	}
	for (i = 0; i < 6; i++) {
		int sh = (int)(rnd() % 41) - 20;
		u32 g = 50 + rnd() % 151, z = rnd() % 5 == 0 ? rnd() % 201 : 0;

		for (j = 0; j < 256; j++) {
			int s = (int)j + sh - (int)z;
			u32 val = s < 0 || j < z ? 0 : (u32)((uint64_t)tot * base[s > 255 ? 255 : s] / 1000 * g / 100 / 256);

			if (rnd() % 100 < 8 && j == 0)
				z = 0xffff;	/* whole histogram random below */
			p32(p, 0xac0 + 0x400 * i + 4 * j, z == 0xffff ? PK(3, 0, X & 0xff, Y >> 4) : val);
		}
	}
}

static uint64_t run(struct rec *r)
{
	const u8 *b = r->b;
	uint64_t h = 0xcbf29ce484222325ULL;
	u32 i;

	Tiziano_wdr_deghost_fpga((uintptr_t)r->b);
	for (i = 0; i < REC; i++) {
		h ^= b[i];
		h *= 0x100000001b3ULL;
	}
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
	printf("t40_wdr_deghost_1554: %u cases, %u vendor-undefined skipped, %u mismatches\n", n, skip, bad);
	return bad || n < 500 ? 1 : 0;
}
