/* openimp #539 (worker Z): host harness for the rewritten T21 subsection_map (L_subsection_map with the lifted
 * fix_point_div_32 / fix_point_mult2_32 helpers it calls, cut out of driver/t21/tx_isp_t21_adr_oem.inc by
 * t21_submap_check.sh into t21_submap.inc).  Reads the cases of t21_submap_cases.py and prints the crc32 of the
 * result the vendor Unicorn run (tools/ko_emu/oracle_t21_submap.py --freeze) produced.  The OEM layer passes
 * addresses as 32-bit words: built -no-pie, tables below 4 GiB, the function runs on a stack mapped below 4 GiB. */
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
static void __ashldi3(void) { }	/* only its address is taken by the lifted helper */
static uint64_t L_fix_point_div_32(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t L_fix_point_mult2_32(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
#include "t21_submap.inc"
static ucontext_t uc_main, uc_fn;
static uint32_t a0, a1, a2, a3, csp, ret;
static void tramp(void) { ret = (uint32_t)L_subsection_map(a0, a1, a2, a3, csp); }
int main(void)
{
	uint32_t *mem = mmap(0, 1 << 16, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	uint32_t *kx = mem, *ky = mem + 256, *bins = mem + 512, *arg = mem + 1100;
	uint32_t h[8];
	char t[16];
	int i;
	while (scanf("%u", &h[0]) == 1) {
		for (i = 1; i < 8; i++) if (scanf("%u", &h[i]) != 1) return 1;
		kx[0] = h[6]; ky[0] = h[7];
		for (i = 0; i < 129; i++) if (scanf("%u", &kx[1 + i]) != 1) return 1;
		for (i = 0; i < 129; i++) if (scanf("%u", &ky[1 + i]) != 1) return 1;
		for (i = 0; i < 512; i++) if (scanf("%u", &bins[i]) != 1) return 1;
		memset(arg, 0, 64);
		arg[4] = (uint32_t)(uintptr_t)(ky + 1); arg[5] = (uint32_t)(uintptr_t)bins; arg[6] = h[3]; arg[7] = h[4]; arg[8] = h[5];
		a0 = h[0]; a1 = h[1]; a2 = h[2]; a3 = (uint32_t)(uintptr_t)(kx + 1); csp = (uint32_t)(uintptr_t)arg;
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		snprintf(t, sizeof t, "%u", ret);
		printf("%08lx\n", crc32(0, (const unsigned char *)t, strlen(t)));
	}
	return 0;
}
