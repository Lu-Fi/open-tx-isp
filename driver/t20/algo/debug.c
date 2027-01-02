/* Apical firmware of the T10 / T20 ISP, read from the stock tx-isp-t20.ko (3.10.14); see int.h. */
/* Apical firmware of the T10 / T20: self test and test pattern */
#include "int.h"

static uintptr_t sensor_calibration_date;
static unsigned char __attribute__((aligned(4))) sensor_no[1] = {
    0x04,
};

/* WHOLE_DRIVER_CANDIDATE fn_000000000001963c origin=model_output original=selftest_sensor_id */
int32_t selftest_sensor_id(struct t20_isp_ctx *ctx, int32_t unused_value,
			   char direction, int32_t *result)
{
	uint16_t (*get_id)(struct t20_sbus *bus);
	static bool warned;

	*result = 0;
	if ((direction & 0xff) != 1)
		return 2;
	/*
	 * OEM 0x18cf4: lw v0,208(a0); jalr v0 with a0 + 52 -- the callback
	 * pointer is loaded from sensor.ctrl.get_id.  The recovery called the
	 * address of the field itself (a jump into __fw data).  Refuse an
	 * unset callback instead of calling NULL.
	 */
	get_id = t20_sensor_ctrl(ctx)->get_id;
	if (!get_id) {
		if (!warned) {
			warned = true;
			printk(KERN_ERR "T20FW selftest_sensor_id: no sensor get_id callback\n");
		}
		return 2;
	}
	*result = get_id(&t20_sensor_ctrl(ctx)->sbus);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019688 origin=model_output original=selftest_sensor_interface */
int32_t selftest_sensor_interface(int32_t unused_a, int32_t unused_b, char mode, int32_t *result)
{
	*result = 0;
	if (((mode & 0xff) ^ 1) == 0)
		return 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000196a0 origin=fragment_seed original=selftest_isp_interface */
int32_t selftest_isp_interface(uint32_t ctx_addr, uint32_t value, uint32_t direction, uintptr_t ret_addr)
{
	/* OEM 0x18ed0: GET only (else 2).  Writes the pattern 0x1234 to the
	 * low half of ISP register 0x10, reads it back, restores the old
	 * value; 0 = the register interface works, 5 = it does not.  The
	 * recovery returned 0 for all of them. */
	uint32_t saved;
	uint32_t readback;

	direction &= 0xff;
	*(uint32_t *)ret_addr = 0;
	if (direction != 1)
		return 2;

	saved = APICAL_READ_32(0x10);
	APICAL_WRITE_32(0x10, (APICAL_READ_32(0x10) & 0xffff0000) | 0x1234);
	readback = APICAL_READ_32(0x10);
	APICAL_WRITE_32(0x10, (APICAL_READ_32(0x10) & 0xffff0000) |
		(saved & 0xffff));
	return (readback & 0xffff) == 0x1234 ? 0 : 5;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a35c origin=fragment_seed original=selftest_lens_interface */
int32_t selftest_lens_interface(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr)
{
	/* OEM 0x199fc: *ret = 0, status 2 (not supported); the recovery lost
	 * the delay-slot "li v0,2" and reported success */
	*(uint32_t *)ret_ptr = 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a368 origin=model_output original=selftest_isp_revision */
int32_t selftest_isp_revision(int32_t unused_a, int32_t unused_b, char mode, int32_t *result)
{
	*result = 0;
	if ((mode & 0xff) != 1)
		return 2;
	*result = APICAL_READ_32(8);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a3b8 origin=model_output original=selftest_fw_revision */
int32_t selftest_fw_revision(int32_t unused_ctx, int32_t unused_value, char direction, int32_t *result)
{
	int32_t revision;
	int32_t status;

	if ((direction & 0xff) != 1) {
		revision = 0;
		status = 2;
	} else {
		revision = 0x379a1bd;
		status = 0;
	}

	*result = revision;
	return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a3e4 origin=model_output original=selftest_api_revision */
int32_t selftest_api_revision(int32_t unused_ctx, int32_t unused_value, char direction, int32_t *result)
{
	/* OEM 0x19a84: GET (1) reports API revision 100 with status 0, any
	 * other direction *ret = 0 and status 2 (movn/movz on dir ^ 1; the
	 * recovery swapped the two values) */
	if ((uint8_t)direction == 1) {
		*result = 100;
		return 0;
	}
	*result = 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a404 origin=fragment_seed original=selftest_calibration_revision */
int32_t selftest_calibration_revision(uint32_t unused_ctx, uint32_t unused_value, uint32_t direction, uintptr_t result_addr)
{
	uint32_t *result = (uint32_t *)result_addr;

	*result = 0;
	if ((direction & 255) == 1) {
		uint32_t date = *(uint16_t *)&sensor_calibration_date;
		uint32_t no = *(uint8_t *)&sensor_no;

		*result = (date << 8) | (no << 24);
		return 0;
	}
	return 2;	/* stock 0x19ab0 */
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a5b4 origin=model_output original=test_pattern_enable */
int32_t test_pattern_enable(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    uint32_t dir = (uint32_t)direction & 0xff;

    *result = 0;

    if (dir == 0) {
        int32_t val;
        if (value != 2)
            val = APICAL_READ_32(0x9c0) & 0xfffffffe;
        else
            val = APICAL_READ_32(0x9c0) | 1;
        APICAL_WRITE_32(0x9c0, val);
        return 0;
    }

    if (dir != 1)
        return 2;

    if ((APICAL_READ_32(0x9c0) & 1) != dir)
        *result = 3;
    else
        *result = 2;

    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a67c origin=model_output original=test_pattern */
int32_t test_pattern(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
	uint32_t mode = (uint32_t)direction;

	*result = 0;

	if (mode != 0) {
		if (mode != 1)
			return 2;

		/* OEM 0x19da8: only the pattern byte */
		*result = (uint32_t)APICAL_READ_32(0x9c4) & 0xff;
		return 0;
	}

	/* OEM 0x19d38/0x19d60: the value (a1) selects the pattern, ctx is
	 * the API context */
	if ((uint32_t)value >= 4) {
		*result = 1;
		return 5;
	}

	APICAL_WRITE_32(0x9c4, (APICAL_READ_32(0x9c4) & 0xffffff00) | (uint32_t)value);
	return 0;
}
