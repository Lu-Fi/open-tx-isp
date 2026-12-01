/* SPDX-License-Identifier: GPL-2.0 */
/*
 * t41_wso_oracle_host: driver/t41/tx_isp_t41_wdr_softout.h against the stock T41
 * tisp_wdr_softout_reg_refresh (openimp #1109).  The expected write count and hash per case come from
 * tools/gen_t41_wso_oracle.py, which ran the stock libt41-firmware 1.2.5 function offline in unicorn
 * on the same xorshift32 inputs (half of them with sorted knots, fusion 1/0/2, some with shadow RAM busy).
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/t41/tx_isp_t41_wdr_softout.h"
#include "t41_wso_oracle_expected.h"

#define PAR 2048
#define HW 1040

static uint64_t h;
static unsigned int nw, busy_reg, busy_msgs;

static void fnv(const void *p, size_t n)
{
	const uint8_t *b = p;

	while (n--) {
		h ^= *b++;
		h *= 0x100000001b3ULL;
	}
}

static uint32_t rd(uint32_t reg) { return reg == T41_WSO_BUSY ? busy_reg : 0; }
static void wr(uint32_t reg, uint32_t val)
{
	uint8_t b[8] = { reg, reg >> 8, reg >> 16, reg >> 24, val, val >> 8, val >> 16, val >> 24 };

	fnv(b, 8);
	nw++;
}
/* the driver's tisp_wdr_log2 (signed compare like stock 0x34c78) */
static int32_t lg2(uint32_t a0)
{
	uint32_t result = 1, threshold = 2;

	while ((int32_t)threshold < (int32_t)a0 && result < 15) {
		threshold <<= 1;
		++result;
	}
	return result;
}
static void busy(void) { busy_msgs++; }

static uint32_t xs(uint32_t s)
{
	s ^= s << 13;
	s ^= s >> 17;
	s ^= s << 5;
	return s;
}

int main(void)
{
	static const struct t41_wso_io io = { rd, wr, lg2, busy };
	unsigned int k, i, fail = 0;

	for (k = 0; k < sizeof(t41_wso_cases) / sizeof(t41_wso_cases[0]); k++) {
		const struct t41_wso_case *c = &t41_wso_cases[k];
		static uint8_t buf[PAR + HW];
		uint8_t *par = buf, *hw = buf + PAR, f8;
		uint32_t s = c->seed, fusion = 0x55, lce = 0;

		for (i = 0; i < sizeof(buf); i++) {
			s = xs(s);
			buf[i] = s & 0xff;
		}
		par[1827] = c->fusion;
		if (c->seed & 1)
			for (i = 0; i < 5; i++) {
				uint32_t v = 100 * i + (hw[754 + 2 * i] & 63);

				hw[754 + 2 * i] = v & 0xff;
				hw[755 + 2 * i] = v >> 8;
			}
		if (c->seed & 2)
			for (i = 0; i < 27; i++) {
				hw[700 + 2 * i] &= 15;
				hw[701 + 2 * i] = 0;
			}
		h = 0xcbf29ce484222325ULL;
		nw = 0;
		busy_reg = c->busy;
		if (t41_wdr_softout_refresh(par, hw, &fusion, &lce, &io) != 0)
			fail++;
		fnv(&lce, 4);
		f8 = fusion & 0xff;
		fnv(&f8, 1);
		fnv(hw, HW);
		if (nw != c->writes || h != c->hash) {
			printf("t41_wso_oracle_host: case %u (seed %#x fusion %u busy %u): writes %u/%u hash %016llx/%016llx\n",
			       k, c->seed, c->fusion, c->busy, nw, c->writes, (unsigned long long)h, c->hash);
			fail++;
		}
	}
	printf("t41_wso_oracle_host: %s (%u cases)\n", fail ? "FAIL" : "ok", k);
	return fail != 0;
}
