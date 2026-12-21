#include <stdint.h>
#include <string.h>
#include "tx_isp_t41_bcsh.h"
void h_wrap(const int *forward, const int *matrix, const int *inverse, unsigned int hue, int *out)
{
	int tmp[9], result[9], sin_v, cos_v;
	unsigned int frac, i;
	t41_bcsh_multiply(tmp, forward, matrix, 10);
	t41_bcsh_multiply(result, tmp, inverse, 16);
	/* H_adjust: rotate the two chroma rows by (hue-128)*360/256 degrees. */
	frac = hue & 15;
	sin_v = (int)t41_bcsh_itp(frac, 0, 16, t41_bcsh_sin_q16(hue >> 4),
				  t41_bcsh_sin_q16((hue >> 4) + 1));
	cos_v = (int)t41_bcsh_itp(frac, 0, 16, t41_bcsh_sin_q16((hue >> 4) + 4),
				  t41_bcsh_sin_q16((hue >> 4) + 5));
	if (hue < 128) sin_v = -sin_v;
	if (hue - 64U >= 128U) cos_v = -cos_v;
	for (i = 0; i < 3; ++i) {
		long long r1 = result[3+i], r2 = result[6+i];
		tmp[i] = t41_bcsh_round(result[i], 6);
		tmp[3+i] = t41_bcsh_round(cos_v*r1 + sin_v*r2, 22);
		tmp[6+i] = t41_bcsh_round(cos_v*r2 - sin_v*r1, 22);
	}
	for (i = 0; i < 9; ++i) result[i] = tmp[i];
	memcpy(out, result, sizeof(result));
}
