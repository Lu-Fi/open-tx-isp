/* SPDX-License-Identifier: GPL-2.0 */
/*
 * V4L2 sensor bridges (T10, T20, T31, T41): analogue gain steps (openimp #2654, #2656).
 *
 * The AE works in log2(gain) Q16 and hands the sensor a 16 bit code. The code
 * is the index into the steps the sensor driver really has. What the value of
 * V4L2_CID_ANALOGUE_GAIN means is up to the sensor driver:
 *  - minimum 1024: linear gain in Q10. The steps are read from the driver, its
 *    try_ctrl rounds down to the next one.
 *  - minimum 0: index into the vendor's gain table; V4L2 does not tell the
 *    gains, so the table has to be known here by sensor name.
 * No kernel calls in here: tests/check_v4l2_gain_2654.sh runs it on the host.
 */
#ifndef __TX_ISP_V4L2_GAIN_H__
#define __TX_ISP_V4L2_GAIN_H__

#define TX_V4L2_GAIN_UNITY_Q10	1024U
#define TX_V4L2_GAIN_STEPS_MAX	400U	/* 1/64 per step up to 512x */

struct tx_v4l2_gain_steps {
	u32 num;
	u32 max_log2;			/* attr->max_again */
	u32 log2_q16[TX_V4L2_GAIN_STEPS_MAX];
	u32 val[TX_V4L2_GAIN_STEPS_MAX];	/* control value of the step */
};

/* value the sensor driver makes of a requested one (its try_ctrl) */
typedef u32 (*tx_v4l2_gain_try_fn)(void *ctx, u32 val);

/* gc8613.c sensor_again_lut; the vendor's max_again is 6.0, 26th step unused */
static const u32 tx_v4l2_gain_gc8613[] = {
	0, 13726, 32233, 46808, 64046, 75349, 88967, 107731,
	124574, 140885, 158178, 174907, 192261, 200230, 216516, 234943,
	254951, 264333, 281526, 298237, 313457, 330767, 347287, 365304,
	382780, 399272,
};

/* sc5336.c and sc2336.c sensor_again_lut, max_again 327680 (32x) */
static const u32 tx_v4l2_gain_sc[] = {
	0, 2886, 5776, 8494, 11136, 13706, 16287, 18723, 21097,
	23414, 25746, 27953, 30109, 32217, 34345, 36361, 38336, 40270,
	42226, 44082, 45904, 47690, 49500, 51220, 52910, 54571, 56254,
	57857, 59433, 60984, 62558, 64059, 65536, 68422, 71312, 74030,
	76672, 79242, 81823, 84259, 86633, 88950, 91282, 93489, 95645,
	97753, 99881, 101897, 103872, 105806, 107762, 109618, 111440, 113226,
	115036, 116756, 118446, 120107, 121790, 123393, 124969, 126520, 128094,
	129595, 131072, 133958, 136848, 139566, 142208, 144778, 147359, 149795,
	152169, 154486, 156818, 159025, 161181, 163289, 165417, 167433, 169408,
	171342, 173298, 175154, 176976, 178762, 180572, 182292, 183982, 185643,
	187326, 188929, 190505, 192056, 193630, 195131, 196608, 199494, 202384,
	205102, 207744, 210314, 212895, 215331, 217705, 220022, 222354, 224561,
	226717, 228825, 230953, 232969, 234944, 236878, 238834, 240690, 242512,
	244298, 246108, 247828, 249518, 251179, 252862, 254465, 256041, 257592,
	259166, 260667, 262144, 265030, 267920, 270638, 273280, 275850, 278431,
	280867, 283241, 285558, 287890, 290097, 292253, 294361, 296489, 298505,
	300480, 302414, 304370, 306226, 308048, 309834, 311644, 313364, 315054,
	316715, 318398, 320001, 321577, 323128, 324702, 326203, 327680,
};

/* jxf23.c sensor_again_lut, max_again 324678 (31x); register 0x00 takes the index as is */
static const u32 tx_v4l2_gain_jxf23[] = {
	0, 5731, 11136, 16248, 21097, 25710, 30109, 34312, 38336, 42195,
	45904, 49472, 52910, 56228, 59433, 62534, 65536, 71267, 76672, 81784,
	86633, 91246, 95645, 99848, 103872, 107731, 111440, 115008, 118446, 121764,
	124969, 128070, 131072, 136803, 142208, 147320, 152169, 156782, 161181, 165384,
	169408, 173267, 176976, 180544, 183982, 187300, 190505, 193606, 196608, 202339,
	207744, 212856, 217705, 222318, 226717, 230920, 234944, 238803, 242512, 246080,
	249518, 252836, 256041, 259142, 262144, 267875, 273280, 278392, 283241, 287854,
	292253, 296456, 300480, 304339, 308048, 311616, 315054, 318372, 321577, 324678,
};

