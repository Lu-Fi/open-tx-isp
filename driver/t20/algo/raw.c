/* Apical firmware of the T10 / T20 ISP, read from the stock tx-isp-t20.ko (3.10.14); see int.h. */
/* Apical firmware of the T10 / T20: defect pixels and black level */
#include "int.h"

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a320 origin=model_output original=system_calibrate_bad_pixels */
int32_t system_calibrate_bad_pixels(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_calibrate_bad_pixels));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d064 origin=model_output original=defect_pixel */
int32_t defect_pixel(int32_t unused, int32_t command, char direction)
{
    if ((direction & 0xff) != 0)
        return 2;
    if (command != 66)
        return 2;
    stab.global_calibrate_bad_pixels = 1;
    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ff7c origin=model_output original=defect_pixel_table_write */
int32_t defect_pixel_table_write(uint32_t *table, uint32_t count)
{
    uint32_t i;
    uint32_t limit;
    uint32_t val;

    if (table == 0)
        return -1;

    limit = 0x1000;
    if (count < 0x1001)
        limit = count;

    for (i = 0; i < limit; i++)
		APICAL_WRITE_32(i << 2 | 0xc000, table[i]);

    val = APICAL_READ_32(0x20c);
	APICAL_WRITE_32(0x20c, (val & 0xfffff000) | (i & 0xfff));

    val = APICAL_READ_32(0x200);
    APICAL_WRITE_32(0x200, val | 1);

    val = APICAL_READ_32(0x200);
    APICAL_WRITE_32(0x200, val & 0xfffffffe);

    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002006c origin=fragment_seed original=defect_pixel_initialize */
int32_t defect_pixel_initialize(uintptr_t fsm_addr)
{
	struct t20_fsm_defect_pixel *fsm = (struct t20_fsm_defect_pixel *)fsm_addr;
	int32_t result;
	uint32_t reg;
	uint16_t threshold;

	reg = APICAL_READ_32(0x1c0);
	APICAL_WRITE_32(0x1c0, reg | 1);
	reg = APICAL_READ_32(0x1c0);
	APICAL_WRITE_32(0x1c0, reg | 4);

	threshold = 0x40;
	fsm->threshold = threshold;
	reg = APICAL_READ_32(0x200);
	APICAL_WRITE_32(0x200, reg | 4);
	reg = APICAL_READ_32(0x1cc);
	result = APICAL_WRITE_32(0x1cc,
		(reg & 0xfffff000) | ((uint32_t)threshold & 0xfff));
	fsm->field_14 = 0;

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000020120 origin=model_output original=defect_pixel_update */
int32_t defect_pixel_update(int32_t *fsm_words)
{
	struct t20_fsm_defect_pixel *fsm = (struct t20_fsm_defect_pixel *)fsm_words;
	uint8_t state = stab.global_calibrate_bad_pixels;
	uint8_t phase;
	uint8_t countdown;
	uint16_t threshold;
	uint32_t reg;
	int32_t result = 1;

	if (state != 1)
		return result;

	phase = fsm->field_14;
	if (phase == 0) {
		cmos_set_exposure_target(*fsm_words + 0x100, 0, 0);
		fsm->field_14 = state;
		fsm->countdown = 0x10;
		fsm->saved_target = (int32_t)stab.global_temper_threshold_target;
		stab.global_temper_threshold_target = 0xff;
		fsm->threshold = 0x100;
		reg = APICAL_READ_32(0x1cc);
		return APICAL_WRITE_32(0x1cc,
			(reg & 0xfffff000) | 0x100);
	}

	countdown = fsm->countdown;
	if (countdown < 9) {
		if (phase == state) {
			fsm->field_14 = 2;
			APICAL_WRITE_32(0x200, APICAL_READ_32(0x200) | 4);
			APICAL_WRITE_32(0x200, APICAL_READ_32(0x200) | 1);
			APICAL_WRITE_32(0x200,
				APICAL_READ_32(0x200) & 0xfffffffe);
			APICAL_WRITE_32(0x200,
				APICAL_READ_32(0x200) | 0x10);
		} else if (countdown == 0) {
			/* The OEM read synchronizes the completed detection pass. */
			APICAL_READ_32(0x204);
			threshold = fsm->threshold;
			threshold = (uint16_t)(((uint32_t)threshold * 15) >> 4);
			fsm->threshold = threshold;
			reg = APICAL_READ_32(0x1cc);
			APICAL_WRITE_32(0x1cc,
				(reg & 0xfffff000) | (threshold & 0xfff));
			fsm->countdown = 0x10;
		}
	}

	result = (int32_t)fsm->countdown - 1;
	fsm->countdown = (uint8_t)result;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027bc0 origin=model_output original=defect_pixel_fsm_clear */
void defect_pixel_fsm_clear(void *fsm)
{
	(void)fsm;	/* nothing to reset, as stock */
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027c4c origin=model_output original=defect_pixel_fsm_switch_state */
int defect_pixel_fsm_switch_state(int32_t *fsm, int32_t new_state)
{
	struct t20_fsm_hdr *hdr = t20_hdr(fsm);

	if (new_state == hdr->state)
		return 0;

	hdr->state = new_state;

	if (new_state == 0)
		return defect_pixel_initialize(fsm);

	if (new_state == 3)
		return defect_pixel_update(fsm);
	return 0;	/* stock jr ra with v0 unset (no defined value), as the unchanged-state path above (#1603) */
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027c8c origin=model_output original=defect_pixel_fsm_process_state */
void defect_pixel_fsm_process_state(int32_t *fsm)
{
	int32_t state = t20_hdr(fsm)->state;

	while (1) {
		if (state == 0) {
			state = 1;
		} else if (state != 3) {
			return;
		} else {
			state = 2;
		}
		defect_pixel_fsm_switch_state(fsm, state);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027cfc origin=model_output original=defect_pixel_fsm_process_event */
int32_t defect_pixel_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t state;

	if (event == 0xf) {
		state = fsm->state;
		if (state == 2) {
			((void **)fsm_ptr)[1] = (void *)1;
			defect_pixel_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event == 0x10) {
		state = fsm->state;
		if (state == 1) {
			((void **)fsm_ptr)[1] = (void *)2;
			defect_pixel_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event == 0xb) {
		state = fsm->state;
		if (state == 2) {
			defect_pixel_fsm_switch_state(fsm_ptr, 3);
			defect_pixel_fsm_process_state(fsm_ptr);
			return 1;
		}
	}
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b024 origin=model_output original=sensor_update_black */
int32_t sensor_update_black(int32_t *fsm)
{
	struct t20_isp_ctx *dev = (struct t20_isp_ctx *)(uintptr_t)*fsm;
	uint8_t idx = t20_wdr_mode(dev);
	int32_t val = t20_ae_sensor_again_log2(dev);
	int32_t hdr1 = _GET_HDR_TABLE_INDEX(0x74, idx);
	int32_t hdr2 = _GET_HDR_TABLE_INDEX(0x79, idx);
	int32_t hdr3 = _GET_HDR_TABLE_INDEX(0x83, idx);
	int32_t hdr4 = _GET_HDR_TABLE_INDEX(0x7e, idx);
	int16_t mod = (int16_t)(val >> 0xb);
	uint32_t m;

	m = calc_modulation_u16(mod, _GET_MOD_ENTRY16_PTR(hdr1), _GET_ROWS(hdr1));
	APICAL_WRITE_32(0x310, (m & 0xfff) | (APICAL_READ_32(0x310) & 0xfffff000));

	m = calc_modulation_u16(mod, _GET_MOD_ENTRY16_PTR(hdr3), _GET_ROWS(hdr3));
	APICAL_WRITE_32(0x314, (m & 0xfff) | (APICAL_READ_32(0x314) & 0xfffff000));

	m = calc_modulation_u16(mod, _GET_MOD_ENTRY16_PTR(hdr4), _GET_ROWS(hdr4));
	APICAL_WRITE_32(0x318, (m & 0xfff) | (APICAL_READ_32(0x318) & 0xfffff000));

	m = calc_modulation_u16(mod, _GET_MOD_ENTRY16_PTR(hdr2), _GET_ROWS(hdr2));
	APICAL_WRITE_32(0x31c, (m & 0xfff) | (APICAL_READ_32(0x31c) & 0xfffff000));

	m = calc_modulation_u16(mod, _GET_MOD_ENTRY16_PTR(hdr3), _GET_ROWS(hdr3));
	return APICAL_WRITE_32(0x1a4, ((uint32_t)(int16_t)(m << 4) & 0xffff) | (APICAL_READ_32(0x1a4) & 0xffff0000));
}
/*
 * Beyond vendor (T10/T20): DPC and DRC strength.  The stock tuning switch
 * has no case for the TISP DPC-ratio and DRC-ratio controls the T21/T23/
 * T31 libimp sends; the hardware blocks exist (raw-frontend dynamic defect
 * pixel: threshold 0x1cc, HP-mask slope 0x1d4; Iridix: strength from
 * iridix_update()).  128 is neutral (the IQ-driven values, identical to
 * stock), so nothing changes until a ratio is set.
 *
 *  - DPC: below 128 the threshold moves towards 4095 and the slope towards
 *    0 (0 = no correction), above 128 the threshold moves towards 1 and the
 *    slope towards 4095 (same shape as the OEM T23 tisp_s_dpc_str_internal
 *    threshold scaling).
 *  - DRC: the auto Iridix strength (after the IQ min/max clamp) is scaled
 *    by ratio/128 below 128 (0 = no local tone mapping) and moves linearly
 *    towards full strength (255) above 128.  Manual Iridix (antifog/defog,
 *    DRC MANUAL) is left alone.
 */
static uint32_t t20_dpc_ratio = 128;
static uint16_t t20_dpc_raw_slope;
static uint16_t t20_dpc_raw_thresh;
static int t20_dpc_raw_valid;

static int32_t t20_dpc_scale_thresh(uint32_t v)
{
	uint32_t s = t20_dpc_ratio;

	if (s == 128)
		return v;
	if (s < 128)
		return v + ((0xfff - v) * (128 - s) >> 7);
	v = (v * (256 - s)) >> 7;
	return v ? v : 1;
}

static int32_t t20_dpc_scale_slope(uint32_t v)
{
	uint32_t s = t20_dpc_ratio;

	if (s == 128)
		return v;
	if (s < 128)
		return (v * s) >> 7;
	return v + ((0xfff - v) * (s - 128) >> 7);
}

/* Called from the tuning ioctl: re-write the registers from the last
 * gain-interpolated values so the new ratio acts before the next gain
 * change. */
static void t20_dpc_apply_ratio(void)
{
	unsigned long flags;

	if (!t20_dpc_raw_valid)
		return;
	/*
	 * dynamic_dpc_strength_calculate rewrites the same two registers from
	 * the firmware's frame path: keep the read-modify-writes in one piece
	 * (interrupts off, uniprocessor), so neither tears the other's word.
	 */
	local_irq_save(flags);
	APICAL_WRITE_32(0x1d4, (APICAL_READ_32(0x1d4) & 0xfffff000) |
		(t20_dpc_scale_slope(t20_dpc_raw_slope) & 0xfff));
	APICAL_WRITE_32(0x1cc, (APICAL_READ_32(0x1cc) & 0xfffff000) |
		(t20_dpc_scale_thresh(t20_dpc_raw_thresh) & 0xfff));
	local_irq_restore(flags);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002e7e0 origin=model_output original=dynamic_dpc_strength_calculate */
int32_t dynamic_dpc_strength_calculate(int32_t *fsm)
{
    struct t20_isp_ctx *isp = (struct t20_isp_ctx *)(uintptr_t)*fsm;
    int32_t gain = t20_ae_gain_log2(isp);
    int32_t reg_slope = APICAL_READ_32(0x1d4);
    int32_t reg_thresh = APICAL_READ_32(0x1cc);
    struct t20_isp_ctx *isp_now = (struct t20_isp_ctx *)(uintptr_t)*fsm;
    uint32_t wdr_mode = (uint32_t)t20_wdr_mode(isp_now);
    int32_t slope;
    int32_t thresh;

    if (wdr_mode != 3) {
        int32_t slope_hdr = _GET_HDR_TABLE_INDEX(0x88, (int32_t)wdr_mode);
        struct t20_isp_ctx *isp_again = (struct t20_isp_ctx *)(uintptr_t)*fsm;
        uint32_t wdr_mode2 = (uint32_t)t20_wdr_mode(isp_again);
        int32_t thresh_hdr = _GET_HDR_TABLE_INDEX(0x8d, (int32_t)wdr_mode2);
        int16_t *slope_table = (int16_t *)_GET_MOD_ENTRY16_PTR(slope_hdr);
        int32_t slope_rows = _GET_ROWS(slope_hdr);
        int16_t *thresh_table = (int16_t *)_GET_MOD_ENTRY16_PTR(thresh_hdr);
        int32_t thresh_rows = _GET_ROWS(thresh_hdr);
        int32_t sum = gain;
        uint16_t shifted = (uint16_t)(sum >> 8);
        slope = (int32_t)calc_modulation_u16(shifted, slope_table, slope_rows);
        thresh = (int32_t)calc_modulation_u16(shifted, thresh_table, thresh_rows);
    } else {
        slope = reg_slope;
        thresh = reg_thresh;
    }

    t20_dpc_raw_slope = (uint16_t)(slope & 0xfff);
    t20_dpc_raw_thresh = (uint16_t)(thresh & 0xfff);
    t20_dpc_raw_valid = 1;
    slope = t20_dpc_scale_slope(t20_dpc_raw_slope);
    thresh = t20_dpc_scale_thresh(t20_dpc_raw_thresh);

    int32_t cur_slope = APICAL_READ_32(0x1d4);
    int32_t new_slope = (slope & 0xfff) | (cur_slope & 0xfffff000);
    APICAL_WRITE_32(0x1d4, (uint32_t)new_slope);

    int32_t cur_thresh = APICAL_READ_32(0x1cc);
    int32_t new_thresh = (thresh & 0xfff) | (cur_thresh & 0xfffff000);
    return APICAL_WRITE_32(0x1cc, (uint32_t)new_thresh);
}

void t20_dpc_ratio_set(uint32_t ratio)
{
	t20_dpc_ratio = ratio;
	t20_dpc_apply_ratio();
}

uint32_t t20_dpc_ratio_get(void)
{
	return t20_dpc_ratio;
}
