#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "../driver/t41/tx_isp_t41_devioctl.h"

int main(void)
{
	uint8_t b = 0xee;
	uint32_t c;

	assert(t41_night_start_word(0) == 0);
	assert(t41_night_start_word(2) == 2);
	assert(t41_night_start_word(3) == -EINVAL);
	assert(t41_night_start_word(0xffffffffU) == -EINVAL);
	{	/* #1115: a night-start word reads as idle in the per-frame apply and stays for the tuning open */
		uint32_t word = T41_NIGHT_START_MAGIC, idle = 7, *p = t41_dn_pending_word(&word, &idle);

		assert(p == &idle && *p == 0 && word == T41_NIGHT_START_MAGIC);
		*p = 0;	/* what the apply writes back on a consumed switch */
		assert(word == T41_NIGHT_START_MAGIC);
		word = 1;
		assert(t41_dn_pending_word(&word, &idle) == &word);
		word = 0;
		assert(t41_dn_pending_word(&word, &idle) == &word);
	}

	assert(t41_wdr_open_mode(0, &b) == -EFAULT && b == 0xee);
	assert(t41_wdr_open_mode(1, &b) == 0 && b == 1);
	assert(t41_wdr_open_mode(2, &b) == 0 && b == 2);
	assert(t41_wdr_open_mode(0x1ff, &b) == 0 && b == 0xff);

	for (c = 0xc0045470U; c < 0xc0045490U; c++) {
		int want = (c >= 0xc0045479U && c <= 0xc004547bU) ||
			   c == 0xc004548eU || c == 0xc004548fU;
		assert(t41_devioctl_is_vendor_noop(c) == want);
	}
	assert(!t41_devioctl_is_vendor_noop(0xc004548dU));
	assert(!t41_devioctl_is_vendor_noop(0xc004542eU));
	{	/* #1381: GetDefaultBinPath reply keeps the bytes after the NUL (vendor libimp stack) */
		uint8_t req[T41_BIN_PATH_REC], st[T41_BIN_PATH_REC], want[T41_BIN_PATH_REC];
		unsigned i;

		memset(st, 0, sizeof(st));
		strcpy((char *)st + 4, "/etc/sensor/sc5336-t41.bin");
		for (i = 0; i < sizeof(req); i++)
			req[i] = (uint8_t)(0xa0 + i);
		req[0] = 1; req[1] = req[2] = req[3] = 0;
		memcpy(want, req, sizeof(want));
		strcpy((char *)want + 4, "/etc/sensor/sc5336-t41.bin");
		assert(t41_bin_path_reply(req, st) == 1);
		assert(memcmp(req, want, sizeof(req)) == 0);
		/* a '%' stays literal (stock uses the path as sprintf format) */
		strcpy((char *)st + 4, "/a%s%n");
		assert(t41_bin_path_reply(req, st) == 1 && strcmp((char *)req + 4, "/a%s%n") == 0);
		/* never set: empty string, rest echoed */
		memset(st, 0, sizeof(st));
		memcpy(req, want, sizeof(req));
		assert(t41_bin_path_reply(req, st) == 1 && req[4] == 0 && req[5] == want[5]);
		/* unterminated record: bounded to the 128-byte field */
		memset(st, 'x', sizeof(st));
		assert(t41_bin_path_reply(req, st) == 1);
		assert(strlen((char *)req + 4) == T41_BIN_PATH_FIELD - 1U);
		/* vinum >= 2 (also the path text a 1.2.5 libimp setter sends): no reply */
		memcpy(req, want, sizeof(req));
		req[0] = 2;
		assert(t41_bin_path_reply(req, st) == 0 && memcmp(req + 1, want + 1, sizeof(req) - 1) == 0);
		req[0] = 1; req[3] = 1;
		assert(t41_bin_path_reply(req, st) == 0);
	}
	puts("tx_isp_t41_devioctl_test: ok");
	return 0;
}
