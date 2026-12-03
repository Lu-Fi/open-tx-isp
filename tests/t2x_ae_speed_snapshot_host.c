/*
 * openimp #1160: ae_speed bin snapshot per word + reload hook + mode-3 clamp (driver/common/tx_isp_ae_speed.h).
 * Off = vendor: ae_speed back to 0 must restore the bin words after a partial writer (tuning tool) and after a
 * day/night reload an AE run falls into; mode 3 must not take words that let the fall factor wrap.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_ae_speed.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)

/* sc2336-t31 day bank (vendor-sdk/sensor-iq/t31/sc2336.bin file 0x198 / 0x1c4) and a night bank that differs */
static const uint32_t day_step[5] = { 0x9a, 0x33, 4, 0x400, 0x200 };
static const uint32_t day_exp[11] = { 1, 0xa, 0xd2a, 0x1e2ab, 0x1000, 4, 6, 1, 0x1e, 0, 2 };
static const uint32_t ngt_step[5] = { 0x80, 0x33, 6, 0x400, 0x180 };
static const uint32_t ngt_exp[11] = { 1, 0xa, 0x8, 0x1e2ab, 0x1000, 4, 6, 3, 0x1e, 0, 2 };

static int bank_is(const uint32_t *step, const uint32_t *expp, const uint32_t *s0, const uint32_t *e0)
{
	return !memcmp(step, s0, 20) && !memcmp(expp, e0, 44);
}

int main(void)
{
	uint32_t step[5], expp[11], cust[5] = { 0, 0, 0, 0, 0 };
	struct tx_isp_ae_speed_state s;
	uint32_t want_step[5];

	/* 1. tuning tool: reads ae_ev_step while set 1 is active, changes dn, writes the array back */
	memcpy(step, day_step, 20); memcpy(expp, day_exp, 44); memset(&s, 0, sizeof(s));
	CHECK(tx_isp_ae_speed_apply(step, expp, 10, 1, cust, &s) == 1, "set 1 writes");
	step[0] = 0x111;			/* the tool's word; dnk / min written back with our set values */
	tx_isp_ae_speed_apply(step, expp, 10, 1, cust, &s);
	CHECK(step[0] == 0x133, "set 1 re-applied over the tool word");
	tx_isp_ae_speed_apply(step, expp, 10, 0, cust, &s);
	memcpy(want_step, day_step, 20); want_step[0] = 0x111;
	CHECK(bank_is(step, expp, want_step, day_exp), "partial writer: ae_speed 0 restores the bin (+ the tool word)");
	CHECK(!s.active, "inactive after 0");

	/* 2. day -> night reload in two copies, one AE run between them */
	memcpy(step, day_step, 20); memcpy(expp, day_exp, 44); memset(&s, 0, sizeof(s));
	tx_isp_ae_speed_apply(step, expp, 10, 2, cust, &s);
	memcpy(step, ngt_step, 20);		/* first copy */
	tx_isp_ae_speed_apply(step, expp, 10, 2, cust, &s);
	memcpy(expp, ngt_exp, 44);		/* second copy */
	tx_isp_ae_speed_apply(step, expp, 10, 2, cust, &s);
	tx_isp_ae_speed_apply(step, expp, 10, 0, cust, &s);
	CHECK(bank_is(step, expp, ngt_step, ngt_exp), "split reload: ae_speed 0 restores the night bin");

	/* 3. a reloaded word equal to the set value: only the reload hook can see it */
	memcpy(step, day_step, 20); memcpy(expp, day_exp, 44); memset(&s, 0, sizeof(s));
	tx_isp_ae_speed_apply(step, expp, 10, 1, cust, &s);
	memcpy(want_step, ngt_step, 20); want_step[2] = 8;	/* night bin min step = set-1 min step */
	memcpy(step, want_step, 20); memcpy(expp, ngt_exp, 44);
	tx_isp_ae_speed_bank_loaded(&s);
	tx_isp_ae_speed_apply(step, expp, 10, 1, cust, &s);
	CHECK(!s.reload, "reload flag consumed");
	tx_isp_ae_speed_apply(step, expp, 10, 0, cust, &s);
	CHECK(bank_is(step, expp, want_step, ngt_exp), "reload hook: coinciding word restored to the new bin");

	/* 4. without the hook that word keeps the old bin value (documented limit of the per-word rule) */
	memcpy(step, day_step, 20); memcpy(expp, day_exp, 44); memset(&s, 0, sizeof(s));
	tx_isp_ae_speed_apply(step, expp, 10, 1, cust, &s);
	memcpy(step, want_step, 20); memcpy(expp, ngt_exp, 44);
	tx_isp_ae_speed_apply(step, expp, 10, 1, cust, &s);
	tx_isp_ae_speed_apply(step, expp, 10, 0, cust, &s);
	CHECK(step[2] == 4 && step[0] == 0x80 && expp[2] == 8, "no hook: per-word snapshot");

	/* 5. mode 3 clamp */
	memcpy(step, day_step, 20); memcpy(expp, day_exp, 44); memset(&s, 0, sizeof(s));
	cust[0] = 0x500; cust[1] = 0x300; cust[2] = 0x400; cust[3] = 500; cust[4] = 40;
	tx_isp_ae_speed_apply(step, expp, 10, 3, cust, &s);
	CHECK(step[0] == 0x3ff && step[4] == 0x200 && step[2] == 0x100 && expp[7] == 128 && expp[8] == 128 && expp[2] == 15,
	      "mode 3 clamped");
	tx_isp_ae_speed_apply(step, expp, 12, 3, cust, &s);
	CHECK(step[0] == 0x3ff << 2, "mode 3 clamp before the Q scaling");
	cust[0] = 0x200; cust[1] = 0; cust[2] = 0; cust[3] = 0; cust[4] = 0;
	tx_isp_ae_speed_apply(step, expp, 10, 3, cust, &s);
	CHECK(step[0] == 0x200 && step[4] == 0x200 && step[2] == 4 && expp[7] == 1 && expp[8] == 0x1e && expp[2] == 0xd2a,
	      "mode 3 in range unchanged, 0 = bin");
	tx_isp_ae_speed_apply(step, expp, 10, 0, cust, &s);
	CHECK(bank_is(step, expp, day_step, day_exp), "mode 3 -> 0 restores");

	/* 6. off = vendor: mode 0 from the start never writes, also with the reload flag */
	memcpy(step, day_step, 20); memcpy(expp, day_exp, 44); memset(&s, 0, sizeof(s));
	tx_isp_ae_speed_bank_loaded(&s);
	CHECK(tx_isp_ae_speed_apply(step, expp, 10, 0, cust, &s) == 0 && bank_is(step, expp, day_step, day_exp),
	      "mode 0: no write");

	printf("%s: ae_speed snapshot / reload / clamp, %d failures\n", fails ? "FAIL" : "PASS", fails);
	return fails != 0;
}
