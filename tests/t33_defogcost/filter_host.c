/*
 * openimp #1322: t32_defog_img_filter (driver/t32/tx_isp_t32_defog.h, window clamped to the 10 x 18 grid once
 * per cell like the vendor tisp_defog_img_filter25 / _filter9) against the plain per-tap reference (each tap
 * outside the grid dropped), for radius 1 and 2, random and edge kernels (corner taps only, zero, all 255).
 * Exit 0 = equal on every cell of every case.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "tx_isp_t32_defog.h"

static void ref_filter(const u8 *img, u8 *out, const u8 *k, int rad)
{
	int kw = 2 * rad + 1, ctr = rad * kw + rad, r, c, dr, dc;

	for (r = 0; r < 10; r++)
		for (c = 0; c < 18; c++) {
			u32 sum = 0, wsum = 0;

			for (dr = -rad; dr <= rad; dr++)
				for (dc = -rad; dc <= rad; dc++) {
					if (r + dr < 0 || r + dr > 9 || c + dc < 0 || c + dc > 17)
						continue;
					wsum += k[ctr + dr * kw + dc];
					sum += (u32)img[(r + dr) * 18 + c + dc] * k[ctr + dr * kw + dc];
				}
			out[r * 18 + c] = (u8)(wsum ? (sum + (wsum >> 1)) / wsum : 0xffffffffU);
		}
}

int main(void)
{
	u8 img[180], a[180], b[180], k[25];
	int i, n, bad = 0, cases = 0;

	srand(1322);
	for (n = 0; n < 4000; n++) {
		int rad = 1 + (n & 1), kn = (2 * rad + 1) * (2 * rad + 1), kind = (n >> 1) % 6;

		for (i = 0; i < 180; i++)
			img[i] = (u8)rand();
		for (i = 0; i < 25; i++)
			k[i] = kind == 0 ? 0 : kind == 1 ? 255 : (u8)rand();
		if (kind == 2 || kind == 3) {	/* one corner tap only: the grid corner cells get no weight */
			memset(k, 0, sizeof(k));
			k[kind == 2 ? 0 : kn - 1] = (u8)(1 + rand() % 255);
		}
		if (kind == 4)			/* one edge column only */
			for (i = 0; i < kn; i++)
				k[i] = i % (2 * rad + 1) == 2 * rad ? (u8)rand() : 0;
		ref_filter(img, a, k, rad);
		memcpy(b, img, sizeof(b));
		t32_defog_img_filter(b, b, k, rad);	/* in place, as the driver calls it */
		cases++;
		if (memcmp(a, b, sizeof(a))) {
			if (bad < 3)
				for (i = 0; i < 180; i++)
					if (a[i] != b[i]) {
						printf("case %d rad %d kind %d cell %d,%d: ref %u ours %u\n", n, rad, kind, i / 18, i % 18, a[i], b[i]);
						break;
					}
			bad++;
		}
	}
	printf("t32_defog_filter: %d cases, %d differ\n", cases, bad);
	return bad != 0;
}
