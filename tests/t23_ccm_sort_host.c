/* openimp #1531: host harness for the T23 tisp_ccm_sort_ct_list (cut out of driver/t23/tx_isp_t23_core.c by
 * t23_ccm_sort_check.sh into t23_ccm_sort.inc).  Reads the cases of t23_ccm_sort_cases.py, runs the function on four
 * words between guard words and prints the crc32 of "<v0>|w0,w1,w2,w3" like tools/ko_emu/oracle_t23_ccm_sort.py
 * (any argument prints the text).  A changed guard word prints "guard". */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#include "t23_ccm_sort.inc"
#define GUARD 64
static uint32_t buf[2 * GUARD + 4];
int main(int argc, char **argv)
{
	char out[96];
	uint32_t v0;
	int i, ok;

	(void)argv;
	for (;;) {
		for (i = 0; i < 2 * GUARD + 4; i++)
			buf[i] = 0xa5000000u + (uint32_t)(i < GUARD ? i : i - GUARD - 4);
		if (scanf("%u %u %u %u", &buf[GUARD], &buf[GUARD + 1], &buf[GUARD + 2], &buf[GUARD + 3]) != 4)
			break;
		v0 = (uint32_t)tisp_ccm_sort_ct_list((int32_t *)&buf[GUARD]);
		for (ok = 1, i = 0; i < GUARD; i++)
			ok &= buf[i] == 0xa5000000u + (uint32_t)i && buf[GUARD + 4 + i] == 0xa5000000u + (uint32_t)i;
		if (!ok) { puts("guard"); continue; }
		sprintf(out, "%x|%x,%x,%x,%x", v0, buf[GUARD], buf[GUARD + 1], buf[GUARD + 2], buf[GUARD + 3]);
		if (argc > 1) puts(out);
		else printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
