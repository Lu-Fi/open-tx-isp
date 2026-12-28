// SPDX-License-Identifier: GPL-2.0
/*
 * t40_wdr_regs_539 host guard: tisp_wdr_default_reg_refresh, tisp_wdr_direct_reg_refresh,
 * tisp_wdr_softout_reg_refresh and tisp_wdr_param_array_get / _set of driver/t40/tx_isp_t40_recovered.c (openimp #539 / #1693,
 * extracted into t40_wdr_regs.c / t40_wdr_get.c by the test script) against frozen vendor results.
 * expected.txt: per case the FNV-1a 64 hash of the vendor outputs of the ten calls (five functions, channel 0
 * and 1, in that order on one state): register write log, the four blocks, deghost_en, wdr_lce_para, the
 * soft-out / getter return value, the getter's destination and length word.  Made by
 * tools/gen_t40_wdr_regs_539.py from the records `host --emit N` writes (vendor tx-isp-t40.ko b311092b
 * 0x3e228 / 0x3e618 / 0x3e98c / 0x42340 / 0x42e98 in Unicorn, system_reg_write trapped like here).
 * Usage: host [EXPECTED]   |   host --emit N > records
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))

#define TOOL 2668
#define USED 13980

static uintptr_t main_wdr_tool_para, main_wdr_used_para, seco_wdr_tool_para, seco_wdr_used_para, deghost_en;
static unsigned char __attribute__((aligned(4))) wdr_lce_para[12];
static uint32_t wlog[2 * 400];
static unsigned int nw;

static int32_t system_reg_write(uint32_t reg, uint32_t value)
{
	if (nw < 400) {
		wlog[2 * nw] = reg;
		wlog[2 * nw + 1] = value;
	}
	nw++;
	return 0;
}

/* same as the driver's (vendor-checked by tests/t40_wdr_log2_host.sh) */
static int32_t tisp_wdr_log2(uint32_t value)
{
	int32_t k;

	for (k = 1; k < 16; k++)
		if (!((int32_t)(1U << k) < (int32_t)value))
			return k;
	return 15;
}

#include "t40_wdr_regs.c"
#include "t40_wdr_get.c"

static uint32_t rs;
static uint32_t rnd(void)
{
	rs ^= rs << 13;
	rs ^= rs >> 17;
	rs ^= rs << 5;
	return rs;
}

struct rec {
	uint8_t blk[2][TOOL + USED];	/* main tool, main used; second tool, second used */
	uint8_t deg[4], lce[12];
};

/* record layout read by tools/gen_t40_wdr_regs_539.py */
_Static_assert(sizeof(struct rec) == 33312 && __builtin_offsetof(struct rec, deg) == 33296, "record layout");

static void put16(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
}

static void gen(struct rec *r, uint32_t seed)
{
	static const uint32_t sums[] = { 0, 4, 5, 6, 1275, 1279, 1280, 1281, 1285, 2000, 5 * 0xffff };
	static const uint32_t wts[] = { 0, 1, 128, 255, 256, 257, 0xffff };
	uint32_t i, c;

	rs = seed * 2654435761u + 1;
	for (c = 0; c < 2; c++) {
		uint8_t *t = r->blk[c], *u = r->blk[c] + TOOL;

		for (i = 0; i < TOOL + USED; i++)
			t[i] = (uint8_t)rnd();
		t[1313] = (uint8_t)(rnd() % 3 ? 1 : rnd() % 4);
		if (seed % 4) {		/* small / edge sums of the five words at +2368: level near its clamp */
			uint32_t s = seed % 4 == 1 ? sums[(seed / 4 + c) % 11] : rnd() % (seed % 4 == 2 ? 3000 : 40000);

			for (i = 0; i < 5; i++) {
				uint32_t d = i == 4 ? s : rnd() % (s + 1);

				if (d > 0xffff)
					d = 0xffff;
				put16(t + 2368 + 2 * i, d);
				s -= d;
			}
		}
		if (seed % 3 == 0)
			put16(u + 12442, wts[rnd() % 7]);
	}
	for (i = 0; i < 4; i++)
		r->deg[i] = (uint8_t)rnd();
	for (i = 0; i < 12; i++)
		r->lce[i] = (uint8_t)rnd();
}

static uint64_t h;
static void fnv(const void *p, size_t n)
{
	const uint8_t *b = p;

	while (n--) {
		h ^= *b++;
		h *= 0x100000001b3ULL;
	}
}

static uint64_t run(struct rec *r)
{
	static uint8_t *dst;	/* the getter takes a 32 bit destination address */
	uint32_t fn, chan, w, len;

	if (!dst) {
		dst = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
		if (dst == MAP_FAILED)
			exit(2);
	}

	main_wdr_tool_para = (uintptr_t)r->blk[0];
	main_wdr_used_para = (uintptr_t)(r->blk[0] + TOOL);
	seco_wdr_tool_para = (uintptr_t)r->blk[1];
	seco_wdr_used_para = (uintptr_t)(r->blk[1] + TOOL);
	deghost_en = 0;
	memcpy(&deghost_en, r->deg, 4);
	memcpy(wdr_lce_para, r->lce, 12);
	h = 0xcbf29ce484222325ULL;
	for (fn = 0; fn < 5; fn++) {
		for (chan = 0; chan < 2; chan++) {
			int32_t ret = 0;

			nw = 0;
			if (fn == 0)
				(void)tisp_wdr_default_reg_refresh(chan);
			else if (fn == 1)
				(void)tisp_wdr_direct_reg_refresh(chan);
			else if (fn == 2)
				ret = tisp_wdr_softout_reg_refresh(chan);
			else if (fn == 4) {	/* setter: the other channel's bytes, deghost on or off */
				memcpy(dst, r->blk[chan ^ 1] + TOOL, TOOL);
				dst[1313] = r->deg[chan] & 1;
				ret = tisp_wdr_param_array_set(chan, (uint32_t)(uintptr_t)dst);
			} else {
				memset(dst, 0xa5, TOOL + 16);
				len = 0x5a5a5a5a;
				ret = tisp_wdr_param_array_get(chan, (uint32_t)(uintptr_t)dst, (uintptr_t)&len);
			}
			if (nw > 400)
				return 0;
			w = (uint32_t)ret;
			fnv(&w, 4);
			fnv(&nw, 4);
			fnv(wlog, 8 * nw);
			fnv(r->blk, sizeof(r->blk));
			fnv(&deghost_en, 4);
			fnv(wdr_lce_para, 12);
			if (fn == 3) {
				fnv(dst, TOOL + 16);
				fnv(&len, 4);
			}
		}
	}
	return h;
}

int main(int argc, char **argv)
{
	static struct rec r;
	char line[64];
	unsigned int n = 0, bad = 0;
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
		uint64_t want = strtoull(line, NULL, 16), got;

		gen(&r, n);
		got = run(&r);
		if (got != want && bad++ < 5)
			printf("case %u: %016llx want %016llx\n", n, (unsigned long long)got, (unsigned long long)want);
		n++;
	}
	fclose(f);
	printf("t40_wdr_regs_539: %u cases, %u mismatches\n", n, bad);
	return bad || n < 500 ? 1 : 0;
}
