/* Host test of driver/t40/tx_isp_t40_af_hw.h (openimp #1212): AF statistics set-up from the tuning bank at init,
 * at a day/night switch, at SetAfAttr and SetAfWeight.
 *   ./t            self test (frozen stock results, see below)
 *   ./t cli        oracle mode for tools/ko_emu/oracle_t40_af_hw_1212.py: one case per stdin line
 *                  "op ch inter16 attr76 bank0x54c outer0x54c" (hex), op i/d/a/w/h; prints the register writes, outer
 *                  and the first 16 inter bytes.
 *   cc -O1 -Wall -o t main.c */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../driver/t40/tx_isp_t40_af_hw.h"

static uint32_t wlog[256][2];
static unsigned int wn;

static void wr(uint32_t reg, uint32_t val)
{
	if (wn < 256U) {
		wlog[wn][0] = reg;
		wlog[wn][1] = val;
	}
	wn++;
}

static int unhex(const char *s, uint8_t *out, size_t n)
{
	size_t i;
	unsigned int v;

	for (i = 0; i < n; i++) {
		if (sscanf(s + 2 * i, "%2x", &v) != 1)
			return -1;
		out[i] = (uint8_t)v;
	}
	return 0;
}

static struct t40_af_hw af;
static uint8_t inter[5420], attr[76], bank[0x18ff4];

/* one operation like the stock entry points; the caller sets inter/attr/bank/outer */
static void run_op(char op, unsigned int ch)
{
	unsigned int i;

	wn = 0;
	switch (op) {
	case 'i':
		t40_af_main_init(&af, inter, bank, t40_af_u16(inter, 0), t40_af_u16(inter, 2), ch, wr);
		break;
	case 'd':
		t40_af_dn_refresh(&af, inter, attr, bank, ch, wr);
		break;
	case 'a':
		t40_af_transmit(&af, inter);
		t40_af_set_attr(&af, inter, attr, ch, wr);
		break;
	case 'w':   /* weights = attr bytes repeated (225), the caller's bank copies */
		t40_af_transmit(&af, inter);
		for (i = 0; i < T40_AF_WEIGHT_BYTES; i++) {
			bank[T40_AF_BANK_OFF + T40_AF_WEIGHT_A + i] = attr[i % 76U];
			bank[T40_AF_BANK_OFF + T40_AF_WEIGHT_B + i] = attr[i % 76U];
		}
		t40_af_weight_refresh(&af, inter, bank, ch, wr);
		break;
	case 'h':
		t40_af_transmit(&af, inter);
		t40_af_set_hardware_param(&af, inter, ch, wr);
		break;
	}
}

static int cli(void)
{
	static char line[16384];
	unsigned int i, ch;
	char op;

	while (fgets(line, sizeof(line), stdin)) {
		char *p = line;

		if (sscanf(p, "%c %u", &op, &ch) != 2)
			continue;
		p = strchr(p + 2, ' ') + 1;
		if (unhex(p, inter, 16) || unhex(p + 33, attr, 76) || unhex(p + 33 + 153, bank + T40_AF_BANK_OFF, 0x54c) ||
		    unhex(p + 33 + 153 + 2 * 0x54c + 1, af.outer, 0x54c))
			return 2;
		run_op(op, ch);
		printf("W");
		for (i = 0; i < wn && i < 256U; i++)
			printf(" %x=%x", wlog[i][0], wlog[i][1]);
		printf("\nO ");
		for (i = 0; i < 0x54c; i++)
			printf("%02x", af.outer[i]);
		printf("\nI ");
		for (i = 0; i < 16; i++)
			printf("%02x", inter[i]);
		printf("\n");
		fflush(stdout);
	}
	return 0;
}

static uint32_t fnv(uint32_t h, uint32_t v)
{
	unsigned int i;

	for (i = 0; i < 4; i++) {
		h ^= (v >> (8 * i)) & 0xffU;
		h *= 16777619U;
	}
	return h;
}

