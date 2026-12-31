/* Host test of driver/t41/tx_isp_t41_v4l2_mbus.h (openimp #2668), see check_t41_v4l2_mbus_2668.sh */
#include <linux/media-bus-format.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint16_t u16;
typedef uint32_t u32;
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#include "tx_isp_t41_v4l2_mbus.h"

/* isp_mbus_to_bayer of the core: order BGGR = 1, GBRG = 3, GRBG = 2, RGGB = 0, depth in bits 16..17 */
static u32 core_bayer(u32 vi)
{
	static const unsigned char order[4] = { 1, 3, 2, 0 };

	return ((vi - 0x5200) >> 2) << 16 | order[(vi - 0x5200) & 3];
}

#define BGGR 1
#define GBRG 3
#define GRBG 2
#define RGGB 0
#define T(o, d) { MEDIA_BUS_FMT_S##o##d##_1X##d, o, d, #o #d }
static const struct { u32 mbus, order, depth; const char *name; } want[] = {
	T(BGGR, 8), T(GBRG, 8), T(GRBG, 8), T(RGGB, 8),
	T(BGGR, 10), T(GBRG, 10), T(GRBG, 10), T(RGGB, 10),
	T(BGGR, 12), T(GBRG, 12), T(GRBG, 12), T(RGGB, 12),
};

int main(void)
{
	unsigned int i;
	int bad = 0;

	for (i = 0; i < ARRAY_SIZE(want); i++) {
		const struct t41_v4l2_mbus *m = t41_v4l2_mbus_find(want[i].mbus);
		u32 raw = (want[i].depth - 8) / 2;

		if (!m || m->vi_fmt < 0x5200 || m->vi_fmt > 0x520b ||
		    core_bayer(m->vi_fmt) != (raw << 16 | want[i].order) || m->csi_fmt != raw) {
			printf("FAIL: %s: core gets 0x%x, CSI %u\n", want[i].name, m ? m->vi_fmt : 0, m ? m->csi_fmt : 0);
			bad = 1;
		}
	}
	if (t41_v4l2_mbus_find(MEDIA_BUS_FMT_UYVY8_1X16) || t41_v4l2_mbus_find(0) || t41_v4l2_mbus_find(MEDIA_BUS_FMT_SRGGB14_1X14)) {
		puts("FAIL: a format the core cannot take is accepted");
		bad = 1;
	}
	return bad;
}
