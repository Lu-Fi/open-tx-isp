/* Shared merge of tuning flags into a register mask. */

#include "../include/tx_isp/tx_isp_reg_profile.h"

u32 tx_isp_reg_flags_merge(u32 value, const u32 *flags,
			   unsigned int count)
{
	unsigned int i;

	if (!flags)
		return value;
	if (count > 32U)
		count = 32U;

	for (i = 0; i < count; ++i)
		value = (value & ~(1U << i)) | (flags[i] << i);

	return value;
}
