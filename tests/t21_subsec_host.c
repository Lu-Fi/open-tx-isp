/* openimp #539 (worker Z): host harness for the rewritten T21 subsection (L_subsection with L_subsection_map and the lifted
 * fix_point_div_32 / fix_point_mult2_32 helpers it calls, cut out of driver/t21/tx_isp_t21_adr_oem.inc by
 * t21_subsec_check.sh into t21_subsec.inc).  Reads the cases of t21_subsec_cases.py and prints the crc32 of the
 * result the vendor Unicorn run (tools/ko_emu/oracle_t21_subsec.py --freeze) produced.  The OEM layer passes
 * addresses as 32-bit words (argv[1] = "guard", openimp #1434: the 512 bins sit between PROT_NONE pages, alternately at
 * the end / the start of their page, so any read outside them faults): built -no-pie, tables below 4 GiB, the function runs on a stack mapped below 4 GiB. */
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
#include "t21_subsec.inc"
static ucontext_t uc_main, uc_fn;
static uint32_t a0, a1, a2, a3, csp, ret;
static void tramp(void) { ret = (uint32_t)L_subsection(a0, a1, a2, a3, csp); }
int main(int argc, char **argv)
{
	uint32_t *mem = mmap(0, 1 << 24, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	/* same offsets as the KoEmu heap of the oracle (16-byte aligned allocations): stock bin reads outside the 512 bins
	 * (split points outside 0..4095) then see the same memory on both sides */
	uint32_t *kx = mem, *ky = mem + 528 / 4, *bins = mem + (1056 + 4 * 16384) / 4, *out = mem + 134176 / 4, *arg = mem + 134240 / 4;
	uint32_t h[6];
	int guard = argc > 1 && !strcmp(argv[1], "guard"), n = 0;
	size_t gsz = (size_t)256 << 20;
	char *g = mmap(0, gsz, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT | MAP_NORESERVE, -1, 0), *gp = g + gsz / 2;
	char t[160];
	int i;
	if (guard) {
		mprotect(gp, 4096, PROT_READ | PROT_WRITE);	/* one readable page in 256 MiB of PROT_NONE */
	}
	for (; scanf("%u", &h[0]) == 1; n++) {
		if (guard) bins = (uint32_t *)(void *)(n & 1 ? gp + 4096 - 2048 : gp);
		for (i = 1; i < 6; i++) if (scanf("%u", &h[i]) != 1) return 1;
		kx[0] = h[4]; ky[0] = h[5];
		for (i = 0; i < 129; i++) if (scanf("%u", &kx[1 + i]) != 1) return 1;
		for (i = 0; i < 129; i++) if (scanf("%u", &ky[1 + i]) != 1) return 1;
		for (i = 0; i < 512; i++) if (scanf("%u", &bins[i]) != 1) return 1;
		for (i = 0; i < 9; i++) if (scanf("%u", &out[i]) != 1) return 1;
		memset(arg, 0, 64);
		arg[4] = (uint32_t)(uintptr_t)bins; arg[5] = h[1]; arg[6] = h[2]; arg[7] = h[3];
		a0 = (uint32_t)(uintptr_t)out; a1 = h[0]; a2 = (uint32_t)(uintptr_t)(kx + 1); a3 = (uint32_t)(uintptr_t)(ky + 1);
		csp = (uint32_t)(uintptr_t)arg;
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		snprintf(t, sizeof t, "%u|%u,%u,%u,%u,%u,%u,%u,%u,%u", ret, out[0], out[1], out[2], out[3], out[4], out[5], out[6], out[7], out[8]);
		printf("%08lx\n", crc32(0, (const unsigned char *)t, strlen(t)));
	}
	return 0;
}
