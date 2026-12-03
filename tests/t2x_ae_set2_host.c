/*
 * openimp #1157: ae_speed set 2 on the lifted T21 / T23 AE law (driver/common/tx_isp_ae_speed.h
 * tx_isp_ae_speed_tune_split / tx_isp_ae_speed_fall_floor_hl).
 * The lifted stock tisp_ae_tune of tx_isp_t23_ae_oem.inc (extracted by t2x_ae_set2_host.sh) runs in a thread whose
 * stack and data sit below 4 GiB (the lifted code keeps addresses in uint32_t).  Checks:
 *  - sets 0 / 1 / 3 and an inactive set 2: the split is one stock call, bit-identical (off = vendor);
 *  - set 2: step_dn = the stock result with the set boost, step_up = the stock result with the bin boost (T31 #1126
 *    semantics), the stock call is skipped for a bin boost <= 0;
 *  - stock tisp_ae_tune updates step_dn from (ratio A, step_dn) and step_up from (ratio B, step_up) only, so the split
 *    equals two independent stock steps;
 *  - fall floor: set 2 raises a factor below 0.5 to 0.5, every other set and every factor >= 0.5 is untouched.
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/mman.h>

#define noinline __attribute__((noinline))
#define __aligned(x) __attribute__((aligned(x)))
#define LIFT_XLATE(va) ((uint32_t)(va))
#include LIFTED_INC
#include "../driver/common/tx_isp_ae_speed.h"

static int fails;
static unsigned long n_cases;
#define CHECK(c, ...) do { if (!(c)) { if (fails++ < 10) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } } while (0)

static uint32_t *mem;	/* below 4 GiB: [0..1] ratios, [4] dn, [5] up, [8..15] csp area */
#define A(i) ((uint32_t)(uintptr_t)&mem[i])

static uint64_t rng = 0x1157;
static uint32_t rnd(void)
{
	rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
	return (uint32_t)rng;
}

static void tune_once(uint32_t q, uint32_t ra, uint32_t rb, uint32_t dn, uint32_t up, uint32_t boost,
		      uint32_t *odn, uint32_t *oup)
{
	mem[0] = ra; mem[1] = rb; mem[4] = dn; mem[5] = up; mem[8 + 4] = q; mem[8 + 5] = 1U << q;
	if ((int32_t)boost > 0)
		LA_tisp_ae_tune(A(0), A(4), A(5), boost, A(8));
	*odn = mem[4]; *oup = mem[5];
}

static void *run(void *arg)
{
	struct tx_isp_ae_speed_state s;
	unsigned long i;
	int mode, word;

	(void)arg;
	for (i = 0; i < 200000; i++) {
		uint32_t q = 10 + rnd() % 3, one = 1U << q;
		uint32_t ra = rnd() % (one + 1), rb = rnd() % (one + 1), dn = rnd() % one, up = rnd() % one;
		uint32_t bset = rnd() % 4 ? 128 : rnd() % 300, bbin = rnd() % 5 ? rnd() % 40 : 0;
		uint32_t d1, u1, d2, u2, rdn, rup, x, y, ubin;

		memset(&s, 0, sizeof(s));
		word = 3 + (int)(rnd() & 1);
		s.bin[word] = bbin;
		s.active = (int)(rnd() % 4 != 0);
		mode = (int)(rnd() % 5);
		/* independence of the two stock steps */
		tune_once(q, ra, rb, dn, up, bset, &d1, &u1);
		tune_once(q, ra, rb, dn, rnd() % one, bset, &d2, &u2);
		CHECK(d1 == d2, "stock step_dn depends on step_up (q %u)", q);
		tune_once(q, ra, rb, rnd() % one, up, bset, &d2, &u2);
		CHECK(u1 == u2, "stock step_up depends on step_dn (q %u)", q);
		/* the split */
		mem[0] = ra; mem[1] = rb; mem[4] = dn; mem[5] = up; mem[8 + 4] = q; mem[8 + 5] = one;
		tx_isp_ae_speed_tune_split(LA_tisp_ae_tune, &s, mode, word, A(0), A(4), A(5), bset, A(8));
		x = mem[4]; y = mem[5];
		/* review 2 S2 (#1155): sets 1 / 2 / 4 take min(bin boost, 2) on the rise step */
		ubin = (int32_t)bbin > 2 ? 2 : bbin;
		if (tx_isp_ae_speed_limited(mode) && s.active && ubin != bset) {
			tune_once(q, ra, rb, dn, up, bset, &rdn, &rup);
			tune_once(q, ra, rb, dn, up, ubin, &d2, &rup);
			if ((int32_t)ubin <= 0)
				rup = up;
			CHECK(x == rdn && y == rup, "set %d: dn %u/%u up %u/%u (bset %u bbin %u)", mode, x, rdn, y, rup, bset, bbin);
		} else {
			tune_once(q, ra, rb, dn, up, bset, &rdn, &rup);
			CHECK(x == rdn && y == rup, "mode %d active %d: not the stock call", mode, s.active);
		}
		n_cases++;
	}
	/* fall floor + rise cap (#1155) */
	for (i = 0; i < 200000; i++) {
		uint32_t qm = 10 + rnd() % 3, hi, lo, h0, l0;
		uint64_t base = 1ULL << (2 * qm), f = ((uint64_t)rnd() << 16 | (rnd() & 0xffff)) % (base * 2), g;

		mode = (int)(rnd() % 5);
		h0 = hi = (uint32_t)(f >> 32); l0 = lo = (uint32_t)f;
		tx_isp_ae_speed_fall_floor_hl(mode, qm, &hi, &lo);
		g = ((uint64_t)hi << 32) | lo;
		if (tx_isp_ae_speed_limited(mode))	/* #1155: sets 1 / 2 keep the factor in 0.5..1.5 */
			CHECK(g == (f < base / 2 ? base / 2 : f > base + base / 2 ? base + base / 2 : f), "clamp set %d", mode);
		else
			CHECK(hi == h0 && lo == l0, "floor mode %d touched the factor", mode);
		n_cases++;
	}
	return NULL;
}

int main(void)
{
	size_t stk = 1 << 20;
	void *lo = mmap(NULL, stk + 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	pthread_attr_t at;
	pthread_t th;

	if (lo == MAP_FAILED || (uintptr_t)lo + stk + 4096 > 0xffffffffULL) {
		printf("SKIP: no memory below 4 GiB\n");
		return 0;
	}
	mem = (uint32_t *)lo;
	pthread_attr_init(&at);
	pthread_attr_setstack(&at, (char *)lo + 4096, stk);
	if (pthread_create(&th, &at, run, NULL)) {
		printf("FAIL: thread\n");
		return 1;
	}
	pthread_join(th, NULL);
	printf("%s: %lu cases, %d failures (T23 lifted tisp_ae_tune, set-2 split + fall floor)\n",
	       fails ? "FAIL" : "PASS", n_cases, fails);
	return fails != 0;
}
