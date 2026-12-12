/* SPDX-License-Identifier: GPL-2.0 */
/*
 * ISP-device ioctls of the T41 stock dispatcher that only store a word
 * or have no handler (pure logic, host-testable).  Oracle: the stock
 * tx_isp_unlocked_ioctl of tx-isp-t41.ko 1.2.5.
 *
 * StartNightMode 0xc004542e: stock copies a 4-byte vinum and stores 10 at
 * core + 0x1d4 + 4 * vinum, unchecked.  core + 0x1d4 is the VIC frame
 * counter that the next isp_core_tunning_open consumes: when it reads 10 it
 * sets tuning + 0x18 = 1 ("night start") and clears the word.  Here vinum
 * is limited to the three counter words (0..2), else -EINVAL.
 *
 * WDR_OPEN 0xc004548d: stock copies 8 bytes {vinum, mode} and stores the
 * mode byte at core + 0x364 (the WDR buffer mode: 1 = line, 2 = frame; read
 * by the WDR enable/disable and WDR_GET_BUF paths).  mode 0 is answered
 * -EFAULT after a "copy from user error" log, as stock does.
 *
 * LDC 0xc0045479..7b and GPIO 0xc004548e/f: stock has no handler and
 * answers 0 without any effect.  Vendor no-op, no function.
 */
#ifndef TX_ISP_T41_DEVIOCTL_H
#define TX_ISP_T41_DEVIOCTL_H

#ifdef __KERNEL__
#include <linux/errno.h>
#include <linux/types.h>
#else
#include <errno.h>
#include <stdint.h>
#endif

#define T41_NIGHT_START_MAGIC	10U
#define T41_NIGHT_WORDS		3U

/* Index of the counter word to set to 10, or -EINVAL. */
static inline int t41_night_start_word(uint32_t vinum)
{
	return vinum < T41_NIGHT_WORDS ? (int)vinum : -EINVAL;
}

/*
 * openimp #1115: the per-frame day/night apply shares core + 468 with the
 * StartNightMode word.  Stock leaves a night-start word alone until the next
 * first tuning open consumes it, so while it holds the magic the per-frame
 * apply sees an idle word (idle points to a zero word) and the magic stays.
 */
static inline uint32_t *t41_dn_pending_word(uint32_t *word, uint32_t *idle)
{
	if (*word == T41_NIGHT_START_MAGIC) {
		*idle = 0;
		return idle;
	}
	return word;
}

/* Returns 0 and the byte to store, or -EFAULT (stock answer for mode 0). */
static inline int t41_wdr_open_mode(uint32_t mode, uint8_t *store)
{
	if (!mode)
		return -EFAULT;
	*store = (uint8_t)mode;
	return 0;
}

/* Commands the stock module answers 0 for without doing anything. */
static inline int t41_devioctl_is_vendor_noop(uint32_t cmd)
{
	return (cmd >= 0xc0045479U && cmd <= 0xc004547bU) ||
	       cmd == 0xc004548eU || cmd == 0xc004548fU;
}

/*
 * Default bin path read-back 0xc004542b (IMP_ISP_GetDefaultBinPath; stock
 * tx_isp_get_default_bin_path.isra.25, 4bf4e6fb 0x24388).  Stock copies the
 * 132-byte request {vinum, path[128]} from the caller, answers 0 without a
 * reply for vinum >= 2, else sprintf()s the stored path of the core record
 * (core + 0x2e4 + vinum * 132) into the request's path field and copies all
 * 132 bytes back.  Only the path string and its NUL change: every byte after
 * the NUL goes back as the caller sent it.  That matters, because the T41
 * 1.2.5 vendor libimp passes a 72-byte stack area (vinum + 64-byte path +
 * 4) and the stock reply runs 60 bytes past it into the saved registers:
 * they survive only because they are echoed unchanged.  Here the stored path
 * is copied as text (stock uses it as the sprintf format) and bounded to the
 * 128-byte field (the setter refuses unterminated paths anyway).
 */
#define T41_BIN_PATH_REC	132U
#define T41_BIN_PATH_FIELD	(T41_BIN_PATH_REC - 4U)

/* Fill req's path field from stored (a 132-byte record); 1 = reply, 0 = no reply. */
static inline int t41_bin_path_reply(uint8_t *req, const uint8_t *stored)
{
	uint32_t vinum = (uint32_t)req[0] | (uint32_t)req[1] << 8 |
			 (uint32_t)req[2] << 16 | (uint32_t)req[3] << 24;
	uint32_t n = 0, i;

	if (vinum >= 2U)
		return 0;
	while (n < T41_BIN_PATH_FIELD - 1U && stored[4U + n])
		n++;
	for (i = 0; i < n; i++)
		req[4U + i] = stored[4U + i];
	req[4U + n] = 0;
	return 1;
}

#endif
