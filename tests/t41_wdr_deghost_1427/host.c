// SPDX-License-Identifier: GPL-2.0
/*
 * t41_wdr_deghost_1427 host guard: driver/t41/tx_isp_t41_wdr_deghost.h (T41 Tiziano_wdr_deghost_fpga,
 * tisp_wdr_degweight_ev, tisp_wdr_getVar; openimp #1427) against frozen vendor results.
 * expected.txt holds per case the FNV-1a 64 hash of the vendor outputs (par, ext, hw, work, the
 * kmalloc sizes and the kfree order) or "-" for a case where the vendor divides by zero (not run here).
 * The hashes come from tools/gen_t41_wdr_deghost_1427.py, which ran the unmodified vendor function
 * (tx-isp-t41.ko a7149dfe 0x39e74, with its own helpers) in Unicorn on the records `host --emit N` writes.
 * Host stand-ins: tisp_wdr_interplate (tx_isp_t41_wdr_fusion.h, proven by #1407), tisp_wdr_exptime_update
 * (the driver's), kmalloc (requested bytes 0xe7).
 * Also (no vendor reference, beyond vendor user OK 2026-12-13): each of the 10 kmalloc calls failing once
 * must free every buffer and leave hw, work and the curves untouched.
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

#define PAR 0x72c
#define EXT 0x70
#define HW 0x40c
#define WORK 0x27d8
#define TAIL 16

static uint32_t wdr_frm_num;
static u8 *blk[4];
#define t41_wdrd_rec(ch, off) ((void)(ch), blk[((off) - 0x0c) / 4])

static uint64_t h;

static void fnv(const void *p, size_t n)
{
	const uint8_t *b = p;

	while (n--) {
		h ^= *b++;
		h *= 0x100000001b3ULL;
	}
}

/* kmalloc log: sizes, kfree order (index of the allocation), optional failure of call number fail_at */
static void *allocs[16];
static u32 nalloc, nfree, frees[16], sizes[16];
static int fail_at = -1;

static void *private_kmalloc(size_t n, int flags)
{
	u8 *p = NULL;

	(void)flags;
	if ((int)nalloc != fail_at) {
		p = malloc(n);
		if (p)
			memset(p, 0xe7, n);
	}
	sizes[nalloc] = (u32)n;
	allocs[nalloc++] = p;
	return p;
}

static void private_kfree(const void *p)
{
	u32 i;

	for (i = 0; i < nalloc; i++)
		if (allocs[i] == p)
			break;
	frees[nfree++] = p ? i : 0xff;
	free((void *)p);
}

int32_t tisp_wdr_interplate(uint32_t x0, uint32_t x1, uint32_t y0, uint32_t y1, uint32_t x)
{
	int span = (int)(x1 - x0);

	return (int)((y1 - y0) * (x - x0) + (uint32_t)(span >> 1)) / span + (int)y0;
}

struct t41_wdr_exptime_history {
	uint32_t reserved_00, new_exptime, old_exptime;
};

static int64_t tisp_wdr_exptime_update(struct t41_wdr_exptime_history *history)
{
	uint32_t n = history->new_exptime, o = history->old_exptime;

	history->old_exptime = n;
	return ((uint64_t)n << 32) | (o < n ? n - o : o - n);
}

u32 tisp_wdr_degweight_ev(const u16 *cfg, const u32 *xs, const u16 *ys, u32 d, const u32 *ext);
u32 tisp_wdr_getVar(const u16 *idx);
int Tiziano_wdr_deghost_fpga(uint32_t ch);

#include "../../driver/t41/tx_isp_t41_wdr_deghost.h"

/* ---- inputs: xorshift32, structured like real WDR blocks ---- */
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
	u8 par[PAR], ext[EXT], hw[HW], work[WORK + TAIL];
	u8 frm, ch;
};
/* record layout read by tools/gen_t41_wdr_deghost_1427.py */
_Static_assert(sizeof(struct rec) == PAR + EXT + HW + WORK + TAIL + 2, "record layout");

