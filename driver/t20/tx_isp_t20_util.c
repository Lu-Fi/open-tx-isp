/* Apical firmware of the T10 / T20: fixed point, logarithm, interpolation */
#include "tx_isp_t20_int.h"

#include "../include/tx_isp/tx_isp_modulation.h"

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016760 origin=model_output original=calc_modulation_u16 */
uint32_t calc_modulation_u16(uint16_t val, uint16_t *table, int32_t count)
{
	/*
	 * The recovered branch conditions were reversed and the upper sample was
	 * dropped from the weighted sum.  T20 uses the same packed { x, y }
	 * modulation ABI as the proven T30 path, so share its host-tested helper.
	 */
	return tx_isp_modulate_pairs_u16(val, table, count);
}

uint32_t calc_adjust_modulation_u16(uint32_t x, uint32_t target_min,
	uint32_t target_max, uintptr_t table, uint32_t count)
{
	return tx_isp_modulate_pairs_adjusted_u16((u16)x, (u16)target_min,
		(u16)target_max, (const u16 *)table, count);
}

uint32_t calc_scaled_modulation_u16(int16_t x, int16_t target_min,
	int16_t target_max, int16_t *table, int32_t count)
{
	return tx_isp_modulate_pairs_scaled_u16((u16)x, (u16)target_min,
		(u16)target_max, (const u16 *)table, count);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016b90 origin=model_output original=calc_equidistant_modulation_u16 */
uint32_t calc_equidistant_modulation_u16(uint16_t pos, uint16_t *table, uint16_t len)
{
    uint32_t *p = pos & 0xffff;
    uint32_t l = len & 0xffff;

    if (p == 0)
        return (uint32_t)table[0];

    if (p == 0xffff)
        return (uint32_t)table[l - 1];

    if (l == 1)
        return (uint32_t)table[0];

    /* OEM 0x16230: the step is used as a u16 (len 2 gives 0x10000 -> 0
     * -> table[0]) and the upper node gets the fractional weight */
    uint32_t step = (0x10000 / (l - 1)) & 0xffff;
    if (step == 0)
        return (uint32_t)table[0];

    uint32_t idx = ((uintptr_t)p / step) & 0xffff;
    int32_t rem = (int32_t)(((uintptr_t)p - idx * step) << 8);
    uint32_t f = (uint32_t)(rem / (int32_t)step) & 0xffff;

    uint32_t lo = (uint32_t)table[idx];
    uint32_t hi = (uint32_t)table[idx + 1];

    int32_t result = (int32_t)(hi * f + lo * (256 - f));
    if (result < 0)
        result += 255;

    return (uint32_t)((uint16_t)(result >> 8));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016d18 origin=model_output original=calc_inv_equidistant_modulation_u16 */
uint32_t calc_inv_equidistant_modulation_u16(uint16_t value, uint16_t *table, uint16_t count)
{
	/* vendor 0x16548 (tx-isp-t10.ko, same in tx-isp-t20.ko), openimp #631: the segment search stops at
	 * the first node above the value (the lift stopped at the first node at or below it), and both
	 * divisions are signed (div). */
	uint32_t v = value;
	uint32_t n = count;
	uint32_t i;
	uint32_t step;
	uint32_t hi;
	uint32_t lo;
	uint32_t frac;
	int32_t interp;

	if (!(table[0] < v))
		return 0;
	if (!(v < table[n - 1]))
		return 0xffff;
	if (n == 1)
		return 0;
	for (i = 1; (int32_t)i < (int32_t)n; i++)
		if (v < table[i])
			break;
	step = (uint32_t)((int32_t)0x10000 / (int32_t)(n - 1));
	hi = table[i];
	lo = table[i - 1];
	if (hi == lo)
		return (step * i) & 0xffff;
	frac = (uint32_t)((int32_t)((v - lo) << 8) / (int32_t)(hi - lo)) & 0xffff;
	step &= 0xffff;
	interp = (int32_t)(step * (i - 1) * (0x100 - frac) + step * i * frac);
	if (interp < 0)
		interp += 0xff;
	return (uint32_t)(interp >> 8) & 0xffff;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016f30 origin=model_output original=leading_one_position */
int32_t leading_one_position(uint32_t value)
{
	int32_t result;

	if (value < 0x10000)
		result = 0;
	else {
		value >>= 16;
		result = 16;
	}

	/* OEM 0x165d0: four independent halving steps (16/8/4/2/1); an
	 * else-if here skipped the 4-bit step after the 8-bit one */
	if (value >= 0x100) {
		value >>= 8;
		result += 8;
	}
	if (value >= 16) {
		value >>= 4;
		result += 4;
	}

	if (value >= 4) {
		value >>= 2;
		result += 2;
	}

	if (value >= 2)
		result += 1;

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000170b4 origin=model_output original=math_exp2 */
uint32_t math_exp2(int32_t value, char in_frac_bits, char out_frac_bits)
{
	/*
	 * OEM 0x16754: 2^x from the 33-entry Q30 _pow2_lut with MIPS shift
	 * semantics (sllv/srlv use the low five bits).  The final right shift
	 * (30 - integer part - out) & 31 makes small negative inputs work:
	 * integer part 0xffff (-1) shifts by one more bit, so 2^-0.1 in Q8 is
	 * 238.  The shared tx_isp_exp2_u32() rejects these inputs and returns
	 * 0; iridix_fsm_process_interrupt() feeds it the (negative) exposure
	 * change of the frame and wrote a gain of 0 to 0x3dc whenever the
	 * exposure went down.
	 */
	static const uint32_t pow2_lut[33] = {
		0x40000000U, 0x4166c34cU, 0x42d561b4U, 0x444c0740U,
		0x45cae0f2U, 0x47521cc6U, 0x48e1e9baU, 0x4a7a77d4U,
		0x4c1bf829U, 0x4dc69cddU, 0x4f7a9930U, 0x51382182U,
		0x52ff6b55U, 0x54d0ad5aU, 0x56ac1f75U, 0x5891fac1U,
		0x5a82799aU, 0x5c7dd7a4U, 0x5e8451d0U, 0x60962665U,
		0x62b39509U, 0x64dcdec3U, 0x6712460bU, 0x69540ec9U,
		0x6ba27e65U, 0x6dfddbccU, 0x70666f76U, 0x72dc8374U,
		0x75606374U, 0x77f25cceU, 0x7a92be8bU, 0x7d41d96eU,
		0x80000000U,
	};
	uint32_t x = (uint32_t)value;
	uint32_t in_bits = (uint8_t)in_frac_bits;
	uint32_t out_bits = (uint8_t)out_frac_bits;
	uint32_t frac = x & ((1U << (in_bits & 31)) - 1);
	uint32_t shift = (30 - (x >> (in_bits & 31)) - out_bits) & 31;
	uint32_t interp_bits, idx, lo, hi;

	if (in_bits < 6)
		return pow2_lut[(frac << ((5 - in_bits) & 31)) & 31] >> shift;

	interp_bits = (in_bits - 5) & 31;
	idx = (frac >> interp_bits) & 31;
	lo = pow2_lut[idx];
	hi = pow2_lut[idx + 1];
	return (lo + (uint32_t)(((uint64_t)(hi - lo) * (frac & ((1U << interp_bits) - 1))) >> interp_bits)) >> shift;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017198 origin=model_output original=sqrt32 */
int32_t sqrt32(int32_t value)
{
	int32_t bit = 0;
	int32_t result = 0;

	do {
		int32_t candidate = (0x8000 >> (bit & 0x1f)) + result;
		bit++;
		if ((uint32_t)value >= (uint32_t)(candidate * candidate))
			result = candidate & 0xffff;
	} while (bit != 0x10);

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001720c origin=model_output original=log16 */
uint32_t log16(uint32_t value)
{
	uint32_t x = value & 0xffff;
	uint32_t x16 = x << 4;
	uint32_t *bit = 0;
	uint32_t result = 0;
	uint32_t pow = 1;

	do {
		uint32_t above = (int32_t)pow < (int32_t)x;
		if (above) {
			uint32_t bitpos = (uintptr_t)bit & 0xff;
			uint32_t lo = (uint32_t)((int32_t)x16 / (int32_t)pow);
			result = (bitpos << 4) - 16 + lo;
			result &= 0xff;
		}
		bit = (void *)(uintptr_t)((uintptr_t)bit + (1));
		pow = 1 << ((uintptr_t)bit & 0x1f);
	} while (bit != 0x10);

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017298 origin=model_output original=math_log2 */
int32_t math_log2(uint32_t value, char iter_bits, char out_frac_bits)
{
	uint32_t iterations = (uint8_t)iter_bits;
	uint32_t out_shift = (uint8_t)out_frac_bits;

	if (value == 0)
		return 0;

	int32_t pos = leading_one_position(value);
	uint32_t mant;

	if (pos >= 0x10)
		mant = value >> ((pos - 0xf) & 0x1f);
	else
		mant = value << ((0xf - pos) & 0x1f);

	int32_t frac_bits = 0;

	for (int32_t i = 0; (uintptr_t)i < (int32_t)iterations; i += 1) {
		int32_t sq = (int32_t)(mant * mant);
		frac_bits <<= 1;

		if (sq >= 0)
			mant = (uint32_t)sq >> 0xf;
		else {
			frac_bits += 1;
			mant = (uint32_t)sq >> 0x10;
		}
	}

	return (int32_t)(((mant & 0x7fff) >> ((0xf - out_shift) & 0x1f)) |
			((uint32_t)(frac_bits + (pos << (iterations & 0x1f))) << (out_shift & 0x1f)));
}

int32_t GET_API2FRM_IDX(void)
{
	return (int32_t)(uintptr_t)t20_api2frm_idx;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002bfdc origin=model_output original=get_point */
uint16_t *get_point(uint16_t *out)
{
	struct t20_awb_point *point = (struct t20_awb_point *)out;
	uint32_t depth = *(uint8_t *)(uintptr_t)_GET_UCHAR_PTR(262);

	if (depth) {
		point->x = (uint16_t)(fifo_rg_avg / depth);
		point->y = (uint16_t)(fifo_gb_avg / depth);
	} else {
		point->x = (uint16_t)fifo_rg_avg;
		point->y = (uint16_t)fifo_gb_avg;
	}
	point->value = 0;
	return out;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002c060 origin=model_output original=interpl */
int32_t interpl(int32_t x0, int32_t x1, int32_t y0, int32_t x2, int32_t y1)
{
	if (x2 == x1)
		return y0;
	return y0 + (y1 - y0) * (x0 - x1) / (x2 - x1);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002c09c origin=model_output original=init_interp_2d_point */
struct t20_awb_point *init_interp_2d_point(struct t20_awb_point *point, int32_t x_idx, int32_t y_idx, void *table, int16_t *x_axis, int16_t *y_axis)
{
	uint32_t len = _GET_LEN(226);
	/* 0: below the axis, 1: on it, 2: above it.  As in the firmware a
	 * negative index compares as unsigned and lands above the axis. */
	uint32_t where_x = len < (uint32_t)x_idx ? 2 : x_idx >= 0;
	uint32_t where_y = len < (uint32_t)y_idx ? 2 : y_idx >= 0;
	uint16_t x;
	uint16_t y;

	if (where_x == 0) {
		x_idx = 0;
		x = (uint16_t)x_axis[0] - 20;
	} else if (where_x == 2) {
		x_idx = len - 1;
		x = (uint16_t)x_axis[x_idx] + 20;
	} else {
		x = (uint16_t)x_axis[x_idx];
	}
	if (where_y == 0) {
		y_idx = 0;
		y = (uint16_t)y_axis[0] - 20;
	} else if (where_y == 2) {
		y_idx = len - 1;
		y = (uint16_t)y_axis[y_idx] + 20;
	} else {
		y = (uint16_t)y_axis[y_idx];
	}
	point->value = ((int16_t *)table)[y_idx * len + x_idx];
	point->x = x;
	point->y = y;
	return point;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002c1fc origin=model_output original=get_index */
int32_t get_index(int32_t value, void *axis_ptr)
{
	uint32_t len = _GET_LEN(226);
	int16_t *axis = axis_ptr;
	uint32_t i;

	for (i = 1; i < len; i++)
		if (value < axis[i])
			return i - 1;
	return len - 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002c4ec origin=model_output original=init_interp_2d_point_LUT */
struct t20_awb_point *init_interp_2d_point_LUT(struct t20_awb_point *point, int32_t x_idx, int32_t y_idx, int32_t x_start, int16_t x_end, int16_t x_step, int16_t y_start, int16_t y_end, int16_t y_step, void *table)
{
	uint32_t len = _GET_LEN(226);
	int16_t x0 = (int16_t)x_start;
	uint16_t x;
	uint16_t y;

	if (x_idx < 0) {
		x = x0 - 20;
		x_idx = 0;
	} else if ((uint32_t)x_idx < len) {
		x = x_step * x_idx + x0;
	} else {
		x_idx = len - 1;
		x = x_end + 20;
	}
	if (y_idx < 0) {
		y = y_start - 20;
		y_idx = 0;
	} else if ((uint32_t)y_idx < len) {
		y = y_step * y_idx + y_start;
	} else {
		y_idx = len - 1;
		y = y_end + 20;
	}
	point->value = ((int16_t *)table)[y_idx * len + x_idx];
	point->x = x;
	point->y = y;
	return point;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002ce54 origin=model_output original=compute_weight */
int32_t compute_weight(int32_t ratio, int32_t offset, void *valid_flags, int32_t *weights, void *factors, void *fsm)
{
	uint16_t count = *(uint16_t *)((char *)fsm + 16);
	uint16_t *zone = (uint16_t *)((char *)fsm + 88);
	uint8_t *valid = valid_flags;
	uint8_t *factor = factors;
	int32_t i;

	for (i = 0; (uint16_t)i < count; i++, zone += 4, weights++) {
		int32_t product;
		int32_t sign;
		int32_t limit;

		if (zone[0] == 0 || zone[1] == 0 || offset == 0x100)
			continue;
		product = (zone[0] - ratio) * (ratio - 0x100);
		sign = product < 0 ? -1 : 1;
		if (!valid[i]) {
			*weights = 0;
			continue;
		}
		/* firmware 0xff8: |product| / (256 - offset), unsigned */
		limit = sign * (int32_t)((uint32_t)((product ^ (product >> 31)) -
				(product >> 31)) / (uint32_t)(0x100 - offset)) + offset;
		if ((uint32_t)zone[1] < (uint32_t)limit)
			*weights = 0;
		else
			*weights *= factor[i];
	}
	return i;
}
