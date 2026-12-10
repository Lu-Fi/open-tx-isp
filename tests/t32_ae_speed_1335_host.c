/* openimp #1335: oimp_ae_plus on the T32 / T33 AE bank (driver/t32/tx_isp_t32_aespeed.h).  Same words as the T41
 * test, at the T32 / T33 tisp_ae_tune offsets (u16 everywhere), same common apply code. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_ae_speed.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)
static uint16_t ld16(const uint8_t *b, unsigned o) { uint16_t v; memcpy(&v, b + o, 2); return v; }
static void st16(uint8_t *b, unsigned o, uint16_t v) { memcpy(b + o, &v, 2); }

int main(void)
{
	static uint8_t T[3200], T0[3200];
	void *const p[TX_ISP_AE_SPEED_N] = { T + 2852, T + 2860, T + 2856, T + 1644, T + 1648, NULL };
	const uint8_t sz[TX_ISP_AE_SPEED_N] = { 2, 2, 2, 2, 2, 2 };
	uint32_t cust[5] = { 0x180, 0, 12, 64, 7 };
	struct tx_isp_ae_speed_state s;
	unsigned i;

	for (i = 0; i < sizeof(T); i++)
		T[i] = (uint8_t)(i * 7 + 3);
	st16(T, 2852, 0x9a); st16(T, 2854, 0x33); st16(T, 2856, 4); st16(T, 2858, 0x400); st16(T, 2860, 0x200);
	st16(T, 1644, 2); st16(T, 1648, 1); st16(T, 1736, 12);
	memcpy(T0, T, sizeof(T));
	memset(&s, 0, sizeof(s));
	CHECK(tx_isp_ae_speed_apply_mixed(p, sz, 12, 0, cust, &s) == 0 && !memcmp(T, T0, sizeof(T)), "mode 0 writes nothing");
	tx_isp_ae_speed_apply_mixed(p, sz, 12, 1, cust, &s);
	CHECK(ld16(T, 2852) == 0x133 << 2 && ld16(T, 2860) == 0x100 << 2 && ld16(T, 2856) == 8 << 2, "mode 1: step words in Q12");
	CHECK(ld16(T, 1644) == 2 && ld16(T, 1648) == 1, "mode 1 keeps both boost words");
	for (i = 0; i < sizeof(T); i++)
		if (T[i] != T0[i] && !(i >= 2852 && i < 2854) && !(i >= 2856 && i < 2858) && !(i >= 2860 && i < 2862))
			break;
	CHECK(i == sizeof(T), "mode 1: no other byte written (rise words, Q, tables, history untouched)");
	CHECK(tx_isp_ae_speed_apply_mixed(p, sz, 12, 1, cust, &s) == 0, "mode 1 again: no write");
	tx_isp_ae_speed_apply_mixed(p, sz, 12, 3, cust, &s);
	CHECK(ld16(T, 2852) == 0x180 << 2 && ld16(T, 2860) == 0x200 && ld16(T, 2856) == 12 << 2 && ld16(T, 1644) == 64 &&
	      ld16(T, 1648) == 64, "mode 3 custom (dnk 0 = bin)");
	/* a stock params refresh reloads the bank words (night bin): new snapshot */
	st16(T, 2852, 0x80); st16(T, 1644, 3); st16(T, 1648, 1); st16(T, 2856, 4); st16(T, 2860, 0x200);
	tx_isp_ae_speed_apply_mixed(p, sz, 12, 3, cust, &s);
	CHECK(s.bin[0] == 0x80 && s.bin[3] == 3 && ld16(T, 2852) == 0x180 << 2, "refresh re-snapshot");
	CHECK(tx_isp_ae_speed_apply_mixed(p, sz, 12, 0, cust, &s) == 1 && ld16(T, 2852) == 0x80 && ld16(T, 1644) == 3 &&
	      ld16(T, 1648) == 1 && ld16(T, 2860) == 0x200 && ld16(T, 2856) == 4, "back to 0 restores the refreshed bin");
	/* mode 4 = set 1 words */
	memset(&s, 0, sizeof(s)); memcpy(T, T0, sizeof(T));
	tx_isp_ae_speed_apply_mixed(p, sz, 12, TX_ISP_AE_SPEED_LATCOMP, cust, &s);
	CHECK(ld16(T, 2852) == 0x133 << 2 && ld16(T, 2856) == 8 << 2, "mode 4 = set 1 words");
	printf("t32_ae_speed_1335_host: %s\n", fails ? "FAIL" : "OK");
	return fails != 0;
}