static void sorted(u32 *x, u32 n, u32 range)
{
	u32 i, j, v;

	for (i = 0; i < n; i++) {
		v = range ? rnd() % range : rnd();
		for (j = i; j && x[j - 1] > v; j--)
			x[j] = x[j - 1];
		x[j] = v;
	}
}

/* pixel-count histogram: a bump at m of width s, optional clipped ends; or edge shapes */
static void hist(u8 *dst, u32 kind, u32 m, u32 s, u32 tot)
{
	u32 i;

	for (i = 0; i < 256; i++) {
		u32 v;

		if (kind == 0)
			v = 0;
		else if (kind == 1)
			v = i == m ? tot : 0;
		else if (kind == 2)
			v = rnd();
		else {
			u32 d = i > m ? i - m : m - i;

			v = d < s ? (tot / (s * 2 + 1)) * (s - d) / s + rnd() % 8 : rnd() % 3;
			if ((i == 255 || i == 0) && kind == 4)
				v += tot / 8;
		}
		p32(dst, 4 * i, v);
	}
}

static void gen(struct rec *r, uint32_t seed)
{
	static const u8 pair[3][2] = { { 1, 4 }, { 0, 3 }, { 2, 5 } };
	u32 i, k, x[8], es, el;

	rs = seed * 2654435761u + 1;
	memset(r, 0, sizeof(*r));
	for (i = 0; i < PAR; i++)
		r->par[i] = (u8)rnd();
	k = rnd() % 10;
	p16(r->par, 0x1e0, k < 5 ? 1 : k < 8 ? 0 : 2);
	k = rnd() % 600;
	p16(r->par, 0x1e2, k);
	p16(r->par, 0x1e4, k + rnd() % 800);
	p16(r->par, 0x1e6, rnd() % 17);
	p16(r->par, 0x1e8, rnd() % 4 ? rnd() % 17 : rnd() % 40);
	p16(r->par, 0x1ea, rnd() % 3 ? 1 : 0);
	k = rnd() % 600;
	p16(r->par, 0x1ec, k);
	p16(r->par, 0x1ee, k + rnd() % 800);
	p16(r->par, 0x1f0, rnd() % 256);
	p16(r->par, 0x1f2, rnd() % 256);
	p16(r->par, 0x1f6, rnd() % 3 ? 1 : 0);
	p16(r->par, 0x1f8, rnd() % 3 ? 1 : 0);
	p16(r->par, 0x1fa, rnd() % 2000);
	p16(r->par, 0x1fc, rnd() % 500);
	p16(r->par, 0x1fe, rnd() % 4096);
	sorted(x, 8, rnd() % 2 ? 200000 : 0);
	for (i = 0; i < 8; i++)
		p32(r->par, 0x2c + 4 * i, x[i]);
	for (i = 0; i < 8; i++)
		p16(r->par, 0x202 + 2 * i, rnd() % 256);
	sorted(x, 4, rnd() % 4 ? 200000 : 0);
	for (i = 0; i < 4; i++)
		p32(r->par, 0x7c + 4 * i, x[i]);
	for (i = 0; i < 108; i++)
		p16(r->par, 0x212 + 2 * i, rnd() % 3 ? rnd() % 1024 : rnd() % 65536);
	r->par[0x71b] = (u8)(rnd() % 3 ? rnd() % 16 : rnd());
	for (i = 0; i < EXT; i++)
		r->ext[i] = (u8)rnd();
	es = 1 + rnd() % 60000;
	el = es * (1u << (rnd() % 8)) + rnd() % 100;
	k = rnd() % 8;
	if (k == 0)
		el = (r->par[0x2c + 4 * (rnd() % 8)] | (u32)r->par[0x2d] << 8) + rnd() % 3 - 1;
	else if (k == 1)
		el = (r->par[0x7c + 4 * (rnd() % 4)] | (u32)r->par[0x7d] << 8 | (u32)r->par[0x7e] << 16) + rnd() % 3 - 1;
	p32(r->ext, 0, es);
	p32(r->ext, 4, el);
	p32(r->ext, 8, rnd() % 2 ? el + rnd() % 600 - 300 : rnd());
	p32(r->ext, 12, rnd() % 5000);
	for (i = 0; i < HW; i++)
		r->hw[i] = (u8)rnd();
	for (i = 0; i < WORK + TAIL; i++)
		r->work[i] = (u8)rnd();
	for (k = 0; k < 3; k++) {
		u32 kind = rnd() % 20, m = rnd() % 256, s = 2 + rnd() % 100, tot = 10000 + rnd() % 2000000;

		kind = kind == 0 ? 0 : kind == 1 ? 1 : kind == 2 ? 2 : kind < 8 ? 4 : 3;
		hist(r->work + 0x38 + 1024 * pair[k][0], kind, m, s, tot);
		hist(r->work + 0x38 + 1024 * pair[k][1], rnd() % 6 ? kind : 3, (m + rnd() % 64) & 0xff,
		     s + rnd() % 8, tot);
	}
	r->frm = (u8)(rnd() % 4 ? 1 : rnd() % 3);
	r->ch = (u8)(rnd() & 1);
}

