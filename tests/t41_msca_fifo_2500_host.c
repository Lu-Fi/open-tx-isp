/* SPDX-License-Identifier: MIT */
/*
 * openimp #2500: MSCA address FIFO model (5 entries, taken in order, not
 * cleared by a stream-off) under the real t41_msca_fifo_put.  N buffers go
 * round between user, driver list and MSCA over 60 stream-off / on cycles.
 */
#include <stdio.h>
#include <string.h>
#include "tx_isp_t41_msca_fifo.h"

static unsigned int hw[5][2], level;		/* the hardware FIFO */
static unsigned int list[8], queued;		/* the driver's queued buffers */
static struct t41_msca_fifo_log fl;
static int fails, pairs, alien, writes;

static void ck(int ok, const char *what)
{
	if (!ok) {
		if (fails < 8)
			printf("FAIL %s\n", what);
		fails++;
	}
}
static unsigned int ctrl(void) { return level << 8 | (level == 5) << 4 | !level; }
static void put(unsigned int y, unsigned int uv)
{
	if (t41_msca_fifo_put(&fl, y, uv, ctrl()))
		return;
	writes++;
	if (level < 5) {
		hw[level][0] = y;
		hw[level++][1] = uv;
	}
}
static void qbuf(unsigned int y) { list[queued++] = y; put(y, y + 0x1000); }
/* one frame: the MSCA takes the first entry; the done event ends that buffer */
static unsigned int frame(void)
{
	unsigned int y, i, k;

	if (!level)
		return 0;
	y = hw[0][0];
	memmove(hw, hw + 1, sizeof(hw[0]) * --level);
	for (i = 0; i < queued && list[i] != y; i++)
		;
	if (i == queued) {
		alien++;		/* written while its owner has it */
		return 0;
	}
	for (k = 0; k < i && t41_msca_fifo_after(&fl, y, list[k]); k++)
		;
	if (k < i)
		pairs++;		/* older buffers end without a picture */
	for (k = i + 1; k < queued; k++)
		list[k - 1] = list[k];
	queued--;
	return y;
}
static unsigned int Y(unsigned int i) { return 0x3800000 + i * 0x300000; }

int main(void)
{
	unsigned int n, r, i, y, seed = 1;

	/* restarts: every buffer is queued again in the same order */
	for (n = 2; n <= 4; n++) {
		memset(&fl, 0, sizeof(fl));
		level = queued = 0; pairs = alien = 0;
		for (r = 0; r < 60; r++) {
			unsigned int frames = 3 + (seed = seed * 1103515245u + 12345u) / 65536u % 9u;

			for (i = 0; i < n; i++)
				qbuf(Y(i));
			ck(level <= n, "a buffer is in the FIFO twice");
			for (i = 0; i < frames; i++) {
				y = frame();
				if (y)
					qbuf(y);
			}
			frame();			/* the frame in flight at the stream-off */
			queued = 0;
		}
		ck(!alien, "the MSCA writes a buffer its owner has");
		ck(!pairs, "a buffer ends without a picture");
		ck(level < n, "entries pile up");
	}
	/* the MSCA dropped a frame: the older buffer is lost, as stock */
	memset(&fl, 0, sizeof(fl)); level = queued = 0;
	put(Y(0), 1); put(Y(1), 1);
	ck(!t41_msca_fifo_after(&fl, Y(2), 0), "unused log entries");
	ck(!t41_msca_fifo_after(&fl, Y(1), Y(0)) && t41_msca_fifo_after(&fl, Y(0), Y(1)) &&
	   !t41_msca_fifo_after(&fl, Y(2), Y(3)), "order of the entries");
	/* an unbroken stream writes every address */
	memset(&fl, 0, sizeof(fl)); level = queued = 0; writes = 0;
	qbuf(Y(0)); qbuf(Y(1));
	for (i = 0; i < 100; i++)
		qbuf(frame());
	ck(writes == 102, "a free buffer was not written");
	/* ISP reset: the FIFO is empty, the log is not */
	level = queued = 0; writes = 0;
	qbuf(Y(0)); qbuf(Y(1));
	ck(writes == 2 && level == 2, "after an ISP reset");
	/* entry already taken by the MSCA (in flight, lost): write again */
	level = 1; memmove(hw, hw + 1, sizeof(hw[0])); writes = 0;
	put(Y(0), Y(0) + 0x1000);
	ck(writes == 1, "an entry the MSCA has taken was not written");
	/* new format: same Y address, other UV address */
	memset(&fl, 0, sizeof(fl)); level = 0; writes = 0;
	put(Y(0), 0x100); put(Y(0), 0x200);
	ck(writes == 2, "other UV address");
	/* direct mode markers are all equal and all written */
	memset(&fl, 0, sizeof(fl)); level = 0; writes = 0;
	for (i = 0; i < 4; i++)
		put(0x80000000U, 0x81000000U);
	ck(writes == 4 && level == 4, "direct mode markers");
	/* a write the full FIFO drops is not taken for an entry */
	memset(&fl, 0, sizeof(fl)); level = 0;
	for (i = 0; i < 6; i++)
		put(Y(i), 1);
	memmove(hw, hw + 1, sizeof(hw[0]) * --level); writes = 0;
	put(Y(5), 1);
	ck(writes == 1, "dropped write");
	put(Y(1), 1);
	ck(writes == 1, "entry behind a dropped write");
	printf("t41_msca_fifo_2500: %s\n", fails ? "FAILED" : "ok");
	return !!fails;
}
