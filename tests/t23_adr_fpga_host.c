/* openimp #539: host harness for the readable T23 Tiziano_adr_fpga (LD_Tiziano_adr_fpga with its helpers,
 * LD_subsection_up, LD_subsection_light, LD_subsection, LD_subsection_map, fix_point_div_32, fix_point_mult2_32 and
 * tisp_math_exp2, cut out of driver/t23/tx_isp_t23_adr_oem.inc by t23_adr_fpga_check.sh into t23_adr_fpga.inc).
 * Reads the cases of t23_adr_fpga_cases.py (stdin) and the frozen vendor results (argv[1],
 * tools/ko_emu/oracle_t23_adr_fpga.py --freeze) and prints the crc32 of the argument arrays and the six module
 * arrays per case; "skip" states (vendor result undefined: division by zero, bin index outside the bins) are not
 * run.  The OEM layer passes addresses as 32-bit words: built -no-pie, the arrays and the stack the function runs
 * on are mapped below 4 GiB. */
#define _GNU_SOURCE
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#define noinline __attribute__((noinline))
#define __aligned(x) __attribute__((aligned(x)))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define oemd_rodata oem_rodata
#define LIFTD_XLATE(va) (va)
/* the module arrays (OEM .bss copy in the driver), GLOB of the oracle */
static uint32_t glob[1312];
#define oemd_adr_hist_512 (glob + 0)
#define oemd_adr_prod (glob + 512)
#define oemd_adr_block_hist_120 (glob + 1024)
#define oemd_adr_block_prod (glob + 1144)
#define oemd_adr_block_y_24 (glob + 1264)
#define oemd_block_mean_y (glob + 1288)
static noinline uint64_t LD_fix_point_div_32(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static noinline uint64_t LD_fix_point_mult2_32(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static noinline uint64_t LD_tisp_math_exp2(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static noinline uint64_t LD_subsection(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static noinline uint64_t LD_subsection_map(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static noinline uint64_t LD_subsection_up(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static noinline uint64_t LD_subsection_light(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
#include "t23_adr_fpga.inc"
/* FIELDS of t23_adr_fpga_cases.py (words; gam_x / gam_y = 130 halfwords, not in the crc) */
static const int words[16] = { 9, 9, 11, 11, 11, 264, 512, 48, 240, 9, 130, 130, 9, 11, 29, 15 };
static uint32_t *fld[16], *arg;
static ucontext_t uc_main, uc_fn;
static void tramp(void)
{
	LD_Tiziano_adr_fpga((uint32_t)(uintptr_t)fld[0], (uint32_t)(uintptr_t)fld[1], (uint32_t)(uintptr_t)fld[2],
			    (uint32_t)(uintptr_t)fld[3], (uint32_t)(uintptr_t)arg);
}
int main(int argc, char **argv)
{
	uint32_t *mem = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	FILE *exp = argc > 1 ? fopen(argv[1], "r") : NULL;
	static char text[1 << 17];
	char e[32];
	int i, j, k;

	if (!exp || mem == MAP_FAILED || stack == MAP_FAILED)
		return 2;
	for (i = 0, k = 0; i < 16; k += words[i++] + 4)
		fld[i] = mem + k;
	arg = mem + k;
	for (;;) {
		for (i = 0; i < 16; i++)
			for (j = 0; j < words[i]; j++) {
				unsigned int v;

				if (scanf("%u", &v) != 1)
					return i || j;
				if (i == 10 || i == 11)
					((int16_t *)fld[i])[j] = (int16_t)v;
				else
					fld[i][j] = v;
			}
		if (!fgets(e, sizeof e, exp))
			return 3;
		if (!strncmp(e, "skip", 4)) {
			puts("skip");
			continue;
		}
		for (i = 0; i < 1312; i++)
			glob[i] = 0x5a000000u + (i < 1024 ? i % 512 : i < 1264 ? (i - 1024) % 120 : (i - 1264) % 24);
		memset(arg, 0, 64);
		for (i = 4; i < 16; i++)
			arg[i] = (uint32_t)(uintptr_t)fld[i] + (i == 10 || i == 11 ? 2 : 0);
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		for (i = 0, k = 0; i < 16; i++) {
			if (i == 10 || i == 11)
				continue;
			for (j = 0; j < words[i]; j++)
				k += sprintf(text + k, j ? ",%u" : "%u", fld[i][j]);
			k += sprintf(text + k, "|");
		}
		for (i = 0; i < 1312; i++)
			k += sprintf(text + k, i == 512 || i == 1024 || i == 1144 || i == 1264 || i == 1288 ? "|%u" : i ? ",%u" : "%u", glob[i]);
		printf("%08lx\n", crc32(0, (const unsigned char *)text, strlen(text)));
	}
}
