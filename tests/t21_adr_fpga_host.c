/* openimp #539: host harness for the readable T21 Tiziano_adr_fpga (L_Tiziano_adr_fpga with its helpers, L_subsection,
 * L_subsection_map, the lifted fix_point_div_32 / tisp_math_exp2 and fix_point_mult2_32, cut out of
 * driver/t21/tx_isp_t21_adr_oem.inc by t21_adr_fpga_check.sh into t21_adr_fpga.inc).  Reads the cases of
 * t21_adr_fpga_cases.py (stdin) and the frozen vendor results (argv[1], tools/ko_emu/oracle_t21_adr_fpga.py --freeze)
 * and prints the crc32 of the output arrays per case; "skip" states (vendor result undefined: division by zero,
 * bin index outside the bins, knot[-1]) are not run.  The OEM layer passes addresses as 32-bit words: built -no-pie,
 * the arrays and the stack the function runs on are mapped below 4 GiB. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#define __always_inline inline __attribute__((always_inline))
#define noinline __attribute__((noinline))
#define __aligned(x) __attribute__((aligned(x)))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
/* stock .rodata VA (0xc000000 + offset, lift_vamap) -> oem_rodata; tisp_math_exp2 reads its power table that way */
#define LIFT_XLATE(va) ((uint32_t)(va) - 0xc000000u < 6976u ? (uint32_t)(uintptr_t)oem_rodata + ((uint32_t)(va) - 0xc000000u) : (uint32_t)(va))
static void __ashldi3(void) { }	/* only the addresses of these two are taken by the lifted helpers */
static void __lshrdi3(void) { }
static uint64_t L_fix_point_div_32(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t L_fix_point_mult2_32(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t L_tisp_math_exp2(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t L_subsection(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
#include "t21_adr_fpga.inc"
/* FIELDS of t21_adr_fpga_cases.py (words), OUT = min_y, ctc_x, ctc_mux, w_dist, map_y */
static const int words[16] = { 4, 4, 11, 11, 11, 220, 32, 512, 20, 100, 9, 129, 129, 11, 29, 15 };
static const int outs[5] = { 3, 0, 1, 6, 5 };
static uint32_t *fld[16], *arg;
static ucontext_t uc_main, uc_fn;
static void tramp(void)
{
	L_Tiziano_adr_fpga((uint32_t)(uintptr_t)fld[0], (uint32_t)(uintptr_t)fld[1], (uint32_t)(uintptr_t)fld[2],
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

	if (!exp || mem == MAP_FAILED || stack == MAP_FAILED)
		return 2;
	for (i = 0, k = 0; i < 16; k += words[i++] + 4)
		fld[i] = mem + k;
	arg = mem + k;
	for (;;) {
		for (i = 0; i < 16; i++)
			for (j = 0; j < words[i]; j++)
				if (scanf("%u", &fld[i][j]) != 1)
					return i || j;
		if (!fgets(e, sizeof e, exp))
			return 3;
		if (!strncmp(e, "skip", 4)) {
			puts("skip");
			continue;
		}
		memset(arg, 0, 64);
		for (i = 4; i < 16; i++)
			arg[i] = (uint32_t)(uintptr_t)fld[i];
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		text[0] = 0;
		for (i = 0, k = 0; i < 5; i++) {
			for (j = 0; j < words[outs[i]]; j++)
				k += sprintf(text + k, j ? ",%u" : "%u", fld[outs[i]][j]);
			if (i < 4)
				k += sprintf(text + k, "|");
		}
		printf("%08lx\n", crc32(0, (const unsigned char *)text, strlen(text)));
	}
}
