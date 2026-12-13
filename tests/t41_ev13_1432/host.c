// SPDX-License-Identifier: GPL-2.0
/*
 * t41_ev13_1432 host guard: driver/t41/tx_isp_t41_tmo_tr.h (T41 tisp_tmo_timeratio_curve_adjust,
 * tisp_tmo_ev_interp, tisp_tmo_detailen_ev_interp; openimp #1432) against frozen vendor results.
 * expected.txt holds per case the FNV-1a 64 hash of the vendor outputs (TMO block, curve, runtime image,
 * timeratio_curve_adjust_flag byte).  The hashes come from tools/gen_t41_ev13_1432.py, which ran the
 * unmodified vendor functions (tx-isp-t41.ko a7149dfe) in Unicorn on the records `host --emit N` writes.
 * Usage: host [EXPECTED]   |   host --emit N > records
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef uint32_t u32;
#define EINVAL 22

#define TPAR 6044
#define TOUT 402
#define TRT 790

static u32 rec[12];
static uintptr_t tmo_info[2] = { 1, 1 };	/* non-zero: the record below */
static uint32_t timeratio_curve_adjust_flag;
static u8 *ptr[3];
/* record words 0 / 4 / 8 are pointers (host: ptr[]), the rest u32 words */
#define t41_tmoe_rec(ch, off) ((void)(ch), (off) < 12 ? (uintptr_t)ptr[(off) / 4] : (uintptr_t)rec[(off) / 4])

int32_t tisp_tmo_detailen_ev_interp(int32_t chan_id);
int64_t tisp_tmo_ev_interp(uint32_t channel);
int32_t tisp_tmo_timeratio_curve_adjust(uint32_t ch, uint32_t ratio, uint32_t mode, uint32_t en, u8 lim, u8 nsm,
					u8 manual, u16 man_gain);

#include "../../driver/t41/tx_isp_t41_tmo_tr.h"

static uint64_t h;

static void fnv(const void *p, size_t n)
{
	const uint8_t *b = p;

	while (n--) {
		h ^= *b++;
		h *= 0x100000001b3ULL;
	}
}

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

struct trec {
	u8 par[TPAR], out[TOUT], rt[TRT];
	u32 ev, force, ratio, mode, en;
	u8 lim, nsm, manual, flag, fn, ch;
	u16 mg;
};
/* record layout read by tools/gen_t41_ev13_1432.py */
_Static_assert(sizeof(struct trec) == TPAR + TOUT + TRT + 28 && __builtin_offsetof(struct trec, mg) == TPAR + TOUT + TRT + 26,
	       "record layout");

static void gen(struct trec *r, uint32_t seed)
{
	static const u16 curves[10] = { 4950, 5416, 1416, 1818, 2220, 2622, 3024, 3426, 3828, 4230 };
	u32 i, j, k, x[10], c;

	rs = seed * 2654435761u + 1;
	memset(r, 0, sizeof(*r));
	for (i = 0; i < TPAR; i++)
		r->par[i] = (u8)rnd();
	k = rnd() % 10;
	p16(r->par, 1372, k < 5 ? 0 : k < 9 ? 1 : 2);
	p16(r->par, 480, rnd() % 2);
	for (i = 0, c = rnd() % 4 ? 200000 : 0; i < 10; i++) {
		u32 v = c ? rnd() % c : rnd();

		for (j = i; j && x[j - 1] > v; j--)
			x[j] = x[j - 1];
		x[j] = v;
	}
	for (i = 0; i < 10; i++)
		p32(r->par, 1312 + 4 * i, x[i]);
	for (i = 0; i < 10; i++)
		p16(r->par, 1352 + 2 * i, rnd() % 3 ? rnd() % 300 : rnd());
	for (i = 0; i < 10; i++)
		for (j = 0; j < 201; j++)
			p16(r->par, curves[i] + 2 * j, rnd() % 4 ? (j * 41 + rnd() % 64) & 0x1fff : rnd());
	for (i = 0; i < TOUT; i++)
		r->out[i] = (u8)rnd();
	for (i = 0; i < TRT; i++)
		r->rt[i] = (u8)rnd();
	k = rnd() % 4;
	r->ev = k == 0 ? x[rnd() % 10] + rnd() % 3 - 1 : k == 1 ? rnd() % 250000 : k == 2 ? rnd() : x[0] - 1;
	r->force = rnd() % 8 ? 0 : 1;
	r->ratio = rnd() % 5 ? (1u << (8 + rnd() % 7)) + rnd() % 80 - 40 : rnd() % 4000;
	r->mode = rnd() % 5 ? 3 : rnd() % 5;
	r->en = rnd() % 5 ? 1 : rnd() % 3;
	r->lim = (u8)(rnd() % 4 ? (r->ratio >> 5) + rnd() % 10 : rnd());
	r->nsm = (u8)(rnd() % 14);
	r->manual = (u8)(rnd() % 3 == 0);
	r->mg = (u16)(rnd() % 5000);
	r->flag = (u8)(rnd() % 3);
	k = rnd() % 10;
	r->fn = (u8)(k < 6 ? 0 : k < 9 ? 1 : 2);
	r->ch = (u8)(rnd() & 1);
}

static uint64_t run(struct trec *r)
{
	ptr[0] = r->par;
	ptr[1] = r->out;
	ptr[2] = r->rt;
	memset(rec, 0, sizeof(rec));
	rec[8] = r->ev;
	rec[9] = r->force;
	timeratio_curve_adjust_flag = r->flag;
	if (r->fn == 0)
		tisp_tmo_timeratio_curve_adjust(r->ch, r->ratio, r->mode, r->en, r->lim, r->nsm, r->manual, r->mg);
	else if (r->fn == 1)
		tisp_tmo_ev_interp(r->ch);
	else
		tisp_tmo_detailen_ev_interp(r->ch);
	h = 0xcbf29ce484222325ULL;
	fnv(r->par, TPAR);
	fnv(r->out, TOUT);
	fnv(r->rt, TRT);
	fnv(&timeratio_curve_adjust_flag, 1);
	return h;
}

int main(int argc, char **argv)
{
	static struct trec r;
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
		gen(&r, n);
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
	printf("t41_ev13_1432: %u cases, %u vendor-undefined skipped, %u mismatches\n", n, skip, bad);
	return bad || n < 1000 ? 1 : 0;
}
