/* openimp #1231: ae_speed=4 on the SoCs without the T31 latency-compensated law (#1158).
 * - common law (T21 / T23 / T40 / T41): set 4 writes exactly the set-1 words and has the same clamp / guard class;
 * - Apical law (T10 / T20 / T30): 4 is not a set, the step stays the vendor step (as 0);
 * - every ae_speed parameter text names what 4 does on that SoC. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_ae_speed.h"
#include "../driver/common/tx_isp_ae_speed_apical.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t seed = 0x1231;
static uint32_t rnd(void) { seed = seed * 1103515245u + 12345u; return seed >> 8; }

static void text_check(const char *file, const char *must)
{
	static char buf[1 << 23];
	FILE *f = fopen(file, "r");
	size_t n;
	char *p, *e;

	CHECK(f != NULL, "open %s", file);
	if (!f)
		return;
	n = fread(buf, 1, sizeof(buf) - 1, f);
	fclose(f);
	buf[n] = 0;
	p = strstr(buf, "MODULE_PARM_DESC(ae_speed,");
	CHECK(p != NULL, "%s: no ae_speed text", file);
	if (!p)
		return;
	e = strchr(p, '\n');
	if (e)
		*e = 0;
	CHECK(strstr(p, must) != NULL, "%s: ae_speed text lacks \"%s\"", file, must);
}

int main(void)
{
	int it, i, mode;

	/* common law: set 4 == set 1, plain and T21 layout, several AePointPos */
	for (it = 0; it < 2000; it++) {
		uint32_t s1[5], e1[11], n1[1], s4[5], e4[11], n4[1], q = 1 + (rnd() % 16);
		struct tx_isp_ae_speed_state a, b;
		const uint32_t cust[5] = { 0, 0, 0, 0, 0 };

		for (i = 0; i < 5; i++)
			s1[i] = s4[i] = rnd() & 0xffff;
		for (i = 0; i < 11; i++)
			e1[i] = e4[i] = rnd() & 0xff;
		n1[0] = n4[0] = rnd() & 0xf;
		memset(&a, 0, sizeof(a));
		memset(&b, 0, sizeof(b));
		if (it & 1) {
			tx_isp_ae_speed_apply_t21(s1, e1, n1, q, 1, cust, &a);
			tx_isp_ae_speed_apply_t21(s4, e4, n4, q, 4, cust, &b);
		} else {
			tx_isp_ae_speed_apply(s1, e1, q, 1, cust, &a);
			tx_isp_ae_speed_apply(s4, e4, q, 4, cust, &b);
		}
		CHECK(!memcmp(s1, s4, sizeof(s1)) && !memcmp(e1, e4, sizeof(e1)) && n1[0] == n4[0] &&
		      !memcmp(&a, &b, sizeof(a)), "set 4 words != set 1 words (it %d)", it);
		/* back to 0 restores the bin in both */
		tx_isp_ae_speed_apply(s4, e4, q, 0, cust, &b);
		CHECK(!b.active, "set 4 -> 0 did not restore");
	}
	CHECK(tx_isp_ae_speed_limited(4) == tx_isp_ae_speed_limited(1), "clamp class 4 != 1");
	CHECK(tx_isp_ae_speed_fall_floor(4, 1 << 20) == tx_isp_ae_speed_fall_floor(1, 1 << 20), "fall floor 4 != 1");
	CHECK(tx_isp_ae_speed_rise_cap(4, 1 << 20) == tx_isp_ae_speed_rise_cap(1, 1 << 20), "rise cap 4 != 1");
	/* values above 4 / below 0 = vendor */
	for (mode = -2; mode <= 7; mode += 9) {
		uint32_t st[5] = { 1, 2, 3, 4, 5 }, ex[11] = { 0 };
		struct tx_isp_ae_speed_state z;
		const uint32_t cust[5] = { 0, 0, 0, 0, 0 };

		memset(&z, 0, sizeof(z));
		CHECK(tx_isp_ae_speed_apply(st, ex, 8, mode, cust, &z) == 0 && st[0] == 1 && !z.active,
		      "mode %d not vendor", mode);
	}

	/* Apical law: 4 = vendor step */
	for (it = 0; it < 500; it++) {
		uint32_t h[256];
		struct tx_isp_ae_apical st;
		int32_t step = -(int32_t)(rnd() & 0xffff);

		for (i = 0; i < 256; i++)
			h[i] = rnd() & 0xff;
		memset(&st, 0, sizeof(st));
		CHECK(tx_isp_ae_apical_step(4, rnd() & 0xfff, rnd() & 0xffff, step, h, 64000, 16, &st) == step,
		      "apical 4 changed the step");
	}

	text_check("../driver/t21/tx_isp_t21_recovered.c", "4 = runs as 1");
	text_check("../driver/t23/tx_isp_t23_ae_oem_glue.inc", "4 = runs as 1");
	text_check("../driver/t40/tx_isp_t40_recovered.c", "4 = stock law, a large light change");
	text_check("../driver/t41/tx_isp_t41_recovered.c", "4 = runs as 1");
	text_check("../driver/t31/tx_isp_tuning.c", "4 = latency-compensated");
	text_check("../driver/t20/tx_isp_t20_firmware.c", "(also 4) = 0");
	text_check("../driver/t30/tx_isp_t30_awb_x.c", "(also 4) = 0");

	printf("ae_speed_set4_1231_host: %s (%d fails)\n", fails ? "FAIL" : "PASS", fails);
	return fails != 0;
}
