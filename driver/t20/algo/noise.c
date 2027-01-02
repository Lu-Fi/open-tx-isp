/* Apical firmware of the T10 / T20 ISP, read from the stock tx-isp-t20.ko (3.10.14); see int.h. */
/* Apical firmware of the T10 / T20: noise reduction: sinter (spatial) and temper (temporal) */
#include "int.h"

int32_t noise_reduction_hw_init(void);

struct tx_isp_t20_nr_owner_view {
	u8 reserved000[0x11c];
	s32 exposure_log2;
	u8 reserved120[0x2ca - 0x120];
	u16 exposure_ratio;
	s32 sensor_analog_gain;
	s32 sensor_digital_gain;
	s32 isp_digital_gain;
	u8 reserved2d8[0x1524 - 0x2d8];
	u8 wdr_mode;
};

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019a38 origin=model_output original=system_manual_sinter */
int32_t system_manual_sinter(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_sinter));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019a74 origin=model_output original=system_manual_temper */
int32_t system_manual_temper(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_temper));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a08c origin=model_output original=system_sinter_threshold_target */
int32_t system_sinter_threshold_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_sinter_threshold_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a0c8 origin=model_output original=system_maximum_sinter_strength */
int32_t system_maximum_sinter_strength(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_maximum_sinter_strength));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a104 origin=model_output original=system_minimum_sinter_strength */
int32_t system_minimum_sinter_strength(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_minimum_sinter_strength));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a140 origin=model_output original=system_temper_threshold_target */
int32_t system_temper_threshold_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_temper_threshold_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a17c origin=model_output original=system_maximum_temper_strength */
int32_t system_maximum_temper_strength(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_maximum_temper_strength));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a1b8 origin=model_output original=system_minimum_temper_strength */
int32_t system_minimum_temper_strength(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_minimum_temper_strength));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001cc5c origin=model_output original=sinter */
int32_t sinter(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    *result = 0;
    uint32_t dir = (uint32_t)direction;
    int32_t reg_40 = APICAL_READ_32(0x40);

    if ((reg_40 & 0x200) != 0)
        return 2;

    if (dir == 0) {
        if (value == 0x3b) {
            APICAL_WRITE_32(0x280, APICAL_READ_32(0x280) | 0x10);
            stab.global_manual_sinter = 1;
            return 0;
        }
        if (value == 0x40) {
            APICAL_WRITE_32(0x280, APICAL_READ_32(0x280) | 0x10);
            stab.global_manual_sinter = 0;
            return 0;
        }
        if (value == 3) {
            APICAL_WRITE_32(0x280, APICAL_READ_32(0x280) & 0xffffffef);
            stab.global_manual_sinter = 0;
            return 0;
        }
        return 2;
    }

    if (dir == 1) {
        int32_t reg_280 = APICAL_READ_32(0x280);
        int32_t mode;
        if ((reg_280 & 0x10) != 0) {
            if (stab.global_manual_sinter == 0)
                mode = 0x40;
            else
                mode = 0x3b;
        } else {
            mode = 3;
        }
        *result = mode;
        return 0;
    }

    return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001cd94 origin=model_output original=sinter_strength */
int32_t sinter_strength(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    int32_t status;
    uint32_t *dir;
    int32_t enabled;
    uint32_t manual;
    int32_t manual_raw;
    int32_t target_raw;

    *result = 0;
    dir = (uint32_t *)(uint8_t)direction;
    status = 2;

    if ((APICAL_READ_32(0x40) & 0x200) == 0) {
        if (dir == 0) {
            enabled = (APICAL_READ_32(0x280) & 0x10) ? 1 : 0;
            status = 3;

            if (enabled != 0) {
                manual_raw = stab.global_manual_sinter;
                manual = (uint32_t)(uint8_t)manual_raw;

                if (manual == (uint32_t)enabled) {
                    if ((uint32_t)value >= 0x100) {
                        *result = (int32_t)manual;
                        return 5;
                    }
                    stab.global_sinter_threshold_target = (uint8_t)value;
                    return 0;
                }
            }
        } else if (dir == 1) {
            target_raw = stab.global_sinter_threshold_target;
            *result = (int32_t)(uint32_t)(uint8_t)target_raw;
            return 0;
        }
    }

    return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ce5c origin=model_output original=temper */
int32_t temper(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    *result = 0;
    uint32_t mode = (uint8_t)direction;
    int32_t status = APICAL_READ_32(0x40);

    if ((status & 0x400) == 0) {
        if (mode == 0) {
            if (value == 0x3b) {
                APICAL_WRITE_32(0x2c0, APICAL_READ_32(0x2c0) | 1);
                stab.global_manual_temper = 1;
            } else {
                int32_t val;
                if (value == 0x40) {
                    val = APICAL_READ_32(0x2c0) | 1;
                } else {
                    if (value != 3) {
                        *result = 1;
                        return 5;
                    }
                    val = APICAL_READ_32(0x2c0) & 0xfffffffe;
                }
                APICAL_WRITE_32(0x2c0, val);
                stab.global_manual_temper = 0;
            }
            return 0;
        }
        if (mode == 1) {
            int32_t cur_mode;
            if ((APICAL_READ_32(0x2c0) & 1) != 0) {
                cur_mode = 0x3b;
                if (stab.global_manual_temper == 0)
                    cur_mode = 0x40;
            } else {
                cur_mode = 3;
            }
            *result = cur_mode;
            return 0;
        }
        return 2;
    }
    return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001cfa0 origin=model_output original=temper_strength */
int32_t temper_strength(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    int32_t status;
    uint32_t *dir;
    int32_t enabled;
    uint32_t manual;

    *result = 0;
    dir = (uint32_t *)(uint8_t)direction;
    status = 2;

    if ((APICAL_READ_32(0x40) & 0x400) == 0) {
        if (dir == 0) {
            enabled = APICAL_READ_32(0x2c0) & 1;
            status = 3;

            if (enabled != 0) {
                manual = (uint32_t)stab.global_manual_temper;

                if (manual == (uint32_t)enabled) {
                    if ((uint32_t)value >= 0x100) {
                        *result = (int32_t)manual;
                        return 5;
                    }
                    stab.global_temper_threshold_target = (uint8_t)value;
                    return 0;
                }
            }
        } else if (dir == 1) {
            *result = (int32_t)stab.global_temper_threshold_target;
            return 0;
        }
    }

    return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028950 origin=model_output original=noise_reduction_fsm_clear */
/* stock 0x27ff0 is an empty function */
int32_t noise_reduction_fsm_clear(void *fsm)
{
	(void)fsm;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000289dc origin=model_output original=noise_reduction_fsm_switch_state */
int32_t noise_reduction_fsm_switch_state(void *fsm_ptr, int32_t new_state)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if (new_state != fsm->state) {
		fsm->state = new_state;
		if (new_state != 1) {
			if (new_state == 2)
				return noise_reduction_hw_init();
			return 2;
		}
		return noise_reduction_initialize(fsm_ptr);
	}
	return 1;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028a1c origin=model_output original=noise_reduction_fsm_process_state */
int32_t noise_reduction_fsm_process_state(void *fsm_ptr)
{
    struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
    if (fsm->state != 2)
        return 2;
    return noise_reduction_fsm_switch_state(fsm_ptr, 0);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028a40 origin=model_output original=noise_reduction_fsm_process_event */
/*
 * libt20-firmware 3.12.0 noise_reduction_fsm.c.o 0xf0. The machine
 * translation had lost its conditional branches: every event but 15 ran
 * the frame-end update, event 16 never initialised the FSM and
 * switch_state was called without its state argument.
 */
int32_t noise_reduction_fsm_process_event(uintptr_t fsm_addr, uint32_t event)
{
	int32_t *fsm_ptr = (int32_t *)fsm_addr;
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if (event == 15) {
		/* sensor reconfiguration: back to idle */
		if (fsm->state != 1)
			return 0;
		fsm->state = 0;
	} else if (event == 16) {
		/* sensor running: initialise */
		if (fsm->state != 0)
			return 0;
		noise_reduction_fsm_switch_state(fsm_ptr, 1);
	} else if (event == 11) {
		/* frame end: update */
		if (fsm->state != 1)
			return 0;
		noise_reduction_update((struct tx_isp_t20_nr_state *)fsm_ptr);
		noise_reduction_fsm_switch_state(fsm_ptr, 1);
	} else {
		return 0;
	}
	noise_reduction_fsm_process_state(fsm_ptr);
	return 1;
}

/* T20 APICAL spatial-denoise modulation, reconstructed from the OEM image. */
int32_t sinter_strength_calculate(struct tx_isp_t20_nr_state *state)
{
	struct tx_isp_t20_nr_owner_view *owner = state->isp;
	u16 strength;
	u16 gain = (u16)((owner->sensor_analog_gain +
		owner->sensor_digital_gain + owner->isp_digital_gain) >> 8);
	u8 log_ratio = log16(owner->exposure_ratio);

	if (stab.global_manual_sinter) {
		strength = stab.global_sinter_threshold_target;
	} else {
		int strength_idx = _GET_HDR_TABLE_INDEX(
			T20_CAL_SINTER_STRENGTH_START, owner->wdr_mode);
		int strength1_idx = _GET_HDR_TABLE_INDEX(
			T20_CAL_SINTER_STRENGTH1_START, owner->wdr_mode);
		int thresh1_idx = _GET_HDR_TABLE_INDEX(
			T20_CAL_SINTER_THRESH1_START, owner->wdr_mode);
		int thresh4_idx = _GET_HDR_TABLE_INDEX(
			T20_CAL_SINTER_THRESH4_START, owner->wdr_mode);
		const u16 *table;
		u32 value;

		table = (void *)(uintptr_t)_GET_MOD_ENTRY16_PTR(strength_idx);
		value = calc_adjust_modulation_u16(gain, stab.global_minimum_sinter_strength, stab.global_maximum_sinter_strength,
			(uintptr_t)table, _GET_ROWS(strength_idx));
		strength = min_t(u32, value, 0xff);
		stab.global_sinter_threshold_target = strength;

		table = (void *)(uintptr_t)_GET_MOD_ENTRY16_PTR(strength1_idx);
		value = calc_modulation_u16(gain, (u16 *)table,
			_GET_ROWS(strength1_idx));
		APICAL_WRITE_32(0x2b0,
			(APICAL_READ_32(0x2b0) & 0xffffff00) | (value & 0xff));

		table = (void *)(uintptr_t)_GET_MOD_ENTRY16_PTR(thresh1_idx);
		value = calc_modulation_u16(gain, (u16 *)table,
			_GET_ROWS(thresh1_idx));
		APICAL_WRITE_32(0x290,
			(APICAL_READ_32(0x290) & 0xff00ffff) |
			((value & 0xff) << 16));
		APICAL_WRITE_32(0x298,
			(APICAL_READ_32(0x298) & 0xff00ffff) |
			((value & 0xff) << 16));

		table = (void *)(uintptr_t)_GET_MOD_ENTRY16_PTR(thresh4_idx);
		value = calc_modulation_u16(gain, (u16 *)table,
			_GET_ROWS(thresh4_idx));
		APICAL_WRITE_32(0x294,
			(APICAL_READ_32(0x294) & 0xff00ffff) |
			((value & 0xff) << 16));
		APICAL_WRITE_32(0x29c,
			(APICAL_READ_32(0x29c) & 0xff00ffff) |
			((value & 0xff) << 16));
	}

	state->sinter_strength_base = strength;
	state->sinter_long = strength;
	if (owner->wdr_mode != 3)
		state->sinter_long = (s16)strength - (s16)log_ratio + 0x60;
	if (state->sinter_long < 0)
		state->sinter_long = 0;
	state->sinter_short = strength;
	return state->sinter_long;
}

uint32_t temper_strength_calculate(struct tx_isp_t20_nr_state *state)
{
	struct tx_isp_t20_nr_owner_view *owner = state->isp;
	s16 log_delta = (s16)((u16)log16(owner->exposure_ratio) - 0x60);
	u16 strength;

	if (stab.global_manual_temper) {
		strength = stab.global_temper_threshold_target;
	} else {
		const u16 *table = (void *)(uintptr_t)
			_GET_MOD_ENTRY16_PTR(T20_CAL_TEMPER_STRENGTH);
		u16 gain = (u16)((owner->sensor_analog_gain +
			owner->sensor_digital_gain + owner->isp_digital_gain) >> 8);
		u32 value = calc_adjust_modulation_u16(gain, stab.global_minimum_temper_strength, stab.global_maximum_temper_strength,
			(uintptr_t)table, _GET_ROWS(T20_CAL_TEMPER_STRENGTH));

		stab.global_temper_threshold_target = value;
		strength = min_t(u32, value, 0xff);
	}

	state->temper_strength = strength;
	state->temper_short = strength;
	state->temper_long =
		(u32)(s32)log_delta < strength ? strength - log_delta : 0;
	state->temper_scaled =
		(u8)(((u32)state->temper_factor * owner->exposure_ratio) >> 6);
	if (owner->exposure_ratio)
		state->temper_ratio = 0x3000 / owner->exposure_ratio;

	return owner->exposure_ratio;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002ee9c origin=model_output original=noise_reduction_hw_init */
int32_t noise_reduction_hw_init(void)
{
	uint32_t (*read_fn)(uint32_t) = APICAL_READ_32;
	uint32_t (*write_fn)(uint32_t, uint32_t) = APICAL_WRITE_32;
	uint32_t v;

	v = read_fn(0x2c0);
	write_fn(0x2c0, v & 0xfffffffe);
	v = read_fn(0xa00);
	return write_fn(0xa00, v & 0xfffeffff);
}

int32_t noise_reduction_initialize(void *fsm)
{
	struct tx_isp_t20_nr_state *state = fsm;
	const u16 *table = (void *)(uintptr_t)
		_GET_MOD_ENTRY16_PTR(T20_CAL_TEMPER_STRENGTH);
	const u16 *temper_recursion = (void *)(uintptr_t)
		_GET_USHORT_PTR(T20_CAL_TEMPER_RECURSION_LIMIT);
	u32 rows = _GET_ROWS(T20_CAL_TEMPER_STRENGTH);
	u32 value;

	BUILD_BUG_ON(sizeof(*state) != 0x24);
	BUILD_BUG_ON(offsetof(struct tx_isp_t20_nr_owner_view,
		sensor_analog_gain) != 0x2cc);
	BUILD_BUG_ON(offsetof(struct tx_isp_t20_nr_owner_view, wdr_mode) !=
		0x1524);
	if (!table || !temper_recursion || !rows)
		return -EINVAL;

	state->update_sinter = 1;
	state->update_temper = 1;
	state->sinter_log_offset = 0xf;
	state->sinter_strength = 0xf;
	state->temper_strength = 0xf;
	state->sinter_strength_base = 0xf;

	/* Modulation entries are packed { u16 gain, u16 value }. */
	stab.global_minimum_temper_strength = table[1];
	stab.global_maximum_temper_strength = table[(rows - 1) * 2 + 1];

	value = APICAL_READ_32(0x448) & 0xffffff00;
	return APICAL_WRITE_32(0x448,
		value | (*(const u8 *)temper_recursion & 0xff));
}

/* OEM T20 gain-driven spatial/temporal denoise update. */
int32_t noise_reduction_update(struct tx_isp_t20_nr_state *state)
{
	static unsigned int trace_count;
	struct tx_isp_t20_nr_owner_view *owner = state->isp;
	u32 total_gain = owner->sensor_analog_gain + owner->sensor_digital_gain +
		owner->isp_digital_gain;
	int table_idx = _GET_HDR_TABLE_INDEX(T20_CAL_NOISE_PROFILE_START,
		owner->wdr_mode);
	const u16 *table = (void *)(uintptr_t)_GET_MOD_ENTRY16_PTR(table_idx);
	u32 value;

	/* stock 0x2e6f8: the row count is always that of table 0x51 */
	value = calc_modulation_u16((u16)(total_gain >> 8), (u16 *)table,
		_GET_ROWS(T20_CAL_NOISE_PROFILE_START));
	APICAL_WRITE_32(0x448,
		(APICAL_READ_32(0x448) & 0xffffff00) | (value & 0xff));

	if (owner->wdr_mode == 1 || owner->wdr_mode == 3)
		stitching_error_calculate((int32_t *)state);

	if (state->update_sinter == 1) {
		s32 long_threshold;
		s32 short_threshold;

		state->sinter_strength = stab.global_sinter_threshold_target;
		sinter_strength_calculate(state);

		if (!owner->exposure_ratio || owner->wdr_mode != 1) {
			APICAL_WRITE_32(0x2e0, APICAL_READ_32(0x2e0) | 0xffff);
			APICAL_WRITE_32(0x2e4,
				(APICAL_READ_32(0x2e4) & 0xffffff00) | 0x20);
			APICAL_WRITE_32(0x2e8,
				(APICAL_READ_32(0x2e8) & 0xffffff00) | 4);
		} else {
			const u32 *offset = (void *)(uintptr_t)
				_GET_UINT_PTR(T20_CAL_SINTER_WDR_OFFSET);
			const u16 *recursion = (void *)(uintptr_t)
				_GET_USHORT_PTR(T20_CAL_TEMPER_RECURSION_LIMIT);
			int32_t *general = (void *)t20_member_ptr((struct t20_isp_ctx *)owner, general);
			u32 ratio = owner->exposure_ratio;
			u32 fe_long;
			u32 fe_short;
			u32 divisor;
			u32 ratio_offset;
			s32 alpha;

			if (!offset || !recursion)
				return -EINVAL;
			fe_long = calc_fe_lut_output(general,
				(u16)((((APICAL_READ_32(0x248) & 0xfff) << 10) /
					ratio) + *offset));
			fe_short = calc_fe_lut_output(general,
				(u16)((((APICAL_READ_32(0x244) & 0xfff) << 10) /
					ratio) + *offset));
			ratio_offset = ((u32)*recursion << 6) / ratio;

			APICAL_WRITE_32(0x2e0,
				(APICAL_READ_32(0x2e0) & 0xffff0000) |
				(fe_short & 0xffff));
			APICAL_WRITE_32(0x2e4,
				(APICAL_READ_32(0x2e4) & 0xffffff00) | 3);
			divisor = fe_long >> 4;
			if (!divisor)
				divisor = 1;
			APICAL_WRITE_32(0x2e8,
				(APICAL_READ_32(0x2e8) & 0xffffff00) |
				(((0x3f80 / divisor) + 1) & 0xff));

			alpha = (s32)*recursion + 15 + ((ratio + 32) >> 6) -
				(s32)ratio_offset;
			APICAL_WRITE_32(0x1d7c,
				(APICAL_READ_32(0x1d7c) & 0x00ffffff) |
				((alpha & 0xff) << 24));
			state->sinter_long = state->sinter_strength_base +
				ratio_offset;
			state->sinter_short = state->sinter_strength_base +
				*recursion;
		}

		long_threshold = clamp_t(s32, state->sinter_long, 0, 0xff);
		short_threshold = clamp_t(s32, state->sinter_short, 0, 0xff);
		APICAL_WRITE_32(0x2a8,
			(APICAL_READ_32(0x2a8) & 0xffffff00) | long_threshold);
		APICAL_WRITE_32(0x2a4,
			(APICAL_READ_32(0x2a4) & 0xffffff00) | short_threshold);
	}

	if (state->update_temper == 1) {
		temper_strength_calculate(state);
		dynamic_dpc_strength_calculate((int32_t *)state);
		APICAL_WRITE_32(0x2c8,
			(APICAL_READ_32(0x2c8) & 0xffffff00) |
			(state->temper_long & 0xff));
		APICAL_WRITE_32(0x2c4,
			(APICAL_READ_32(0x2c4) & 0xffffff00) |
			(state->temper_short & 0xff));
	}

	if (t20_trace_events && trace_count++ < 12)
		printk(KERN_INFO
		       "T20NR gain=%u sinter=%u/%u temper=%u/%u enable=%u/%u\n",
		       total_gain >> 8,
		       APICAL_READ_32(0x2a4) & 0xff,
		       APICAL_READ_32(0x2a8) & 0xff,
		       APICAL_READ_32(0x2c4) & 0xff,
		       APICAL_READ_32(0x2c8) & 0xff,
		       (APICAL_READ_32(0x280) >> 4) & 1,
		       APICAL_READ_32(0x2c0) & 1);

	return 0;
}
