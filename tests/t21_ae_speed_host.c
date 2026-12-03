/* openimp #1104: driver/common/tx_isp_ae_speed.h on the T21 bank layout (tx_isp_ae_speed_apply_t21):
 * boost = _exp_parameter[8] only, flag [7] and the integration-time limit [2] untouched, history = ae_switch_night_mode[0]. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_ae_speed.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)

int main(void)
{
	/* jxf23-t21 day bank (sensor-iq/t21/jxf23.bin 0x110..): ae_switch_night_mode, _exp_parameter, ae_ev_step (Q10) */
	const uint32_t nm0[4] = { 1, 0, 0x5ad2, 0x3a98 };
	const uint32_t exp0[11] = { 4, 0xa, 0xa88, 0x3d49, 0xc00, 4, 6, 1, 2, 0, 2 };
	const uint32_t step0[5] = { 0x78, 0x5a, 4, 0x200, 0x200 };
	uint32_t nm[4], expp[11], step[5], cust[5] = { 0, 0, 0, 0, 0 };
	struct tx_isp_ae_speed_state s;

	memcpy(nm, nm0, sizeof(nm)); memcpy(expp, exp0, sizeof(expp)); memcpy(step, step0, sizeof(step));
	memset(&s, 0, sizeof(s));
	CHECK(tx_isp_ae_speed_apply_t21(step, expp, nm, 10, 0, cust, &s) == 0, "mode 0 writes nothing");
	CHECK(!memcmp(step, step0, sizeof(step)) && !memcmp(expp, exp0, sizeof(expp)) && !memcmp(nm, nm0, sizeof(nm)),
	      "mode 0 keeps the bin words");

	tx_isp_ae_speed_apply_t21(step, expp, nm, 10, 1, cust, &s);
	CHECK(step[0] == 0x133 && step[4] == 0x100 && step[2] == 8 && step[1] == 0x64 && step[3] == 0x66, "mode 1 ae_ev_step (#1155: up knee / up step 0.1)");
	CHECK(expp[8] == 2 && expp[7] == 1 && nm[0] == 1, "mode 1 keeps the boost, history 1");
	CHECK(expp[2] == 0xa88 && !memcmp(expp, exp0, 8 * 4) && !memcmp(nm + 1, nm0 + 1, 3 * 4), "mode 1: IT limit and rest untouched");
	CHECK(tx_isp_ae_speed_apply_t21(step, expp, nm, 10, 1, cust, &s) == 0, "mode 1 again: no write");

	CHECK(tx_isp_ae_speed_apply_t21(step, expp, nm, 10, 2, cust, &s) == 1 && step[0] == 0x100 && expp[8] == 128, "mode 2 set");
	CHECK(expp[7] == 1 && expp[2] == 0xa88, "mode 2: boost flag and IT limit untouched");

	/* stock params refresh to the night bank (switch 0, boost 5, IT limit 0xd2b): new snapshot, set applied again */
	nm[0] = 0; expp[8] = 5; expp[2] = 0xd2b; step[0] = 0x78; step[4] = 0x200; step[2] = 4;
	CHECK(tx_isp_ae_speed_apply_t21(step, expp, nm, 10, 2, cust, &s) == 1 && step[0] == 0x100 && expp[8] == 128 && nm[0] == 1,
	      "re-apply after refresh");
	CHECK(expp[2] == 0xd2b, "IT limit of the refreshed bank kept");
	CHECK(tx_isp_ae_speed_apply_t21(step, expp, nm, 10, 0, cust, &s) == 1, "back to 0 restores");
	CHECK(step[0] == 0x78 && step[4] == 0x200 && step[2] == 4 && expp[8] == 5 && nm[0] == 0 && expp[7] == 1,
	      "restored words = the refreshed bank");
	CHECK(tx_isp_ae_speed_apply_t21(step, expp, nm, 10, 0, cust, &s) == 0, "0 after restore: no write");

	/* custom: history 8 goes to ae_switch_night_mode[0], boost 64 to [8] only */
	cust[3] = 64; cust[4] = 8;
	CHECK(tx_isp_ae_speed_apply_t21(step, expp, nm, 10, 3, cust, &s) == 1 && nm[0] == 8 && expp[8] == 64 && expp[7] == 1 &&
	      step[0] == 0x78, "custom boost + history");
	CHECK(tx_isp_ae_speed_apply_t21(step, expp, nm, 10, 9, cust, &s) == 1 && nm[0] == 0 && expp[8] == 5, "unknown mode = vendor");
	printf("t21_ae_speed_host: %s\n", fails ? "FAIL" : "OK");
	return fails != 0;
}
