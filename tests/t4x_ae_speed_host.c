/* openimp #1104: driver/common/tx_isp_ae_speed.h tx_isp_ae_speed_apply_mixed on the T40 parsed bank (u16 spd[] /
 * mp48[]) and the T41 tisp bank (u16 step words +0x75c/+0x760/+0x764, u32 boost +0x664/+0x668, no history word). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_ae_speed.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)

static uint16_t ld16(const uint8_t *b, unsigned o) { uint16_t v; memcpy(&v, b + o, 2); return v; }
static uint32_t ld32(const uint8_t *b, unsigned o) { uint32_t v; memcpy(&v, b + o, 4); return v; }
static void st16(uint8_t *b, unsigned o, uint16_t v) { memcpy(b + o, &v, 2); }
static void st32(uint8_t *b, unsigned o, uint32_t v) { memcpy(b + o, &v, 4); }

static int t40(void)
{
	/* sc830ai-t40 day bank: spd 0x9a/0x33/4/0x400/0x200, mp48[2] history 1, [7]/[8] boost 2 */
	uint16_t spd[5] = { 0x9a, 0x33, 4, 0x400, 0x200 }, mp48[11] = { 0, 3, 1, 0, 0, 0, 0, 2, 2, 0, 5 };
	const uint16_t spd0[5] = { 0x9a, 0x33, 4, 0x400, 0x200 }, mp0[11] = { 0, 3, 1, 0, 0, 0, 0, 2, 2, 0, 5 };
	void *const p[TX_ISP_AE_SPEED_N] = { &spd[0], &spd[4], &spd[2], &mp48[7], &mp48[8], &mp48[2] };
	const uint8_t sz[TX_ISP_AE_SPEED_N] = { 2, 2, 2, 2, 2, 2 };
	uint32_t cust[5] = { 0 };
	struct tx_isp_ae_speed_state s;

	memset(&s, 0, sizeof(s));
	CHECK(tx_isp_ae_speed_apply_mixed(p, sz, 10, 0, cust, &s) == 0 && !memcmp(spd, spd0, sizeof(spd)) &&
	      !memcmp(mp48, mp0, sizeof(mp48)), "t40 mode 0 writes nothing");
	tx_isp_ae_speed_apply_mixed(p, sz, 10, 2, cust, &s);
	CHECK(spd[0] == 0x100 && spd[4] == 0x100 && spd[2] == 8 && mp48[7] == 128 && mp48[8] == 128 && mp48[2] == 1,
	      "t40 mode 2 words");
	CHECK(spd[1] == 0x33 && spd[3] == 0x400 && mp48[10] == 5 && mp48[1] == 3, "t40 mode 2: rise words, rest untouched");
	/* the driver re-parses the bank every pass: the bin words come back, the set is applied again */
	memcpy(spd, spd0, sizeof(spd)); memcpy(mp48, mp0, sizeof(mp48));
	CHECK(tx_isp_ae_speed_apply_mixed(p, sz, 10, 2, cust, &s) == 1 && spd[0] == 0x100 && mp48[7] == 128, "t40 re-parse");
	CHECK(s.bin[0] == 0x9a && s.bin[3] == 2, "t40 snapshot = bin");
	CHECK(tx_isp_ae_speed_apply_mixed(p, sz, 10, 0, cust, &s) == 1 && !memcmp(spd, spd0, sizeof(spd)) &&
	      !memcmp(mp48, mp0, sizeof(mp48)) && !s.active, "t40 back to 0 restores");
	return 0;
}

static int t41(void)
{
	static uint8_t bank[0x800], bank0[0x800];
	void *const p[TX_ISP_AE_SPEED_N] = { bank + 0x75c, bank + 0x764, bank + 0x760, bank + 0x664, bank + 0x668, NULL };
	const uint8_t sz[TX_ISP_AE_SPEED_N] = { 2, 2, 2, 4, 4, 4 };
	uint32_t cust[5] = { 0x180, 0, 12, 64, 7 };
	struct tx_isp_ae_speed_state s;
	unsigned i;

	for (i = 0; i < sizeof(bank); i++)
		bank[i] = (uint8_t)(i * 7 + 3);
	st16(bank, 0x75c, 0x9a); st16(bank, 0x75e, 0x33); st16(bank, 0x760, 4); st16(bank, 0x762, 0x400);
	st16(bank, 0x764, 0x200); st32(bank, 0x664, 2); st32(bank, 0x668, 1); st32(bank, 0x6c0, 12);
	memcpy(bank0, bank, sizeof(bank));
	memset(&s, 0, sizeof(s));
	CHECK(tx_isp_ae_speed_apply_mixed(p, sz, 12, 0, cust, &s) == 0 && !memcmp(bank, bank0, sizeof(bank)), "t41 mode 0");
	tx_isp_ae_speed_apply_mixed(p, sz, 12, 1, cust, &s);
	CHECK(ld16(bank, 0x75c) == 0x133 << 2 && ld16(bank, 0x764) == 0x100 << 2 && ld16(bank, 0x760) == 8 << 2,
	      "t41 mode 1: step words scaled to Q12");
	CHECK(ld32(bank, 0x664) == 2 && ld32(bank, 0x668) == 1, "t41 mode 1 keeps both boost words");
	for (i = 0; i < sizeof(bank); i++)
		if (bank[i] != bank0[i] && !(i >= 0x75c && i < 0x75e) && !(i >= 0x760 && i < 0x762) && !(i >= 0x764 && i < 0x766))
			break;
	CHECK(i == sizeof(bank), "t41 mode 1: no other byte written (no history word)");
	CHECK(tx_isp_ae_speed_apply_mixed(p, sz, 12, 1, cust, &s) == 0, "t41 mode 1 again: no write");
	tx_isp_ae_speed_apply_mixed(p, sz, 12, 3, cust, &s);
	CHECK(ld16(bank, 0x75c) == 0x180 << 2 && ld16(bank, 0x764) == 0x200 && ld16(bank, 0x760) == 12 << 2 &&
	      ld32(bank, 0x664) == 64 && ld32(bank, 0x668) == 64, "t41 mode 3 custom (dnk 0 = bin)");
	/* stock params refresh reloads the whole bank (night bin: fall 0x80, boost 3): new snapshot */
	st16(bank, 0x75c, 0x80); st32(bank, 0x664, 3); st32(bank, 0x668, 1); st16(bank, 0x760, 4); st16(bank, 0x764, 0x200);
	tx_isp_ae_speed_apply_mixed(p, sz, 12, 3, cust, &s);
	CHECK(s.bin[0] == 0x80 && s.bin[3] == 3 && ld16(bank, 0x75c) == 0x180 << 2, "t41 refresh re-snapshot");
	CHECK(tx_isp_ae_speed_apply_mixed(p, sz, 12, 0, cust, &s) == 1 && ld16(bank, 0x75c) == 0x80 &&
	      ld32(bank, 0x664) == 3 && ld32(bank, 0x668) == 1 && ld16(bank, 0x764) == 0x200 && ld16(bank, 0x760) == 4,
	      "t41 back to 0 restores the refreshed bin");
	return 0;
}

int main(void)
{
	t40();
	t41();
	printf("t4x_ae_speed_host: %s\n", fails ? "FAIL" : "OK");
	return fails != 0;
}
