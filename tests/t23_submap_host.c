/* openimp #539 (worker Z5): host harness for the rewritten T23 subsection_map (LD_subsection_map, cut out of
 * driver/t23/tx_isp_t23_adr_oem.inc by t23_submap_check.sh into t23_submap.inc).  Reads the cases of
 * t23_submap_cases.py, runs the function with fix_point_div_32 / fix_point_mult2_32 as C models of the vendor code and
 * prints the crc32 of the result ("%u", like tools/ko_emu/oracle_t23_submap.py).  Built -no-pie: the OEM layer passes
 * the tables as 32-bit addresses. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#define noinline __attribute__((noinline))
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
#include "t23_submap.inc"
static int16_t kx[130], ky[130];
static int32_t bins[512];
static uint32_t cspw[10];
static int rd(uint32_t *w) { return scanf("%u", w) == 1; }
int main(void)
{
	uint32_t c[9], w, r;
	char t[16];
	int i;

	for (;;) {
		for (i = 0; i < 9; i++)
			if (!rd(&c[i])) return 0;
		kx[0] = (int16_t)c[7];
		ky[0] = (int16_t)c[8];
		for (i = 0; i < 129; i++) { rd(&w); kx[i + 1] = (int16_t)w; }
		for (i = 0; i < 129; i++) { rd(&w); ky[i + 1] = (int16_t)w; }
		for (i = 0; i < 512; i++) { rd(&w); bins[i] = (int32_t)w; }
		cspw[4] = (uint32_t)(uintptr_t)&ky[1]; cspw[5] = (uint32_t)(uintptr_t)bins;
		cspw[6] = c[3]; cspw[7] = c[4]; cspw[8] = c[5]; cspw[9] = c[6];
		r = (uint32_t)LD_subsection_map(c[0], c[1], c[2], (uint32_t)(uintptr_t)&kx[1], (uint32_t)(uintptr_t)cspw);
		sprintf(t, "%u", r);
		printf("%08lx\n", crc32(0, (const unsigned char *)t, strlen(t)));
	}
}
