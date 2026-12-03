/* openimp #1156: driver/common/tx_isp_ae_speed.h hunting guard (tx_isp_ae_speed_guard_mode / _step) and the
 * bin-history hold luma (tx_isp_ae_speed_split) of oimp_ae_plus sets 1 / 2. */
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
	printf("ae_speed_guard_host: %s\n", fails ? "FAIL" : "OK");
	return fails != 0;
}
