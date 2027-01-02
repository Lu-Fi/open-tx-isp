/* Apical firmware of the T10 / T20 ISP, read from the stock tx-isp-t20.ko (3.10.14); see int.h. */
/* Apical firmware of the T10 / T20: tuning commands of the library */
#include "int.h"

/*
 * OEM API accessor template (51 functions, e.g. system_manual_awb 0x19150):
 * *ret = 0 first (bne delay slot); dir 1 (GET) returns the stab field,
 * dir 0 (SET) stores it, any other direction returns 2 without a store.
 */
T20_FW_FN int32_t t20_api_stab_u8(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off)
{
	*ret = 0;
	if ((uint8_t)dir == 1) {
		*ret = ((uint8_t *)&stab)[off];
		return 0;
	}
	if ((uint8_t)dir != 0)
		return 2;
	((uint8_t *)&stab)[off] = (uint8_t)val;
	return 0;
}

T20_FW_FN int32_t t20_api_stab_u16(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off)
{
	*ret = 0;
	if ((uint8_t)dir == 1) {
		*ret = *(uint16_t *)((uint8_t *)&stab + off);
		return 0;
	}
	if ((uint8_t)dir != 0)
		return 2;
	*(uint16_t *)((uint8_t *)&stab + off) = (uint16_t)val;
	return 0;
}

