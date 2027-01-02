/* Exact T20/T30 OEM matches implemented by the shared fixed-point core. */

#include <linux/types.h>

#include "../../include/tx_isp/tx_isp_math.h"

u32 log2_fixed_to_fixed(u32 value, int input_precision, u8 output_precision)
{
	return (u32)tx_isp_log2_fixed_u32(value, (u32)input_precision,
					 output_precision);
}

u16 line_offset(u16 line_length, u8 bytes_per_pixel)
{
	return tx_isp_line_offset_u16(line_length, bytes_per_pixel);
}
