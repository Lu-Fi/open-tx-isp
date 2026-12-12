/*
 * openimp #1268: t41_tmo_select_kernels (stock tisp_tmo_fpga kernel selection, tx-isp-t41.ko 4bf4e6fb) on fixed
 * LCG inputs.  The expected checksum was taken from this implementation after it matched the stock code in
 * Unicorn (tools/ko_emu/oracle_t41_tmo_select_1268.py, 1000 cases, 0 mismatches); it freezes the result.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "tx_isp_t41_tmo_map.h"

#ifndef EXPECT_SUM
#define EXPECT_SUM 0x305a1211U
#endif

static unsigned int seed = 12345;
static unsigned int lcg(void) { seed = seed * 1103515245U + 12345U; return seed >> 8; }
static unsigned char p[T41_TMO_PARAM_BYTES], q[T41_TMO_PARAM_BYTES];
static unsigned int sums[T41_TMO_SAMPLES], counts[T41_TMO_SAMPLES];

static void tables(void)
{
	static const unsigned char t1[3] = { 20, 50, 80 }, t2[3] = { 5, 30, 60 }, tb[3] = { 2, 5, 8 }, tl[3] = { 40, 120, 200 };
	static const unsigned short tx[8] = { 10, 40, 90, 160, 300, 600, 1200, 3000 };
	unsigned int i;

	memcpy(p + 0x1717, t1, 3); memcpy(p + 0x171a, t2, 3); memcpy(p + 0x1723, tb, 3); memcpy(p + 0x1733, tl, 3);
	for (i = 0; i < 8; ++i) {
		p[0x1508 + 2 * i] = tx[i] & 0xff;
		p[0x1509 + 2 * i] = tx[i] >> 8;
	}
}

int main(void)
{
	unsigned int i, sum = 0;

	for (i = 0; i < sizeof(p); ++i)
		p[i] = lcg();
	tables();
	for (i = 0; i < T41_TMO_SAMPLES; ++i) {
		counts[i] = lcg() % 4096;
		sums[i] = lcg() % 65536;
	}
	p[0x1739] = 2;
	t41_tmo_select_kernels(p, 6, sums, counts);
	for (i = 0; i < 2 * T41_TMO_TILES; ++i)
		sum = sum * 31 + p[0x230 + i];
	/* border copy: row 0 = row 1, col 24 = col 23 */
	for (i = 0; i < T41_TMO_COLS; ++i)
		assert(p[0x230 + i] == p[0x230 + 25 + i] && p[0x3a7 + i] == p[0x3a7 + 25 + i]);
	for (i = 0; i < T41_TMO_ROWS; ++i)
		assert(p[0x230 + 25 * i + 24] == p[0x230 + 25 * i + 23]);
	fprintf(stderr, "t41_tmo_select_1268_host: mode 2 checksum %#x\n", sum);
	assert(sum == EXPECT_SUM);
	memcpy(q, p, sizeof(p));
	q[0x1739] = 0;
	t41_tmo_select_kernels(q, 6, sums, counts);
	q[0x1739] = 2;
	assert(!memcmp(p, q, sizeof(p)));	/* mode 0 leaves the tables */
	p[0x1739] = 1;
	t41_tmo_select_kernels(p, 6, sums, counts);
	for (i = 0; i < T41_TMO_TILES; ++i)
		assert(p[0x230 + i] == p[0x173b] && p[0x3a7 + i] == p[0x173a]);
	printf("t41_tmo_select_1268_host: ok\n");
	return 0;
}
