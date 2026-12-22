/* openimp #539: host harness for the readable T23 tisp_defog_soft_process (LD_tisp_defog_soft_process with its
 * helpers and the two block filters, cut out of driver/t23/tx_isp_t23_adr_oem.inc by t23_defog_soft_check.sh into
 * t23_defog_soft.inc).  Reads the cases of t23_defog_soft_cases.py (stdin) and the frozen vendor results (argv[1],
 * tools/ko_emu/oracle_t23_defog_soft.py --freeze) and prints the crc32 of the output arrays per case; "skip" states
 * (vendor result undefined: division by zero) are not run.  The OEM layer passes addresses as 32-bit words: built
 * -no-pie, the arrays, the scratch buffers and the stack the function runs on are mapped below 4 GiB. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#define noinline __attribute__((noinline))
#define __aligned(x) __attribute__((aligned(x)))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define GFP_ATOMIC 0x20
static void *kmalloc_caches[16];
static uint8_t *pool;
static int pool_n;
#define kmem_cache_alloc(c, f) ((void)(c), (void *)(pool + 1024 * pool_n++))
#define kfree(p) ((void)(p))
#define oemd_rodata oem_rodata
static uint64_t LD_tisp_defog_max_filter3(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t LD_tisp_defog_img_filter5(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
#include "t23_defog_soft.inc"
/* FIELDS of t23_defog_soft_cases.py (words), OUT = y_last, knot_y, transmit, air_r, air_g, air_b, manual */
static const int words[24] = { 540, 180, 180, 180, 180, 5, 5, 4, 2, 8, 180, 180, 180, 180, 9, 9, 9, 9, 9, 9, 11, 29, 7, 5 };
static const int outs[7] = { 4, 6, 10, 11, 12, 13, 22 };
static uint32_t *fld[24], *arg;
static ucontext_t uc_main, uc_fn;
static void tramp(void)
{
	LD_tisp_defog_soft_process((uint32_t)(uintptr_t)fld[0], (uint32_t)(uintptr_t)fld[1], (uint32_t)(uintptr_t)fld[2],
				   (uint32_t)(uintptr_t)fld[3], (uint32_t)(uintptr_t)arg);
}
int main(int argc, char **argv)
{
	uint32_t *mem = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	FILE *exp = argc > 1 ? fopen(argv[1], "r") : NULL;
	static char text[1 << 16];
	char e[32];
	int i, j, k;

	pool = mmap(0, 1 << 16, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	if (!exp || mem == MAP_FAILED || stack == MAP_FAILED || pool == MAP_FAILED)
		return 2;
	for (i = 0, k = 0; i < 24; k += words[i++] + 4)
		fld[i] = mem + k;
	arg = mem + k;
	for (;;) {
		for (i = 0; i < 24; i++)
			for (j = 0; j < words[i]; j++)
				if (scanf("%u", &fld[i][j]) != 1)
					return i || j;
		if (!fgets(e, sizeof e, exp))
			return 3;
		if (!strncmp(e, "skip", 4)) {
			puts("skip");
			continue;
		}
		memset(arg, 0, 96);
		for (i = 4; i < 24; i++)
			arg[i] = (uint32_t)(uintptr_t)fld[i];
		pool_n = 0;
		memset(pool, 0xa5, 8 * 1024);	/* slab memory is not zeroed */
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		text[0] = 0;
		for (i = 0, k = 0; i < 7; i++) {
			for (j = 0; j < words[outs[i]]; j++)
				k += sprintf(text + k, j ? ",%u" : "%u", fld[outs[i]][j]);
			if (i < 6)
				k += sprintf(text + k, "|");
		}
		printf("%08lx\n", crc32(0, (const unsigned char *)text, strlen(text)));
	}
}
