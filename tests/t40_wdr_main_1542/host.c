// SPDX-License-Identifier: GPL-2.0
/*
 * t40_wdr_main_1542 host guard: tisp_wdr_main_process and the two short-frame stores of
 * driver/t40/tx_isp_t40_recovered.c (openimp #1542 / #1551, extracted into t40_wdr_main.c by the test script)
 * against frozen vendor results.  expected.txt: per case the FNV-1a 64 hash of the vendor outputs (return
 * value, tool and used block, the WDR globals, the callee log), made by tools/gen_t40_wdr_main_1542.py from
 * the records `host --emit N` writes (vendor tx-isp-t40.ko b311092b 0x40f7c / 0x39d14 / 0x39d68 in Unicorn,
 * callees trapped like here).
 * Usage: host [EXPECTED]   |   host --emit N > records
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TOOL 2668
#define USED 13980

static uintptr_t main_wdr_tool_para, main_wdr_used_para, wdr_cnt, wdr_ev_changed, wdr_frm_num, deghost_en;
static unsigned char stat_en[2];
static uint32_t ev_wdr_s[4], ev_wdr_l[4], tgain_wdr_s[4];
static uint8_t dg[24], calls[16];
static unsigned int ncalls;

static int32_t Tiziano_wdr_deghost_fpga(uintptr_t a0)
{
	calls[ncalls++] = (uint8_t)(0x10 | (a0 == main_wdr_used_para));
	memcpy((uint8_t *)main_wdr_used_para + 0x3a, dg, sizeof(dg));
	return 0;
}

static int64_t Tiziano_wdr_fusion_fpga(uintptr_t a0)
{
	calls[ncalls++] = (uint8_t)(0x20 | (a0 == main_wdr_used_para));
	return 0;
}

static int32_t tisp_wdr_softout_reg_refresh(uint32_t a0)
{
	calls[ncalls++] = (uint8_t)(0x30 | a0);
	return 0;
}

#include "t40_wdr_main.c"

static uint32_t rs;
static uint32_t rnd(void)
{
	rs ^= rs << 13;
	rs ^= rs >> 17;
	rs ^= rs << 5;
	return rs;
}

struct rec {
	uint8_t tool[TOOL], used[USED], dg[24];
	uint32_t frm, evs[4], evl[4], tg[4], cnt, lo, hi;
	uint8_t evch, deg, pad[2];
};

/* record layout read by tools/gen_t40_wdr_main_1542.py */
_Static_assert(sizeof(struct rec) == 16740 && __builtin_offsetof(struct rec, frm) == 16672 &&
	       __builtin_offsetof(struct rec, evch) == 16736, "record layout");

static void gen(struct rec *r, uint32_t seed)
{
	static const uint32_t pick[] = { 0, 1, 100, 0xffff, 0xffffffff };
	uint32_t i;

	rs = seed * 2654435761u + 1;
	memset(r, 0, sizeof(*r));
	for (i = 0; i < TOOL; i++)
		r->tool[i] = (uint8_t)rnd();
	for (i = 0; i < USED; i++)
		r->used[i] = (uint8_t)rnd();
	r->tool[0x521] = (uint8_t)(rnd() % 4 ? 1 : rnd() % 3);
	for (i = 0; i < 24; i++)
		r->dg[i] = (uint8_t)rnd();
	r->dg[0] = (uint8_t)(rnd() % 3);
	r->dg[1] = (uint8_t)(rnd() % 5 ? 0 : rnd());
	r->dg[0xc] = (uint8_t)(rnd() % 2);	/* +0x46 */
	r->dg[0xd] = (uint8_t)(rnd() % 4 ? 0 : rnd());
	r->dg[0xe] = (uint8_t)(rnd() % 2);	/* +0x48 */
	r->dg[0xf] = (uint8_t)(rnd() % 4 ? 0 : rnd());
	r->frm = rnd() % 3 ? pick[rnd() % 2] : rnd();
	for (i = 0; i < 4; i++) {
		r->evs[i] = rnd();
		r->evl[i] = rnd();
		r->tg[i] = rnd();
	}
	r->tg[0] = rnd() % 2 ? pick[rnd() % 5] : rnd();
	r->tg[1] = rnd() % 3 ? 0 : rnd();
	r->dg[0x14] = (uint8_t)(rnd() % 2 ? r->tg[0] : r->tg[0] - 1);	/* +0x4e near tgain */
	r->dg[0x15] = (uint8_t)(rnd() % 2 ? r->tg[0] >> 8 : rnd());
	r->cnt = rnd();
	r->lo = rnd();
	r->hi = rnd() % 2 ? rnd() % 4 : rnd();
	r->evch = (uint8_t)(rnd() % 3 ? 1 : rnd() % 3);
	r->deg = (uint8_t)rnd();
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
	uint32_t w;
	int64_t ret;

	main_wdr_tool_para = (uintptr_t)r->tool;
	main_wdr_used_para = (uintptr_t)r->used;
	memcpy(dg, r->dg, sizeof(dg));
	wdr_frm_num = r->frm;
	wdr_ev_changed = r->evch;
	memcpy(ev_wdr_s, r->evs, 16);
	memcpy(ev_wdr_l, r->evl, 16);
	memcpy(tgain_wdr_s, r->tg, 16);
	wdr_cnt = r->cnt;
	deghost_en = r->deg;
	ncalls = 0;
	memset(calls, 0, sizeof(calls));
	ret = tisp_wdr_main_process();
	h = 0xcbf29ce484222325ULL;
	w = (uint32_t)ret;
	fnv(&w, 4);
	fnv(r->tool, TOOL);
	fnv(r->used, USED);
	w = (uint32_t)wdr_frm_num;
	fnv(&w, 4);
	w = (uint8_t)wdr_ev_changed;
	fnv(&w, 1);
	fnv(ev_wdr_s, 16);
	fnv(ev_wdr_l, 16);
	fnv(tgain_wdr_s, 16);
	w = (uint32_t)wdr_cnt;
	fnv(&w, 4);
	w = (uint8_t)deghost_en;
	fnv(&w, 1);
	fnv(calls, sizeof(calls));
	/* the two short-frame stores */
	tisp_wdr_main_short_ev_update(r->lo, r->hi);
	tisp_wdr_main_short_tgain_update(r->hi, r->lo);
	fnv(ev_wdr_s, 16);
	fnv(tgain_wdr_s, 16);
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
	(void)stat_en;
	printf("t40_wdr_main_1542: %u cases, %u mismatches\n", n, bad);
	return bad || n < 1000 ? 1 : 0;
}
