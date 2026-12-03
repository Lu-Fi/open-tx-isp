/* openimp #1156: driver/common/tx_isp_ae_speed.h hunting guard (tx_isp_ae_speed_guard_mode / _step) and the
 * bin-history hold luma (tx_isp_ae_speed_split) of oimp_ae_plus sets 1 / 2; openimp #1158: set 4 helpers
 * (tx_isp_ae_speed_predict, tx_isp_ae_speed_law4, words and limits of set 4). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_ae_speed.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)

/* n runs of the guard with configured mode, EV moving by dir[] (cycled); returns runs with mode 0 */
static int drive(struct tx_isp_ae_speed_guard *g, int mode, const int *dir, int nd, int n)
{
	uint32_t ev = 1000;
	int i, off = 0;

	for (i = 0; i < n; i++) {
		uint32_t nev = ev + dir[i % nd] * 10;

		if (tx_isp_ae_speed_guard_mode(g, mode) == 0 && mode != 0)
			off++;
		tx_isp_ae_speed_guard_step(g, mode, ev, nev);
		ev = nev;
	}
	return off;
}

int main(void)
{
	static const int hunt[] = { 1, 1, 1, 1, -1, -1, -1, -1 };	/* reversal every 4 runs */
	static const int slow[] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
				     1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
				     -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
				     -1 };				/* reversal every 35 runs: 3 need 70 > 60 */
	static const int step[] = { 1 };
	struct tx_isp_ae_speed_guard g;
	uint32_t fifo[15];
	int i, off;

	memset(&g, 0, sizeof(g));
	CHECK(drive(&g, 0, hunt, 8, 1000) == 0 && g.hold == 0 && g.trips == 0 && g.run == 0, "mode 0: guard idle");
	CHECK(drive(&g, 3, hunt, 8, 1000) == 0 && g.trips == 0, "mode 3 (custom): guard idle");
	CHECK(drive(&g, 1, step, 1, 500) == 0 && g.trips == 0, "set 1 monotone step: no trip");
	memset(&g, 0, sizeof(g));
	{
		static const int over[] = { 1, 1, 1, 1, 1, 1, -1, -1 };	/* one overshoot, then settled */
		uint32_t ev = 1000;

		for (i = 0; i < 8; i++) {
			tx_isp_ae_speed_guard_mode(&g, 1);
			tx_isp_ae_speed_guard_step(&g, 1, ev, ev + over[i] * 10);
			ev += over[i] * 10;
		}
		for (i = 0; i < 100; i++) {
			tx_isp_ae_speed_guard_mode(&g, 1);
			tx_isp_ae_speed_guard_step(&g, 1, ev, ev);
		}
		CHECK(g.trips == 0 && g.hold == 0, "one reversal (overshoot) + hold: no trip");
	}
	memset(&g, 0, sizeof(g));
	CHECK(drive(&g, 1, slow, 70, 1000) == 0 && g.trips == 0, "reversals 35 runs apart: no trip");
	memset(&g, 0, sizeof(g));
	off = drive(&g, 1, hunt, 8, 13);		/* reversals at runs 5, 9, 13 */
	CHECK(off == 0 && g.trips == 1 && g.hold == TX_ISP_AE_SPEED_GUARD_HOLD, "3 reversals in 60 runs: trip");
	CHECK(tx_isp_ae_speed_guard_mode(&g, 1) == 0 && tx_isp_ae_speed_guard_mode(&g, 2) == 0 &&
	      tx_isp_ae_speed_guard_mode(&g, 3) == 3, "held: sets 1 / 2 -> 0, custom stays");
	g.hold = 2;
	CHECK(tx_isp_ae_speed_guard_mode(&g, 1) == 0 && tx_isp_ae_speed_guard_mode(&g, 1) == 0 &&
	      tx_isp_ae_speed_guard_mode(&g, 1) == 1, "hold expires");
	g.hold = 50;
	tx_isp_ae_speed_guard_step(&g, 0, 1000, 990);
	CHECK(g.hold == 0 && g.run == 0 && g.dir == 0 && g.rev[0] == 0, "ae_speed 0 resets the guard");
	memset(&g, 0, sizeof(g));
	tx_isp_ae_speed_guard_step(&g, 1, 1000, 1010);
	tx_isp_ae_speed_guard_step(&g, 1, 1010, 0);
	CHECK(g.dir == 1 && g.rev[0] == 0, "EV 0 (stock unknown-state hold) is no move");

	for (i = 0; i < 15; i++)
		fifo[i] = 100 + 7 * i;
	{
		uint64_t sw = 0, s = 0;

		for (i = 0; i < 15; i++) {
			sw += (uint64_t)(i + 1) * fifo[i];
			s += i + 1;
		}
		CHECK(tx_isp_ae_speed_split(fifo, 15, 15) == sw / s, "split depth 15 = stock FIFO mean");
		sw = 13 * fifo[12] + 14 * fifo[13] + 15 * fifo[14];
		CHECK(tx_isp_ae_speed_split(fifo, 15, 3) == sw / 42, "split depth 3 = stock weights 13..15");
	}
	CHECK(tx_isp_ae_speed_split(fifo, 15, 0) == fifo[14] && tx_isp_ae_speed_split(fifo, 15, 1) == fifo[14] &&
	      tx_isp_ae_speed_split(fifo, 15, 0x693) == tx_isp_ae_speed_split(fifo, 15, 15), "split depth clamp 1..15");
	/* #1158 set 4 */
	CHECK(tx_isp_ae_speed_predict(60, 2000, 1000) == 120 && tx_isp_ae_speed_predict(60, 1000, 2000) == 30, "predict x2 / x0.5");
	CHECK(tx_isp_ae_speed_predict(60, 100000, 1000) == 240 && tx_isp_ae_speed_predict(60, 1000, 100000) == 15,
	      "predict factor kept in 1/4..4");
	CHECK(tx_isp_ae_speed_predict(60, 0, 1000) == 60 && tx_isp_ae_speed_predict(60, 1000, 0) == 60 &&
	      tx_isp_ae_speed_predict(1, 1, 4000) == 1, "predict: no delay-line value -> luma, never 0");
	CHECK(tx_isp_ae_speed_law4(60, 60, 10) == 1ULL << 20, "law4: on target = 1.0");
	CHECK(tx_isp_ae_speed_law4(30, 60, 10) == (1024ULL + 410) << 10, "law4: luma half the target -> 1 + 0.4");
	CHECK(tx_isp_ae_speed_law4(120, 60, 10) == (1024ULL - 205) << 10, "law4: luma twice the target -> 1 - 0.2");
	CHECK(tx_isp_ae_speed_law4(1, 255, 16) == 17ULL << 32, "law4: huge rise kept at 17 (caller clamps), no overflow");
	CHECK(tx_isp_ae_speed_law4(60, 60, 0) == 0 && tx_isp_ae_speed_law4(60, 60, 17) == 0, "law4: bad Q -> 0");
	CHECK(tx_isp_ae_speed_limited(4) && !tx_isp_ae_speed_limited(3) && !tx_isp_ae_speed_limited(5) &&
	      tx_isp_ae_speed_rise_cap(4, 1024) == 1536 && tx_isp_ae_speed_fall_floor(4, 1024) == 512, "set 4 clamp");
	{
		uint32_t step[5] = { 0x9a, 0x64, 4, 0x400, 0x200 }, expp[11] = { 0, 3, 15, 0, 0, 0, 0, 2, 2, 0, 2 };
		const uint32_t step0[5] = { 0x9a, 0x64, 4, 0x400, 0x200 };
		uint32_t cust[5] = { 0 };
		struct tx_isp_ae_speed_state st;

		memset(&st, 0, sizeof(st));
		tx_isp_ae_speed_apply(step, expp, 10, 4, cust, &st);
		CHECK(step[0] == 0x133 && step[4] == 0x100 && step[2] == 8 && step[3] == 0x66 && step[1] == 0x64 &&
		      expp[2] == 1 && expp[7] == 2, "set 4 words = set 1");
		CHECK(tx_isp_ae_speed_apply(step, expp, 10, 5, cust, &st) == 1 && !memcmp(step, step0, sizeof(step)) &&
		      expp[2] == 15 && !st.active, "ae_speed 5 = vendor");
	}
	printf("ae_speed_guard_host: %s\n", fails ? "FAIL" : "OK");
	return fails != 0;
}