T20_FW_FN int32_t t20_api_stab_u32(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off)
{
	*ret = 0;
	if ((uint8_t)dir == 1) {
		*ret = *(int32_t *)((uint8_t *)&stab + off);
		return 0;
	}
	if ((uint8_t)dir != 0)
		return 2;
	*(uint32_t *)((uint8_t *)&stab + off) = val;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019768 origin=model_output original=system_freeze_firmware */
int32_t system_freeze_firmware(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_freeze_firmware));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019aec origin=model_output original=system_slow_frame_rate_enable */
int32_t system_slow_frame_rate_enable(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_slow_frame_rate_enable));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001aac8 origin=model_output original=fps_mode */
int32_t fps_mode(void *ctx, int32_t unused_value, char direction, int32_t *result)
{
	uint32_t mode = (uint32_t)direction & 0xff;

	*result = 0;

	if (mode == 0)
		return 2;

	if (mode != 1)
		return 1;

	*result = cmos_get_fps(&((struct t20_isp_ctx *)ctx)->cmos);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001c5f4 origin=model_output original=flash_mode */
int32_t flash_mode(void *ctx, char value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t mode = (uint32_t)(uint8_t)direction;

	*result = 0;

	if (mode == 0) {
		t20_flash_set(isp, value);
		apical_isp_raise_event(isp->flash.hdr.isp, 9);
		return 0;
	}

	if (mode != 1)
		return 2;

	*result = t20_flash_get(isp);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001c654 origin=model_output original=flash_time */
int32_t flash_time(void *ctx, int32_t unused_value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t dir = (uint32_t)direction & 0xff;

	*result = 0;

	if (dir == 0) {
		apical_isp_raise_event(*(int32_t *)t20_member_ptr(isp, flash), 9);
		return 0;
	}

	if (dir == 1)
		return 0;

	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d2b4 origin=model_output original=scene_mode */
int32_t scene_mode(void *isp, int32_t mode, char direction, int32_t *result_ptr)
{
	struct t20_isp_ctx *ctx = isp;
	int32_t reset_ok;
	int32_t extra_ok;

	*result_ptr = 0;

	if (direction == 1) {
		*result_ptr = ctx->general.scene_mode;
		return 0;
	}
	if (direction != 0)
		return 2;

	ctx->general.scene_mode = (uint16_t)mode;

	/* back to the defaults: AE/AWB auto, gains auto, no exposure limit */
	reset_ok = apical_command(3, 0x56, 0x25, 0, result_ptr) < 1;

	stab.global_manual_sensor_analog_gain = 0;
	stab.global_manual_sensor_digital_gain = 0;
	stab.global_manual_isp_digital_gain = 0;
	stab.global_max_integration_time = 0xffff;

	if (apical_command(3, 0x60, 0x32, 0, result_ptr) != 0)
		reset_ok = 0;

	apical_command(3, 0x61, 0x15, 0, result_ptr);
	apical_command(3, 0x62, 0x64, 0, result_ptr);

	t20_color_manual(ctx, 0);

	if (apical_command(4, 0x79, 0x80, 0, result_ptr) != 0)
		reset_ok = 0;

	t20_sharp_set_scale(ctx, 0x80);

	switch (mode) {
	case 0x40:
		break;
	case 0x45:
		stab.global_max_integration_time =
			t20_sensor_ctrl(ctx)->param.total.height << 1;
		break;
	case 0x46:
		stab.global_max_integration_time =
			t20_sensor_ctrl(ctx)->param.total.height / 100;
		break;
	case 0x47:
		extra_ok = apical_command(3, 0x61, 0x15, 0, result_ptr) == 0;
		if (apical_command(3, 0x62, 0x2d, 0, result_ptr) != 0)
			return 5;
		if (!extra_ok)
			return 5;
		break;
	case 0x48:
		stab.global_manual_sensor_analog_gain = 1;
		stab.global_sensor_analog_gain = 1;
		stab.global_manual_sensor_digital_gain = 1;
		stab.global_sensor_digital_gain = 1;
		stab.global_manual_isp_digital_gain = 1;
		stab.global_isp_digital_gain = 1;
		if (apical_command(3, 0x5b, 0x8c, 0, result_ptr) != 0)
			return 5;
		break;
	case 0x49:
	case 0x4a:
		extra_ok = apical_command(3, 0x61, 0x23, 0, result_ptr) == 0;
		if (apical_command(3, 0x62, 0x23, 0, result_ptr) != 0)
			extra_ok = 0;
		if (apical_command(4, 0x79, 0x9a, 0, result_ptr) != 0)
			return 5;
		if (!extra_ok)
			return 5;
		break;
	case 0x4b:
		stab.global_manual_sensor_analog_gain = 1;
		stab.global_sensor_analog_gain = 1;
		stab.global_manual_sensor_digital_gain = 1;
		stab.global_sensor_digital_gain = 1;
		stab.global_manual_isp_digital_gain = 1;
		stab.global_isp_digital_gain = 1;
		stab.global_max_integration_time =
			t20_sensor_ctrl(ctx)->param.total.height << 1;
		break;
	case 0x4c:
		t20_sharp_set_scale(ctx, 0x9a);
		break;
	case 0x4d:
		stab.global_max_integration_time =
			t20_sensor_ctrl(ctx)->param.total.height;
		extra_ok = apical_command(3, 0x61, 0x14, 0, result_ptr) == 0;
		if (apical_command(3, 0x62, 0x14, 0, result_ptr) != 0)
			return 5;
		if (!extra_ok)
			return 5;
		break;
	case 0x4e:
		stab.global_max_integration_time =
			t20_sensor_ctrl(ctx)->param.total.height;
		/* fall through */
	case 0x43:
		/* manual colour matrix from calibration table 0xe8 */
		t20_color_manual(ctx, 1);
		t20_color_manual_set(ctx, 0, ((const uint8_t *)_GET_UCHAR_PTR(0xe8))[0]);
		t20_color_manual_set(ctx, 1, ((const uint8_t *)_GET_UCHAR_PTR(0xe8))[1]);
		t20_color_manual_set(ctx, 2, ((const uint8_t *)_GET_UCHAR_PTR(0xe8))[2]);
		t20_color_manual_set(ctx, 3, ((const uint8_t *)_GET_UCHAR_PTR(0xe8))[3]);
		t20_color_manual_set(ctx, 4, ((const uint8_t *)_GET_UCHAR_PTR(0xe8))[4]);
		t20_color_manual_set(ctx, 5, ((const uint8_t *)_GET_UCHAR_PTR(0xe8))[5]);
		t20_color_manual_set(ctx, 6, ((const uint8_t *)_GET_UCHAR_PTR(0xe8))[6]);
		t20_color_manual_set(ctx, 7, ((const uint8_t *)_GET_UCHAR_PTR(0xe8))[7]);
		t20_color_manual_set(ctx, 8, ((const uint8_t *)_GET_UCHAR_PTR(0xe8))[8]);
		break;
	default:
		/* 0x41, 0x42, 0x44 and everything outside 0x40..0x4e */
		return 2;
	}

	return reset_ok ? 0 : 5;
}
/* WHOLE_DRIVER_CANDIDATE fn_00000000000250d0 origin=fragment_seed original=GET_API2FRM_IDX */

/* T21/T23 keep this API-to-firmware mapping in one dedicated table.  The
 * T20 OEM image does the same at .bss + 0x8290; the recovered fragment had
 * incorrectly spread the 140 entries across unrelated globals. */
static uint16_t t20_api2frm_idx[140];
static const uint16_t t20_api2frm_init[140] = {
	239, 226, 251, 238, 217, 214, 231, 246, 227, 212,
	250, 252, 244, 253, 236, 240, 229, 248, 215, 225,
	254, 245, 230, 247, 224, 228, 235, 221, 241, 216,
	151, 152, 243, 116, 131, 126, 121, 233, 222, 232,
	213, 220, 219, 242, 237, 249, 156, 161, 166, 171,
	176, 181, 186, 191, 196, 157, 162, 167, 172, 177,
	182, 187, 192, 197, 223, 234, 218,   1,   6,   2,
	  7,  27,  32, 117, 132, 127, 122,  11,  12, 203,
	204, 207, 268, 136, 137, 141, 142, 201, 267, 266,
	262, 263, 264, 256, 257, 258, 259, 260,  91,  92,
	208, 209, 210, 211,  36,  37,  41,  42, 206,  46,
	 47,  51,  52,  56,  57,  61,  62,  66,  67,  71,
	 72, 101, 102, 106, 107, 111, 112,  81,  82, 202,
	 86,  87, 205, 269, 270, 265, 146, 147, 261, 276,
};

int32_t apical_api_init_idx_array(void)
{
	/*
	 * The OEM compiler materializes this fixed map in the function rather
	 * than lowering it to a short memcpy call.  Keep the stores explicit so
	 * the recovery audit cannot hide a missing or truncated calibration map.
	 */
#define COPY_API2FRM(index) \
	t20_api2frm_idx[index] = t20_api2frm_init[index]
	COPY_API2FRM(0);
	COPY_API2FRM(1);
	COPY_API2FRM(2);
	COPY_API2FRM(3);
	COPY_API2FRM(4);
	COPY_API2FRM(5);
	COPY_API2FRM(6);
	COPY_API2FRM(7);
	COPY_API2FRM(8);
	COPY_API2FRM(9);
	COPY_API2FRM(10);
	COPY_API2FRM(11);
	COPY_API2FRM(12);
	COPY_API2FRM(13);
	COPY_API2FRM(14);
	COPY_API2FRM(15);
	COPY_API2FRM(16);
	COPY_API2FRM(17);
	COPY_API2FRM(18);
	COPY_API2FRM(19);
	COPY_API2FRM(20);
	COPY_API2FRM(21);
	COPY_API2FRM(22);
	COPY_API2FRM(23);
	COPY_API2FRM(24);
	COPY_API2FRM(25);
	COPY_API2FRM(26);
	COPY_API2FRM(27);
	COPY_API2FRM(28);
	COPY_API2FRM(29);
	COPY_API2FRM(30);
	COPY_API2FRM(31);
	COPY_API2FRM(32);
	COPY_API2FRM(33);
	COPY_API2FRM(34);
	COPY_API2FRM(35);
	COPY_API2FRM(36);
	COPY_API2FRM(37);
	COPY_API2FRM(38);
	COPY_API2FRM(39);
	COPY_API2FRM(40);
	COPY_API2FRM(41);
	COPY_API2FRM(42);
	COPY_API2FRM(43);
	COPY_API2FRM(44);
	COPY_API2FRM(45);
	COPY_API2FRM(46);
	COPY_API2FRM(47);
	COPY_API2FRM(48);
	COPY_API2FRM(49);
	COPY_API2FRM(50);
	COPY_API2FRM(51);
	COPY_API2FRM(52);
	COPY_API2FRM(53);
	COPY_API2FRM(54);
	COPY_API2FRM(55);
	COPY_API2FRM(56);
	COPY_API2FRM(57);
	COPY_API2FRM(58);
	COPY_API2FRM(59);
	COPY_API2FRM(60);
	COPY_API2FRM(61);
	COPY_API2FRM(62);
	COPY_API2FRM(63);
	COPY_API2FRM(64);
	COPY_API2FRM(65);
	COPY_API2FRM(66);
	COPY_API2FRM(67);
	COPY_API2FRM(68);
	COPY_API2FRM(69);
	COPY_API2FRM(70);
	COPY_API2FRM(71);
	COPY_API2FRM(72);
	COPY_API2FRM(73);
	COPY_API2FRM(74);
	COPY_API2FRM(75);
	COPY_API2FRM(76);
	COPY_API2FRM(77);
	COPY_API2FRM(78);
	COPY_API2FRM(79);
	COPY_API2FRM(80);
	COPY_API2FRM(81);
	COPY_API2FRM(82);
	COPY_API2FRM(83);
	COPY_API2FRM(84);
	COPY_API2FRM(85);
	COPY_API2FRM(86);
	COPY_API2FRM(87);
	COPY_API2FRM(88);
	COPY_API2FRM(89);
	COPY_API2FRM(90);
	COPY_API2FRM(91);
	COPY_API2FRM(92);
	COPY_API2FRM(93);
	COPY_API2FRM(94);
	COPY_API2FRM(95);
	COPY_API2FRM(96);
	COPY_API2FRM(97);
	COPY_API2FRM(98);
	COPY_API2FRM(99);
	COPY_API2FRM(100);
	COPY_API2FRM(101);
	COPY_API2FRM(102);
	COPY_API2FRM(103);
	COPY_API2FRM(104);
	COPY_API2FRM(105);
	COPY_API2FRM(106);
	COPY_API2FRM(107);
	COPY_API2FRM(108);
	COPY_API2FRM(109);
	COPY_API2FRM(110);
	COPY_API2FRM(111);
	COPY_API2FRM(112);
	COPY_API2FRM(113);
	COPY_API2FRM(114);
	COPY_API2FRM(115);
	COPY_API2FRM(116);
	COPY_API2FRM(117);
	COPY_API2FRM(118);
	COPY_API2FRM(119);
	COPY_API2FRM(120);
	COPY_API2FRM(121);
	COPY_API2FRM(122);
	COPY_API2FRM(123);
	COPY_API2FRM(124);
	COPY_API2FRM(125);
	COPY_API2FRM(126);
	COPY_API2FRM(127);
	COPY_API2FRM(128);
	COPY_API2FRM(129);
	COPY_API2FRM(130);
	COPY_API2FRM(131);
	COPY_API2FRM(132);
	COPY_API2FRM(133);
	COPY_API2FRM(134);
	COPY_API2FRM(135);
	COPY_API2FRM(136);
	COPY_API2FRM(137);
	COPY_API2FRM(138);
	COPY_API2FRM(139);
#undef COPY_API2FRM
	return (int32_t)(uintptr_t)t20_api2frm_idx;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000025578 origin=model_output original=apical_command */
int32_t apical_command(uint32_t cmd, uint32_t sub, uint32_t val, uint32_t type, uint32_t *data)
{
	struct t20_fw_outer *fw;
	uint32_t api_base;
	uint32_t cmd_idx;
	uint32_t sub_idx;
	uint32_t type_b;
	uint32_t val_b;
	uint32_t val_w;

	type_b = type & 0xff;
	cmd_idx = cmd & 0xff;
	sub_idx = sub & 0xff;
	val_b = val & 0xff;
	val_w = val & 0xffff;

	/* OEM 0x255b8-0x255d0: the command API works on the selected ISP
	 * context of the firmware object. */
	fw = (struct t20_fw_outer *)(uintptr_t)apical_get_fw();
	api_base = (uint32_t)(uintptr_t)&fw->isp[fw->isp_index];

	switch (cmd_idx) {
	case 0:
		if (sub_idx >= 8)
			return 4;
		switch (sub_idx) {
		case 0: return selftest_sensor_id(api_base, val, type_b, data);
		case 1: return selftest_sensor_interface(api_base, val, type_b, data);
		case 2: return selftest_isp_interface(api_base, val, type_b, data);
		case 3: return selftest_lens_interface(api_base, val, type, data);
		case 4: return selftest_isp_revision(api_base, val, type_b, data);
		case 5: return selftest_fw_revision(api_base, val, type_b, data);
		case 6: return selftest_api_revision(api_base, val, type_b, data);
		case 7: return selftest_calibration_revision(api_base, val, type_b, data);
		}
		break;
	case 1:
		sub_idx = (sub_idx - 8) & 0xff;
		if (sub_idx >= 0x37)
			return 4;
		switch (sub_idx) {
		case 0: return buffer_data_type(api_base, val, type_b, data);
		case 1: return isp_system_state(api_base, val, type_b, data);
		case 2: return test_pattern_enable(api_base, val, type_b, data);
		case 3: return test_pattern(api_base, val, type_b, data);
		case 4: return system_freeze_firmware(api_base, val_b, type_b, data);
		case 5: return system_manual_exposure(api_base, val_b, type_b, data);
		case 6: return system_manual_exposure_ratio(api_base, val_b, type_b, data);
		case 7: return system_manual_integration_time(api_base, val_b, type_b, data);
		case 8: return system_manual_sensor_analog_gain(api_base, val_b, type_b, data);
		case 9: return system_manual_sensor_digital_gain(api_base, val_b, type_b, data);
		case 0xa: return system_manual_isp_digital_gain(api_base, val_b, type_b, data);
		case 0xb: return system_manual_directional_sharpening(api_base, val_b, type_b, data);
		case 0xc: return system_manual_un_directional_sharpening(api_base, val_b, type_b, data);
		case 0xd: return system_manual_iridix(api_base, val_b, type_b, data);
		case 0xe: return system_dis_x(api_base, val_w, type_b, data);
		case 0xf: return system_dis_y(api_base, val_w, type_b, data);
		case 0x10: return system_manual_sinter(api_base, val_b, type_b, data);
		case 0x11: return system_manual_temper(api_base, val_b, type_b, data);
		case 0x12: return system_manual_awb(api_base, val_b, type_b, data);
		case 0x13: return system_slow_frame_rate_enable(api_base, val_b, type_b, data);
		case 0x14: return system_manual_saturation(api_base, val_b, type_b, data);
		case 0x15: return system_manual_exposure_time(api_base, val, type_b, data);
		case 0x16: return system_exposure_dark_target(api_base, val_b, type_b, data);
		case 0x17: return system_exposure_bright_target(api_base, val_b, type_b, data);
		case 0x18: return system_exposure_ratio(api_base, val_b, type_b, data);
		case 0x19: return system_max_exposure_ratio(api_base, val_b, type_b, data);
		case 0x1a: return system_integration_time(api_base, val_w, type_b, data);
		case 0x1b: return system_max_integration_time(api_base, val_w, type_b, data);
		case 0x1c: return system_sensor_analog_gain(api_base, val_b, type_b, data);
		case 0x1d: return system_max_sensor_analog_gain(api_base, val_b, type_b, data);
		case 0x1e: return system_sensor_digital_gain(api_base, val_b, type_b, data);
		case 0x1f: return system_max_sensor_digital_gain(api_base, val_b, type_b, data);
		case 0x20: return system_isp_digital_gain(api_base, val_b, type_b, data);
		case 0x21: return system_max_isp_digital_gain(api_base, val_b, type_b, data);
		case 0x22: return system_directional_sharpening_target(api_base, val_b, type_b, data);
		case 0x23: return system_maximum_directional_sharpening(api_base, val_b, type_b, data);
		case 0x24: return system_minimum_directional_sharpening(api_base, val_b, type_b, data);
		case 0x25: return system_un_directional_sharpening_target(api_base, val_b, type_b, data);
		case 0x26: return system_maximum_un_directional_sharpening(api_base, val_b, type_b, data);
		case 0x27: return system_minimum_un_directional_sharpening(api_base, val_b, type_b, data);
		case 0x28: return system_iridix_strength_target(api_base, val_b, type_b, data);
		case 0x29: return system_maximum_iridix_strength(api_base, val_b, type_b, data);
		case 0x2a: return system_minimum_iridix_strength(api_base, val_b, type_b, data);
		case 0x2b: return system_sinter_threshold_target(api_base, val_b, type_b, data);
		case 0x2c: return system_maximum_sinter_strength(api_base, val_b, type_b, data);
		case 0x2d: return system_minimum_sinter_strength(api_base, val_b, type_b, data);
		case 0x2e: return system_temper_threshold_target(api_base, val_b, type_b, data);
		case 0x2f: return system_maximum_temper_strength(api_base, val_b, type_b, data);
		case 0x30: return system_minimum_temper_strength(api_base, val_b, type_b, data);
		case 0x31: return system_awb_red_gain(api_base, val_b, type_b, data);
		case 0x32: return system_awb_blue_gain(api_base, val_b, type_b, data);
		case 0x33: return system_saturation_target(api_base, val_b, type_b, data);
		case 0x34: return system_anti_flicker_frequency(api_base, val_b, type_b, data);
		case 0x35: return system_ae_compensation(api_base, val_b, type_b, data);
		case 0x36: return system_calibrate_bad_pixels(api_base, val_b, type_b, data);
		}
		break;
	case 2:
		sub_idx = (sub_idx - 0x3f) & 0xff;
		if (sub_idx >= 0x12)
			return 4;
		switch (sub_idx) {
		case 0: return resolution_active_image(api_base, val, type_b, data);
		case 1: return set_sensor_fps(api_base, val, type_b, data);
		case 2: return fr_pipe_status(api_base, val, type_b, data);
		case 3: return ds1_pipe_status(api_base, val, type_b, data);
		case 4: return ds2_pipe_status(api_base, val, type_b, data);
		case 5: return fps_mode(api_base, val, type_b, data);
		case 6: return wdr_mode(api_base, val, type_b, data);
		case 7: return dvi_output();
		case 8: return orientation_hflip(api_base, val, type_b, data);
		case 9: return orientation_vflip(api_base, val, type_b, data);
		case 0xa: return image_resize_enable(api_base, val, type_b, data);
		case 0xb: return image_resize_width(api_base, val, type_b, data);
		case 0xc: return image_resize_height(api_base, val, type_b, data);
		case 0xd: return image_crop_xoffset(api_base, val, type_b, data);
		case 0xe: return image_crop_yoffset(api_base, val, type_b, data);
		case 0xf: return histogram_lum(api_base, val, type_b, data);
		case 0x10: return sd_capture_frames();
		case 0x11: return sd_capture_run();
		}
		break;
	case 3:
		sub_idx = (sub_idx - 0x51) & 0xff;
		if (sub_idx >= 0x20)
			return 4;
		switch (sub_idx) {
		case 0: return af_mode(api_base, val, type, data);
		case 1: return af_range_low(api_base, val, type, data);
		case 2: return af_range_high(api_base, val, type, data);
		case 3: return af_roi(api_base, val, type_b, data);
		case 4: return af_status(api_base, val, type, data);
		case 5: return ae_mode(api_base, val, type_b, data);
		case 6: return ae_split_preset(api_base, val, type_b, data);
		case 7: return ae_gain(api_base, val, type_b, data);
		case 8: return ae_exposure(api_base, val, type_b, data);
		case 9: return ae_roi(api_base, val, type_b, data);
		case 0xa: return ae_compensation(api_base, val, type_b, data);
		case 0xb: return ae_freeze(api_base, val, type_b, data);
		case 0xc: return ae_integrator_set(api_base, val, type_b, data);
		case 0xd: return antifog_mode(api_base, val, type_b, data);
		case 0xe: return antifog_set_preset(api_base, val, type_b, data);
		case 0xf: return awb_mode(api_base, val, type_b, data);
		case 0x10: return awb_range_low(api_base, val, type_b, data);
		case 0x11: return awb_range_high(api_base, val, type_b, data);
		case 0x12: return awb_red_gain(api_base, val, type_b, data);
		case 0x13: return awb_blue_gain(api_base, val, type_b, data);
		case 0x14: return awb_temperature(api_base, val, type_b, data);
		case 0x15: return awb_roi(api_base, val, type_b, data);
		case 0x16: return awb_freeze(api_base, val, type_b, data);
		case 0x17: return antiflicker_mode(api_base, val, type_b, data);
		case 0x18: return iridix(api_base, val, type_b, data);
		case 0x19: return iridix_strength(api_base, val, type_b, data);
		case 0x1a: return dis_mode(api_base, val, type_b, data);
		case 0x1b: return sinter(api_base, val, type_b, data);
		case 0x1c: return sinter_strength(api_base, val, type_b, data);
		case 0x1d: return temper(api_base, val, type_b, data);
		case 0x1e: return temper_strength(api_base, val, type_b, data);
		case 0x1f: return defect_pixel(api_base, val, type_b);
		}
		break;
	case 4:
		sub_idx = (sub_idx - 0x71) & 0xff;
		if (sub_idx >= 0xb)
			return 4;
		switch (sub_idx) {
		case 0: return scene_mode(api_base, val, type_b, data);
		case 1: return color_mode(api_base, val, type_b, data);
		case 2: return fr_output_mode(api_base, val, type_b, data);
		case 3: return ds1_output_mode(api_base, val, type_b, data);
		case 4: return ds2_output_mode(api_base, val, type_b, data);
		case 5: return sharpening_strength(api_base, val, type_b, data);
		case 6: return brightness_strength(api_base, val, type_b, data);
		case 7: return contrast_strength(api_base, val, type_b, data);
		case 8: return saturation_strength(api_base, val, type_b, data);
		case 9: return flash_mode(api_base, val, type_b, data);
		case 0xa: return flash_time(api_base, val, type_b, data);
		}
		break;
	case 5:
		/* OEM 0x25efc: ids 124..127 (the recovery had 125..128) */
		if (sub_idx == 0x7c)
			return register_address(api_base, val, type_b, data);
		if (sub_idx == 0x7d)
			return register_size(api_base, val, type_b, data);
		if (sub_idx == 0x7e)
			return register_source(api_base, val, type_b, data);
		if (sub_idx == 0x7f)
			return register_value(api_base, val, type_b, data);
		break;
	case 6:
		if (sub_idx == 0x80)
			return exposure_log2(api_base, val, type_b, data);
		if (sub_idx == 0x81)
			return gain_log2(api_base, val, type_b, data);
		break;
	default:
		return 4;
	}
	/* OEM 0x2605c: unmatched sub-commands fall through to "return 4".
	 * Without this the status was whatever was left in v0 (-O0 only). */
	return 4;
}

int32_t GET_API2FRM_IDX(void)
{
	return (int32_t)(uintptr_t)t20_api2frm_idx;
}
