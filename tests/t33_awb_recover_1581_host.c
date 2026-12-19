/* openimp #1581: the awb_recover rule shared by T32 and T33 (t32_awb_recover_step, driver/t32/tx_isp_t32_awb_plus.h):
 * 0 = vendor (only the counters are cleared, the AWB state untouched), a gain change sets the reference, N still-gate
 * frames with an unfinished transition clear lg_calm, N held frames with the zone means moved past 24 restart the
 * history, a refused frame or a small move resets the count. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
#include "tx_isp_t32_awblong.h"	/* -I driver/t32 */
#include "tx_isp_t32_awb_plus.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)

static struct t32_awb_par par;
static struct t32_awb_state *st;
static struct t32_awb a;
static u16 rr, rb;
static unsigned int cnt, armed;

static int step(unsigned int n, int refused, int rc, int path)
{
	return t32_awb_recover_step(n, refused, &rc, &path, &a, &rr, &rb, &cnt, &armed);
}

int main(void)
{
	static u8 snap[sizeof(struct t32_awb_state)];
	int i, fired = 0;

	st = calloc(1, sizeof(*st));
	a.par = &par;
	a.st = st;
	st->lg_have = 1;
	st->lg_calm = 1;
	st->avg[0] = 500;
	st->avg[1] = 400;
	par.lg_cnt_a = 1;
	/* off: never acts, never writes the AWB state */
	memcpy(snap, st, sizeof(*st));
	for (i = 0; i < 1000; i++)
		fired += step(0, 0, i % 3, i % 7);
	CHECK(!fired && !cnt && !armed && !memcmp(snap, st, sizeof(*st)), "awb_recover=0: vendor, state untouched");
	/* first frame: reference */
	CHECK(!step(3, 0, 0, 2) && armed && rr == 500 && rb == 400, "first frame takes the reference");
	/* still gate with a transition running: fires on the 3rd frame, clears lg_calm */
	CHECK(!step(3, 0, 1, 0) && !step(3, 0, 1, 0) && st->lg_calm == 1, "two still frames: not yet");
	CHECK(step(3, 0, 1, 0) && st->lg_calm == 0 && st->lg_have == 1 && !cnt, "third still frame: lg_calm cleared");
	/* gains changed: new reference, no count */
	st->lg_calm = 1;
	st->avg[0] = 600;
	CHECK(!step(3, 0, 0, 4) && rr == 600 && !cnt, "gain change: new reference");
	/* held (path 2) with means moved by 24: no; by 25: restart after 3 */
	par.lg_cnt_a = 0;
	st->avg[0] = 612;
	st->avg[1] = 412;
	CHECK(!step(3, 0, 0, 2) && !cnt, "move 24 = threshold: no count");
	st->avg[1] = 413;
	CHECK(!step(3, 0, 0, 2) && !step(3, 0, 0, 2) && cnt == 2, "move 25: counting");
	CHECK(!step(3, 1, 0, 2) && !cnt && !armed, "refused frame: reset");
	CHECK(!step(3, 0, 0, 2) && armed && rr == 612 && rb == 413, "re-armed on the next frame");
	st->avg[0] = 650;
	CHECK(!step(3, 0, 0, 2) && !step(3, 0, 0, 2) && step(3, 0, 0, 2) && st->lg_have == 0 && st->lg_calm == 1,
	      "three held frames far away: history restarted");
	/* calm path 1 and dropped buffers never count */
	st->lg_have = 1;
	st->avg[0] = 700;
	for (i = 0; i < 10; i++)
		fired += step(3, 0, i & 1 ? 0 : 2, 1);
	CHECK(!fired && st->lg_have == 1, "calm / dropped frames do not count");
	free(st);
	if (!fails)
		printf("t33_awb_recover_1581_host: ok\n");
	return fails ? 1 : 0;
}
