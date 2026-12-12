/* openimp #539 (worker Z5): host harness for the rewritten T23 subsection (LD_subsection with LD_subsection_map, cut
 * out of driver/t23/tx_isp_t23_adr_oem.inc by t23_subsec_check.sh into t23_subsec.inc).  Reads the cases of
 * t23_subsec_cases.py, runs the function with fix_point_div_32 / fix_point_mult2_32 as C models of the vendor code
 * (bins inside the ext() window of the cases) and prints the crc32 of the canonical result text (out[0..11] and v0
 * in hex, like tools/ko_emu/oracle_t23_subsec.py).  Built -no-pie and run on a stack mapped below 4 GiB: the OEM
 * layer passes 32-bit addresses (also of its stack frames).  argv[1] = "guard" (openimp #1391): the 512 bins sit
 * between PROT_NONE pages (alternately at the end / the start of their page), so any read outside them faults. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#define noinline __attribute__((noinline))
#define EXT 32768
/* vendor fix_point_mult2_32 */
static noinline uint64_t LD_fix_point_mult2_32(uint32_t q, uint32_t x, uint32_t y, uint32_t a3, uint32_t csp)
{
	uint32_t sh = q & 31, mask = 0xffffffffu >> (-q & 31), xi = x >> sh, yi = y >> sh, xf = x & mask, yf = y & mask;

	(void)a3; (void)csp;
	return ((yi * xi) << sh) + yf * xi + xf * yi + ((yf * xf) >> sh);
}
/* vendor fix_point_div_32: integer quotient << q | q fraction bits by restoring division */
static noinline uint64_t LD_fix_point_div_32(uint32_t q, uint32_t a, uint32_t b, uint32_t a3, uint32_t csp)
{
	uint32_t quot = a / b, rem = a - quot * b, s = 0, i = 0;

	(void)a3; (void)csp;
	while (i != q) {
		rem <<= 1;
		if (b < rem) {
			s = s << 1 | 1;
			rem -= b;
			i++;
		} else {
			s <<= 1;
			if (rem != b) {
				i++;
			} else {
				s |= 1;
				s <<= (q - 1 - i) & 31;
				break;
			}
		}
	}
	return (uint32_t)((uint64_t)quot << (q & 63)) | s;
}
static uint64_t LD_subsection_map(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
#include "t23_subsec.inc"
static int16_t kx[130], ky[130];
static uint32_t win[2 * EXT + 512];
static uint32_t cspw[9], outw[12], *bp;
static uint32_t c[7], v0;
static ucontext_t uc_main, uc_fn;
static void tramp(void)
{
	v0 = (uint32_t)LD_subsection((uint32_t)(uintptr_t)outw, c[0], (uint32_t)(uintptr_t)&kx[1], (uint32_t)(uintptr_t)&ky[1],
				     (uint32_t)(uintptr_t)cspw);
}
static int rd(uint32_t *w) { return scanf("%u", w) == 1; }
int main(int argc, char **argv)
{
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	uint32_t w;
	int guard = argc > 1 && !strcmp(argv[1], "guard"), n = 0;
	char *g = mmap(0, 4 * 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	char t[512];
	int i;

	for (i = 0; i < 2 * EXT + 512; i++)
		win[i] = (uint32_t)(((uint64_t)i * 2654435761u) >> 7) & 0xfff;
	if (guard) {
		mprotect(g, 4096, PROT_NONE);
		mprotect(g + 3 * 4096, 4096, PROT_NONE);
	}
	for (;; n++) {
		bp = !guard ? &win[EXT] : (uint32_t *)(void *)(n & 1 ? g + 3 * 4096 - 2048 : g + 4096);
		for (i = 0; i < 7; i++)
			if (!rd(&c[i])) return 0;
		kx[0] = (int16_t)c[5];
		ky[0] = (int16_t)c[6];
		for (i = 0; i < 129; i++) { rd(&w); kx[i + 1] = (int16_t)w; }
		for (i = 0; i < 129; i++) { rd(&w); ky[i + 1] = (int16_t)w; }
		for (i = 0; i < 512; i++) rd(&bp[i]);
		for (i = 0; i < 12; i++) outw[i] = 0x5a5a0000u + i;
		cspw[4] = (uint32_t)(uintptr_t)bp; cspw[5] = c[1]; cspw[6] = c[2]; cspw[7] = c[3]; cspw[8] = c[4];
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		t[0] = 0;
		for (i = 0; i < 12; i++) sprintf(t + strlen(t), "%s%x", i ? "," : "", outw[i]);
		sprintf(t + strlen(t), "|%x", v0);
		printf("%08lx\n", crc32(0, (const unsigned char *)t, strlen(t)));
		for (i = 0; i < 512; i++) win[EXT + i] = (uint32_t)(((uint64_t)(EXT + i) * 2654435761u) >> 7) & 0xfff;
	}
}
