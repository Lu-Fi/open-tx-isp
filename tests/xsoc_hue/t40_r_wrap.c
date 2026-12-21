#include <stdint.h>
#include <string.h>
extern uint64_t fix_point_mult2_32(int32_t, int32_t, int32_t);
static inline int32_t t40_bcsh_smul(uint32_t a, uint32_t b, unsigned int shift)
{
	int32_t s = ((int32_t)a < 0) != ((int32_t)b < 0) ? -1 : 1;
	uint32_t ma = (int32_t)a < 0 ? 0U - a : a, mb = (int32_t)b < 0 ? 0U - b : b;

	return (int32_t)((uint32_t)s * (uint32_t)fix_point_mult2_32(16, (int32_t)ma, (int32_t)(mb << shift)));
}

/* x / 64 rounded towards zero */
static inline uint32_t t40_bcsh_div64(uint32_t v)
{
	if ((int32_t)v < 0)
		return 0U - (uint32_t)((int32_t)(0U - v) >> 6);
	return (uint32_t)((int32_t)v >> 6);
}

static void t40_bcsh_rgbyuv(uint32_t *out, const uint32_t *m, const uint32_t *c, const uint32_t *minv, uint32_t hue)
{
	uint32_t row[3], snap[9], cosv, sinv, s;
	unsigned int r, i, k;

	for (r = 0; r < 3; r++) {
		for (i = 0; i < 3; i++) {
			row[i] = 0;
			for (k = 0; k < 3; k++)
				row[i] += (uint32_t)t40_bcsh_smul(m[3 * r + k], c[3 * k + i], 6);
		}
		for (i = 0; i < 3; i++) {
			out[3 * r + i] = 0;
			for (k = 0; k < 3; k++)
				out[3 * r + i] += (uint32_t)t40_bcsh_smul(row[k], minv[3 * k + i], 0);
		}
	}
	if (hue == 60) {
		sinv = 0;
		cosv = 0x10000;
		s = 1;
	} else if (hue < 60) {
		cosv = (hue << 15) / 60 + 0x8000;
		sinv = 56756 - hue * 56756 / 60;
		s = 0xffffffffU;
	} else {
		cosv = 0x10000 - ((hue - 60) << 15) / 60;
		sinv = (hue - 60) * 56756 / 60;
		s = 1;
	}
	memcpy(snap, out, sizeof(snap));
	for (i = 3; i < 6; i++)
		out[i] = (uint32_t)t40_bcsh_smul(cosv, snap[i], 0) + s * (uint32_t)t40_bcsh_smul(sinv, snap[i + 3], 0);
	for (i = 6; i < 9; i++)
		out[i] = (0U - s) * (uint32_t)t40_bcsh_smul(sinv, snap[i - 3], 0) + (uint32_t)t40_bcsh_smul(cosv, snap[i], 0);
	for (i = 0; i < 9; i++)
		out[i] = t40_bcsh_div64(out[i]);
}
void r_wrap(uint32_t *o, const uint32_t *m, const uint32_t *c, const uint32_t *mi, uint32_t hue) { t40_bcsh_rgbyuv(o, m, c, mi, hue); }