static void setup(struct rec *r)
{
	blk[0] = r->par;
	blk[1] = r->ext;
	blk[2] = r->hw;
	blk[3] = r->work;
	wdr_frm_num = r->frm;
	nalloc = nfree = 0;
}

static uint64_t run(struct rec *r)
{
	u32 i;

	setup(r);
	Tiziano_wdr_deghost_fpga(r->ch);
	h = 0xcbf29ce484222325ULL;
	fnv(r->par, PAR);
	fnv(r->ext, EXT);
	fnv(r->hw, HW);
	fnv(r->work, WORK);
	for (i = 0; i < nalloc; i++) {
		u8 w[2] = { (u8)sizes[i], (u8)(sizes[i] >> 8) };

		fnv(w, 2);
	}
	for (i = 0; i < nfree; i++) {
		u8 w = (u8)frees[i];

		fnv(&w, 1);
	}
	return h;
}

/* beyond vendor: kmalloc call k fails once -> every allocation freed, hw / work unchanged */
static unsigned int null_check(struct rec *r)
{
	static struct rec c;
	unsigned int bad = 0;
	int k;

	for (k = 0; k < 10; k++) {
		u32 i, j, lost = 0;

		c = *r;
		fail_at = k;
		setup(&c);
		Tiziano_wdr_deghost_fpga(c.ch);
		fail_at = -1;
		if (k >= (int)nalloc)
			continue;	/* mode 0 / other: one allocation only */
		for (i = 0; i < nalloc; i++) {
			for (j = 0; j < nfree && frees[j] != i; j++)
				;
			lost += allocs[i] && j == nfree;
		}
		if (memcmp(c.hw, r->hw, HW) || memcmp(c.work, r->work, WORK) || lost) {
			if (bad++ < 3)
				printf("null_check: kmalloc %d failing: hw/work changed or %u buffers not freed\n", k, lost);
		}
	}
	return bad;
}

int main(int argc, char **argv)
{
	static struct rec r;
	char line[64];
	unsigned int n = 0, bad = 0, skip = 0, nbad = 0;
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
		gen(&r, n);
		if (n < 200)
			nbad += null_check(&r);
		if (line[0] == '-') {
			skip++;
		} else {
			uint64_t want = strtoull(line, NULL, 16), got = run(&r);

			if (got != want && bad++ < 5)
				printf("case %u: %016llx want %016llx\n", n, (unsigned long long)got, (unsigned long long)want);
		}
		n++;
	}
	fclose(f);
	printf("t41_wdr_deghost_1427: %u cases, %u vendor-undefined skipped, %u mismatches, %u kmalloc-NULL faults\n", n,
	       skip, bad, nbad);
	return bad || nbad || n < 1000 ? 1 : 0;
}
