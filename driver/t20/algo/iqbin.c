/* Apical firmware of the T10 / T20 ISP, read from the stock tx-isp-t20.ko (3.10.14); see int.h. */
/* Apical firmware of the T10 / T20: IQ tables: calibration, tuning values (stab), sensor sequences */
#include "int.h"

int32_t _GET_SIZE(int32_t arg1);
int32_t apical_custom_sequence(void);
char * sensor_load_binary_sequence(int32_t *dev, void *base, int32_t idx);

/* WHOLE_DRIVER_CANDIDATE fn_00000000000156e8 origin=fragment_seed original=apical_get_fw */
int32_t apical_get_fw(void)
{
	/* OEM 0x156e8 returns the firmware context at .bss + 0x3e70. */
	return (int32_t)(uintptr_t)&__fw;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000156f4 origin=model_output original=apical_init_calibrations */
int32_t apical_init_calibrations(int32_t mode)
{
	int32_t supported;
	int32_t ret;

	supported = preview_set_supported();
	if (supported == 0) {
		ret = 0;
	} else {
		if (mode == 1) {
			ret = 1;
		} else if (mode != 3) {
			ret = 0;
		} else {
			ret = 1;
		}
	}
	return init_isp_set(ret);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001574c origin=model_output original=init_stab */
int32_t init_stab(void)
{
    stab.global_freeze_firmware = 0;
    stab.global_exposure_ratio = 8;
    stab.global_anti_flicker_frequency = 50;
    stab.global_max_exposure_ratio = 16;
    stab.global_max_sensor_analog_gain = 117;
    stab.global_max_isp_digital_gain = 32;
    stab.global_manual_exposure = 0;
    stab.global_manual_integration_time = 0;
    stab.global_manual_sensor_analog_gain = 0;
    stab.global_manual_sensor_digital_gain = 0;
    stab.global_manual_isp_digital_gain = 0;
    stab.global_manual_directional_sharpening = 0;
    stab.global_manual_un_directional_sharpening = 0;
    stab.global_manual_iridix = 0;
    stab.global_manual_sinter = 0;
    stab.global_manual_temper = 0;
    stab.global_manual_awb = 0;
    stab.global_manual_saturation = 0;
    stab.global_manual_exposure_ratio = 0;
    stab.global_antiflicker_enable = 0;
    stab.global_sensor_analog_gain = 0;
    stab.global_sensor_digital_gain = 0;
    stab.global_isp_digital_gain = 0;
    stab.global_directional_sharpening_target = 0;
    stab.global_un_directional_sharpening_target = 0;
    stab.global_max_sensor_digital_gain = 0;
    stab.global_iridix_strength_target = 0;
    stab.global_sinter_threshold_target = 0;
    stab.global_temper_threshold_target = 0;
    stab.global_awb_red_gain = -128;
    stab.global_awb_blue_gain = -128;
    stab.global_saturation_target = 0;
    stab.global_ae_compensation = -128;
    stab.global_calibrate_bad_pixels = 0;
    stab.global_dis_x = 0;
    stab.global_dis_y = 0;
    return (int32_t)&stab;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016220 origin=model_output original=load_isp_sequence */
char *load_isp_sequence(char sequence_idx)
{
	struct apical_sbus_dev bus;
	int32_t custom_ret;

	/* OEM 0x16220 reserves 24 bytes at sp+0x10 for apical_sbus_t.
	 * T20's SDK header confirms mask/read/write at byte offsets 0/16/20. */
	apical_sbus_isp_init(&bus);
	bus.flags = 0xa7;
	custom_ret = apical_custom_sequence();
	t20fw_trace("T20FW load_sequence idx=%u bus=%p read=%p write=%p data=%p\n",
	       (uint32_t)(sequence_idx & 0xff), &bus, (void *)bus.pad[3],
	       (void *)bus.write_fn, (void *)custom_ret);
	if (custom_ret != 0) {
		char *result = sensor_load_binary_sequence((int32_t *)&bus,
			(void *)custom_ret, (uint32_t)(sequence_idx & 0xff));
		t20fw_trace("T20FW load_sequence done result=%p\n", result);
		return result;
	}
	return NULL;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000183ac origin=model_output original=sensor_load_binary_sequence */
char *sensor_load_binary_sequence(int32_t *dev, void *base, int32_t idx)
{
	uint8_t *p;
	uint32_t offset = 0;
	uint8_t *buf;
	uint32_t len;
	uint32_t reg;
	uint32_t i;
	uint32_t u32_count;
	uint32_t u16_count;
	uint32_t u8_count;
	uint32_t val;
	uint32_t mask;
	uint32_t data;
	uint8_t *dst;
	uint8_t *src;
	uint8_t *mask_ptr;
	uint8_t *data_ptr;
	uint32_t sbus_addr;
	uint32_t tmp;

	p = (uintptr_t)base + (idx << 1);
	reg = ((uint32_t)p[1] << 8) | (uint32_t)p[0];
	p = (uintptr_t)base + reg;

	while (1) {
		uint8_t op = *p;

		if (op == 0x10) {
			offset += p[1];
			p = (void *)(uintptr_t)((uintptr_t)p + (2));
			continue;
		}

		if (op < 0x11) {
			if (op == 1) {
				offset = ((uint32_t)p[2] << 8) | (uint32_t)p[1];
				p = (void *)(uintptr_t)((uintptr_t)p + (3));
				continue;
			}
			if (op == 0)
				break;
			if (op == 2) {
				offset = ((uint32_t)p[4] << 24) | ((uint32_t)p[3] << 16) |
					((uint32_t)p[2] << 8) | (uint32_t)p[1];
				p = (void *)(uintptr_t)((uintptr_t)p + (5));
				continue;
			}
			goto handle_op;
		}

		if (op == 0xe0) {
			usleep_range(p[1], p[1] + 100);
			p = (void *)(uintptr_t)((uintptr_t)p + (2));
			continue;
		}

		if (op < 0xe1) {
			if (op == 0x11) {
				offset -= p[1];
				p = (void *)(uintptr_t)((uintptr_t)p + (2));
				continue;
			}
			goto handle_op;
		}

		if (op == 0xe1) {
			usleep_range(((uint32_t)p[2] << 8) | (uint32_t)p[1],
				(((uint32_t)p[2] << 8) | (uint32_t)p[1]) + 100);
			p = (void *)(uintptr_t)((uintptr_t)p + (3));
			continue;
		}

		if (op == 0xe2) {
			uint32_t delay = ((uint32_t)p[4] << 24) | ((uint32_t)p[3] << 16) |
				((uint32_t)p[2] << 8) | (uint32_t)p[1];
			usleep_range(delay, delay + 100);
			p = (void *)(uintptr_t)((uintptr_t)p + (5));
			continue;
		}

handle_op:
		switch (op >> 4) {
		case 3:
			len = (op & 0xf) + 1;
			reg = (uint32_t)p[1] + offset;
			buf = (uintptr_t)p + 2;

			/* stock 0x17c44: longer masked writes are skipped (openimp #1957) */
			if (len >= 5) {
				p = (void *)(uintptr_t)((uintptr_t)p + (2 + (len << 1)));
				continue;
			}
			{
				uint8_t local_buf[8];
				memcpy(local_buf, (uintptr_t)buf, len << 1);
				buf = local_buf;
			}

			u32_count = len >> 2;
			dst = buf;
			src = buf + len;
			mask_ptr = buf;
			data_ptr = buf;

			for (i = 0; i < u32_count; i++) {
				val = apical_sbus_read_u32(dev, reg + ((uintptr_t)i << 2));
				/* OEM HLIL 0x1860c-0x18638 starts the mask at
				 * buf + len + byte_offset. */
				mask = ((uint32_t)src[3] << 24) | ((uint32_t)src[2] << 16) |
					((uint32_t)src[1] << 8) | (uint32_t)src[0];
				data = ((uint32_t)mask_ptr[3] << 24) | ((uint32_t)mask_ptr[2] << 16) |
					((uint32_t)mask_ptr[1] << 8) | (uint32_t)mask_ptr[0];
				val = (val & ~mask) | (mask & data);
				/* These are byte stores in OEM 0x18678-0x1868c.  The
				 * recovered void ** stores overwrote the interpreter stack. */
				dst[3] = (uint8_t)(val >> 24);
				dst[2] = (uint8_t)(val >> 16);
				dst[1] = (uint8_t)(val >> 8);
				dst[0] = (uint8_t)val;
				dst = (void *)(uintptr_t)((uintptr_t)dst + (4));
				src = (void *)(uintptr_t)((uintptr_t)src + (4));
				mask_ptr = (void *)(uintptr_t)((uintptr_t)mask_ptr + (4));
				data_ptr = (void *)(uintptr_t)((uintptr_t)data_ptr + (4));
			}

			u16_count = (len - (u32_count << 2)) >> 1;
			dst = (uintptr_t)buf + (u32_count << 2);
			src = (uintptr_t)buf + len + (u32_count << 2);
			mask_ptr = (uintptr_t)buf + (u32_count << 2);
			data_ptr = (uintptr_t)buf + (u32_count << 2);

			for (i = 0; i < u16_count; i++) {
				val = apical_sbus_read_u16(dev, reg + (u32_count << 2) + ((uintptr_t)i << 1));
				mask = ((uint32_t)src[1] << 8) | (uint32_t)src[0];
				data = ((uint32_t)mask_ptr[1] << 8) | (uint32_t)mask_ptr[0];
				val = (val & ~mask) | (mask & data);
				dst[1] = (uint8_t)(val >> 8);
				dst[0] = (uint8_t)val;
				dst = (void *)(uintptr_t)((uintptr_t)dst + (2));
				src = (void *)(uintptr_t)((uintptr_t)src + (2));
				mask_ptr = (void *)(uintptr_t)((uintptr_t)mask_ptr + (2));
				data_ptr = (void *)(uintptr_t)((uintptr_t)data_ptr + (2));
			}

			u8_count = len - (u32_count << 2) - (u16_count << 1);
			dst = (uintptr_t)buf + (u32_count << 2) + (u16_count << 1);
			src = (uintptr_t)buf + len + (u32_count << 2) + (u16_count << 1);
			mask_ptr = (uintptr_t)buf + (u32_count << 2) + (u16_count << 1);
			data_ptr = (uintptr_t)buf + (u32_count << 2) + (u16_count << 1);

			for (i = 0; i < u8_count; i++) {
				val = apical_sbus_read_u8(dev, reg + (u32_count << 2) + (u16_count << 1) + (uintptr_t)i);
				mask = src[0];
				data = mask_ptr[0];
				val = (val & ~mask) | (mask & data);
				dst[0] = (uint8_t)val;
				dst++;
				src++;
				mask_ptr++;
				data_ptr++;
			}

			sensor_write_data(dev, reg, (char *)buf, len);
			p = (void *)(uintptr_t)((uintptr_t)p + (2 + (len << 1)));
			break;

		case 0xf:
			sensor_load_binary_sequence(dev, base, op & 0xf);
			p = (void *)(uintptr_t)((uintptr_t)p + (1));
			break;

		case 2:
			sensor_write_data(dev, (uint32_t)p[1] + offset, (uintptr_t)p + 2, (op & 0xf) + 1);
			p = (void *)(uintptr_t)((uintptr_t)p + ((op & 0xf) + 3));
			break;

		default:
			p = (void *)(uintptr_t)((uintptr_t)p + (1));
			break;
		}
	}

	return (char *)p;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e328 origin=fragment_seed original=apical_sensor_calibration_update */
int32_t apical_sensor_calibration_update(uint32_t table_id, uint32_t direction, uintptr_t data, uint32_t data_size, uintptr_t result_ptr)
{
	uint32_t *status = (uint32_t *)result_ptr;
	uint8_t *buffer = (uint8_t *)data;
	uint8_t *lut;
	uint32_t lut_size;

	/* OEM 0x1e328 takes the result pointer as its fifth argument. */
	*status = 0;
	if (table_id >= 0x115 || !buffer) {
		*status = 1;
		return 5;
	}

	lut_size = (uint32_t)_GET_SIZE(table_id);
	if (data_size != lut_size) {
		*status = 2;
		return 5;
	}

	lut = (uint8_t *)_GET_LUT_PTR(table_id);
	if ((direction & 0xff) == 1)
		memcpy(buffer, lut, lut_size);
	else
		memcpy(lut, buffer, lut_size);

	*status = 0;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e408 origin=model_output original=get_calibration_description */
int32_t get_calibration_description(int32_t calibration_id)
{
	uint32_t width;
	uint32_t rows;
	uint32_t cols;

	if ((uint32_t)calibration_id >= 0x115)
		return 0;

	width = (uint32_t)_GET_WIDTH(calibration_id);
	rows = (uint32_t)_GET_ROWS(calibration_id);
	cols = (uint32_t)_GET_COLS(calibration_id);

	return (int32_t)((rows << 0xf) | cols | ((width - 1) << 0x1e));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e520 origin=model_output original=apical_api_calibration */
int32_t apical_api_calibration(uint32_t cal_id, uint32_t direction, void *data, uint32_t length, int32_t *result_out)
{
/*
 * An empty "continue": carries GCC's not-taken branch hint of the vendor
 * jump that stood here, so the build keeps the vendor block layout.
 */
#define T20_JUMP_HINT() do { continue; } while (0)
	uint32_t idx = cal_id & 0xff;
	uint32_t mode = direction & 0xff;
	uint32_t result = 5;
	uint32_t api2frm;
	uint32_t fw_base;
	uint32_t isp_index;
	uint32_t fw_ctx;
	uint32_t owner;
	uint32_t sensor_idx;
	uint32_t cmp_val;
	uint32_t cmp2;

/* Address of a member of the ISP context selected by fw_ctx. */
#define CAL_CTX(member) (fw_ctx + (__builtin_offsetof(struct t20_fw_outer, isp) + \
				   __builtin_offsetof(struct t20_isp_ctx, member)))
/* WDR mode of the context that owns the general FSM. */
#define CAL_WDR_MODE() t20_wdr_mode((struct t20_isp_ctx *)(uintptr_t)(owner))

	*result_out = 0;
	api2frm = (uint32_t)(uintptr_t)GET_API2FRM_IDX();
	fw_base = (uint32_t)(uintptr_t)apical_get_fw();
	isp_index = *(uint32_t *)(uintptr_t)fw_base;	/* fw->isp_index */

	if (mode >= 2) {
		*result_out = 1;
		return 5;
	}

	if (idx >= 0x8c)
		return 5;

	sensor_idx = (int16_t)(*(uint16_t *)(api2frm + (idx << 1)));
	/* The table marks unmapped ids with 0xffff; sensor_idx is the
	 * sign-extended halfword, so compare the halfword. */
	if ((uint16_t)sensor_idx == 0xffff)
		return 5;

	result = apical_sensor_calibration_update(sensor_idx, mode, data, length, result_out);
	if (mode != 0)
		return result;

	/*
	 * The stock T20 binary uses a 0x2fb8-byte firmware-context stride:
	 *
	 *     fw_ctx = apical_get_fw() + fw_index * 0x2fb8
	 *
	 * This was previously reconstructed as multiplication by the address of
	 * calibration_rghigh_lut_max.  That happened to survive some load layouts,
	 * but made the first calibration IRQ walk far beyond the firmware context.
	 */
	fw_ctx = fw_base + isp_index * sizeof(struct t20_isp_ctx);

	/* general_fsm.p_fsm_mgr (fw_ctx + 0x18 + 0x14e8) is only set by
	 * apical_isp_init().  The stock code dereferences it unconditionally;
	 * a calibration that arrives while the context is not initialised (or
	 * is being re-initialised) must fail instead of oopsing at 0x1524. */
	if (isp_index != 0 || *(uint32_t *)CAL_CTX(general.hdr.isp) == 0) {
		*result_out = 1;
		return 5;
	}

	/*
	 * One pass over the id ranges.  "break" leaves the switch for the
	 * WDR bound check (cmp2 = 2 or 3: re-apply when cmp_val <= cmp2),
	 * "continue" leaves the loop for the colour-matrix id check
	 * (cmp2 = the one id that needs the CCM refresh).
	 */
	do {
		switch (0) {
		default:
			if (sensor_idx < 0x1e) {
				if (sensor_idx < 0x1a) {
					if (sensor_idx >= 0xf) {
						if (sensor_idx < 0x11) {
							result = 0;
							return result;
						}
						if (sensor_idx < 0x14) {
							owner = *(uint32_t *)CAL_CTX(general.hdr.isp);
							apical_switch_wdr_mode(CAL_WDR_MODE());
							return 0;
						}
						cmp_val = sensor_idx - 0x16;
						cmp2 = 2;
						T20_JUMP_HINT();
						break;
					}
					if (sensor_idx >= 0xb) {
						owner = *(uint32_t *)CAL_CTX(general.hdr.isp);
						apical_switch_wdr_mode(CAL_WDR_MODE());
						return 0;
					}
					if (sensor_idx <= 0) {
						result = 0;
						return result;
					}
					cmp_val = sensor_idx - 6;
					if (sensor_idx >= 5) {
						cmp2 = 3;
						T20_JUMP_HINT();
						break;
					}
					owner = *(uint32_t *)CAL_CTX(general.hdr.isp);
					apical_switch_wdr_mode(CAL_WDR_MODE());
					return 0;
				}
				owner = *(uint32_t *)CAL_CTX(general.hdr.isp);
				apical_switch_wdr_mode(CAL_WDR_MODE());
				return 0;
			}

			if (sensor_idx < 0xdd) {
				if (sensor_idx >= 0xdb) {
					color_matrix_change_CCMs((int32_t *)CAL_CTX(color_matrix));
					return 0;
				}
				if (sensor_idx != 0xcf) {
					cmp2 = 0xd5;
					if (sensor_idx >= 0xd0)
						continue;
					cmp_val = sensor_idx - 0x1f;
					cmp2 = 3;
					T20_JUMP_HINT();
					break;
				}
				iridix_initialize((int32_t *)CAL_CTX(iridix));
				return 0;
			} else if (sensor_idx == 0xf2) {
				color_matrix_change_CCMs((int32_t *)CAL_CTX(color_matrix));
				return 0;
			} else {
				cmp2 = 0xed;
				if (sensor_idx != 0x10c)
					continue;
				result = 5;
				if (defect_pixel_table_write(data, _GET_LEN(0x10c)) == 0)
					return 0;
				return result;
			}
		}

		/* WDR bound check */
		if (cmp2 < cmp_val)
			return 0;
		owner = *(uint32_t *)CAL_CTX(general.hdr.isp);
		apical_switch_wdr_mode(CAL_WDR_MODE());
		return 0;
	} while (0);

	/* colour-matrix id check */
	if (sensor_idx != cmp2)
		return 0;
	color_matrix_change_CCMs((int32_t *)CAL_CTX(color_matrix));
	return 0;
#undef CAL_WDR_MODE
#undef CAL_CTX
#undef T20_JUMP_HINT
}
