/* Apical firmware of the T10 / T20: colour matrix, saturation, YUV matrix */
#include "tx_isp_t20_int.h"

static uint32_t color_matrix_fsm_interrupt_pending;
unsigned char __attribute__((aligned(4))) v_filter[1312] = {
    0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xfe, 0x40, 0x02, 0x00, 0x00, 0x00, 0x00,
    0x01, 0xfd, 0x40, 0x03, 0xff, 0x00, 0x00, 0x00, 0x01, 0xfc, 0x3f, 0x05, 0xff, 0x00, 0x00, 0x00,
    0x01, 0xfb, 0x3f, 0x07, 0xfe, 0x00, 0x00, 0x00, 0x01, 0xfa, 0x3e, 0x09, 0xfe, 0x00, 0x00, 0x00,
    0x01, 0xf9, 0x3c, 0x0c, 0xfe, 0x00, 0x00, 0x00, 0x01, 0xf9, 0x3b, 0x0e, 0xfd, 0x00, 0x00, 0x00,
    0x01, 0xf8, 0x38, 0x11, 0xfd, 0x01, 0x00, 0x00, 0x01, 0xf8, 0x37, 0x13, 0xfc, 0x01, 0x00, 0x00,
    0x01, 0xf8, 0x35, 0x16, 0xfb, 0x01, 0x00, 0x00, 0x01, 0xf8, 0x32, 0x19, 0xfb, 0x01, 0x00, 0x00,
    0x01, 0xf8, 0x31, 0x1b, 0xfa, 0x01, 0x00, 0x00, 0x01, 0xf8, 0x2e, 0x1e, 0xfa, 0x01, 0x00, 0x00,
    0x01, 0xf8, 0x2c, 0x21, 0xf9, 0x01, 0x00, 0x00, 0x01, 0xf8, 0x29, 0x24, 0xf9, 0x01, 0x00, 0x00,
    0x01, 0xf9, 0x26, 0x26, 0xf9, 0x01, 0x00, 0x00, 0x01, 0xf9, 0x24, 0x29, 0xf8, 0x01, 0x00, 0x00,
    0x01, 0xf9, 0x21, 0x2c, 0xf8, 0x01, 0x00, 0x00, 0x01, 0xfa, 0x1e, 0x2e, 0xf8, 0x01, 0x00, 0x00,
    0x01, 0xfa, 0x1b, 0x31, 0xf8, 0x01, 0x00, 0x00, 0x01, 0xfb, 0x19, 0x32, 0xf8, 0x01, 0x00, 0x00,
    0x01, 0xfb, 0x16, 0x35, 0xf8, 0x01, 0x00, 0x00, 0x01, 0xfc, 0x13, 0x37, 0xf8, 0x01, 0x00, 0x00,
    0x01, 0xfd, 0x11, 0x38, 0xf8, 0x01, 0x00, 0x00, 0x00, 0xfd, 0x0e, 0x3b, 0xf9, 0x01, 0x00, 0x00,
    0x00, 0xfe, 0x0c, 0x3c, 0xf9, 0x01, 0x00, 0x00, 0x00, 0xfe, 0x09, 0x3e, 0xfa, 0x01, 0x00, 0x00,
    0x00, 0xfe, 0x07, 0x3f, 0xfb, 0x01, 0x00, 0x00, 0x00, 0xff, 0x05, 0x3f, 0xfc, 0x01, 0x00, 0x00,
    0x00, 0xff, 0x03, 0x40, 0xfd, 0x01, 0x00, 0x00, 0x00, 0x00, 0x02, 0x40, 0xfe, 0x00, 0x00, 0x00,
    0xfd, 0xfb, 0x26, 0x25, 0xfb, 0xfd, 0x05, 0x00, 0xfe, 0xfa, 0x24, 0x27, 0xfc, 0xfc, 0x05, 0x00,
    0xfe, 0xf9, 0x23, 0x28, 0xfd, 0xfc, 0x05, 0x00, 0xff, 0xf9, 0x21, 0x29, 0xfe, 0xfb, 0x05, 0x00,
    0xff, 0xf8, 0x20, 0x29, 0xff, 0xfb, 0x06, 0x00, 0x00, 0xf8, 0x1e, 0x2a, 0x00, 0xfa, 0x06, 0x00,
    0x00, 0xf7, 0x1d, 0x2b, 0x01, 0xfa, 0x06, 0x00, 0x01, 0xf7, 0x1c, 0x2b, 0x02, 0xf9, 0x06, 0x00,
    0x01, 0xf7, 0x1a, 0x2c, 0x03, 0xf9, 0x06, 0x00, 0x02, 0xf6, 0x19, 0x2d, 0x04, 0xf8, 0x06, 0x00,
    0x02, 0xf6, 0x17, 0x2d, 0x06, 0xf8, 0x06, 0x00, 0x03, 0xf6, 0x15, 0x2d, 0x07, 0xf8, 0x06, 0x00,
    0x03, 0xf6, 0x14, 0x2f, 0x08, 0xf7, 0x05, 0x00, 0x04, 0xf6, 0x12, 0x2f, 0x09, 0xf7, 0x05, 0x00,
    0x04, 0xf6, 0x10, 0x2f, 0x0b, 0xf7, 0x05, 0x00, 0x04, 0xf6, 0x0f, 0x2f, 0x0d, 0xf6, 0x05, 0x00,
    0x05, 0xf6, 0x0e, 0x2f, 0x0d, 0xf6, 0x05, 0x00, 0x05, 0xf6, 0x0d, 0x2f, 0x0f, 0xf6, 0x04, 0x00,
    0x05, 0xf7, 0x0b, 0x2f, 0x10, 0xf6, 0x04, 0x00, 0x05, 0xf7, 0x09, 0x2f, 0x12, 0xf6, 0x04, 0x00,
    0x05, 0xf7, 0x08, 0x2f, 0x14, 0xf6, 0x03, 0x00, 0x06, 0xf8, 0x07, 0x2d, 0x15, 0xf6, 0x03, 0x00,
    0x06, 0xf8, 0x06, 0x2d, 0x17, 0xf6, 0x02, 0x00, 0x06, 0xf8, 0x04, 0x2d, 0x19, 0xf6, 0x02, 0x00,
    0x06, 0xf9, 0x03, 0x2c, 0x1a, 0xf7, 0x01, 0x00, 0x06, 0xf9, 0x02, 0x2b, 0x1c, 0xf7, 0x01, 0x00,
    0x06, 0xfa, 0x01, 0x2b, 0x1d, 0xf7, 0x00, 0x00, 0x06, 0xfa, 0x00, 0x2a, 0x1e, 0xf8, 0x00, 0x00,
    0x06, 0xfb, 0xff, 0x29, 0x20, 0xf8, 0xff, 0x00, 0x05, 0xfb, 0xfe, 0x29, 0x21, 0xf9, 0xff, 0x00,
    0x05, 0xfc, 0xfd, 0x28, 0x23, 0xf9, 0xfe, 0x00, 0x05, 0xfc, 0xfc, 0x27, 0x24, 0xfa, 0xfe, 0x00,
    0xfa, 0x0a, 0x1e, 0x1e, 0x0a, 0xfa, 0xfc, 0x00, 0xfa, 0x09, 0x1e, 0x1e, 0x0b, 0xfa, 0xfc, 0x00,
    0xfa, 0x09, 0x1d, 0x1e, 0x0c, 0xfb, 0xfb, 0x00, 0xfa, 0x08, 0x1d, 0x1f, 0x0c, 0xfb, 0xfb, 0x00,
    0xf9, 0x07, 0x1d, 0x20, 0x0d, 0xfb, 0xfb, 0x00, 0xf9, 0x07, 0x1c, 0x20, 0x0e, 0xfb, 0xfb, 0x00,
    0xf9, 0x06, 0x1c, 0x20, 0x0e, 0xfc, 0xfb, 0x00, 0xf9, 0x05, 0x1c, 0x21, 0x0f, 0xfc, 0xfa, 0x00,
    0xf9, 0x05, 0x1b, 0x21, 0x10, 0xfc, 0xfa, 0x00, 0xf9, 0x04, 0x1a, 0x21, 0x11, 0xfd, 0xfa, 0x00,
    0xf9, 0x03, 0x1a, 0x22, 0x11, 0xfd, 0xfa, 0x00, 0xf9, 0x03, 0x18, 0x22, 0x12, 0xfe, 0xfa, 0x00,
    0xf9, 0x02, 0x18, 0x22, 0x13, 0xfe, 0xfa, 0x00, 0xf9, 0x02, 0x18, 0x22, 0x13, 0xff, 0xf9, 0x00,
    0xf9, 0x01, 0x17, 0x22, 0x15, 0xff, 0xf9, 0x00, 0xf9, 0x01, 0x17, 0x22, 0x15, 0xff, 0xf9, 0x00,
    0xf9, 0x00, 0x16, 0x22, 0x16, 0x00, 0xf9, 0x00, 0xf9, 0xff, 0x15, 0x22, 0x17, 0x01, 0xf9, 0x00,
    0xf9, 0xff, 0x15, 0x22, 0x17, 0x01, 0xf9, 0x00, 0xf9, 0xff, 0x13, 0x22, 0x18, 0x02, 0xf9, 0x00,
    0xfa, 0xfe, 0x13, 0x22, 0x18, 0x02, 0xf9, 0x00, 0xfa, 0xfe, 0x12, 0x22, 0x18, 0x03, 0xf9, 0x00,
    0xfa, 0xfd, 0x11, 0x22, 0x1a, 0x03, 0xf9, 0x00, 0xfa, 0xfd, 0x11, 0x21, 0x1a, 0x04, 0xf9, 0x00,
    0xfa, 0xfc, 0x10, 0x21, 0x1b, 0x05, 0xf9, 0x00, 0xfa, 0xfc, 0x0f, 0x21, 0x1c, 0x05, 0xf9, 0x00,
    0xfb, 0xfc, 0x0e, 0x20, 0x1c, 0x06, 0xf9, 0x00, 0xfb, 0xfb, 0x0e, 0x20, 0x1c, 0x07, 0xf9, 0x00,
    0xfb, 0xfb, 0x0d, 0x20, 0x1d, 0x07, 0xf9, 0x00, 0xfb, 0xfb, 0x0c, 0x1f, 0x1d, 0x08, 0xfa, 0x00,
    0xfb, 0xfb, 0x0c, 0x1e, 0x1d, 0x09, 0xfa, 0x00, 0xfc, 0xfa, 0x0b, 0x1e, 0x1e, 0x09, 0xfa, 0x00,
    0x06, 0x0b, 0x0e, 0x0e, 0x0b, 0x06, 0x02, 0x00, 0x06, 0x0b, 0x0d, 0x0e, 0x0b, 0x07, 0x02, 0x00,
    0x06, 0x0b, 0x0d, 0x0e, 0x0b, 0x07, 0x02, 0x00, 0x06, 0x0b, 0x0d, 0x0e, 0x0b, 0x07, 0x02, 0x00,
    0x06, 0x0a, 0x0d, 0x0e, 0x0c, 0x07, 0x02, 0x00, 0x06, 0x0a, 0x0d, 0x0e, 0x0c, 0x07, 0x02, 0x00,
    0x05, 0x0a, 0x0d, 0x0e, 0x0c, 0x07, 0x03, 0x00, 0x05, 0x0a, 0x0d, 0x0e, 0x0c, 0x07, 0x03, 0x00,
    0x05, 0x0a, 0x0d, 0x0e, 0x0c, 0x07, 0x03, 0x00, 0x05, 0x09, 0x0d, 0x0e, 0x0c, 0x08, 0x03, 0x00,
    0x05, 0x09, 0x0d, 0x0e, 0x0c, 0x08, 0x03, 0x00, 0x05, 0x09, 0x0d, 0x0e, 0x0c, 0x08, 0x03, 0x00,
    0x05, 0x09, 0x0d, 0x0e, 0x0c, 0x08, 0x03, 0x00, 0x04, 0x09, 0x0d, 0x0e, 0x0c, 0x08, 0x04, 0x00,
    0x04, 0x09, 0x0d, 0x0e, 0x0c, 0x08, 0x04, 0x00, 0x04, 0x09, 0x0c, 0x0e, 0x0c, 0x09, 0x04, 0x00,
    0x04, 0x09, 0x0c, 0x0e, 0x0c, 0x09, 0x04, 0x00, 0x04, 0x09, 0x0c, 0x0e, 0x0c, 0x09, 0x04, 0x00,
    0x04, 0x08, 0x0c, 0x0e, 0x0d, 0x09, 0x04, 0x00, 0x04, 0x08, 0x0c, 0x0e, 0x0d, 0x09, 0x04, 0x00,
    0x03, 0x08, 0x0c, 0x0e, 0x0d, 0x09, 0x05, 0x00, 0x03, 0x08, 0x0c, 0x0e, 0x0d, 0x09, 0x05, 0x00,
    0x03, 0x08, 0x0c, 0x0e, 0x0d, 0x09, 0x05, 0x00, 0x03, 0x08, 0x0c, 0x0e, 0x0d, 0x09, 0x05, 0x00,
    0x03, 0x07, 0x0c, 0x0e, 0x0d, 0x0a, 0x05, 0x00, 0x03, 0x07, 0x0c, 0x0e, 0x0d, 0x0a, 0x05, 0x00,
    0x03, 0x07, 0x0c, 0x0e, 0x0d, 0x0a, 0x05, 0x00, 0x02, 0x07, 0x0c, 0x0e, 0x0d, 0x0a, 0x06, 0x00,
    0x02, 0x07, 0x0c, 0x0e, 0x0d, 0x0a, 0x06, 0x00, 0x02, 0x07, 0x0b, 0x0e, 0x0d, 0x0b, 0x06, 0x00,
    0x02, 0x07, 0x0b, 0x0e, 0x0d, 0x0b, 0x06, 0x00, 0x02, 0x07, 0x0b, 0x0e, 0x0d, 0x0b, 0x06, 0x00,
    0x00, 0x40, 0xfe, 0x3f, 0xf6, 0x3f, 0xea, 0x3f, 0xd8, 0x3f, 0xc2, 0x3f, 0xa6, 0x3f, 0x86, 0x3f,
    0x61, 0x3f, 0x36, 0x3f, 0x07, 0x3f, 0xd3, 0x3e, 0x9a, 0x3e, 0x5c, 0x3e, 0x19, 0x3e, 0xd2, 0x3d,
    0x85, 0x3d, 0x34, 0x3d, 0xde, 0x3c, 0x83, 0x3c, 0x24, 0x3c, 0xc0, 0x3b, 0x57, 0x3b, 0xea, 0x3a,
    0x78, 0x3a, 0x01, 0x3a, 0x86, 0x39, 0x06, 0x39, 0x82, 0x38, 0xfa, 0x37, 0x6d, 0x37, 0xdc, 0x36,
    0x46, 0x36, 0xad, 0x35, 0x0f, 0x35, 0x6d, 0x34, 0xc7, 0x33, 0x1d, 0x33, 0x6f, 0x32, 0xbd, 0x31,
    0x07, 0x31, 0x4d, 0x30, 0x90, 0x2f, 0xce, 0x2e, 0x0a, 0x2e, 0x41, 0x2d, 0x75, 0x2c, 0xa6, 0x2b,
    0xd3, 0x2a, 0xfd, 0x29, 0x23, 0x29, 0x47, 0x28, 0x67, 0x27, 0x84, 0x26, 0x9e, 0x25, 0xb5, 0x24,
    0xca, 0x23, 0xdb, 0x22, 0xea, 0x21, 0xf6, 0x20, 0x00, 0x20, 0x07, 0x1f, 0x0c, 0x1e, 0x0e, 0x1d,
    0x0e, 0x1c, 0x0c, 0x1b, 0x08, 0x1a, 0x02, 0x19, 0xfa, 0x17, 0xf0, 0x16, 0xe4, 0x15, 0xd6, 0x14,
    0xc7, 0x13, 0xb6, 0x12, 0xa4, 0x11, 0x90, 0x10, 0x7c, 0x0f, 0x66, 0x0e, 0x4e, 0x0d, 0x36, 0x0c,
    0x1d, 0x0b, 0x03, 0x0a, 0xe8, 0x08, 0xcd, 0x07, 0xb1, 0x06, 0x94, 0x05, 0x77, 0x04, 0x59, 0x03,
    0x3c, 0x02, 0x1e, 0x01, 0x00, 0x00, 0x00, 0x00, 0x23, 0x13, 0xdd, 0x2c, 0xbc, 0x0a, 0x91, 0x25,
    0x6f, 0xda, 0x13, 0x15, 0x4c, 0x07, 0xb4, 0xf8, 0x30, 0xe0, 0x23, 0x13, 0xdd, 0xec, 0x00, 0xeb,
    0x91, 0x25, 0x6f, 0x1a, 0x45, 0x02, 0x4c, 0x07, 0xb4, 0xf8, 0xbb, 0x12, 0x23, 0x13, 0xdd, 0xec,
    0xf9, 0x4f, 0x91, 0x25, 0x6f, 0xda, 0x09, 0xbd, 0x4c, 0x07, 0xb4, 0x38, 0xff, 0xf2, 0x00, 0x00,
    0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xb3, 0x00, 0x6b, 0xff, 0xe4, 0xff, 0xb4, 0xff,
    0x68, 0x00, 0xe3, 0xff, 0xb5, 0xff, 0x6c, 0xff, 0xe2, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019b28 origin=model_output original=system_manual_saturation */
int32_t system_manual_saturation(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_saturation));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a26c origin=model_output original=system_saturation_target */
int32_t system_saturation_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_saturation_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001da00 origin=model_output original=brightness_strength */
int32_t brightness_strength(void *ctx, int32_t value, char direction, int32_t *result)
{
    struct t20_isp_ctx *isp = ctx;
    uint32_t mode = (uint32_t)(uint8_t)direction;

    *result = 0;

    if (mode == 0) {
		isp->matrix_yuv.strength[2] = (uint8_t)value;
        if ((uint32_t)value < 0x100) {
            matrix_yuv_update((void *)&isp->matrix_yuv);
            return 0;
        }
        return 2;
    } else if (mode == 1) {
        *result = isp->matrix_yuv.strength[2];
        return 0;
    }

    return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001dad0 origin=model_output original=saturation_strength */
int32_t saturation_strength(void *ctx, int32_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *c = ctx;
	uint32_t mode = (uint32_t)(uint8_t)direction;

	*result = 0;

	if (mode == 0) {
		c->matrix_yuv.strength[0] = (uint8_t)value;
		if ((uint32_t)value < 0x100) {
			matrix_yuv_update((void *)&c->matrix_yuv);
			return 0;
		}
		return 2;
	}

	if (mode == 1) {
		*result = (uint32_t)c->matrix_yuv.strength[0];
		return 0;
	}

	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e184 origin=model_output original=color_mode */
int32_t color_mode(void *ctx, int32_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t mode = (uint32_t)(uint8_t)direction;

	*result = 0;

	if (mode != 0) {
		if (mode == 1) {
			*result = (int32_t)(uint16_t)isp->matrix_yuv.color_mode;
			return 0;
		}
		return 2;
	}

	apical_command(4, 0x79, 0x80, 0, result);

	if ((uint32_t)value >= 0x4f) {
		if ((uint32_t)value >= 0x53) {
			if (value != 0x53) {
				return 2;
			}
			apical_command(4, 0x79, 0x9a, 0, result);
		}
		isp->matrix_yuv.color_mode = (uint16_t)value;
		matrix_yuv_update((void *)&isp->matrix_yuv);
		return 0;
	}

	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002038c origin=model_output original=saturation_modulate_strength */
int32_t saturation_modulate_strength(int32_t *fsm_ptr)
{
    int32_t *base = (int32_t *)*fsm_ptr;
    int32_t sum = base[0x2cc / 4] + base[0x2d0 / 4] + base[0x2d4 / 4];
    uint8_t byte_val = *(uint8_t *)((uintptr_t)base + 0x1524);
    int32_t idx = _GET_HDR_TABLE_INDEX(0x56, byte_val);
    int32_t rows = _GET_ROWS(idx);
    int16_t *mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(idx);
    int32_t result = calc_modulation_u16((sum >> 8) & 0xffff, (uintptr_t)mod_ptr, rows);
    stab.global_saturation_target = (uint8_t)result;
    return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000020430 origin=model_output original=color_matrix_fsm_process_interrupt */
void color_matrix_fsm_process_interrupt(void)
{
	color_matrix_fsm_interrupt_pending = 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000020438 origin=model_output original=matrix_matrix_multiply */
int32_t matrix_matrix_multiply(void *lhs, void *rhs, void *dst, int32_t rows, int32_t inner, int32_t cols)
{
	const int16_t *a = lhs;
	const int16_t *b = rhs;
	int16_t *c = dst;
	int32_t row;
	int32_t col;
	int32_t k;

	/* T20 shares this fixed-point matrix ABI with the proven T30 path. */
	for (row = 0; row < rows; row++) {
		for (col = 0; col < cols; col++) {
			int32_t sum = 0;

			for (k = 0; k < inner; k++)
				sum += ((int32_t)a[row * inner + k] *
					(int32_t)b[k * cols + col]) >> 8;
			c[row * cols + col] = (int16_t)sum;
		}
	}
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000020540 origin=model_output original=complement_to_direct */
int32_t complement_to_direct(int32_t value)
{
	int32_t v = (int16_t)value;

	if (v < 0)
		return ((-v) & 0xffff) | 0x8000;

	return v & 0xffff;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000020564 origin=model_output original=direct_to_complement */
int32_t direct_to_complement(int32_t value)
{
	int32_t v = value & 0x7fff;
	int32_t s = (int16_t)value;

	if (s < 0)
		v = -v;

	return (int16_t)v;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002058c origin=model_output original=color_matrix_recalculate */
int32_t color_matrix_recalculate(int32_t *fsm_words)
{
	struct t20_fsm_color_matrix *cm = (struct t20_fsm_color_matrix *)fsm_words;
	const struct t20_partition_tables *tables =
		(const struct t20_partition_tables *)exposure_partitions_balanced;
	const int16_t *identity = tables->ccm_identity;
	const int16_t *gray = tables->ccm_gray;
	int16_t *saturation = cm->sat_matrix;
	int16_t *active = cm->active_matrix;
	uint16_t *output = cm->out_matrix;
	int32_t strength;
	int32_t scaled;
	int32_t inv_scaled;
	int32_t result = 0;
	int32_t i;

	if (stab.global_manual_saturation == 0)
		saturation_modulate_strength(fsm_words);

	/* saturation matrix = blend of identity and gray, Q8 rounded */
	strength = stab.global_saturation_target;
	scaled = strength << 1;
	inv_scaled = 0x100 - scaled;
	for (i = 0; i < 9; i++) {
		int32_t identity_part = identity[i] * scaled + 128;
		int32_t gray_part = gray[i] * inv_scaled + 128;

		saturation[i] = (int16_t)((identity_part >> 8) +
					 (gray_part >> 8));
	}

	matrix_matrix_multiply(saturation, active, output, 3, 3, 3);
	for (i = 0; i < 9; i++) {
		result = complement_to_direct((int16_t)output[i]);
		output[i] = (uint16_t)result;
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000206d8 origin=model_output original=color_matrix_setup */
int32_t color_matrix_setup(int16_t *coefs, int16_t c0, int16_t c1, int16_t c2, int16_t c3, int16_t c4, int16_t c5, int16_t c6, int16_t c7, int16_t c8)
{
	int16_t result;

	coefs[0] = direct_to_complement((uint16_t)c0);
	coefs[1] = direct_to_complement((uint16_t)c1);
	coefs[2] = direct_to_complement((uint16_t)c2);
	coefs[3] = direct_to_complement((uint16_t)c3);
	coefs[4] = direct_to_complement((uint16_t)c4);
	coefs[5] = direct_to_complement((uint16_t)c5);
	coefs[6] = direct_to_complement((uint16_t)c6);
	coefs[7] = direct_to_complement((uint16_t)c7);
	result = direct_to_complement((uint16_t)c8);
	coefs[8] = result;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000020bfc origin=model_output original=color_matrix_write */
int32_t color_matrix_write(void *ccm)
{
    struct t20_fsm_color_matrix *cm = ccm;
    uint32_t val;
    uint16_t field;

    if (cm->manual_matrix_enabled == 0) {
        val = APICAL_READ_32(0x480);
        field = cm->out_matrix[0];
        APICAL_WRITE_32(0x480, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x484);
        field = cm->out_matrix[1];
        APICAL_WRITE_32(0x484, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x488);
        field = cm->out_matrix[2];
        APICAL_WRITE_32(0x488, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x48c);
        field = cm->out_matrix[3];
        APICAL_WRITE_32(0x48c, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x490);
        field = cm->out_matrix[4];
        APICAL_WRITE_32(0x490, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x494);
        field = cm->out_matrix[5];
        APICAL_WRITE_32(0x494, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x498);
        field = cm->out_matrix[6];
        APICAL_WRITE_32(0x498, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x49c);
        field = cm->out_matrix[7];
        APICAL_WRITE_32(0x49c, (val & 0xffff0000) | field);

        field = cm->out_matrix[8];
    } else {
        val = APICAL_READ_32(0x394);
        APICAL_WRITE_32(0x394, (val & 0xfffffff8) | 2);

        val = APICAL_READ_32(0x394);
        APICAL_WRITE_32(0x394, (val & 0xfffff8ff) | 0x200);

        val = APICAL_READ_32(0x394);
        APICAL_WRITE_32(0x394, (val & 0xfff8ffff) | 0x20000);

        val = APICAL_READ_32(0x398);
        APICAL_WRITE_32(0x398, val & 0xffffff00);

        val = APICAL_READ_32(0x398);
        APICAL_WRITE_32(0x398, val & 0xffff00ff);

        val = APICAL_READ_32(0x398);
        APICAL_WRITE_32(0x398, val & 0xff00ffff);

        val = APICAL_READ_32(0x480);
        field = cm->manual_matrix[0];
        APICAL_WRITE_32(0x480, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x484);
        field = cm->manual_matrix[1];
        APICAL_WRITE_32(0x484, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x488);
        field = cm->manual_matrix[2];
        APICAL_WRITE_32(0x488, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x48c);
        field = cm->manual_matrix[3];
        APICAL_WRITE_32(0x48c, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x490);
        field = cm->manual_matrix[4];
        APICAL_WRITE_32(0x490, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x494);
        field = cm->manual_matrix[5];
        APICAL_WRITE_32(0x494, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x498);
        field = cm->manual_matrix[6];
        APICAL_WRITE_32(0x498, (val & 0xffff0000) | field);

        val = APICAL_READ_32(0x49c);
        field = cm->manual_matrix[7];
        APICAL_WRITE_32(0x49c, (val & 0xffff0000) | field);

        field = cm->manual_matrix[8];
    }

    val = APICAL_READ_32(0x4a0);
    return APICAL_WRITE_32(0x4a0, (val & 0xffff0000) | field);
}

static int16_t *color_matrix_source(struct t20_fsm_color_matrix *cm, uint8_t sel)
{
	/* OEM 0x205dc..0x20638: 1 -> +98, 2 -> +116, 3 -> +134, else +152 */
	if (sel == 2)
		return cm->ccm_mode2;
	if (sel == 3)
		return cm->ccm_mode3;
	if (sel == 1)
		return cm->ccm_mode1;
	return cm->ccm_identity;
}

static void color_matrix_cm_mode(uint32_t sel)
{
	/* three 3-bit fields of 0x394 (bits 0, 8, 16) set to sel */
	APICAL_WRITE_32(0x394, (APICAL_READ_32(0x394) & 0xfffffff8) | sel);
	APICAL_WRITE_32(0x394, (APICAL_READ_32(0x394) & 0xfffff8ff) | (sel << 8));
	APICAL_WRITE_32(0x394, (APICAL_READ_32(0x394) & 0xfff8ffff) | (sel << 16));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000020eec origin=model_output original=color_matrix_update */
int32_t color_matrix_update(int32_t *fsm_words)
{
	/*
	 * OEM 0x2058c, rewritten from the vendor code.  During a CCM
	 * transition (ccm_countdown != 0) the 9 coefficients of the active
	 * matrix are interpolated between the matrices selected by ccm_from
	 * and ccm_to.  The matrix mode in register 0x394 and the blend byte
	 * (written to the three bytes of 0x398) follow the cm_* thresholds
	 * against the AWB colour temperature.  The recovery mapped two source
	 * matrices to the wrong offsets and mixed up the threshold chain.
	 */
	struct t20_fsm_color_matrix *cm = (struct t20_fsm_color_matrix *)fsm_words;
	struct t20_isp_ctx *isp;
	uint8_t countdown = cm->ccm_countdown;
	int32_t color_temp, hi = 0, lo = 0;
	int interp = 0;
	uint32_t i, blend;

	if (countdown != 0) {
		int16_t *from = color_matrix_source(cm, cm->ccm_from);
		int16_t *to = color_matrix_source(cm, cm->ccm_to);
		uint32_t steps = cm->ccm_steps;

		for (i = 0; i < 9; i++)
			if (steps >= 2)
				cm->active_matrix[i] = (int16_t)(
					((int32_t)to[i] - from[i]) * (int32_t)(steps - countdown) /
					(int32_t)(steps - 1) + from[i]);
	}

	isp = cm->hdr.isp;
	color_temp = isp->awb.color_temp;
	if (color_temp < cm->cm_mode0_below) {
		color_matrix_cm_mode(0);
		cm->cm_blend = 0;
		cm->cm_stage = 1;
	} else if (cm->cm_mode1_from < color_temp && color_temp < cm->cm_mode1_to) {
		color_matrix_cm_mode(1);
		cm->field_ac = 1;
		cm->cm_blend = 0;
		cm->cm_stage = 2;
	} else if (cm->cm_mode2_above < color_temp) {
		color_matrix_cm_mode(2);
		cm->field_ac = 0;
		cm->cm_blend = 0;
		cm->cm_stage = 3;
	} else if (cm->cm_blend01_from < color_temp && color_temp < cm->cm_blend01_to) {
		color_matrix_cm_mode(0);
		lo = cm->cm_blend01_from;
		hi = cm->cm_blend01_to;
		interp = 1;
	} else if (cm->cm_blend12_from < color_temp && color_temp < cm->cm_blend12_to) {
		color_matrix_cm_mode(1);
		lo = cm->cm_blend12_from;
		hi = cm->cm_blend12_to;
		interp = 1;
	}
	if (interp && hi != lo)
		cm->cm_blend = (uint16_t)(
			(isp->awb.color_temp - lo) * 255 / (hi - lo));

	blend = cm->cm_blend_lo;
	APICAL_WRITE_32(0x398, (APICAL_READ_32(0x398) & 0xffffff00) | blend);
	blend = cm->cm_blend_lo;
	APICAL_WRITE_32(0x398, (APICAL_READ_32(0x398) & 0xffff00ff) | (blend << 8));
	blend = cm->cm_blend_lo;
	APICAL_WRITE_32(0x398, (APICAL_READ_32(0x398) & 0xff00ffff) | (blend << 16));

	color_matrix_recalculate(fsm_words);
	color_matrix_write(fsm_words);
	mesh_shading_modulate_strength(fsm_words);

	if (cm->ccm_countdown != 0)
		cm->ccm_countdown--;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002137c origin=model_output original=color_matrix_change_CCMs */
int32_t color_matrix_change_CCMs(int32_t *fsm_words)
{
	struct t20_fsm_color_matrix *cm = (struct t20_fsm_color_matrix *)fsm_words;
	uint8_t *base = (uint8_t *)fsm_words;
	struct t20_isp_ctx *isp = (struct t20_isp_ctx *)(uint8_t *)(uintptr_t)fsm_words[0];
	uint8_t mode;
	int16_t *lut;
	int16_t *src;
	uint32_t i;

	lut = (int16_t *)(uintptr_t)_GET_USHORT_PTR((uint8_t)(isp->general.wdr_mode - 1) < 2 ? 0xf2 : 0xd5);
	color_matrix_setup(cm->ccm_mode1, lut[0], lut[1], lut[2], lut[3],
			lut[4], lut[5], lut[6], lut[7], lut[8]);

	isp = (struct t20_isp_ctx *)(uint8_t *)(uintptr_t)fsm_words[0];
	lut = (int16_t *)(uintptr_t)_GET_USHORT_PTR((uint8_t)(isp->general.wdr_mode - 1) < 2 ? 0xed : 0xdc);
	color_matrix_setup(cm->ccm_mode2, lut[0], lut[1], lut[2], lut[3],
			lut[4], lut[5], lut[6], lut[7], lut[8]);

	isp = (struct t20_isp_ctx *)(uint8_t *)(uintptr_t)fsm_words[0];
	lut = (int16_t *)(uintptr_t)_GET_USHORT_PTR((uint8_t)(isp->general.wdr_mode - 1) < 2 ? 0xf9 : 0xdb);
	color_matrix_setup(cm->ccm_mode3, lut[0], lut[1], lut[2], lut[3],
			lut[4], lut[5], lut[6], lut[7], lut[8]);

	color_matrix_setup(cm->ccm_identity, 0x100, 0, 0, 0, 0x100, 0, 0, 0, 0x100);

	if (cm->field_61) {
		return color_matrix_update(fsm_words);
	}

	mode = cm->field_5e;
	if (mode == 2)
		src = cm->ccm_mode2;
	else if (mode == 3)
		src = cm->ccm_mode3;
	else if (mode == 1)
		src = cm->ccm_mode1;
	else
		src = cm->ccm_identity;	/* OEM 0x128c-0x1298: identity (+152) */

	for (i = 0; i != sizeof(cm->active_matrix); i += 2)
		*(int16_t *)(base + i + __builtin_offsetof(struct t20_fsm_color_matrix, active_matrix)) =
			*(int16_t *)((uint8_t *)src + i);

	return i;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000215c4 origin=model_output original=color_matrix_initialize */
int32_t color_matrix_initialize(int32_t *cm_fsm)
{
	struct t20_fsm_color_matrix *cm = (struct t20_fsm_color_matrix *)cm_fsm;
	struct t20_isp_ctx *isp;
	struct t20_isp_ctx *owner;

	color_matrix_change_CCMs(cm_fsm);
	cm->saturation = (uint8_t)0x80;
	cm->field_11 = 0;
	stab.global_saturation_target = (uint8_t)0x80;

	isp = cm->hdr.isp;
	owner = isp->general.hdr.isp;
	shading_mesh_load(owner->general.wdr_mode);

	cm->field_ac = 2;
	cm->cm_blend = 0;
	cm->cm_stage = 3;

	APICAL_WRITE_32(0x394, (APICAL_READ_32(0x394) & 0xfffffff8) | 0x2);
	APICAL_WRITE_32(0x394, (APICAL_READ_32(0x394) & 0xfffff8ff) | 0x200);
	APICAL_WRITE_32(0x394, (APICAL_READ_32(0x394) & 0xfff8ffff) | 0x20000);
	APICAL_WRITE_32(0x398, APICAL_READ_32(0x398) & 0xffffff00);
	APICAL_WRITE_32(0x398, APICAL_READ_32(0x398) & 0xffff00ff);
	APICAL_WRITE_32(0x398, APICAL_READ_32(0x398) & 0xff00ffff);

	cm->cm_mode0_below = 3000;
	cm->cm_mode1_from = 3900;
	cm->cm_mode1_to = 4100;
	cm->cm_mode2_above = 4900;
	cm->cm_blend01_from = 2999;
	cm->cm_blend01_to = 3899;
	cm->cm_blend12_from = 4099;
	cm->cm_blend12_to = 4899;

	return 0x1323;
}
static const uint16_t t20_matrix_yuv_src[12] = {
	0x100, 0, 0,
	0, 0x100, 0,
	0, 0, 0x100,
	0, 0, 0,
};

/*
 * The hue/saturation matrix uses a 91-entry Q15 sine LUT (0..90 degrees)
 * and 9 rows of three Q15 coefficients, both embedded in v_filter.  The
 * 16-bit hue is folded into that quarter table with an int8_t truncation;
 * 76 is the int8 bias for 180 degrees (180 - 256).
 */
enum t20_hue_matrix {
	T20_HUE_ORIGIN = 0xb4,			/* 180 degrees */
	T20_HUE_WRAP_MASK = 0xffff,		/* keep the folded angle in 16 bits */
	T20_HUE_LUT_SIZE = 0x5b,		/* 91 entries, 0..90 degrees */
	T20_HUE_MAX_INDEX = 0x5a,		/* 90 degrees / last LUT index */
	T20_HUE_SECOND_START = T20_HUE_ORIGIN + T20_HUE_LUT_SIZE, /* 271 */
	T20_HUE_INDEX_BIAS = 76,		/* 180 - 256, for int8 folding */
	T20_HUE_MATRIX_ROWS = 3,
	T20_HUE_MATRIX_COLS = 3,
	T20_HUE_MATRIX_ENTRIES = T20_HUE_MATRIX_ROWS * T20_HUE_MATRIX_COLS,
	T20_HUE_COEFF_COUNT = T20_HUE_MATRIX_ENTRIES * T20_HUE_MATRIX_COLS,
	T20_HUE_Q15_SHIFT = 15,
	T20_HUE_CENTER_SHIFT = 1,
	T20_HUE_OUTPUT_SHIFT = 5,
	T20_MATRIX_SIN_LUT_OFFSET = 0x400,
	T20_MATRIX_HUE_COEFF_OFFSET = 0x4b8,
};

/* WHOLE_DRIVER_CANDIDATE fn_0000000000023e80 origin=model_output original=matrix_compute_hue_saturation */
int16_t *matrix_compute_hue_saturation(int32_t angle, int16_t *out)
{
	int16_t sin_lut[T20_HUE_LUT_SIZE];
	int16_t coefficients[T20_HUE_COEFF_COUNT];
	uint32_t hue = ((uint32_t)angle - T20_HUE_ORIGIN) & T20_HUE_WRAP_MASK;
	int32_t idx1, idx2;
	int32_t sign1, sign2;
	int32_t coeff1, coeff2;
	unsigned int i;

	/* T20 OEM .rodata +0x24b0/+0x2568/+0x25a0.  The same
	 * byte-indexed implementation is used by the working T30/T21 path. */
	memcpy(sin_lut, v_filter + T20_MATRIX_SIN_LUT_OFFSET, sizeof(sin_lut));
	memcpy(coefficients, v_filter + T20_MATRIX_HUE_COEFF_OFFSET,
	       sizeof(coefficients));
	memcpy(out, t20_matrix_yuv_src, sizeof(t20_matrix_yuv_src));

	if (hue < T20_HUE_LUT_SIZE) {
		idx1 = (int8_t)hue;
		sign1 = 1;
	} else if ((uint32_t)angle - T20_HUE_SECOND_START < T20_HUE_MAX_INDEX) {
		idx1 = (int8_t)(-T20_HUE_INDEX_BIAS - hue);
		sign1 = -1;
	} else if ((uint32_t)angle - T20_HUE_MAX_INDEX >= T20_HUE_MAX_INDEX) {
		if ((uint32_t)angle >= T20_HUE_MAX_INDEX) {
			idx1 = 0;
			sign1 = 0;
		} else {
			idx1 = (int8_t)(hue - T20_HUE_INDEX_BIAS);
			sign1 = -1;
		}
	} else {
		idx1 = (int8_t)(-hue);
		sign1 = 1;
	}

	if (hue < T20_HUE_LUT_SIZE) {
		idx2 = (int8_t)(T20_HUE_MAX_INDEX - hue);
		sign2 = 1;
	} else if ((uint32_t)angle - T20_HUE_SECOND_START < T20_HUE_MAX_INDEX) {
		idx2 = (int8_t)(hue - T20_HUE_MAX_INDEX);
		sign2 = 1;
	} else if ((uint32_t)angle >= T20_HUE_MAX_INDEX) {
		if ((uint32_t)angle - T20_HUE_MAX_INDEX >= T20_HUE_MAX_INDEX) {
			idx2 = 0;
			sign2 = 0;
		} else {
			idx2 = (int8_t)(hue + T20_HUE_MAX_INDEX);
			sign2 = -1;
		}
	} else {
		idx2 = (int8_t)(-T20_HUE_MAX_INDEX - hue);
		sign2 = -1;
	}

	idx1 = clamp(idx1, 0, T20_HUE_MAX_INDEX);
	idx2 = clamp(idx2, 0, T20_HUE_MAX_INDEX);
	coeff1 = (int16_t)((uint16_t)sin_lut[idx1] * sign1);
	coeff2 = (int16_t)((uint16_t)sin_lut[idx2] * sign2);

	for (i = 0; i < T20_HUE_MATRIX_ENTRIES; i++) {
		int32_t value = (int32_t)coefficients[i * T20_HUE_MATRIX_COLS] >>
				T20_HUE_CENTER_SHIFT;

		value += ((int32_t)coefficients[i * T20_HUE_MATRIX_COLS + 1] *
			  coeff1) >> T20_HUE_Q15_SHIFT;
		value += ((int32_t)coefficients[i * T20_HUE_MATRIX_COLS + 2] *
			  coeff2) >> T20_HUE_Q15_SHIFT;
		out[i] = (int16_t)value >> T20_HUE_OUTPUT_SHIFT;
	}

	return out + T20_HUE_MATRIX_ENTRIES;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000024080 origin=model_output original=update_composite_matrix */
int32_t update_composite_matrix(void *src_matrix, void *dst_matrix)
{
	const int16_t *src = src_matrix;
	int16_t *dst = dst_matrix;
	int16_t product[9];
	int16_t offsets[3];
	unsigned int row, column, k;

	for (row = 0; row < 3; row++) {
		for (column = 0; column < 3; column++) {
			int32_t sum = 0;

			for (k = 0; k < 3; k++)
				sum += ((int32_t)src[row * 3 + k] *
					(int32_t)dst[k * 3 + column]) >> 8;
			product[row * 3 + column] = (int16_t)sum;
		}
	}

	for (row = 0; row < 3; row++) {
		int32_t sum = 0;

		for (k = 0; k < 3; k++)
			sum += ((int32_t)src[row * 3 + k] *
				(int32_t)dst[9 + k]) >> 8;
		offsets[row] = (int16_t)sum;
	}

	memcpy(dst, product, sizeof(product));
	for (row = 0; row < 3; row++) {
		int32_t value = clamp((int32_t)offsets[row], -1023, 1023);

		dst[9 + row] = (int16_t)value + src[9 + row];
	}

	return 6;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000024208 origin=model_output original=compute_transfrom_matrix */
uint32_t compute_transfrom_matrix(void *matrix_base, void *dst_matrix, char mode_arg)
{
	uint8_t *base = matrix_base;
	int16_t *dst = dst_matrix;
	uint32_t mode = (uint8_t)mode_arg;
	uint16_t *lut;
	unsigned int i;

	memcpy(dst, t20_matrix_yuv_src, sizeof(t20_matrix_yuv_src));

	update_composite_matrix(base + 0x70, dst);
	update_composite_matrix(base + 0x58, dst);
	update_composite_matrix(base + 0x10, dst);
	update_composite_matrix(base + 0x28, dst);
	update_composite_matrix(base + 0x40, dst);

	if (mode != 4) {
		lut = _GET_USHORT_PTR(0x114);
		if (lut) {
			int16_t *calibration = (int16_t *)(base + 0x88);

			for (i = 0; i < 12; i++)
				calibration[i] = direct_to_complement(lut[i]);
			update_composite_matrix(calibration, dst);
		}
	}

	for (i = 0; i < 9; i++) {
		int32_t value = clamp((int32_t)dst[i], -511, 512);

		dst[i] = (int16_t)complement_to_direct(value);
	}

	for (i = 9; i < 12; i++) {
		int32_t value = clamp((int32_t)dst[i], -1023, 1023);

		if (value < 0)
			value += 0x800;
		dst[i] = (int16_t)value;
	}

	return 12;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000243f8 origin=model_output original=matrix_yuv_recompute */
/* COLOR_MODE API values handled by matrix_yuv_recompute and the five case
 * indices used by the switch below (selector - T20_YUV_COLOR_MODE_FIRST). */
enum t20_yuv_color_mode {
	T20_YUV_COLOR_IDENTITY = 0,
	T20_YUV_COLOR_MONOCHROME,
	T20_YUV_COLOR_INVERTED,
	T20_YUV_COLOR_FIXED,
	T20_YUV_COLOR_IDENTITY_ALT,
	T20_YUV_COLOR_MODE_FIRST = 0x4f,
	T20_YUV_COLOR_MODE_LAST = 0x53,
};

/* Q8 matrix coefficients and the embedded saturation seed table. */
enum t20_yuv_coeff {
	T20_YUV_UNITY = 0x100,
	T20_YUV_MAX = 0x3ff,
	T20_YUV_NEUTRAL = 0x80,
	T20_YUV_MATRIX_ROWS = 3,
	T20_YUV_MATRIX_COLS = 3,
	T20_YUV_OFFSET_COUNT = 3,
	T20_YUV_MATRIX_ENTRIES = T20_YUV_MATRIX_ROWS * T20_YUV_MATRIX_COLS +
				 T20_YUV_OFFSET_COUNT,
	T20_YUV_MATRIX_BYTES = 0x18,	/* 12 int16_t entries */
	T20_MATRIX_YUV_MODE_OFFSET = 0x4f0,
	T20_MATRIX_YUV_SATURATION_OFFSET = 0x508,
};

int32_t matrix_yuv_recompute(void *fsm)
{
	static const int16_t mode3_matrix[12] = {
		0x75, 0x15, 0x05,
		0x20, 0x70, 0x05,
		0x20, 0x20, 0x05,
		0xd3, 0, 0,
	};
	struct t20_fsm_matrix_yuv *matrix = fsm;
	uint8_t *base = fsm;
	int16_t *mode_matrix = matrix->mode_matrix;
	int16_t *brightness_matrix = matrix->brightness_matrix;
	int16_t *contrast_matrix = matrix->contrast_matrix;
	int16_t *saturation_matrix =
		(int16_t *)(base + offsetof(struct t20_fsm_matrix_yuv,
					    saturation_matrix));
	const int16_t *saturation_src =
		(const int16_t *)(v_filter + T20_MATRIX_YUV_SATURATION_OFFSET);
	uint16_t selector = matrix->color_mode;
	uint8_t brightness = matrix->strength[2];
	uint8_t contrast = matrix->strength[1];
	uint8_t saturation = matrix->strength[0];
	int32_t brightness_offset;
	int32_t saturation_scale;
	unsigned int row, i;

	memcpy(mode_matrix, t20_matrix_yuv_src,
	       sizeof(t20_matrix_yuv_src));
	if (selector >= T20_YUV_COLOR_MODE_FIRST &&
	    selector <= T20_YUV_COLOR_MODE_LAST) {
		switch (selector - T20_YUV_COLOR_MODE_FIRST) {
		case T20_YUV_COLOR_IDENTITY:
		case T20_YUV_COLOR_IDENTITY_ALT:
			memcpy(mode_matrix, t20_matrix_yuv_src,
			       sizeof(t20_matrix_yuv_src));
			break;
		case T20_YUV_COLOR_MONOCHROME:
			for (row = 0; row < T20_YUV_MATRIX_ROWS; row++)
				memcpy(mode_matrix + row * T20_YUV_MATRIX_COLS,
				       matrix->mono_coef,
				       T20_YUV_MATRIX_COLS * sizeof(int16_t));
			memset(mode_matrix + T20_YUV_MATRIX_ROWS *
			       T20_YUV_MATRIX_COLS, 0,
			       T20_YUV_OFFSET_COUNT * sizeof(int16_t));
			break;
		case T20_YUV_COLOR_INVERTED:
			memset(mode_matrix, 0, sizeof(t20_matrix_yuv_src));
			mode_matrix[0] = -T20_YUV_UNITY;
			mode_matrix[4] = -T20_YUV_UNITY;
			mode_matrix[8] = -T20_YUV_UNITY;
			mode_matrix[9] = T20_YUV_MAX;
			mode_matrix[10] = T20_YUV_MAX;
			mode_matrix[11] = T20_YUV_MAX;
			break;
		case T20_YUV_COLOR_FIXED:
			memcpy(mode_matrix, mode3_matrix,
			       sizeof(mode3_matrix));
			break;
		}
	}

	if ((int8_t)brightness < 0)
		brightness_offset =
			((int32_t)brightness * T20_YUV_MAX -
			 T20_YUV_MAX * T20_YUV_NEUTRAL) /
			(T20_YUV_NEUTRAL - 1);
	else
		brightness_offset =
			((int32_t)brightness * -T20_YUV_MAX +
			 T20_YUV_MAX * (T20_YUV_NEUTRAL - 1)) /
			-(T20_YUV_NEUTRAL - 1);

	memset(brightness_matrix, 0, sizeof(t20_matrix_yuv_src));
	brightness_matrix[0] = T20_YUV_UNITY;
	brightness_matrix[4] = T20_YUV_UNITY;
	brightness_matrix[8] = T20_YUV_UNITY;
	brightness_matrix[9] = (int16_t)brightness_offset;
	brightness_matrix[10] = (int16_t)brightness_offset;
	brightness_matrix[11] = (int16_t)brightness_offset;

	memset(contrast_matrix, 0, sizeof(t20_matrix_yuv_src));
	contrast_matrix[0] = (uint16_t)contrast << 1;
	contrast_matrix[4] = (uint16_t)contrast << 1;
	contrast_matrix[8] = (uint16_t)contrast << 1;
	contrast_matrix[9] = ((int32_t)T20_YUV_NEUTRAL - contrast) << 2;
	contrast_matrix[10] = ((int32_t)T20_YUV_NEUTRAL - contrast) << 2;
	contrast_matrix[11] = ((int32_t)T20_YUV_NEUTRAL - contrast) << 2;

	saturation_scale = ((int32_t)saturation - T20_YUV_NEUTRAL) << 1;
	for (i = 0; i < T20_YUV_MATRIX_ENTRIES; i++)
		saturation_matrix[i] =
			((int32_t)saturation_src[i] * saturation_scale) >> 8;
	saturation_matrix[0] += T20_YUV_UNITY;
	saturation_matrix[4] += T20_YUV_UNITY;
	saturation_matrix[8] += T20_YUV_UNITY;

	matrix_compute_hue_saturation(matrix->hue, matrix->hue_matrix);
	compute_transfrom_matrix(base, matrix->transform_aa,
				 matrix->fr_output_mode);
	compute_transfrom_matrix(base, matrix->transform_c4,
				 matrix->ds1_output_mode);
	return compute_transfrom_matrix(base, matrix->transform_de,
					matrix->ds2_output_mode);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000024828 origin=model_output original=matrix_yuv_coefft_write_to_hardware */
int32_t matrix_yuv_coefft_write_to_hardware(void *matrix_yuv)
{
    struct t20_matrix_yuv_regs *p = matrix_yuv;
    uint16_t v;
    int16_t sv;
    uint32_t r;
    uint8_t mode;

    v = p->coef_aa[0];
    r = APICAL_READ_32(0x540);
    APICAL_WRITE_32(0x540, (r & 0xffff0000) | v);

    v = p->coef_aa[1];
    r = APICAL_READ_32(0x544);
    APICAL_WRITE_32(0x544, (r & 0xffff0000) | v);

    v = p->coef_aa[2];
    r = APICAL_READ_32(0x548);
    APICAL_WRITE_32(0x548, (r & 0xffff0000) | v);

    v = p->coef_aa[3];
    r = APICAL_READ_32(0x54c);
    APICAL_WRITE_32(0x54c, (r & 0xffff0000) | v);

    v = p->coef_aa[4];
    r = APICAL_READ_32(0x550);
    APICAL_WRITE_32(0x550, (r & 0xffff0000) | v);

    v = p->coef_aa[5];
    r = APICAL_READ_32(0x554);
    APICAL_WRITE_32(0x554, (r & 0xffff0000) | v);

    v = p->coef_aa[6];
    r = APICAL_READ_32(0x558);
    APICAL_WRITE_32(0x558, (r & 0xffff0000) | v);

    v = p->coef_aa[7];
    r = APICAL_READ_32(0x55c);
    APICAL_WRITE_32(0x55c, (r & 0xffff0000) | v);

    v = p->coef_aa[8];
    r = APICAL_READ_32(0x560);
    APICAL_WRITE_32(0x560, (r & 0xffff0000) | v);

    sv = p->off_aa[0];
    r = APICAL_READ_32(0x564);
    APICAL_WRITE_32(0x564, (r & 0xfffff800) | (sv & 0x7ff));

    sv = p->off_aa[1];
    r = APICAL_READ_32(0x568);
    APICAL_WRITE_32(0x568, (r & 0xfffff800) | (sv & 0x7ff));

    sv = p->off_aa[2];
    r = APICAL_READ_32(0x56c);
    APICAL_WRITE_32(0x56c, (r & 0xfffff800) | (sv & 0x7ff));

    r = APICAL_READ_32(0x570);
    APICAL_WRITE_32(0x570, r | 1);

    mode = p->fr_output_mode;
    if (mode == 2) {
        r = APICAL_READ_32(0x570);
        APICAL_WRITE_32(0x570, r | 2);
        r = APICAL_READ_32(0x570);
        APICAL_WRITE_32(0x570, r | 4);
        r = APICAL_READ_32(0x570);
        APICAL_WRITE_32(0x570, r & 0xfffffff7);
    } else if (mode != 3) {
        r = APICAL_READ_32(0x570);
        APICAL_WRITE_32(0x570, r & 0xfffffffd);
        r = APICAL_READ_32(0x570);
        APICAL_WRITE_32(0x570, r & 0xfffffffb);
        r = APICAL_READ_32(0x570);
        APICAL_WRITE_32(0x570, r & 0xfffffff7);
    } else {
        r = APICAL_READ_32(0x570);
        APICAL_WRITE_32(0x570, r | 2);
        r = APICAL_READ_32(0x570);
        APICAL_WRITE_32(0x570, r | 4);
        r = APICAL_READ_32(0x570);
        APICAL_WRITE_32(0x570, r | 8);
    }

    v = p->coef_c4[0];
    r = APICAL_READ_32(0x680);
    APICAL_WRITE_32(0x680, (r & 0xffff0000) | v);

    v = p->coef_c4[1];
    r = APICAL_READ_32(0x684);
    APICAL_WRITE_32(0x684, (r & 0xffff0000) | v);

    v = p->coef_c4[2];
    r = APICAL_READ_32(0x688);
    APICAL_WRITE_32(0x688, (r & 0xffff0000) | v);

    v = p->coef_c4[3];
    r = APICAL_READ_32(0x68c);
    APICAL_WRITE_32(0x68c, (r & 0xffff0000) | v);

    v = p->coef_c4[4];
    r = APICAL_READ_32(0x690);
    APICAL_WRITE_32(0x690, (r & 0xffff0000) | v);

    v = p->coef_c4[5];
    r = APICAL_READ_32(0x694);
    APICAL_WRITE_32(0x694, (r & 0xffff0000) | v);

    v = p->coef_c4[6];
    r = APICAL_READ_32(0x698);
    APICAL_WRITE_32(0x698, (r & 0xffff0000) | v);

    v = p->coef_c4[7];
    r = APICAL_READ_32(0x69c);
    APICAL_WRITE_32(0x69c, (r & 0xffff0000) | v);

    v = p->coef_c4[8];
    r = APICAL_READ_32(0x6a0);
    APICAL_WRITE_32(0x6a0, (r & 0xffff0000) | v);

    sv = p->off_c4[0];
    r = APICAL_READ_32(0x6a4);
    APICAL_WRITE_32(0x6a4, (r & 0xfffff800) | (sv & 0x7ff));

    sv = p->off_c4[1];
    r = APICAL_READ_32(0x6a8);
    APICAL_WRITE_32(0x6a8, (r & 0xfffff800) | (sv & 0x7ff));

    sv = p->off_c4[2];
    r = APICAL_READ_32(0x6ac);
    APICAL_WRITE_32(0x6ac, (r & 0xfffff800) | (sv & 0x7ff));

    r = APICAL_READ_32(0x6b0);
    APICAL_WRITE_32(0x6b0, r | 1);

    mode = p->mode_c2;
    if (mode == 2) {
        r = APICAL_READ_32(0x6b0);
        APICAL_WRITE_32(0x6b0, r | 2);
        r = APICAL_READ_32(0x6b0);
        APICAL_WRITE_32(0x6b0, r | 4);
        r = APICAL_READ_32(0x6b0);
        APICAL_WRITE_32(0x6b0, r & 0xfffffff7);
    } else if (mode != 3) {
        r = APICAL_READ_32(0x6b0);
        APICAL_WRITE_32(0x6b0, r & 0xfffffffd);
        r = APICAL_READ_32(0x6b0);
        APICAL_WRITE_32(0x6b0, r & 0xfffffffb);
        r = APICAL_READ_32(0x6b0);
        APICAL_WRITE_32(0x6b0, r & 0xfffffff7);
    } else {
        r = APICAL_READ_32(0x6b0);
        APICAL_WRITE_32(0x6b0, r | 2);
        r = APICAL_READ_32(0x6b0);
        APICAL_WRITE_32(0x6b0, r | 4);
        r = APICAL_READ_32(0x6b0);
        APICAL_WRITE_32(0x6b0, r | 8);
    }

    v = p->coef_de[0];
    r = APICAL_READ_32(0x780);
    APICAL_WRITE_32(0x780, (r & 0xffff0000) | v);

    v = p->coef_de[1];
    r = APICAL_READ_32(0x784);
    APICAL_WRITE_32(0x784, (r & 0xffff0000) | v);

    v = p->coef_de[2];
    r = APICAL_READ_32(0x788);
    APICAL_WRITE_32(0x788, (r & 0xffff0000) | v);

    v = p->coef_de[3];
    r = APICAL_READ_32(0x78c);
    APICAL_WRITE_32(0x78c, (r & 0xffff0000) | v);

    v = p->coef_de[4];
    r = APICAL_READ_32(0x790);
    APICAL_WRITE_32(0x790, (r & 0xffff0000) | v);

    v = p->coef_de[5];
    r = APICAL_READ_32(0x794);
    APICAL_WRITE_32(0x794, (r & 0xffff0000) | v);

    v = p->coef_de[6];
    r = APICAL_READ_32(0x798);
    APICAL_WRITE_32(0x798, (r & 0xffff0000) | v);

    v = p->coef_de[7];
    r = APICAL_READ_32(0x79c);
    APICAL_WRITE_32(0x79c, (r & 0xffff0000) | v);

    v = p->coef_de[8];
    r = APICAL_READ_32(0x7a0);
    APICAL_WRITE_32(0x7a0, (r & 0xffff0000) | v);

    sv = p->off_de[0];
    r = APICAL_READ_32(0x7a4);
    APICAL_WRITE_32(0x7a4, (r & 0xfffff800) | (sv & 0x7ff));

    sv = p->off_de[1];
    r = APICAL_READ_32(0x7a8);
    APICAL_WRITE_32(0x7a8, (r & 0xfffff800) | (sv & 0x7ff));

    sv = p->off_de[2];
    r = APICAL_READ_32(0x7ac);
    APICAL_WRITE_32(0x7ac, (r & 0xfffff800) | (sv & 0x7ff));

    r = APICAL_READ_32(0x7b0);
    APICAL_WRITE_32(0x7b0, r | 1);

    mode = p->mode_dc;
    if (mode == 2) {
        r = APICAL_READ_32(0x7b0);
        APICAL_WRITE_32(0x7b0, r | 2);
        r = APICAL_READ_32(0x7b0);
        APICAL_WRITE_32(0x7b0, r | 4);
        r = APICAL_READ_32(0x7b0);
        return APICAL_WRITE_32(0x7b0, r & 0xfffffff7);
    } else if (mode != 3) {
        r = APICAL_READ_32(0x7b0);
        APICAL_WRITE_32(0x7b0, r & 0xfffffffd);
        r = APICAL_READ_32(0x7b0);
        APICAL_WRITE_32(0x7b0, r & 0xfffffffb);
        r = APICAL_READ_32(0x7b0);
        return APICAL_WRITE_32(0x7b0, r & 0xfffffff7);
    } else {
        r = APICAL_READ_32(0x7b0);
        APICAL_WRITE_32(0x7b0, r | 2);
        r = APICAL_READ_32(0x7b0);
        APICAL_WRITE_32(0x7b0, r | 4);
        r = APICAL_READ_32(0x7b0);
        return APICAL_WRITE_32(0x7b0, r | 8);
    }
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000024f70 origin=model_output original=matrix_yuv_update */
int32_t matrix_yuv_update(void *fsm)
{
	matrix_yuv_recompute(fsm);
	return matrix_yuv_coefft_write_to_hardware(fsm);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000024fa8 origin=fragment_seed original=matrix_yuv_initialize */
int32_t matrix_yuv_initialize(uintptr_t fsm_addr)
{
	struct t20_matrix_yuv_regs *regs = (struct t20_matrix_yuv_regs *)fsm_addr;
	uint16_t identity[12];
	unsigned int i;
	int32_t result = 0;

	/* OEM .rodata + 0x25a0 is the same 3x3 identity-plus-offset
	 * seed used by the working T30/T21 lineage. */
	memcpy(identity, t20_matrix_yuv_src, sizeof(identity));

	regs->strength[0] = 0x80;
	regs->strength[1] = 0x80;
	regs->strength[2] = 0x80;
	regs->hue = 0xb4;
	regs->field_a5 = 0x40;
	regs->field_a7 = 0x40;
	regs->field_a6 = 0x40;
	regs->color_mode = 0x4f;

	/* One coefficient per iteration: the pointer walks the 12-entry
	 * matrix banks, which share a fixed stride from the struct base. */
	for (i = 0; i < ARRAY_SIZE(identity); i++,
	     regs = (void *)((uint8_t *)regs + sizeof(regs->coef_28[0]))) {
		int32_t coef = direct_to_complement(identity[i]);

		regs->coef_88[0] = coef;
		regs->coef_40[0] = coef;
		regs->coef_28[0] = coef;
		regs->coef_58[0] = coef;
		regs->coef_aa[0] = coef;
		regs->coef_c4[0] = coef;
		result = coef;
		regs->coef_de[0] = coef;
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000284f0 origin=model_output original=color_matrix_fsm_clear */
T20_NO_STORE_MERGE int32_t color_matrix_fsm_clear(struct t20_fsm_color_matrix *fsm)
{
	/*
	 * Start from CCM profile 3 with a full 20-step blend.  OEM 0x284f0
	 * issues one byte store per field, do not merge them.
	 */
	fsm->applied_light_source = 3;
	fsm->previous_light_source = 3;
	fsm->ccm_to = 3;
	fsm->ccm_from = 3;
	fsm->ccm_steps = 0x14;
	fsm->ccm_countdown = 0;
	fsm->manual_matrix_enabled = 0;

	return 0x14;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028518 origin=model_output original=color_matrix_request_interrupt */
int32_t color_matrix_request_interrupt(int32_t *fsm, int32_t mask)
{
	return t20_fsm_request_interrupt(fsm, mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002859c origin=model_output original=color_matrix_fsm_switch_state */
int color_matrix_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if (new_state == fsm->state)
		return 0;

	fsm->state = new_state;

	if (new_state != 0) {
		if (new_state == 2)
			return color_matrix_request_interrupt(fsm_ptr, 1);
		if (new_state == 3)
			return color_matrix_update(fsm_ptr);
	} else {
		return color_matrix_initialize(fsm_ptr);
	}
	return 0;	/* stock jr ra with v0 unset (no defined value), as the unchanged-state path above (#1603) */
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000285f4 origin=model_output original=color_matrix_fsm_process_state */
void color_matrix_fsm_process_state(int32_t *fsm_ptr)
{
	volatile int32_t state = t20_hdr(fsm_ptr)->state;
	int32_t *fsm = fsm_ptr;
	int32_t limit = 3;

	while (1) {
		if (state == 0)
			state = 1;
		else if (state != limit)
			return;
		else
			state = 2;

		color_matrix_fsm_switch_state(fsm, state);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028664 origin=model_output original=color_matrix_fsm_process_event */
int32_t color_matrix_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t state;
	int32_t next_state;

	if (event == 0xf) {
		state = fsm->state;
		if (state == 2) {
			((void **)fsm_ptr)[1] = (void *)1;
			color_matrix_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	}

	if (event == 0x10) {
		state = fsm->state;
		if (state == 1) {
			next_state = 2;
			color_matrix_fsm_switch_state(fsm_ptr, next_state);
			color_matrix_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	}

	if (event != 0xb)
		return 0;

	state = fsm->state;
	if (state == 2) {
		next_state = 3;
		color_matrix_fsm_switch_state(fsm_ptr, next_state);
		color_matrix_fsm_process_state(fsm_ptr);
		return 1;
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000294c0 origin=model_output original=matrix_yuv_fsm_clear */
T20_NO_STORE_MERGE int32_t matrix_yuv_fsm_clear(void *fsm_ptr)
{
	struct t20_fsm_matrix_yuv *fsm = fsm_ptr;

	fsm->strength[0] = 0x80;
	fsm->strength[1] = 0x80;
	fsm->strength[2] = 0x80;
	fsm->hue = 0;
	fsm->fr_output_mode = 4;
	fsm->ds1_output_mode = 4;
	fsm->ds2_output_mode = 4;
	return 4;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000294e8 origin=model_output original=matrix_yuv_request_interrupt */
int32_t matrix_yuv_request_interrupt(int32_t *fsm, int32_t mask)
{
	return t20_fsm_request_interrupt(fsm, mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002956c origin=model_output original=matrix_yuv_fsm_switch_state */
int32_t matrix_yuv_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t result = fsm->state;

	if (new_state != result) {
		fsm->state = new_state;

		if (new_state == 0) {
			matrix_yuv_initialize(fsm_ptr);
			return matrix_yuv_update(fsm_ptr);
		}

		result = 2;

		if (new_state == 2)
			return matrix_yuv_request_interrupt(fsm_ptr, 1);
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000295dc origin=model_output original=matrix_yuv_fsm_process_state */
void matrix_yuv_fsm_process_state(int32_t *fsm)
{
	int32_t state = t20_hdr(fsm)->state;

	for (;;) {
		if (state == 0)
			state = 1;
		else if (state != 3)
			return;
		else
			state = 2;

		matrix_yuv_fsm_switch_state(fsm, state);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002964c origin=model_output original=matrix_yuv_fsm_process_event */
int32_t matrix_yuv_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t state;

	if (event == 0xf) {
		state = fsm->state;
		if (state == 2) {
			((void **)fsm_ptr)[1] = (void *)1;
			matrix_yuv_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	}

	if (event == 0x10) {
		state = fsm->state;
		if (state == 1) {
			matrix_yuv_fsm_switch_state(fsm_ptr, 2);
			matrix_yuv_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	}

	if (event != 0xb)
		return 0;

	state = fsm->state;
	if (state == 2) {
		((void **)fsm_ptr)[1] = (void *)3;
		matrix_yuv_fsm_process_state(fsm_ptr);
		return 1;
	}

	return 0;
}
