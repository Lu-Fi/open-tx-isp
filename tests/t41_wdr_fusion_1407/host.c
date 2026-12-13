// SPDX-License-Identifier: GPL-2.0
/*
 * t41_wdr_fusion_1407 host guard: driver/t41/tx_isp_t41_wdr_fusion.h (T41 Tiziano_wdr_fusion_fpga,
 * tisp_wdr_interplate, tisp_wdr_get_lum_s; openimp #1407) against frozen vendor results.
 * expected.txt holds per case the FNV-1a 64 hash of the vendor outputs (par, ext, hw, the fusion
 * globals, the TMO hook arguments) or "-" for a case where the vendor divides by zero (not run here).
 * The hashes come from tools/gen_t41_wdr_fusion_1407.py, which ran the unmodified vendor function
 * (tx-isp-t41.ko a7149dfe 0x37c20) in Unicorn on the records `host --emit N` writes.
 * Host stand-ins: tisp_wdr_log2 (the driver's, signed compare), tisp_wdr_paixu / .part.1 (the vendor
 * selection sorts, proven by tests/t41_paixu_1407_oracle.sh), kmalloc (512 bytes, requested bytes 0xe7).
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

#define PAR 0x72c
#define EXT 0x70
#define HW 0x40c
#define WORK 0x27d8

static uint16_t FrameSize[5];
static uint32_t WDRMODE, wdr_frm_num;
static u8 *blk[4];
#define t41_wdrf_rec(ch, off) ((void)(ch), blk[((off) - 0x0c) / 4])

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
	u8 *p = calloc(1, 512);

	(void)flags;
	if (p)
		memset(p, 0xe7, n < 512 ? n : 512);
	return p;
}

static void private_kfree(const void *p)
{
	free((void *)p);
}

static int32_t tisp_wdr_log2(uint32_t value)
{
	uint32_t result = 1, threshold = 2;

	while ((int32_t)threshold < (int32_t)value && result < 15) {
		threshold <<= 1;
		++result;
	}
	return result;
}

static int64_t sel_sort(u16 *t, uint32_t passes, int desc)
{
	uint32_t i = 0, j;
	u16 *dest = t, a;

	while (i != passes) {
		i = (i + 1) & 0xff;
		for (j = i; j < 225; j = (j + 1) & 0xff)
			if (desc ? *dest < t[j] : t[j] < *dest) {
				a = *dest;
				*dest = t[j];
				t[j] = a;
			}
		dest++;
	}
	return i + 1;
}

static int64_t tisp_wdr_paixu_part_1(uintptr_t table, uint32_t passes)
{
	return sel_sort((u16 *)table, passes, 1);
}

static int64_t tisp_wdr_paixu(uintptr_t a0, uint32_t a1, uint32_t a2)
{
	return sel_sort((u16 *)a0, a1, a2 == 0);
}

static uint32_t tmo_args[8];
static int32_t tisp_tmo_timeratio_curve_adjust(int32_t a1, int32_t a2, int32_t a3, uint32_t a4, char a5, char a6, char a7,
					       int16_t a8)
{
	uint32_t v[8] = { (uint32_t)a1, (uint32_t)a2 & 0xffff, (uint32_t)a3 & 0xff, a4 & 0xff, (u8)a5, (u8)a6, (u8)a7, (u16)a8 };

	memcpy(tmo_args, v, sizeof(v));
	return 0;
}

int32_t tisp_wdr_interplate(uint32_t x0, uint32_t x1, uint32_t y0, uint32_t y1, uint32_t x);
int64_t tisp_wdr_get_lum_s(uintptr_t a0, uintptr_t a1, uintptr_t a2, uintptr_t a3, uintptr_t arg4);
int64_t Tiziano_wdr_fusion_fpga(uint32_t a0);

#include "../../driver/t41/tx_isp_t41_wdr_fusion.h"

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
	u8 par[PAR], ext[EXT], hw[HW], work[WORK];
	u16 fix_y[5], thr, evl;
	u8 fsum, frm, mode;
	u16 fs[5];
	u8 ch;
};

/* record layout read by tools/gen_t41_wdr_fusion_1407.py */
_Static_assert(sizeof(struct rec) == 13214 && __builtin_offsetof(struct rec, fs) == 13202 &&
	       __builtin_offsetof(struct rec, ch) == 13212, "record layout");

