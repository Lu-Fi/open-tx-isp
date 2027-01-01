/* Apical firmware of the T10 / T20: sharpening */
#include "tx_isp_t20_int.h"

/* WHOLE_DRIVER_CANDIDATE fn_000000000001990c origin=model_output original=system_manual_directional_sharpening */
int32_t system_manual_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_directional_sharpening));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019948 origin=model_output original=system_manual_un_directional_sharpening */
int system_manual_un_directional_sharpening(int unused, char value, char direction, int *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_un_directional_sharpening));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019e70 origin=model_output original=system_directional_sharpening_target */
int32_t system_directional_sharpening_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_directional_sharpening_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019eac origin=model_output original=system_maximum_directional_sharpening */
int32_t system_maximum_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_maximum_directional_sharpening));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019ee8 origin=model_output original=system_minimum_directional_sharpening */
int32_t system_minimum_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_minimum_directional_sharpening));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019f24 origin=model_output original=system_un_directional_sharpening_target */
int32_t system_un_directional_sharpening_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_un_directional_sharpening_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019f60 origin=model_output original=system_maximum_un_directional_sharpening */
int32_t system_maximum_un_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_maximum_un_directional_sharpening));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019f9c origin=model_output original=system_minimum_un_directional_sharpening */
int32_t system_minimum_un_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_minimum_un_directional_sharpening));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d6c4 origin=model_output original=sharpening_strength */
int32_t sharpening_strength(void *ctx, int32_t value, char direction, int32_t *result)
{
	/* OEM 0x1cd64: *ret = 0 first (delay slot); GET returns the byte at
	 * +0x1036; SET takes values < 256 (unsigned) and, like the OEM,
	 * reports status 2 even when it stored them */
	struct t20_fsm_sharpening *sh = &((struct t20_isp_ctx *)ctx)->sharpening;
	uint32_t strength = (uint32_t)value;

	*result = 0;
	if (direction & 0xff) {
		if ((uint8_t)direction == 1) {
			*result = sh->strength;
			return 0;
		}
		return 2;
	}
	if (strength >= 256)
		return 2;
	sh->strength = (uint8_t)strength;
	if (strength < 129) {
		sh->strength_scale = (uint16_t)strength;
		return 2;
	}
	strength *= strength;
	strength *= strength;
	sh->strength_scale = (uint16_t)(strength >> 21);
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028b00 origin=fragment_seed original=sharpening_fsm_clear */
T20_NO_STORE_MERGE int32_t sharpening_fsm_clear(struct t20_fsm_sharpening *fsm)
{
	/* Neutral strength (Q7 0x80 = unity) and its 0..255 API value. */
	fsm->strength_scale = 128;
	fsm->strength = (uint8_t)-128;
	fsm->field_4d = 10;
	fsm->field_4e = (uint8_t)-26;
	/* Histogram thresholds in percent and their default width/height divisor. */
	fsm->hist_thresh1 = 5;
	fsm->hist_thresh2 = 10;
	fsm->hist_thresh3 = 10;
	fsm->hist_thresh4 = 10;
	fsm->hist_width = 1;
	fsm->hist_height = 1;
	fsm->inv_slope = 256;
	fsm->mode = 0;
	fsm->field_60 = 0;
	fsm->offset = 0;
	fsm->gamma_log2 = 12;

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028be8 origin=model_output original=sharpening_fsm_switch_state */
int32_t sharpening_fsm_switch_state(int32_t *fsm, int32_t new_state)
{
	int32_t result = fsm[1];

	if (new_state == result)
		return result;

	((void **)fsm)[1] = new_state;

	if (result == 0)
		apical_isp_raise_event(*fsm, 0x12);

	result = 3;

	if (new_state == 0)
		return sharpening_initialize((struct t20_fsm_sharpening *)fsm);

	if (new_state == result)
		return sharpening_update(fsm);

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028c7c origin=model_output original=sharpening_fsm_process_state */
void sharpening_fsm_process_state(int32_t *fsm)
{
	volatile int32_t state = t20_hdr(fsm)->state;

	for (;;) {
		if (state == 0) {
			state = 1;
		} else {
			if ((unsigned)(state - 3) >= 2)
				return;
			state = 2;
		}
		sharpening_fsm_switch_state(fsm, state);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028ce8 origin=model_output original=sharpening_fsm_process_event */
int32_t sharpening_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t next_state;

	if (event == 15) {
		if (fsm->state != 2)
			return 0;
		next_state = 1;
	} else if (event < 16) {
		if (event != 11)
			return 0;
		if (fsm->state != 2)
			return 0;
		next_state = 3;
	} else if (event == 16) {
		if (fsm->state != 1)
			return 0;
		next_state = 2;
	} else {
		if (event != 20)
			return 0;
		if (fsm->state != 2)
			return 0;
		next_state = 4;
	}

	sharpening_fsm_switch_state(fsm_ptr, next_state);
	sharpening_fsm_process_state(fsm_ptr);
	return 1;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002f558 origin=fragment_seed original=setup_parameters_to_default */
int32_t setup_parameters_to_default(uintptr_t fsm_addr)
{
	struct t20_fsm_sharpening *fsm = (struct t20_fsm_sharpening *)fsm_addr;

	fsm->offset = 0;
	fsm->inv_slope = 256;

	return sensor_update_black((int32_t *)((char *)fsm->hdr.isp + 12));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002f578 origin=model_output original=sharpening_initialize */
uint32_t sharpening_initialize(struct t20_fsm_sharpening *sharp)
{
	enum {
		CALIBRATION_GAMMA_LINEAR = 0xb,
		CALIBRATION_GAMMA_FS_HDR = 0xc,
		CALIBRATION_GAMMA_NATIVE = 0xd,
		CALIBRATION_GAMMA_FS_LIN = 0xe,
	};
	struct t20_isp_ctx *owner = sharp->hdr.isp;
	uint8_t wdr_mode = owner->general.wdr_mode;
	const uint16_t *gamma;
	int32_t gamma_idx;
	uint32_t result;
	int32_t rows;
	int32_t *entry;
	int32_t *entry2;

	if (wdr_mode == 1)
		gamma_idx = CALIBRATION_GAMMA_FS_HDR;
	else if (wdr_mode == 0)
		gamma_idx = CALIBRATION_GAMMA_LINEAR;
	else if (wdr_mode == 2)
		gamma_idx = CALIBRATION_GAMMA_NATIVE;
	else if (wdr_mode == 3)
		gamma_idx = CALIBRATION_GAMMA_FS_LIN;
	else
		gamma_idx = 0;

	sharp->mode = 0x2d;
	sharp->inv_slope = 0x3ff;
	sharp->offset = 0;

	gamma = (const uint16_t *)(uintptr_t)_GET_USHORT_PTR(gamma_idx);

	/* The last gamma entry defines the fixed-point range used by the
	 * sharpening curve. */
	{
		int32_t len = _GET_LEN(CALIBRATION_GAMMA_LINEAR);
		int32_t off = (len - 1) << 1;
		uint16_t last = *(const uint16_t *)((const char *)gamma + off);
		sharp->gamma_log2 = (uint8_t)math_log2(last + 1, 0, 0);
	}

	sharp->field_1c = 1;

	result = owner->general.wdr_mode;

	/* OEM 0x2ecec..0x2eefc: for WDR modes 0..3 publish the first/last
	 * values of the directional table 0x42+mode and of the
	 * un-directional table 0x47+mode as the global sharpening limits. */
	if (result <= 3) {
		static const uint8_t mod_tab[4][2] = {
			{ 0x42, 0x47 }, { 0x43, 0x48 }, { 0x44, 0x49 }, { 0x45, 0x4a },
		};
		int32_t mod_idx = mod_tab[result][0];
		int32_t mod_idx2 = mod_tab[result][1];

		/* Packed rows are { u16 gain, u16 value }: the value of row n
		 * is at byte offset 4*n + 2. */
		entry = (int32_t *)_GET_MOD_ENTRY16_PTR(mod_idx);
		stab.global_maximum_directional_sharpening = (uint8_t)(*(uint16_t *)((char *)entry + 2));
		rows = _GET_ROWS(mod_idx);
		entry2 = (int32_t *)_GET_MOD_ENTRY16_PTR(mod_idx);
		stab.global_minimum_directional_sharpening = (uint8_t)(*(uint16_t *)((uintptr_t)entry2 + ((rows - 1) << 2) + 2));
		entry = (int32_t *)_GET_MOD_ENTRY16_PTR(mod_idx2);
		stab.global_maximum_un_directional_sharpening = (uint8_t)(*(uint16_t *)((char *)entry + 2));
		rows = _GET_ROWS(mod_idx2);
		result = (uint32_t)(*(uint16_t *)((uintptr_t)entry + ((rows - 1) << 2) + 2));
		stab.global_minimum_un_directional_sharpening = (uint8_t)result;
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002f87c origin=model_output original=sharpening_update */
int32_t sharpening_update(int32_t *fsm)
{
	int32_t *base;
	uint32_t mode;
	uint16_t *lut;
	int32_t hist_val;
	int32_t width;
	int32_t height;
	int32_t thresh1;
	int32_t thresh2;
	int32_t thresh3;
	int32_t thresh4;
	uint32_t idx1;
	uint32_t idx2;
	uint32_t idx3;
	uint32_t idx4;
	uint32_t flag;
	uint32_t val;
	uint32_t gamma_lo;
	uint32_t gamma_hi;
	uint32_t avg_lo;
	uint32_t avg_hi;
	int32_t shift;
	uint32_t scaled_lo;
	uint32_t scaled_hi;
	uint32_t max_val;
	uint32_t diff;
	uint32_t inv;
	uint32_t result;
	int32_t neg_result;
	uint32_t hdr_idx;
	int32_t mod_val;
	int16_t *mod_ptr;
	int32_t mod_idx;
	int16_t *mod_ptr2;
	uint32_t s1_val;
	uint32_t fp_val;
	uint32_t mask;
	uint32_t calc_val;
	uint32_t rows;
	uint32_t scale;
	uint32_t hdr_byte;

	mode = ((struct t20_fsm_sharpening *)fsm)->mode;
	base = (int32_t *)*fsm;

	if (mode == 0x2d) {
		setup_parameters_to_default(fsm);
		base = (int32_t *)*fsm;
	} else if (mode != 0x2e) {
		base = (int32_t *)*fsm;
	} else {
		au_read_histogram(fsm);
		base = (int32_t *)*fsm;
		hdr_idx = _GET_HDR_TABLE_INDEX(0xb, ((struct t20_isp_ctx *)base)->general.wdr_mode);
		lut = (uint16_t *)_GET_USHORT_PTR(hdr_idx);
		hist_val = ((struct t20_fsm_sharpening *)fsm)->hist_total;
		width = ((struct t20_fsm_sharpening *)fsm)->hist_width;
		height = ((struct t20_fsm_sharpening *)fsm)->hist_height;
		thresh1 = ((struct t20_fsm_sharpening *)fsm)->hist_thresh1;
		thresh2 = ((struct t20_fsm_sharpening *)fsm)->hist_thresh2;
		thresh3 = ((struct t20_fsm_sharpening *)fsm)->hist_thresh3;
		thresh4 = ((struct t20_fsm_sharpening *)fsm)->hist_thresh4;

		if (width == 0)
			return -1;
		if (height == 0)
			return -1;

		idx1 = 0;
		while (idx1 < 0x100) {
			if ((uint32_t)((struct t20_fsm_sharpening *)fsm)->hist[idx1] >= (uint32_t)thresh1 * (uint32_t)hist_val / (uint32_t)(width * 0x64))
				break;
			idx1++;
		}
		if (idx1 >= 0x100)
			idx1 = 0;

		idx2 = 0;
		while (idx2 < 0x100) {
			if ((uint32_t)((struct t20_fsm_sharpening *)fsm)->hist[idx2] >= (uint32_t)thresh3 * (uint32_t)hist_val / (uint32_t)(width * 0x64))
				break;
			idx2++;
		}
		if (idx2 >= 0x100)
			idx2 = 0;

		idx3 = 0;
		while (idx3 < 0x100) {
			if ((uint32_t)((struct t20_fsm_sharpening *)fsm)->hist[idx3] >= (uint32_t)hist_val - (uint32_t)thresh4 * (uint32_t)hist_val / (uint32_t)(height * 0x64))
				break;
			idx3++;
		}
		if (idx3 >= 0x100)
			idx3 = 0;

		idx4 = 0;
		flag = 0;
		while (idx4 < 0x100) {
			if ((uint32_t)((struct t20_fsm_sharpening *)fsm)->hist[idx4] >= (uint32_t)hist_val - (uint32_t)thresh2 * (uint32_t)hist_val / (uint32_t)(height * 0x64)) {
				flag = (((struct t20_fsm_sharpening *)fsm)->field_4d < idx1) ? 1 : 0;
				break;
			}
			idx4++;
		}
		if (idx4 >= 0x100) {
			idx4 = 0;
			flag = (((struct t20_fsm_sharpening *)fsm)->field_4d < idx1) ? 1 : 0;
		}

		if (flag == 0) {
			idx2 = 0;
		} else {
			uint32_t diff_idx = (uint32_t)idx1 - (uint32_t)(((struct t20_fsm_sharpening *)fsm)->field_4d);
			if (idx2 < diff_idx) {
				/* keep idx2 */
			} else {
				idx2 = diff_idx;
			}
		}

		val = 0xff;
		if ((idx4 < ((struct t20_fsm_sharpening *)fsm)->field_4e) != 0) {
			if (((struct t20_fsm_sharpening *)fsm)->field_4e == 0)
				return -1;
			val = ((idx4 << 8) / ((struct t20_fsm_sharpening *)fsm)->field_4e) & 0xffff;
		}

		if (val < idx3)
			val = idx3;

		gamma_lo = histogramspace_to_gamma_space(idx2);
		gamma_hi = histogramspace_to_gamma_space(val);

		avg_lo = 0;
		if (gamma_lo != 0) {
			avg_lo = ((uint32_t)lut[gamma_lo] + (uint32_t)lut[gamma_lo - 1]) >> 1;
		}

		shift = ((struct t20_fsm_sharpening *)fsm)->gamma_log2 - 0xa;
		/* vendor 0x2f340..0x2f3b4: srav then andi 0xffff (zero extension) */
		scaled_lo = (uint32_t)((int32_t)avg_lo >> (shift & 0x1f)) & 0xffff;

		if (val != 0xff) {
			avg_hi = ((uint32_t)lut[gamma_hi] + (uint32_t)lut[gamma_hi + 1]) >> 1;
		} else {
			avg_hi = (uint32_t)lut[gamma_hi];
		}

		scaled_hi = (uint32_t)((int32_t)avg_hi >> (shift & 0x1f)) & 0xffff;

		if ((int32_t)(scaled_lo << 1) >= (int32_t)scaled_hi)
			max_val = ((scaled_lo << 1) + 1) & 0xffff;
		else
			max_val = scaled_hi;

		diff = max_val - scaled_lo;
		if (max_val == scaled_lo) {
			result = 0;
			inv = 0x100;
		} else {
			if (diff == 0)
				return -1;
			inv = (uint16_t)(0x3ff0000 / (diff << 8));
			result = (uint16_t)((int32_t)(scaled_lo * 0x3ff) / (int32_t)diff);
		}

		neg_result = -(int32_t)result;
		((struct t20_fsm_sharpening *)fsm)->offset = (int16_t)neg_result;
		((struct t20_fsm_sharpening *)fsm)->inv_slope = (uint16_t)inv;
		base = (int32_t *)*fsm;
	}

	hdr_byte = ((struct t20_isp_ctx *)base)->general.wdr_mode;
	mod_val = ((int32_t)(((struct t20_isp_ctx *)base)->cmos.sensor_again_log2 + ((struct t20_isp_ctx *)base)->cmos.sensor_dgain_log2 + ((struct t20_isp_ctx *)base)->cmos.isp_dgain_log2) >> 8);

	if (hdr_byte == 1) {
		mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(0x43);
		mod_idx = 0x48;
	} else if (hdr_byte == 2) {
		mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(0x44);
		mod_idx = 0x49;
	} else {
		mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(0x42);
		mod_idx = 0x47;
	}

	mod_ptr2 = (int16_t *)_GET_MOD_ENTRY16_PTR(mod_idx);

	if (stab.global_manual_directional_sharpening == 0) {
		rows = _GET_ROWS(0x42);
		calc_val = calc_scaled_modulation_u16((int16_t)(mod_val & 0xffff),
			(int16_t)stab.global_maximum_directional_sharpening,
			(int16_t)stab.global_minimum_directional_sharpening,
			(uintptr_t)mod_ptr, (int32_t)rows);
		scale = ((struct t20_fsm_sharpening *)fsm)->strength_scale;
		s1_val = (uint32_t)((uint16_t)((calc_val * scale) >> 7));
		if (s1_val >= 0x100)
			s1_val = 0xff;
		stab.global_directional_sharpening_target = (uint8_t)s1_val;
	} else {
		s1_val = stab.global_directional_sharpening_target;
	}

	if (stab.global_manual_un_directional_sharpening == 0) {
		rows = _GET_ROWS(0x47);
		calc_val = calc_scaled_modulation_u16((int16_t)(mod_val & 0xffff),
			(int16_t)stab.global_maximum_un_directional_sharpening,
			(int16_t)stab.global_minimum_un_directional_sharpening,
			(uintptr_t)mod_ptr2, (int32_t)rows);
		scale = ((struct t20_fsm_sharpening *)fsm)->strength_scale;
		fp_val = (uint32_t)((uint16_t)((calc_val * scale) >> 7));
		if (fp_val >= 0x100)
			fp_val = 0xff;
		stab.global_un_directional_sharpening_target = (uint8_t)fp_val;
	} else {
		fp_val = stab.global_un_directional_sharpening_target;
	}

	mask = 0xffffff00;
	APICAL_WRITE_32(0x43c, (APICAL_READ_32(0x43c) & mask) | s1_val);
	APICAL_WRITE_32(0x440, (APICAL_READ_32(0x440) & mask) | fp_val);

	hdr_idx = _GET_HDR_TABLE_INDEX(0x65, ((struct t20_isp_ctx *)base)->general.wdr_mode);
	mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(hdr_idx);
	rows = _GET_ROWS(0x65);
	calc_val = calc_modulation_u16((uint16_t)(mod_val & 0xffff), (uintptr_t)mod_ptr, (int32_t)rows);
	APICAL_WRITE_32(0x504, (calc_val & 0xff) | (APICAL_READ_32(0x504) & mask));

	hdr_idx = _GET_HDR_TABLE_INDEX(0x6a, ((struct t20_isp_ctx *)base)->general.wdr_mode);
	mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(hdr_idx);
	rows = _GET_ROWS(0x6a);
	calc_val = calc_modulation_u16((uint16_t)(mod_val & 0xffff), (uintptr_t)mod_ptr, (int32_t)rows);
	APICAL_WRITE_32(0x624, (calc_val & 0xff) | (APICAL_READ_32(0x624) & mask));

	hdr_idx = _GET_HDR_TABLE_INDEX(0x6f, ((struct t20_isp_ctx *)base)->general.wdr_mode);
	mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(hdr_idx);
	rows = _GET_ROWS(0x6f);
	calc_val = calc_modulation_u16((uint16_t)(mod_val & 0xffff), (uintptr_t)mod_ptr, (int32_t)rows);
	/* firmware 0x9b0/0xa08/0xa5c: the modulation values are masked to 8 bits */
	return APICAL_WRITE_32(0x724, (calc_val & 0xff) | (APICAL_READ_32(0x724) & mask));
}
