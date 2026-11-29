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
	printf("t31_large vic_dvp_fmt: %ld/%ld equal (%d error, %ld success cases)\n", ok, n, cls[7], n - cls[7]);
	return ok != n;
}
