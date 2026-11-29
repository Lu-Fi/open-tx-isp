/* SPDX-License-Identifier: GPL-2.0 */
/*
 * tisp_code_tuning_open/_release buffer handling (pure logic, host-testable).
 *
 * Vendor T41/T23: release frees the global buffer pointer but does not clear
 * it, and open overwrites it, so two openers double-free or leak.  Like the
 * T33 vendor (open reuses an existing buffer, release clears the pointer) and
 * additionally reference counted (beyond vendor: T33 frees under a second
 * opener).  Caller holds the lock and does the alloc/free itself.
 */
#ifndef TX_ISP_TUNING_BUF_H
#define TX_ISP_TUNING_BUF_H

/* 1 = caller must allocate (and store the pointer), 0 = reuse the buffer. */
static inline int tisp_tuning_buf_open(unsigned long cur, unsigned int *refs)
{
	if (cur) {
		(*refs)++;
		return 0;
	}
	*refs = 1;
	return 1;
}

/* 1 = caller must free the buffer and set the pointer to NULL. */
static inline int tisp_tuning_buf_release(unsigned long cur, unsigned int *refs)
{
	if (!cur)
		return 0;
	if (*refs > 1) {
		(*refs)--;
		return 0;
	}
	*refs = 0;
	return 1;
}

#endif