/* deterministic case k (xorshift); same generator as the oracle's --freeze */
static uint32_t xs;
static uint32_t rnd(void)
{
	xs ^= xs << 13;
	xs ^= xs >> 17;
	xs ^= xs << 5;
	return xs;
}

static uint32_t case_hash(char op, unsigned int ch, uint32_t seed)
{
	uint32_t h = 2166136261U;
	unsigned int i;

	xs = seed;
	for (i = 0; i < 16; i++)
		inter[i] = (uint8_t)rnd();
	inter[0] = 0x80; inter[1] = 0x07; inter[2] = 0x38; inter[3] = 0x04;   /* 1920x1080 */
	inter[4] = inter[7] = 0;
	inter[5] = (uint8_t)(rnd() & 1U);
	inter[0xe] = (uint8_t)(rnd() & 1U);
	for (i = 0; i < 76; i++)
		attr[i] = (uint8_t)rnd();
	for (i = 0; i < 0x54c; i++)
		bank[T40_AF_BANK_OFF + i] = (uint8_t)rnd();
	/* window: y0 3, rows 15, x0 1, cols 15 (the Eufy bins) */
	bank[T40_AF_BANK_OFF + 0] = 3; bank[T40_AF_BANK_OFF + 1] = 0;
	bank[T40_AF_BANK_OFF + 2] = 15; bank[T40_AF_BANK_OFF + 3] = 0;
	bank[T40_AF_BANK_OFF + 4] = 1; bank[T40_AF_BANK_OFF + 5] = 0;
	bank[T40_AF_BANK_OFF + 6] = 15; bank[T40_AF_BANK_OFF + 7] = 0;
	memset(af.outer, 0, sizeof(af.outer));
	run_op(op, ch);
	for (i = 0; i < wn; i++)
		h = fnv(fnv(h, wlog[i][0]), wlog[i][1]);
	for (i = 0; i < 0x54c; i++)
		h = fnv(h, af.outer[i]);
	for (i = 0; i < 16; i++)
		h = fnv(h, inter[i]);
	return fnv(h, wn);
}

int main(int argc, char **argv)
{
	/* stock tx-isp-t40.ko b311092b in Unicorn (tools/ko_emu/oracle_t40_af_hw_1212.py --freeze), FNV-1a over the
	 * register writes, outer and inter +0..15 */
	static const struct { char op; unsigned int ch; uint32_t seed, hash; } frozen[] = {
#include "frozen.inc"
	};
	unsigned int i, fails = 0;

	if (argc > 1 && !strcmp(argv[1], "cli"))
		return cli();
	if (argc > 1 && !strcmp(argv[1], "freeze")) {   /* print "op ch seed hash" for the oracle to confirm */
		static const char ops[] = "idawh";
		for (i = 0; i < 10; i++) {
			uint32_t seed = 0x1212U + 977U * i;
			printf("%c %u %u %u\n", ops[i % 5], i / 5, seed, case_hash(ops[i % 5], i / 5, seed));
		}
		return 0;
	}
	for (i = 0; i < sizeof(frozen) / sizeof(frozen[0]); i++) {
		uint32_t h = case_hash(frozen[i].op, frozen[i].ch, frozen[i].seed);

		if (h != frozen[i].hash) {
			printf("FAIL: case %c ch%u seed %u hash %08x, stock %08x\n", frozen[i].op, frozen[i].ch, frozen[i].seed,
			       h, frozen[i].hash);
			fails++;
		}
	}
	/* window registers once per refresh: the first write after a dn refresh is 0x1a004 */
	xs = 1;
	case_hash('d', 0, 7);
	if (wn != 51U || wlog[0][0] != 0x1a004U || wlog[13][0] != 0x1a000U)
		printf("FAIL: dn refresh writes %u, first %x\n", wn, wlog[0][0]), fails++;
	printf("t40_af_hw_host: %u frozen cases, %s\n", (unsigned int)(sizeof(frozen) / sizeof(frozen[0])),
	       fails ? "FAIL" : "ok");
	return fails ? 1 : 0;
}