static const struct {
	const char *name;
	const u32 *log2_q16;
	u32 num;
	u32 max_log2;
} tx_v4l2_gain_index_tables[] = {
	{ "gc8613", tx_v4l2_gain_gc8613, ARRAY_SIZE(tx_v4l2_gain_gc8613), 6U << 16 },
	{ "sc5336", tx_v4l2_gain_sc, ARRAY_SIZE(tx_v4l2_gain_sc), 327680 },
	{ "sc2336", tx_v4l2_gain_sc, ARRAY_SIZE(tx_v4l2_gain_sc), 327680 },
	{ "jxf23", tx_v4l2_gain_jxf23, ARRAY_SIZE(tx_v4l2_gain_jxf23), 324678 },
};

/* log2(val / 1024) in Q16, val >= 1024 */
static u32 tx_v4l2_gain_log2_q10(u32 val)
{
	u64 m = val;
	u32 r = 0, bit;

	while (m >= 2 * TX_V4L2_GAIN_UNITY_Q10) {
		m >>= 1;
		r += 1U << 16;
	}
	/* mantissa 1.0 .. 2.0 in Q30, from the full value */
	m = ((u64)val << 20) >> (r >> 16);
	for (bit = 1U << 15; bit; bit >>= 1) {
		m = (m * m) >> 30;
		if (m >= 2ULL << 30) {
			m >>= 1;
			r += bit;
		}
	}
	return r;
}

/* Walk up the driver's steps; without rounding in the driver: 1/64 per step. */
static int tx_v4l2_gain_steps_linear(struct tx_v4l2_gain_steps *g, u32 max,
				 tx_v4l2_gain_try_fn try_val, void *ctx)
{
	u32 cur = try_val(ctx, TX_V4L2_GAIN_UNITY_Q10);

	if (cur < TX_V4L2_GAIN_UNITY_Q10)
		return -EINVAL;
	for (;;) {
		u32 lo, hi, next;

		g->val[g->num] = cur;
		g->log2_q16[g->num++] = tx_v4l2_gain_log2_q10(cur);
		if (cur >= max || g->num == TX_V4L2_GAIN_STEPS_MAX)
			break;
		/* smallest request above cur that gives a higher step */
		lo = min_t(u32, cur + (cur >> 6), max);
		hi = max;
		if (try_val(ctx, hi) <= cur)
			break;
		while (lo < hi) {
			u32 mid = lo + (hi - lo) / 2;

			if (try_val(ctx, mid) > cur)
				hi = mid;
			else
				lo = mid + 1;
		}
		next = try_val(ctx, lo);
		if (next <= cur)
			break;
		cur = next;
	}
	g->max_log2 = g->log2_q16[g->num - 1];
	return 0;
}

/*
 * Fill the steps for a sensor whose gain control runs from min to max.
 * -ENOENT: unit not known; the sensor then stays at its lowest gain and the
 * AE is told so.
 */
static int tx_v4l2_gain_steps_init(struct tx_v4l2_gain_steps *g, const char *name,
			       u32 min, u32 max, tx_v4l2_gain_try_fn try_val,
			       void *ctx)
{
	u32 i, n;

	g->num = 0;
	if (min == TX_V4L2_GAIN_UNITY_Q10 &&
	    !tx_v4l2_gain_steps_linear(g, max, try_val, ctx))
		return 0;

	for (i = 0; !min && i < ARRAY_SIZE(tx_v4l2_gain_index_tables); i++) {
		if (strcmp(name, tx_v4l2_gain_index_tables[i].name))
			continue;
		for (n = 0; n < tx_v4l2_gain_index_tables[i].num && n <= max; n++) {
			if (tx_v4l2_gain_index_tables[i].log2_q16[n] >
			    tx_v4l2_gain_index_tables[i].max_log2)
				break;
			g->log2_q16[n] = tx_v4l2_gain_index_tables[i].log2_q16[n];
			g->val[n] = n;
		}
		g->num = n;
		g->max_log2 = tx_v4l2_gain_index_tables[i].max_log2;
		return 0;
	}

	g->num = 1;
	g->log2_q16[0] = 0;
	g->val[0] = min;
	g->max_log2 = 0;
	return -ENOENT;
}

/* Vendor alloc_again rule: the highest step not above the request. */
static u32 tx_v4l2_gain_steps_alloc(const struct tx_v4l2_gain_steps *g, u32 isp_gain,
				u32 *code)
{
	u32 lo = 0, hi = g->num - 1;

	while (lo < hi) {
		u32 mid = (lo + hi + 1) / 2;

		if (g->log2_q16[mid] <= isp_gain)
			lo = mid;
		else
			hi = mid - 1;
	}
	*code = lo;
	return g->log2_q16[lo];
}

#endif
