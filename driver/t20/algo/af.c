/* Apical firmware of the T10 / T20 ISP, read from the stock tx-isp-t20.ko (3.10.14); see int.h. */
/* Apical firmware of the T10 / T20: focus values */
#include "int.h"

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b39c origin=fragment_seed original=af_mode */
int32_t af_mode(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr)
{
	/* OEM 0x1aa3c: *ret = 0, status 2 (not supported); the recovery lost
	 * the delay-slot "li v0,2" and reported success */
	*(uint32_t *)ret_ptr = 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b3a8 origin=fragment_seed original=af_range_low */
int32_t af_range_low(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr)
{
	/* OEM 0x1aa48: *ret = 0, status 2 (not supported); the recovery lost
	 * the delay-slot "li v0,2" and reported success */
	*(uint32_t *)ret_ptr = 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b3b4 origin=fragment_seed original=af_range_high */
int32_t af_range_high(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr)
{
	/* OEM 0x1aa54: *ret = 0, status 2 (not supported); the recovery lost
	 * the delay-slot "li v0,2" and reported success */
	*(uint32_t *)ret_ptr = 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b3c0 origin=fragment_seed original=af_roi */
int64_t af_roi(uint32_t ctx_addr, uint32_t roi, uint32_t direction, uintptr_t ret_addr)
{
	/* OEM 0x1aa60: GET (1) -> 0, other directions -> 2; SET accepts the
	 * ROI only when x1 >= x2 byte order holds ((roi >> 24) < ((roi >> 8) &
	 * 0xff) and ((roi >> 16) & 0xff) < (roi & 0xff)), else *ret = 1 and
	 * status 5.  The recovery fell through all three exits (status 0). */
	uint32_t dir = direction & 0xff;

	if (dir != 0)
		return dir == 1 ? 0 : 2;
	if ((roi >> 24) < ((roi >> 8) & 0xff) && ((roi >> 16) & 0xff) < (roi & 0xff))
		return 0;
	*(uint32_t *)ret_addr = 1;
	return 5;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b424 origin=fragment_seed original=af_status */
int32_t af_status(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr)
{
	/* OEM 0x1aac4: *ret = 0, status 2 (not supported); the recovery lost
	 * the delay-slot "li v0,2" and reported success */
	*(uint32_t *)ret_ptr = 0;
	return 2;
}
