/* Exhaustive host equivalence: old goto-based DVP input format block vs the new vic_dvp_input_fmt (openimp #539).
 * Domain: every mbus code 0..0xffff x every dvp gpio 0..7 x mode 0..3: return value and format must be equal.
 * Messages (pr_err) are not compared; the error return is. */
#include <stdio.h>
#include <stdint.h>
typedef uint32_t u32;
#define pr_err(...) ((void)0)
enum { DVP_PA_LOW_10BIT, DVP_PA_HIGH_10BIT, DVP_PA_12BIT, DVP_PA_LOW_8BIT, DVP_PA_HIGH_8BIT };
enum { SENSOR_DVP_HREF_MODE, SENSOR_DVP_SONY_MODE };
struct tx_isp_dvp_bus { int mode, gpio; };
#define __LINE_DUMMY 0
#include "vic_dvp_old.inc"
#include "vic_dvp_new.inc"
int main(void)
{
	long n = 0, ok = 0; int cls[8] = {0};
	for (unsigned m = 0; m < 0x10000; m++)
		for (int g = 0; g < 8; g++)
			for (int md = 0; md < 4; md++) {
				struct tx_isp_dvp_bus d = { md, g };
				unsigned o = 0xdead, w = 0xbeef;
				int ro = old_dvp_input_fmt(&d, m, &o), rw = vic_dvp_input_fmt(&d, m, &w);
				n++;
				if (ro == rw && (ro ? 1 : o == w)) ok++;
				else if (n - ok < 5) printf("DIFF m=%x g=%d md=%d old=%d/%x new=%d/%x\n", m, g, md, ro, o, rw, w);
				cls[ro ? 7 : 0]++;
			}
	/* openimp #2011: the stock values of the 8-bit Bayer codes and of the unsupported range, by name */
	{
		static const struct { unsigned m; int g, ret; unsigned fmt; } v[] = {
			{ 0x3001, DVP_PA_LOW_8BIT, 0, 0 }, { 0x3002, DVP_PA_LOW_8BIT, 0, 0 },
			{ 0x3001, DVP_PA_HIGH_8BIT, 0, 0x100000 }, { 0x3002, DVP_PA_HIGH_8BIT, 0, 0x100000 },
			{ 0x3001, DVP_PA_LOW_10BIT, -1, 0 }, { 0x3013, DVP_PA_LOW_8BIT, 0, 0 },
			{ 0x3100, DVP_PA_LOW_8BIT, 0, 0 }, { 0x3015, DVP_PA_LOW_8BIT, -1, 0 },
			{ 0x30ff, DVP_PA_LOW_10BIT, -1, 0 }, { 0x3110, DVP_PA_LOW_8BIT, -1, 0 },
			{ 0x2011, DVP_PA_LOW_8BIT, 0, 0xc0000 }, { 0x1008, DVP_PA_LOW_8BIT, 0, 0x80000 },
		};
		for (unsigned i = 0; i < sizeof(v) / sizeof(v[0]); i++) {
			struct tx_isp_dvp_bus d = { SENSOR_DVP_HREF_MODE, v[i].g };
			unsigned w = 0xbeef;
			int r = vic_dvp_input_fmt(&d, v[i].m, &w);
			if (r != v[i].ret || (!r && w != v[i].fmt)) {
				printf("STOCK m=%x g=%d: %d/%x, stock %d/%x\n", v[i].m, v[i].g, r, w, v[i].ret, v[i].fmt);
				ok = -1;
			}
		}
	}
	printf("t31_large vic_dvp_fmt: %ld/%ld equal (%d error, %ld success cases)\n", ok, n, cls[7], n - cls[7]);
	return ok != n;
}
