/* openimp #539 (worker Z): host harness for T21 register-writer bodies of tx_isp_t21_recovered.c that the OEM layer now
 * runs (cut out by t21_regw_check.sh into t21_regw.inc; REGW_FN = the function, REGW_BLOCKS = its blocks as
 * X(name, words)).  Reads the cases of t21_regw_cases.py and prints the crc32 of the result line of
 * tools/ko_emu/oracle_t21_regw.py. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#define X(n, l) static unsigned char n[4 * (l)] __attribute__((aligned(4)));
REGW_BLOCKS
#undef X
static char log_[1 << 15];
static int nlog;
static int32_t system_reg_write(uint32_t a, uint32_t v)
{
	sprintf(log_ + strlen(log_), "%s%u:%u", nlog++ ? ";" : "", a, v);
	return 0;
}
#define uintptr_t uint32_t
#include "t21_regw.inc"
#undef uintptr_t
int main(void)
{
#define X(n, l) { (uint32_t *)(void *)n, l },
	struct { uint32_t *w; int l; } blk[] = { REGW_BLOCKS };
#undef X
	static char out[1 << 16];
	int k, i, nb = sizeof(blk) / sizeof(blk[0]);
	for (;;) {
		int32_t r;
		for (k = 0; k < nb; k++)
			for (i = 0; i < blk[k].l; i++)
				if (scanf("%u", &blk[k].w[i]) != 1) return 0;
		log_[0] = 0; nlog = 0;
		r = REGW_FN();
		sprintf(out, "%u|", (uint32_t)r);
		for (k = 0; k < nb; k++)
			for (i = 0; i < blk[k].l; i++)
				sprintf(out + strlen(out), "%s%u", i ? "," : (k ? ";" : ""), blk[k].w[i]);
		sprintf(out + strlen(out), "|%s", log_);
		printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
}