static void gen(struct rec *r, uint32_t seed)
{
	static const u16 f16[] = { 0x2ee, 0x2fc, 0x312, 0x680, 0x324, 0x354, 0x384, 0x3b4, 0x5e6, 0x694, 0x6a8, 0x6d0 };
	static const u16 kn[][2] = { { 0x2f2, 5 }, { 0x308, 5 }, { 0x326, 11 }, { 0x356, 11 }, { 0x386, 11 }, { 0x3b6, 5 },
				     { 0x5cc, 4 }, { 0x3cc, 6 }, { 0x5fc, 2 }, { 0x600, 2 }, { 0x604, 2 }, { 0x696, 4 },
				     { 0x6aa, 9 }, { 0x682, 4 }, { 0x5dc, 5 }, { 0x6d2, 2 }, { 0x31e, 3 } };
	static const u16 sz[][2] = { { 2880, 1620 }, { 2560, 1440 }, { 1920, 1080 }, { 2304, 1296 }, { 640, 360 }, { 3840, 2160 } };
	static const u16 nsort[] = { 1, 10, 50, 225, 226, 255 };
	u32 i, k, w, hh, th, tw, rh, rw, g, es, el;

	rs = seed * 2654435761u + 1;
	memset(r, 0, sizeof(*r));
	for (i = 0; i < PAR; i++)
		r->par[i] = (u8)rnd();
	for (i = 0; i < sizeof(f16) / sizeof(f16[0]); i++) {
		k = rnd() % 8;
		p16(r->par, f16[i], k < 4 ? 1 : k < 7 ? 0 : 2);
	}
	r->par[0x725] = rnd() % 3 ? 1 : 0;
	r->par[0x64] = rnd() % 3 ? 1 : 0;
	for (i = 0; i < sizeof(kn) / sizeof(kn[0]); i++) {
		u16 x[11];

		if (rnd() % 4 == 0)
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
			p16(r->par, kn[i][0] + 2 * k, x[k]);
	}
	for (i = 0; i < 3; i++) {
		u32 e0 = rnd() % 200000;

		p32(r->par, 0x8c + 8 * i, e0);
		p32(r->par, 0x90 + 8 * i, e0 + rnd() % 20000);
	}
	p32(r->par, 0x68, rnd() % 40);
	p32(r->par, 0x6c, rnd() % 300);
	p32(r->par, 0x70, rnd() % 300000);
	p16(r->par, 0x2f0, nsort[rnd() % 6]);
	p32(r->par, 0, rnd() % 4096);
	p32(r->par, 4, rnd() % 8192);
	k = rnd() % 6;
	w = sz[k][0];
	hh = sz[k][1];
	th = (hh - 1) / 15 + 1;
	tw = (w - 1) / 15 + 1;
	rh = (hh - th * 14) & 0xffff;
	rw = (w - tw * 14) & 0xffff;
	r->fs[0] = (u16)(th * rw);
	r->fs[1] = (u16)(tw * rh);
	r->fs[2] = (u16)(rh * rw);
	r->fs[3] = (u16)(th * tw);
	r->fs[4] = (u16)((w * hh + 5000) / 10000);
	for (i = 0; i < EXT; i++)
		r->ext[i] = (u8)rnd();
	es = 1 + rnd() % 60000;
	el = es * (1u << (rnd() % 7)) + rnd() % 100;
	if (rnd() % 4 == 0)
		el = (u32)r->par[0x8c + 4 * (rnd() % 6)] | (u32)r->par[0x8d + 4 * (rnd() % 6)] << 8;
	p32(r->ext, 0, es);
	p32(r->ext, 4, el);
	for (i = 0; i < HW; i++)
		r->hw[i] = (u8)rnd();
	g = r->fs[3];
	for (i = 0; i < 225; i++) {
		p32(r->work, 0x1850 + 4 * i, rnd() % (g * 4095 / 16 + 1));
		p32(r->work, 0x1bd4 + 4 * i, rnd() % (g * 4095 / 16 + 1));
	}
	for (i = 0; i < 160; i++)
		p32(r->work, 0x1f58 + 4 * i, rnd() % (rnd() % 8 ? 600 : 65536));
	for (i = 0; i < 4; i++)
		p32(r->work, 0x1838 + 4 * i, rnd() % (rnd() % 2 ? 65536 : 0x40000));
	p32(r->work, 0x184c, rnd() % 2 ? rnd() % 0x30000 : rnd());
	for (i = 0; i < 5; i++)
		r->fix_y[i] = (u16)(r->par[0x5e8 + 2 * i] | r->par[0x5e9 + 2 * i] << 8) + (u16)(rnd() % 5) - 2;
	r->thr = (u16)rnd();
	r->evl = (u16)(el + rnd() % 400 - 200);
	r->fsum = (u8)(rnd() % 4 ? rnd() % 40 : 0);
	r->frm = (u8)(rnd() % 3);
	r->mode = (u8)(rnd() % 2 ? 3 : rnd());
	r->ch = (u8)(rnd() & 1);
}

static uint64_t run(struct rec *r)
{
	u8 *b[4];
	uint32_t i;

	b[0] = r->par;
	b[1] = r->ext;
	b[2] = r->hw;
	b[3] = r->work;
	for (i = 0; i < 4; i++)
		blk[i] = b[i];
	memcpy(fix_y_tmp, r->fix_y, sizeof(fix_y_tmp));
	thr_maxvalue_tmp = r->thr;
	ev_last_switch = r->evl;
	frameSum = r->fsum;
	wdr_frm_num = r->frm;
	WDRMODE = r->mode;
	memcpy(FrameSize, r->fs, sizeof(FrameSize));
	memset(tmo_args, 0, sizeof(tmo_args));
	Tiziano_wdr_fusion_fpga(r->ch);
	h = 0xcbf29ce484222325ULL;
	fnv(r->par, PAR);
	fnv(r->ext, EXT);
	fnv(r->hw, HW);
	fnv(fix_y_tmp, 10);
	fnv(&thr_maxvalue_tmp, 2);
	fnv(&ev_last_switch, 2);
	fnv(&frameSum, 1);
	for (i = 0; i < 8; i++) {
		u8 w[4] = { (u8)tmo_args[i], (u8)(tmo_args[i] >> 8), (u8)(tmo_args[i] >> 16), (u8)(tmo_args[i] >> 24) };

		fnv(w, 4);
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
	printf("t41_wdr_fusion_1407: %u cases, %u vendor-undefined skipped, %u mismatches\n", n, skip, bad);
	return bad || n < 1000 ? 1 : 0;
}
