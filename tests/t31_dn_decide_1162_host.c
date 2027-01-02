/*
 * openimp #1162: day / night proposal from exposure + colour (driver/common/tx_isp_dn_decide.h) on the series measured
 * in the light box on 2027-01-02 (T31X, sc4336p, 5000 K, filter in).  figure, rg, bg: measured at every level.  ev:
 * measured at 100 / 20 / 4 %, off = the exposure limit; 50, 10, 5, 2 % interpolated.  luma: AE target kept down to 4 %
 * (picture mean 138 / 121 / 110), 2 % and off estimated.  Argument 1: -v.
 */
#include <stdio.h>
#include <string.h>
#include "../driver/common/tx_isp_dn_decide.h"

struct lv { int pct; unsigned fig, rg, bg, ev, luma, zones; };
static const struct lv box[] = {
	{ 100, 79, 652, 516, 2300, 50, 225 }, { 50, 81, 640, 516, 11000, 50, 225 }, { 20, 100, 620, 509, 63400, 48, 225 },
	{ 10, 136, 633, 500, 90000, 46, 225 }, { 5, 174, 649, 488, 108000, 44, 225 }, { 2, 210, 668, 465, 111352, 25, 225 },
	{ 0, 66, 555, 554, 111352, 1, 225 } };
static int fails, verbose;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
static const struct tx_isp_dn_decide_cfg cfg = TX_ISP_DN_DECIDE_INIT;
static struct tx_isp_dn_decide st;

static unsigned run(unsigned ev, unsigned luma, unsigned zones, unsigned rg, unsigned bg, int n)
{
	unsigned r = 0;

	while (n--) r = tx_isp_dn_decide_frame(&st, &cfg, ev, luma, zones, rg, bg, 0, 0);
	return r;
}
static unsigned at(int i, int n) { return run(box[i].ev, box[i].luma, box[i].zones, box[i].rg, box[i].bg, n); }

int main(int argc, char **argv)
{
	static const unsigned want_down[7] = { 0, 0, 0, 0, 0, 0, 1 }, want_up[7] = { 0, 0, 0, 0, 1, 1, 1 };
	unsigned i, r, lo = ~0U, hi = 0, c0;

	verbose = argc > 1 && !strcmp(argv[1], "-v");
	/* the figure alone: the dark value lies below every lit value, a threshold "above = light" fails at full light
	 * only by a margin smaller than the spread between lit levels; "above = dark" fails outright */
	for (i = 0; i < 6; i++) { if (box[i].fig < lo) lo = box[i].fig; if (box[i].fig > hi) hi = box[i].fig; }
	CHECK(box[6].fig * 2 > lo && hi > 2 * lo, "series does not show the fault of the figure alone");
	for (i = 0; i < 7; i++) { r = at(i, 600); if (verbose) printf("down %3d %%: eff %8u share %3u night %u\n", box[i].pct, st.eff, st.share, r);
		CHECK(r == want_down[i], "down %d %%: night %u", box[i].pct, r); }
	for (i = 7; i-- > 0;) { r = at(i, 600); if (verbose) printf("up   %3d %%: eff %8u share %3u night %u\n", box[i].pct, st.eff, st.share, r);
		CHECK(r == want_up[i], "up %d %%: night %u", box[i].pct, r); }
	CHECK(st.changes == 2, "one dimming cycle: %u changes", st.changes);
	/* light flickering round each of the two limits: no change more than the first */
	memset(&st, 0, sizeof(st)); at(3, 10);
	for (i = 0; i < 40; i++) { at(4, 50); at(5, 50); at(6, 60); }
	CHECK(!st.changes, "short dark spells of 60 frames: %u changes", st.changes);
	/* night with the own IR lamp: exposure as by day, colour point near R = G = B, or no zone in the colour window */
	memset(&st, 0, sizeof(st)); at(6, 300);
	CHECK(run(9000, 50, 225, 1010, 1000, 3000) == 1, "IR light alone must stay night");
	CHECK(run(9000, 50, 3, 640, 516, 3000) == 1, "IR light without valid zones must stay night");
	CHECK(run(2000, 50, 225, 985, 975, 3000) == 1, "strong IR lamp on a near wall must stay night");
	CHECK(run(20000, 50, 225, 940, 930, 3000) == 1, "IR light with a little visible light stays night");
	CHECK(run(3000, 50, 225, 760, 700, 600) == 0, "full light over the IR lamp is day");
	/* pumping: the change to day switches the IR lamp off and the scene is dark again; waits must grow */
	memset(&st, 0, sizeof(st)); at(6, 300); c0 = st.changes;
	for (i = 0; i < 9000; i++) { if (st.night) run(20000, 50, 225, 640, 516, 1); else at(6, 1); }
	CHECK(st.changes - c0 <= 14, "pumping: %u changes in 9000 frames", st.changes - c0);
	if (verbose) printf("pumping: %u changes in 9000 frames (fixed dwell: 48), factor %u\n", st.changes - c0, st.hold);
	/* limits: nothing overflows */
	memset(&st, 0, sizeof(st)); CHECK(run(~0U, 0, 0, 0, 0, 3) == 1, "largest exposure"); CHECK(run(0, 255, 225, 0, 0, 600) == 0, "exposure 0");
	printf("t31_dn_decide_1162: %s\n", fails ? "FAIL" : "PASS");
	return fails != 0;
}
