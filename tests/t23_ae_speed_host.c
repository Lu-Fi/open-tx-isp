/* openimp #1104: driver/common/tx_isp_ae_speed.h - the switchable AE fall speed (default 0 = vendor words untouched) */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_ae_speed.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)

int main(void)
{
	/* sc2336p-t23 day bank: ae_ev_step, _exp_parameter (Q10) */
	const uint32_t step0[5] = { 0x9a, 0x64, 4, 0x400, 0x200 };
	const uint32_t exp0[11] = { 1, 0xa, 1, 0x445c, 0x2000, 4, 6, 2, 2, 0, 2 };
	uint32_t step[5], expp[11], cust[5] = { 0, 0, 0, 0, 0 };
	struct tx_isp_ae_speed_state s;
	uint32_t b4;

	memcpy(step, step0, sizeof(step)); memcpy(expp, exp0, sizeof(expp)); memset(&s, 0, sizeof(s));
	CHECK(tx_isp_ae_speed_apply(step, expp, 10, 0, cust, &s) == 0, "mode 0 writes nothing");
	CHECK(!memcmp(step, step0, sizeof(step)) && !memcmp(expp, exp0, sizeof(expp)), "mode 0 keeps the bin words");

	CHECK(tx_isp_ae_speed_apply(step, expp, 10, 1, cust, &s) == 1, "mode 1 writes");
	CHECK(step[0] == 0x133 && step[4] == 0x100 && step[2] == 8 && step[1] == 0x64 && step[3] == 0x66, "mode 1 ae_ev_step (#1155: up knee 0.1)");
	CHECK(expp[7] == 2 && expp[8] == 2 && expp[2] == 1, "mode 1 keeps the boost, history 1");
	CHECK(tx_isp_ae_speed_apply(step, expp, 10, 1, cust, &s) == 0, "mode 1 again: no write");

	CHECK(tx_isp_ae_speed_apply(step, expp, 10, 2, cust, &s) == 1 && step[0] == 0x100 && expp[7] == 128 && expp[8] == 128,
	      "mode 2 set");
	/* stock params refresh (day/night) reloads the bank: new snapshot, set applied again */
	memcpy(step, step0, sizeof(step)); memcpy(expp, exp0, sizeof(expp)); step[1] = 0x33; expp[2] = 0x693;
	CHECK(tx_isp_ae_speed_apply(step, expp, 10, 2, cust, &s) == 1 && step[0] == 0x100 && step[1] == 0x64, "re-apply after refresh (#1155: set up step)");
	CHECK(expp[2] == 1, "history 1 after refresh");
	CHECK(tx_isp_ae_speed_apply(step, expp, 10, 0, cust, &s) == 1, "back to 0 restores");
	CHECK(step[0] == 0x9a && step[4] == 0x200 && step[2] == 4 && expp[7] == 2 && expp[8] == 2 && step[1] == 0x33 && expp[2] == 0x693,
	      "restored words = the refreshed bank");
	CHECK(tx_isp_ae_speed_apply(step, expp, 10, 0, cust, &s) == 0, "0 after restore: no write");

	/* openimp #1126: set 2 boosts the fall step only (up step keeps the bin boost word) and floors the fall factor at 0.5;
	 * sets 0 / 1 / 3 see the live word and no floor */
	memset(&s, 0, sizeof(s)); memcpy(step, step0, sizeof(step)); memcpy(expp, exp0, sizeof(expp));
	CHECK(tx_isp_ae_speed_up_boost(&s, 2, 3, expp[7]) == 2, "set 2 inactive: live word");
	tx_isp_ae_speed_apply(step, expp, 10, 2, cust, &s);
	CHECK(expp[7] == 128 && tx_isp_ae_speed_up_boost(&s, 2, 3, expp[7]) == 2 && tx_isp_ae_speed_up_boost(&s, 2, 4, expp[8]) == 2,
	      "set 2: up step uses the bin boost");
	CHECK(tx_isp_ae_speed_up_boost(&s, 0, 3, 77) == 77 && tx_isp_ae_speed_up_boost(&s, 3, 3, 77) == 77,
	      "sets 0/3: live boost word");
	/* review 2 S2 (#1155): sets 1 / 2 / 4 take min(bin boost, 2) on the rise (sc2336 bin boost 30 -> 2) */
	b4 = s.bin[4];
	s.bin[4] = 30;
	CHECK(tx_isp_ae_speed_up_boost(&s, 1, 4, 30) == 2 && tx_isp_ae_speed_up_boost(&s, 2, 4, 128) == 2 &&
	      tx_isp_ae_speed_up_boost(&s, 4, 4, 30) == 2 && tx_isp_ae_speed_up_boost(&s, 1, 3, 77) == 2,
	      "sets 1/2/4: rise boost min(bin, 2)");
	s.bin[4] = 1;
	CHECK(tx_isp_ae_speed_up_boost(&s, 1, 4, 1) == 1, "set 1: bin boost 1 kept");
	s.bin[4] = 0xffffffffU;
	CHECK(tx_isp_ae_speed_up_boost(&s, 1, 4, 5) == 0xffffffffU, "set 1: bin boost <= 0 kept (stock skips the boost)");
	CHECK(tx_isp_ae_speed_up_boost_set2(&s, 1, 4, 5) == 5 && tx_isp_ae_speed_up_boost_set2(&s, 2, 4, 5) == 0xffffffffU,
	      "T40 variant: set 2 only, bin word");
	s.bin[4] = b4;
	CHECK(tx_isp_ae_speed_fall_floor(2, 1ULL << 20) == 1ULL << 19 && tx_isp_ae_speed_fall_floor(0, 1ULL << 20) == 0 &&
	      tx_isp_ae_speed_fall_floor(1, 1ULL << 20) == 1ULL << 19 && tx_isp_ae_speed_fall_floor(3, 1ULL << 20) == 0,
	      "fall floor sets 1 / 2 (#1155)");
	CHECK(tx_isp_ae_speed_rise_cap(1, 1ULL << 20) == 3ULL << 19 && tx_isp_ae_speed_rise_cap(2, 1ULL << 20) == 3ULL << 19 &&
	      tx_isp_ae_speed_rise_cap(0, 1ULL << 20) == 0 && tx_isp_ae_speed_rise_cap(3, 1ULL << 20) == 0 &&
	      tx_isp_ae_speed_rise_cap(7, 1ULL << 20) == 0, "rise cap 1.5 sets 1 / 2 only (#1155)");
	tx_isp_ae_speed_apply(step, expp, 10, 0, cust, &s);
	CHECK(!memcmp(step, step0, sizeof(step)) && !memcmp(expp, exp0, sizeof(expp)), "set 2 -> 0 restores");

	/* custom, 0 = keep; Q16 bank (stock .data defaults) scales the Q10 values */
	cust[0] = 0x200;
	CHECK(tx_isp_ae_speed_apply(step, expp, 16, 3, cust, &s) == 1 && step[0] == 0x200 << 6 && step[4] == 0x200 && step[2] == 4,
	      "custom dn only, Q16");
	CHECK(step[3] == 0x400 && step[1] == 0x64, "custom keeps the bin up knee / up step (#1155)");
	CHECK(tx_isp_ae_speed_apply(step, expp, 10, 7, cust, &s) == 1 && step[0] == 0x9a, "unknown mode = vendor");
	printf("t23_ae_speed_host: %s\n", fails ? "FAIL" : "OK");
	return fails != 0;
}
