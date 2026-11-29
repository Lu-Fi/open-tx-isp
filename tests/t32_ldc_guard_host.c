/*
 * t32_ldc_guard_host: the T32 offline LDC job guards (openimp #978, beyond vendor, approved 2026-11-29):
 * d) a block with width/height/stride 0 is refused, e.g. the all-zero PRJ007 default and the vendor
 *    1920x1080 block is accepted (words +12..+24 of the block, header past the 20 bytes);
 * c) three consecutive done timeouts gate the next job with -ETIMEDOUT, a completed job resets the count.
 * The ioctl order (b: no wait after a failed copy) is checked by check_t32_ldc_guards.sh.
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8;
typedef uint32_t u32;
#include "tx_isp_t32_ldcguard.h"

static int fails;
static void expect(const char *what, long got, long want)
{
	if (got != want) {
		printf("t32_ldc_guard_host: FAIL %s: %ld, expected %ld\n", what, got, want);
		fails++;
	}
}

static void blk(u32 *b, u32 w, u32 h, u32 ys, u32 uvs)
{
	memset(b, 0, 1096);
	b[3] = w; b[4] = h; b[5] = ys; b[6] = uvs;
}

int main(void)
{
	u32 b[274], n = 0;
	int i;

	blk(b, 1920, 1080, 1920, 1920); expect("vendor 1920x1080 block", t32_ldc_blk_ok((u8 *)b), 1);
	blk(b, 0, 0, 0, 0);             expect("all-zero default", t32_ldc_blk_ok((u8 *)b), 0);
	blk(b, 0, 1080, 1920, 1920);    expect("width 0", t32_ldc_blk_ok((u8 *)b), 0);
	blk(b, 1920, 0, 1920, 1920);    expect("height 0", t32_ldc_blk_ok((u8 *)b), 0);
	blk(b, 1920, 1080, 0, 1920);    expect("y stride 0", t32_ldc_blk_ok((u8 *)b), 0);
	blk(b, 1920, 1080, 1920, 0);    expect("uv stride 0", t32_ldc_blk_ok((u8 *)b), 0);
	blk(b, 1, 1, 1, 1);             expect("1x1 stride 1", t32_ldc_blk_ok((u8 *)b), 1);

	for (i = 0; i < 3; i++) {
		expect("gate open before timeout", t32_ldc_gate(n), 0);
		n = t32_ldc_account(n, 0);
	}
	expect("3 timeouts counted", n, 3);
	expect("gate after 3 timeouts", t32_ldc_gate(n), -ETIMEDOUT);
	expect("gate stays", t32_ldc_gate(n + 5), -ETIMEDOUT);
	n = 2;
	n = t32_ldc_account(n, 1);
	expect("success resets", n, 0);
	expect("gate open after reset", t32_ldc_gate(n), 0);
	n = t32_ldc_account(t32_ldc_account(2, 0), 1);
	expect("2 timeouts + done: not gated", t32_ldc_gate(n), 0);

	if (fails)
		return 1;
	puts("t32_ldc_guard_host: ok");
	return 0;
}
