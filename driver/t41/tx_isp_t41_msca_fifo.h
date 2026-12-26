/* SPDX-License-Identifier: MIT */
/*
 * T41 MSCA address FIFO (0xf016c / 0xf0184 + channel * 0x100, 5 entries): the
 * buffers it still holds (openimp #2500).
 *
 * A stream-off leaves unused entries in the FIFO.  The same buffer queued
 * again after the restart would be in there twice, and the MSCA would write
 * it while its owner has it.  The FIFO is in order, so its content is the
 * last `level` addresses written; one that is still inside is not written
 * again.  The level is read from the hardware (0xf0170 bits 11:8), so an ISP
 * reset or a frame in flight needs no bookkeeping here.
 */
#ifndef TX_ISP_T41_MSCA_FIFO_H
#define TX_ISP_T41_MSCA_FIFO_H

#define T41_MSCA_FIFO_LOG	8U		/* > depth 5, power of two */
#define T41_MSCA_FIFO_FULL	(1U << 4)
#define T41_MSCA_FIFO_LEVEL(ctrl)	(((ctrl) >> 8) & 0xfU)
#define T41_MSCA_FIFO_DMA_END	0x10000000U	/* direct mode writes 0x80000000 markers */

struct t41_msca_fifo_log {
	unsigned int y[T41_MSCA_FIFO_LOG], uv[T41_MSCA_FIFO_LOG];
	unsigned int next;
};

/* 1: the pair is still in the FIFO, do not write it; 0: write it (logged) */
static inline int t41_msca_fifo_put(struct t41_msca_fifo_log *l, unsigned int y,
				    unsigned int uv, unsigned int ctrl)
{
	unsigned int level = T41_MSCA_FIFO_LEVEL(ctrl);
	unsigned int i;

	if (level > T41_MSCA_FIFO_LOG)
		level = T41_MSCA_FIFO_LOG;
	for (i = 1; i <= level && y < T41_MSCA_FIFO_DMA_END; ++i) {
		unsigned int k = (l->next - i) & (T41_MSCA_FIFO_LOG - 1U);

		if (l->y[k] == y && l->uv[k] == uv)
			return 1;
	}
	if (!(ctrl & T41_MSCA_FIFO_FULL)) {	/* a full FIFO drops the write */
		l->y[l->next & (T41_MSCA_FIFO_LOG - 1U)] = y;
		l->uv[l->next & (T41_MSCA_FIFO_LOG - 1U)] = uv;
		l->next++;
	}
	return 0;
}

/* 1: `old` was written after `done`, so its frame is still to come */
static inline int t41_msca_fifo_after(const struct t41_msca_fifo_log *l,
				      unsigned int done, unsigned int old)
{
	unsigned int next = l->next, i;

	for (i = 1; i <= T41_MSCA_FIFO_LOG; ++i) {
		unsigned int y = l->y[(next - i) & (T41_MSCA_FIFO_LOG - 1U)];

		if (y == old && y)
			return 1;
		if (y == done)
			return 0;
	}
	return 0;
}

#endif
