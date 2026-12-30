#include <assert.h>
#include <errno.h>
#include <stdio.h>

#include "tx_isp/tx_isp_reg_profile.h"

static void test_register_flag_merge(void)
{
	u32 zeroes[40] = { 0 };
	u32 ones[40];
	u32 non_boolean[] = { 2U };
	unsigned int i;

	for (i = 0; i < sizeof(ones) / sizeof(ones[0]); ++i)
		ones[i] = 1U;

	assert(tx_isp_reg_flags_merge(0xffffffffU, zeroes, 32U) == 0U);
	assert(tx_isp_reg_flags_merge(0U, ones, 32U) == 0xffffffffU);
	assert(tx_isp_reg_flags_merge(0U, ones, 40U) == 0xffffffffU);
	assert(tx_isp_reg_flags_merge(0x12345678U, NULL, 32U) ==
	       0x12345678U);
	assert(tx_isp_reg_flags_merge(0U, non_boolean, 1U) == 2U);
}

int main(void)
{
	test_register_flag_merge();
	puts("tx_isp_reg_profile tests passed");
	return 0;
}
