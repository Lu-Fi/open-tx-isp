/* Apical firmware of the T10 / T20 ISP, read from the stock tx-isp-t20.ko (3.10.14); see int.h. */
/* Apical firmware of the T10 / T20: frame channels: crop, scaler, output modes, flip, image stabilisation (DIS) */
#include "int.h"

int32_t crop_resolution_changed(int32_t *arg1);
int32_t crop_request_interrupt(int32_t *arg1, int32_t arg2);
int32_t dis_initialize(uintptr_t a0);
void dis_analyze_stats(void *arg1);
int32_t dis_get_default_settings(int32_t *arg1);
int32_t dis_reset(void *arg1);
int32_t dis_set_settings(int32_t arg1, struct t20_dis_settings *arg2);
int32_t dis_get_settings(int32_t arg1, struct t20_dis_settings *arg2);
int32_t dis_open(void **arg1, int32_t setting0, int32_t setting1,
		 int32_t setting2, int32_t setting3, int32_t setting4,
		 int32_t setting5, int32_t setting6, int32_t setting7,
		 int32_t use_global);
int32_t dis_analyze(void *arg1, void *arg2, int32_t *arg3, int32_t *arg4);
int32_t validate_motion_vectors(int32_t arg1, void *arg2, int32_t arg3, int32_t arg4);
int32_t get_gmv_gauss_init(void **arg1, int32_t arg2);
int32_t get_gmv_gauss_method_fast_v2(void *arg1, int32_t *arg2, int32_t arg3, int32_t arg4, int32_t *arg5);
int32_t iir_filter_reset(void *arg1);
int32_t iir_filter_v2(int32_t arg1, int32_t arg2, int32_t arg3, int32_t *arg4);

/* length of the answer that waits in the API buffer */
static uintptr_t apical_api_buffer_data_size;
static int32_t iir_filter_v2_state[8];
static unsigned char __attribute__((aligned(4))) dis_global_static[0x12c];
static unsigned char __attribute__((aligned(4))) v_filter[1024] = {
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
};
static unsigned char __attribute__((aligned(4))) h_filter[1024] = {
    0x00, 0x02, 0xf7, 0x27, 0x27, 0xf7, 0x02, 0x00, 0x00, 0x02, 0xf7, 0x29, 0x24, 0xf8, 0x02, 0x00,
    0x00, 0x02, 0xf7, 0x2c, 0x21, 0xf8, 0x02, 0x00, 0x00, 0x02, 0xf7, 0x2e, 0x1e, 0xf9, 0x02, 0x00,
    0x00, 0x02, 0xf7, 0x30, 0x1c, 0xf9, 0x02, 0x00, 0x00, 0x02, 0xf7, 0x33, 0x19, 0xfa, 0x01, 0x00,
    0x00, 0x02, 0xf7, 0x35, 0x17, 0xfa, 0x01, 0x00, 0x00, 0x02, 0xf7, 0x37, 0x14, 0xfb, 0x01, 0x00,
    0x00, 0x02, 0xf7, 0x39, 0x11, 0xfc, 0x01, 0x00, 0x00, 0x02, 0xf8, 0x3a, 0x0f, 0xfc, 0x01, 0x00,
    0x00, 0x02, 0xf9, 0x3b, 0x0c, 0xfd, 0x01, 0x00, 0x00, 0x02, 0xfa, 0x3c, 0x0a, 0xfd, 0x01, 0x00,
    0x00, 0x01, 0xfb, 0x3e, 0x08, 0xfe, 0x00, 0x00, 0x00, 0x01, 0xfc, 0x3e, 0x06, 0xff, 0x00, 0x00,
    0x00, 0x01, 0xfd, 0x3f, 0x04, 0xff, 0x00, 0x00, 0x00, 0x00, 0xfe, 0x40, 0x02, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x40, 0xfe, 0x00, 0x00, 0x00,
    0x00, 0xff, 0x04, 0x3f, 0xfd, 0x01, 0x00, 0x00, 0x00, 0xff, 0x06, 0x3e, 0xfc, 0x01, 0x00, 0x00,
    0x00, 0xfe, 0x08, 0x3e, 0xfb, 0x01, 0x00, 0x00, 0x01, 0xfd, 0x0a, 0x3c, 0xfa, 0x02, 0x00, 0x00,
    0x01, 0xfd, 0x0c, 0x3b, 0xf9, 0x02, 0x00, 0x00, 0x01, 0xfc, 0x0f, 0x3a, 0xf8, 0x02, 0x00, 0x00,
    0x01, 0xfc, 0x11, 0x39, 0xf7, 0x02, 0x00, 0x00, 0x01, 0xfb, 0x14, 0x37, 0xf7, 0x02, 0x00, 0x00,
    0x01, 0xfa, 0x17, 0x35, 0xf7, 0x02, 0x00, 0x00, 0x01, 0xfa, 0x19, 0x33, 0xf7, 0x02, 0x00, 0x00,
    0x02, 0xf9, 0x1c, 0x30, 0xf7, 0x02, 0x00, 0x00, 0x02, 0xf9, 0x1e, 0x2e, 0xf7, 0x02, 0x00, 0x00,
    0x02, 0xf8, 0x21, 0x2c, 0xf7, 0x02, 0x00, 0x00, 0x02, 0xf8, 0x24, 0x29, 0xf7, 0x02, 0x00, 0x00,
    0x05, 0xfd, 0xfb, 0x25, 0x26, 0xfb, 0xfd, 0x00, 0x05, 0xfc, 0xfc, 0x27, 0x24, 0xfa, 0xfe, 0x00,
    0x05, 0xfc, 0xfd, 0x28, 0x23, 0xf9, 0xfe, 0x00, 0x05, 0xfb, 0xfe, 0x29, 0x21, 0xf9, 0xff, 0x00,
    0x06, 0xfb, 0xff, 0x29, 0x20, 0xf8, 0xff, 0x00, 0x06, 0xfa, 0x00, 0x2a, 0x1e, 0xf8, 0x00, 0x00,
    0x06, 0xfa, 0x01, 0x2b, 0x1d, 0xf7, 0x00, 0x00, 0x06, 0xf9, 0x02, 0x2b, 0x1c, 0xf7, 0x01, 0x00,
    0x06, 0xf9, 0x03, 0x2c, 0x1a, 0xf7, 0x01, 0x00, 0x06, 0xf8, 0x04, 0x2d, 0x19, 0xf6, 0x02, 0x00,
    0x06, 0xf8, 0x06, 0x2d, 0x17, 0xf6, 0x02, 0x00, 0x06, 0xf8, 0x07, 0x2d, 0x15, 0xf6, 0x03, 0x00,
    0x05, 0xf7, 0x08, 0x2f, 0x14, 0xf6, 0x03, 0x00, 0x05, 0xf7, 0x09, 0x2f, 0x12, 0xf6, 0x04, 0x00,
    0x05, 0xf7, 0x0b, 0x2f, 0x10, 0xf6, 0x04, 0x00, 0x05, 0xf6, 0x0d, 0x2f, 0x0f, 0xf6, 0x04, 0x00,
    0x05, 0xf6, 0x0d, 0x2f, 0x0e, 0xf6, 0x05, 0x00, 0x04, 0xf6, 0x0f, 0x2f, 0x0d, 0xf6, 0x05, 0x00,
    0x04, 0xf6, 0x10, 0x2f, 0x0b, 0xf7, 0x05, 0x00, 0x04, 0xf6, 0x12, 0x2f, 0x09, 0xf7, 0x05, 0x00,
    0x03, 0xf6, 0x14, 0x2f, 0x08, 0xf7, 0x05, 0x00, 0x03, 0xf6, 0x15, 0x2d, 0x07, 0xf8, 0x06, 0x00,
    0x02, 0xf6, 0x17, 0x2d, 0x06, 0xf8, 0x06, 0x00, 0x02, 0xf6, 0x19, 0x2d, 0x04, 0xf8, 0x06, 0x00,
    0x01, 0xf7, 0x1a, 0x2c, 0x03, 0xf9, 0x06, 0x00, 0x01, 0xf7, 0x1c, 0x2b, 0x02, 0xf9, 0x06, 0x00,
    0x00, 0xf7, 0x1d, 0x2b, 0x01, 0xfa, 0x06, 0x00, 0x00, 0xf8, 0x1e, 0x2a, 0x00, 0xfa, 0x06, 0x00,
    0xff, 0xf8, 0x20, 0x29, 0xff, 0xfb, 0x06, 0x00, 0xff, 0xf9, 0x21, 0x29, 0xfe, 0xfb, 0x05, 0x00,
    0xfe, 0xf9, 0x23, 0x28, 0xfd, 0xfc, 0x05, 0x00, 0xfe, 0xfa, 0x24, 0x27, 0xfc, 0xfc, 0x05, 0x00,
    0xfc, 0xfa, 0x0a, 0x1e, 0x1e, 0x0a, 0xfa, 0x00, 0xfc, 0xfa, 0x0b, 0x1e, 0x1e, 0x09, 0xfa, 0x00,
    0xfb, 0xfb, 0x0c, 0x1e, 0x1d, 0x09, 0xfa, 0x00, 0xfb, 0xfb, 0x0c, 0x1f, 0x1d, 0x08, 0xfa, 0x00,
    0xfb, 0xfb, 0x0d, 0x20, 0x1d, 0x07, 0xf9, 0x00, 0xfb, 0xfb, 0x0e, 0x20, 0x1c, 0x07, 0xf9, 0x00,
    0xfb, 0xfc, 0x0e, 0x20, 0x1c, 0x06, 0xf9, 0x00, 0xfa, 0xfc, 0x0f, 0x21, 0x1c, 0x05, 0xf9, 0x00,
    0xfa, 0xfc, 0x10, 0x21, 0x1b, 0x05, 0xf9, 0x00, 0xfa, 0xfd, 0x11, 0x21, 0x1a, 0x04, 0xf9, 0x00,
    0xfa, 0xfd, 0x11, 0x22, 0x1a, 0x03, 0xf9, 0x00, 0xfa, 0xfe, 0x12, 0x22, 0x18, 0x03, 0xf9, 0x00,
    0xfa, 0xfe, 0x13, 0x22, 0x18, 0x02, 0xf9, 0x00, 0xf9, 0xff, 0x13, 0x22, 0x18, 0x02, 0xf9, 0x00,
    0xf9, 0xff, 0x15, 0x22, 0x17, 0x01, 0xf9, 0x00, 0xf9, 0xff, 0x15, 0x22, 0x17, 0x01, 0xf9, 0x00,
    0xf9, 0x00, 0x16, 0x22, 0x16, 0x00, 0xf9, 0x00, 0xf9, 0x01, 0x17, 0x22, 0x15, 0xff, 0xf9, 0x00,
    0xf9, 0x01, 0x17, 0x22, 0x15, 0xff, 0xf9, 0x00, 0xf9, 0x02, 0x18, 0x22, 0x13, 0xff, 0xf9, 0x00,
    0xf9, 0x02, 0x18, 0x22, 0x13, 0xfe, 0xfa, 0x00, 0xf9, 0x03, 0x18, 0x22, 0x12, 0xfe, 0xfa, 0x00,
    0xf9, 0x03, 0x1a, 0x22, 0x11, 0xfd, 0xfa, 0x00, 0xf9, 0x04, 0x1a, 0x21, 0x11, 0xfd, 0xfa, 0x00,
    0xf9, 0x05, 0x1b, 0x21, 0x10, 0xfc, 0xfa, 0x00, 0xf9, 0x05, 0x1c, 0x21, 0x0f, 0xfc, 0xfa, 0x00,
    0xf9, 0x06, 0x1c, 0x20, 0x0e, 0xfc, 0xfb, 0x00, 0xf9, 0x07, 0x1c, 0x20, 0x0e, 0xfb, 0xfb, 0x00,
    0xf9, 0x07, 0x1d, 0x20, 0x0d, 0xfb, 0xfb, 0x00, 0xfa, 0x08, 0x1d, 0x1f, 0x0c, 0xfb, 0xfb, 0x00,
    0xfa, 0x09, 0x1d, 0x1e, 0x0c, 0xfb, 0xfb, 0x00, 0xfa, 0x09, 0x1e, 0x1e, 0x0b, 0xfa, 0xfc, 0x00,
    0x02, 0x06, 0x0b, 0x0e, 0x0e, 0x0b, 0x06, 0x00, 0x02, 0x07, 0x0b, 0x0e, 0x0d, 0x0b, 0x06, 0x00,
    0x02, 0x07, 0x0b, 0x0e, 0x0d, 0x0b, 0x06, 0x00, 0x02, 0x07, 0x0b, 0x0e, 0x0d, 0x0b, 0x06, 0x00,
    0x02, 0x07, 0x0c, 0x0e, 0x0d, 0x0a, 0x06, 0x00, 0x02, 0x07, 0x0c, 0x0e, 0x0d, 0x0a, 0x06, 0x00,
    0x03, 0x07, 0x0c, 0x0e, 0x0d, 0x0a, 0x05, 0x00, 0x03, 0x07, 0x0c, 0x0e, 0x0d, 0x0a, 0x05, 0x00,
    0x03, 0x07, 0x0c, 0x0e, 0x0d, 0x0a, 0x05, 0x00, 0x03, 0x08, 0x0c, 0x0e, 0x0d, 0x09, 0x05, 0x00,
    0x03, 0x08, 0x0c, 0x0e, 0x0d, 0x09, 0x05, 0x00, 0x03, 0x08, 0x0c, 0x0e, 0x0d, 0x09, 0x05, 0x00,
    0x03, 0x08, 0x0c, 0x0e, 0x0d, 0x09, 0x05, 0x00, 0x04, 0x08, 0x0c, 0x0e, 0x0d, 0x09, 0x04, 0x00,
    0x04, 0x08, 0x0c, 0x0e, 0x0d, 0x09, 0x04, 0x00, 0x04, 0x09, 0x0c, 0x0e, 0x0c, 0x09, 0x04, 0x00,
    0x04, 0x09, 0x0c, 0x0e, 0x0c, 0x09, 0x04, 0x00, 0x04, 0x09, 0x0c, 0x0e, 0x0c, 0x09, 0x04, 0x00,
    0x04, 0x09, 0x0d, 0x0e, 0x0c, 0x08, 0x04, 0x00, 0x04, 0x09, 0x0d, 0x0e, 0x0c, 0x08, 0x04, 0x00,
    0x05, 0x09, 0x0d, 0x0e, 0x0c, 0x08, 0x03, 0x00, 0x05, 0x09, 0x0d, 0x0e, 0x0c, 0x08, 0x03, 0x00,
    0x05, 0x09, 0x0d, 0x0e, 0x0c, 0x08, 0x03, 0x00, 0x05, 0x09, 0x0d, 0x0e, 0x0c, 0x08, 0x03, 0x00,
    0x05, 0x0a, 0x0d, 0x0e, 0x0c, 0x07, 0x03, 0x00, 0x05, 0x0a, 0x0d, 0x0e, 0x0c, 0x07, 0x03, 0x00,
    0x05, 0x0a, 0x0d, 0x0e, 0x0c, 0x07, 0x03, 0x00, 0x06, 0x0a, 0x0d, 0x0e, 0x0c, 0x07, 0x02, 0x00,
    0x06, 0x0a, 0x0d, 0x0e, 0x0c, 0x07, 0x02, 0x00, 0x06, 0x0b, 0x0d, 0x0e, 0x0b, 0x07, 0x02, 0x00,
    0x06, 0x0b, 0x0d, 0x0e, 0x0b, 0x07, 0x02, 0x00, 0x06, 0x0b, 0x0d, 0x0e, 0x0b, 0x07, 0x02, 0x00,
};
static unsigned char __attribute__((aligned(4))) exp_lut_2fx[64] = {
    0x00, 0x00, 0x00, 0x01, 0x98, 0x45, 0x9b, 0x00, 0x59, 0x2d, 0x5e, 0x00, 0x0f, 0x1f, 0x39, 0x00,
    0x55, 0xa5, 0x22, 0x00, 0x85, 0x03, 0x15, 0x00, 0xd8, 0xbe, 0x0c, 0x00, 0x04, 0xbb, 0x07, 0x00,
    0x55, 0xb0, 0x04, 0x00, 0x0a, 0xd8, 0x02, 0x00, 0x93, 0xb9, 0x01, 0x00, 0xd4, 0x0b, 0x01, 0x00,
    0x72, 0xa2, 0x00, 0x00, 0x87, 0x62, 0x00, 0x00, 0xc2, 0x3b, 0x00, 0x00, 0x3f, 0x24, 0x00, 0x00,
};
static unsigned char __attribute__((aligned(4))) exp_lut_4fx[64] = {
    0x00, 0x00, 0x00, 0x01, 0x7d, 0x5f, 0xc7, 0x00, 0x98, 0x45, 0x9b, 0x00, 0x03, 0xed, 0x78, 0x00,
    0x59, 0x2d, 0x5e, 0x00, 0x61, 0x58, 0x49, 0x00, 0x0f, 0x1f, 0x39, 0x00, 0x72, 0x7c, 0x2c, 0x00,
    0x55, 0xa5, 0x22, 0x00, 0x71, 0xfb, 0x1a, 0x00, 0x85, 0x03, 0x15, 0x00, 0x93, 0x5d, 0x10, 0x00,
    0xd8, 0xbe, 0x0c, 0x00, 0x1b, 0xed, 0x09, 0x00, 0x04, 0xbb, 0x07, 0x00, 0x42, 0x05, 0x06, 0x00,
};
static unsigned char __attribute__((aligned(4))) exp_lut_8fx[64] = {
    0x00, 0x00, 0x00, 0x01, 0x51, 0xeb, 0xe1, 0x00, 0x7d, 0x5f, 0xc7, 0x00, 0x30, 0xf2, 0xaf, 0x00,
    0x98, 0x45, 0x9b, 0x00, 0xe5, 0x06, 0x89, 0x00, 0x03, 0xed, 0x78, 0x00, 0x78, 0xb7, 0x6a, 0x00,
    0x59, 0x2d, 0x5e, 0x00, 0x6c, 0x1c, 0x53, 0x00, 0x61, 0x58, 0x49, 0x00, 0x18, 0xba, 0x40, 0x00,
    0x0f, 0x1f, 0x39, 0x00, 0xcd, 0x68, 0x32, 0x00, 0x72, 0x7c, 0x2c, 0x00, 0x45, 0x42, 0x27, 0x00,
};
static unsigned char __attribute__((aligned(4))) exp_lut_16fx[64] = {
    0x00, 0x00, 0x00, 0x01, 0x5f, 0x7d, 0xf0, 0x00, 0x51, 0xeb, 0xe1, 0x00, 0x40, 0x3b, 0xd4, 0x00,
    0x7d, 0x5f, 0xc7, 0x00, 0x29, 0x4b, 0xbb, 0x00, 0x30, 0xf2, 0xaf, 0x00, 0x39, 0x49, 0xa5, 0x00,
    0x98, 0x45, 0x9b, 0x00, 0x49, 0xdd, 0x91, 0x00, 0xe5, 0x06, 0x89, 0x00, 0x92, 0xb9, 0x80, 0x00,
    0x03, 0xed, 0x78, 0x00, 0x6c, 0x99, 0x71, 0x00, 0x78, 0xb7, 0x6a, 0x00, 0x44, 0x40, 0x64, 0x00,
};
static unsigned char apical_api_buffer[1036];

/* SDK and firmware objects retain their native static initializers. */
/* WHOLE_DRIVER_CANDIDATE fn_0000000000015680 origin=model_output original=disable_all_frame_buffers */
int32_t disable_all_frame_buffers(void)
{
    int32_t val = APICAL_READ_32(0x2c0);
    APICAL_WRITE_32(0x2c0, val & 0xfffffffe);
    val = APICAL_READ_32(0xa00);
    return APICAL_WRITE_32(0xa00, val & 0xfffeffff);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015e04 origin=model_output original=apical_interrupt_frame_buffer_fr */
int32_t apical_interrupt_frame_buffer_fr(int32_t *fsm_ptr)
{
	struct t20_fsm_hdr *fsm = (struct t20_fsm_hdr *)fsm_ptr;

	fsm->state += 1;

	if (stab.global_freeze_firmware == 0) {
		void *saved = fsm->isp;
		fsm->isp = 0;
		apical_isp_process_interrupt((int32_t *)((uint8_t *)fsm + 0x18), 5);
		fsm->isp = saved;
	}

	fsm->state -= 1;
	return fsm->state;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015e70 origin=model_output original=apical_interrupt_frame_buffer_ds */
int32_t apical_interrupt_frame_buffer_ds(int32_t *fsm_ptr)
{
	struct t20_fsm_hdr *fsm = (struct t20_fsm_hdr *)fsm_ptr;
	int32_t result;

	fsm->state += 1;

	if (stab.global_freeze_firmware == 0) {
		void *saved = fsm->isp;
		fsm->isp = 0;
		apical_isp_process_interrupt((int32_t *)((uint8_t *)fsm + 0x18), 6);
		fsm->isp = saved;
	}

	result = fsm->state - 1;
	fsm->state = result;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015edc origin=model_output original=apical_interrupt_frame_buffer_ds2 */
int32_t apical_interrupt_frame_buffer_ds2(int32_t *fsm_ptr)
{
	struct t20_fsm_hdr *fsm = (struct t20_fsm_hdr *)fsm_ptr;

	fsm->state += 1;

	if (stab.global_freeze_firmware == 0) {
		void *saved = fsm->isp;
		fsm->isp = 0;
		apical_isp_process_interrupt((int32_t *)((uint8_t *)fsm + 0x18), 12);
		fsm->isp = saved;
	}

	fsm->state -= 1;
	return fsm->state;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000177c0 origin=model_output original=apical_loop_buffer_init */
int32_t apical_loop_buffer_init(int32_t *buf, int32_t data, int32_t size)
{
	struct t20_loop_buffer *lb = (struct t20_loop_buffer *)buf;

	lb->tail = 0;
	lb->data = data;
	lb->head = 0;
	lb->size = size;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000177d4 origin=model_output original=apical_loop_buffer_read_u8 */
uint32_t apical_loop_buffer_read_u8(void *buffer, int32_t offset)
{
	struct t20_loop_buffer *buf = buffer;
	int32_t idx = offset + buf->tail;
	int32_t size = buf->size;

	if (idx >= size)
		idx -= size;

	return (uint32_t)(*(uint8_t *)(buf->data + idx));
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000177fc origin=model_output original=apical_loop_buffer_write_u8 */
int32_t apical_loop_buffer_write_u8(int32_t *buffer, int32_t offset, char value)
{
	struct t20_loop_buffer *buf = (struct t20_loop_buffer *)buffer;
	int32_t pos = offset + buf->head;
	int32_t size = buf->size;
	int32_t idx;
	int32_t next;

	if (pos >= size)
		idx = pos - size;
	else
		idx = pos;

	*(char *)(buf->data + idx) = value;

	next = idx + 1;
	if (next >= size)
		return next - size;
	return next;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019630 origin=fragment_seed original=get_apical_api_buffer */
int32_t get_apical_api_buffer(void)
{
	/*
	 * OEM 0x19630 returns the .bss API buffer that apical_api_read_buffer()
	 * copies out (vendor build: both use .bss+0x7bc4).  The recovered body
	 * computed that address from an unrelated anchor and then returned 0,
	 * so ae_read_full_histogram_data() copied 1 KiB to address 0 whenever
	 * a full-histogram read was requested.
	 */
	return (int32_t)(uintptr_t)apical_api_buffer;
}

/* The answer in the API buffer has this length, 0 = taken.  Returns the address of the length: what stock leaves in v0 (AE trace). */
T20_FW_FN uintptr_t t20_api_buffer_set(uint32_t size)
{
	apical_api_buffer_data_size = size;
	return (uintptr_t)&apical_api_buffer_data_size;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000199c0 origin=model_output original=system_dis_x */
int32_t system_dis_x(int32_t unused, int16_t value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u16(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_dis_x));
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000199fc origin=model_output original=system_dis_y */
int32_t system_dis_y(int32_t unused, int16_t value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u16(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_dis_y));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a728 origin=model_output original=fr_pipe_status */
int32_t fr_pipe_status(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
	uint32_t dir = (uint32_t)direction & 0xff;
	int32_t reg;

	*result = 0;

	if (dir == 0) {
		uint32_t new_reg;

		if (value == 0xc) {
			reg = APICAL_READ_32(0xb00);
			new_reg = reg | 0x200;
		} else if (value != 0xd) {
			return 0;
		} else {
			reg = APICAL_READ_32(0xb00);
			new_reg = reg & 0xfffffdff;
		}

		APICAL_WRITE_32(0xb00, new_reg);
		return 0;
	}

	if (dir != 1)
		return 2;

	reg = 0xd;
	if (((APICAL_READ_32(0xb00) & 0x200) != 0) == dir)
		reg = 0xc;

	*result = reg;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a7fc origin=model_output original=ds1_pipe_status */
int32_t ds1_pipe_status(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
	uint32_t cmd = (uint32_t)direction & 0xff;
	int32_t val;

	*result = 0;

	if (cmd == 0) {
		if (value == 12) {
			val = APICAL_READ_32(0xc00) | 0x200;
		} else if (value == 13) {
			val = APICAL_READ_32(0xc00) & 0xfffffdff;
		} else {
			return 0;
		}
		APICAL_WRITE_32(0xc00, val);
		return 0;
	}

	if (cmd != 1)
		return 2;

	val = 13;
	if ((APICAL_READ_32(0xc00) & 0x200) != 0)
		val = 12;

	*result = val;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a8d0 origin=model_output original=ds2_pipe_status */
int32_t ds2_pipe_status(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
	uint32_t cmd = (uint32_t)direction & 0xff;
	int32_t status;

	*result = 0;

	if (cmd == 0) {
		uint32_t val;

		if (value == 12)
			val = APICAL_READ_32(0xd00) | 0x200;
		else if (value != 13)
			return 0;
		else
			val = APICAL_READ_32(0xd00) & 0xfffffdff;

		APICAL_WRITE_32(0xd00, val);
		return 0;
	}

	if (cmd != 1)
		return 2;

	status = 13;
	if ((APICAL_READ_32(0xd00) & 0x200) != 0)
		status = 12;

	*result = status;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a9ac origin=model_output original=resolution_active_image */
int32_t resolution_active_image(void *ctx, int32_t value, char direction, int32_t *result)
{
    uint32_t dir = (uint32_t)(uint8_t)direction;
    uint8_t cur;
    int32_t new_mode;
    struct t20_isp_ctx *isp;
    int32_t val;

    *result = 0;

    if (dir == 0) {
        isp = ctx;
        if (value == 4) {
            new_mode = 1;
        } else if (value == 5) {
            new_mode = 0;
        } else {
            *result = 1;
            return 5;
        }
        t20_sensor_set_mode(isp, new_mode);
        val = APICAL_READ_32(0x130);
        APICAL_WRITE_32(0x130, val & 0xfffffff8);
        t20_wait_isp_state_clear(0x130);
        apical_isp_raise_event(isp, 3);
        apical_init_calibrations(new_mode);
        return 0;
    }

    if (dir != 1)
        return 1;

    cur = t20_sensor_mode(ctx);
    if (cur == 0) {
        *result = 5;
        return 0;
    }
    if (cur != dir)
        return 5;
    *result = 4;
    return 0;
}

/*
 * Window selector of the image_resize_ and image_crop_ commands (value
 * bits 31..16): full-resolution crop, then crop and scaler of the two
 * down-scaler pipes.
 */
enum {
	T20_WIN_FR_CROP = 0x13,
	T20_WIN_DS1_CROP = 0x14,
	T20_WIN_DS1_SCALER = 0x15,
	T20_WIN_DS2_CROP = 0x16,
	T20_WIN_DS2_SCALER = 0x17,
};

static uint8_t *t20_crop_enable_field(struct t20_fsm_crop *crop, uint32_t win)
{
	switch (win) {
	case T20_WIN_FR_CROP:
		return &crop->fr.crop_enable;
	case T20_WIN_DS1_CROP:
		return &crop->ds1.crop_enable;
	case T20_WIN_DS1_SCALER:
		return &crop->ds1.scaler_enable;
	case T20_WIN_DS2_CROP:
		return &crop->ds2.crop_enable;
	case T20_WIN_DS2_SCALER:
		return &crop->ds2.scaler_enable;
	}
	return NULL;
}

static uint16_t *t20_crop_width_field(struct t20_fsm_crop *crop, uint32_t win)
{
	switch (win) {
	case T20_WIN_FR_CROP:
		return &crop->fr.crop.width;
	case T20_WIN_DS1_CROP:
		return &crop->ds1.crop.width;
	case T20_WIN_DS1_SCALER:
		return &crop->ds1.scaled_width;
	case T20_WIN_DS2_CROP:
		return &crop->ds2.crop.width;
	case T20_WIN_DS2_SCALER:
		return &crop->ds2.scaled_width;
	}
	return NULL;
}

static uint16_t *t20_crop_height_field(struct t20_fsm_crop *crop, uint32_t win)
{
	switch (win) {
	case T20_WIN_FR_CROP:
		return &crop->fr.crop.height;
	case T20_WIN_DS1_CROP:
		return &crop->ds1.crop.height;
	case T20_WIN_DS1_SCALER:
		return &crop->ds1.scaled_height;
	case T20_WIN_DS2_CROP:
		return &crop->ds2.crop.height;
	case T20_WIN_DS2_SCALER:
		return &crop->ds2.scaled_height;
	}
	return NULL;
}

/* only the three crop windows have an offset */
static struct t20_crop_window *t20_crop_window_of(struct t20_fsm_crop *crop,
						  uint32_t win)
{
	switch (win) {
	case T20_WIN_FR_CROP:
		return &crop->fr.crop;
	case T20_WIN_DS1_CROP:
		return &crop->ds1.crop;
	case T20_WIN_DS2_CROP:
		return &crop->ds2.crop;
	}
	return NULL;
}

/*
 * Set (direction 0) or get (direction 1) one 16-bit window value; a get
 * answers with the selector in the upper half.  field == NULL: the
 * selector has no such value.
 */
static int32_t t20_crop_api_u16(uint16_t *field, int32_t value,
				uint8_t direction, uint32_t *result)
{
	*result = 0;

	if (direction > 1)
		return 1;
	if (!field) {
		*result = 1;
		return 5;
	}

	if (direction == 0)
		*field = (uint16_t)value;
	else
		*result = ((uint32_t)value & 0xffff0000) | *field;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001acb4 origin=model_output original=image_resize_enable */
/* value bits 15..0: 0xc = on, 0xd = off */
int32_t image_resize_enable(void *api, int32_t value, char direction, uint32_t *result_out)
{
	struct t20_isp_ctx *ctx = api;
	uint8_t *enable = t20_crop_enable_field(&ctx->crop, (uint32_t)value >> 16);
	uint32_t setting = (uint32_t)value & 0xffff;

	*result_out = 0;

	if ((uint8_t)direction > 1)
		return 1;
	if (!enable) {
		*result_out = 1;
		return 5;
	}

	if ((uint8_t)direction == 1) {
		*result_out = ((uint32_t)value & 0xffff0000) | (*enable ? 0xc : 0xd);
		return 0;
	}

	if (setting != 0xc && setting != 0xd) {
		*result_out = 1;
		return 5;
	}
	*enable = setting == 0xc;
	crop_resolution_changed((int32_t *)&ctx->crop);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001aeb0 origin=model_output original=image_resize_width */
int32_t image_resize_width(void *api, int32_t value, char direction, uint32_t *result_out)
{
	struct t20_isp_ctx *ctx = api;

	return t20_crop_api_u16(t20_crop_width_field(&ctx->crop, (uint32_t)value >> 16),
				value, direction, result_out);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001afc4 origin=model_output original=image_resize_height */
int32_t image_resize_height(void *api, int32_t value, char direction, uint32_t *result_out)
{
	struct t20_isp_ctx *ctx = api;

	return t20_crop_api_u16(t20_crop_height_field(&ctx->crop, (uint32_t)value >> 16),
				value, direction, result_out);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b0d8 origin=model_output original=image_crop_xoffset */
int32_t image_crop_xoffset(void *api, int32_t value, char direction, uint32_t *result)
{
	struct t20_isp_ctx *ctx = api;
	struct t20_crop_window *win = t20_crop_window_of(&ctx->crop, (uint32_t)value >> 16);

	return t20_crop_api_u16(win ? &win->x : NULL, value, direction, result);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b1a4 origin=model_output original=image_crop_yoffset */
int32_t image_crop_yoffset(void *api, int32_t value, char direction, uint32_t *result)
{
	struct t20_isp_ctx *ctx = api;
	struct t20_crop_window *win = t20_crop_window_of(&ctx->crop, (uint32_t)value >> 16);

	return t20_crop_api_u16(win ? &win->y : NULL, value, direction, result);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001cbe8 origin=model_output original=dis_mode */
int32_t dis_mode(void *ctx, int32_t value, char direction, int32_t *result)
{
    uint32_t dir = (uint32_t)(uint8_t)direction;
    int32_t *p = (int32_t *)ctx;
    int32_t mode;

    *result = 0;

    if (dir == 0) {
        if (value == 0xc) {
            ((void **)(uintptr_t)p)[0x2d6c / 4] = 1;
            ((void **)(uintptr_t)p)[0x2d70 / 4] = 1;
            return 0;
        }
        if (value == 0xd) {
            ((void **)(uintptr_t)p)[0x2d6c / 4] = 0;
            ((void **)(uintptr_t)p)[0x2d70 / 4] = 1;
            return 0;
        }
        *result = 1;
    } else {
        if (dir == 1) {
            mode = 0xc;
            if (p[0x2d6c / 4] < 1)
                mode = 0xd;
            *result = mode;
            return 0;
        }
        *result = 1;
    }

    return 5;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ddf0 origin=model_output original=orientation_hflip */
int32_t orientation_hflip(void *ctx, int32_t value, char direction, int32_t *result)
{
    uint32_t dir = (uint32_t)(uint8_t)direction;
    int32_t val;
    int32_t roi_val;
    struct t20_isp_ctx *c = ctx;
    struct t20_fw_outer *fw;

    *result = 0;

    if (dir != 0) {
        if (dir != 1)
            return 1;

        val = 0xc;
        fw = c->fw;
        if (fw->hflip == 0)
            val = 0xd;
        *result = val;
        return 0;
    }

    if (value == 0xc) {
        fw = c->fw;
        fw->hflip = 1;
    } else {
        if (value != 0xd) {
            *result = 1;
            return 5;
        }
        fw = c->fw;
        fw->hflip = 0;
    }

    fw = c->fw;
    fw->flip_pending = 1;
    val = APICAL_READ_32(0x2cc) & 0xf;
    fw->saved_2cc = val;
    APICAL_WRITE_32(0x2cc, APICAL_READ_32(0x2cc) | 0xf);

    roi_val = t20_ae_roi(c);
    ae_roi_part_1(ctx, roi_val, &roi_val);

    roi_val = t20_awb_roi(c);
    awb_roi_part_2(ctx, roi_val, &roi_val);

    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001df28 origin=model_output original=orientation_vflip */
int32_t orientation_vflip(void *api, int32_t value, char direction, int32_t *result_out)
{
    struct t20_isp_ctx *ctx = api;
    uint32_t mode = (uint8_t)direction;
    int32_t ret;
    int32_t val;
    uint32_t width;
    int32_t mode_reg;
    int32_t abs_val;
    int32_t vflip;
    int32_t last_off;
    int32_t last_tmp;

    *result_out = 0;

    if (mode != 0) {
        if (mode != 1) {
            return 1;
        }
        val = 0xc;
        if (ctx->fw->vflip == 0)
            val = 0xd;
        *result_out = val;
        return 0;
    }

    if (value == 0xc) {
        ctx->fw->vflip = 1;
    } else {
        if (value != 0xd) {
            *result_out = 1;
            return 5;
        }
        ctx->fw->vflip = 0;
    }

    width = APICAL_READ_32(0xb04) >> 16;
    mode_reg = APICAL_READ_32(0xb1c) & 7;
    val = APICAL_READ_32(0xb20);
    abs_val = (val ^ (val >> 31)) - (val >> 31);
    vflip = ctx->fw->vflip;

    if (vflip != 0) {
        if (mode_reg == 1) {
            APICAL_WRITE_32(0xb0c, abs_val * ((width << 1) - 1));
            last_off = width - 1;
        } else {
            last_off = width - 1;
            if (mode_reg != 0) {
                if (mode_reg != 2) {
                    if (mode_reg == 3) {
                        last_tmp = width << 2;
                    } else {
                        APICAL_WRITE_32(0xb18, abs_val * (width * 5 - 1));
                        last_tmp = width << 2;
                    }
                    APICAL_WRITE_32(0xb14, abs_val * (last_tmp - 1));
                }
                APICAL_WRITE_32(0xb10, abs_val * (width * 3 - 1));
                APICAL_WRITE_32(0xb0c, abs_val * ((width << 1) - 1));
                last_off = width - 1;
            }
        }
        APICAL_WRITE_32(0xb08, abs_val * last_off);
        ret = -abs_val;
    } else {
        if (mode_reg == 1) {
            APICAL_WRITE_32(0xb0c, abs_val * width);
        } else if (mode_reg != 0) {
            last_off = width << 1;
            if (mode_reg != 2) {
                if (mode_reg != 3) {
                    APICAL_WRITE_32(0xb18, (width << 2) * abs_val);
                }
                APICAL_WRITE_32(0xb14, width * 3 * abs_val);
                last_off = width << 1;
            }
            APICAL_WRITE_32(0xb10, last_off * abs_val);
            APICAL_WRITE_32(0xb0c, abs_val * width);
        }
        APICAL_WRITE_32(0xb08, 0);
        ret = abs_val;
    }

    APICAL_WRITE_32(0xb20, ret);
    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e2e0 origin=one_off_repair original=apical_api_read_buffer */
uint32_t apical_api_read_buffer(void *dest)
{
	uint8_t *dst = dest;
	uint32_t size = (uint32_t)apical_api_buffer_data_size;
	uint32_t i;

	if (dst) {
		for (i = 0; i < size; i++)
			dst[i] = apical_api_buffer[i];
	}

	return size;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e490 origin=model_output original=buffer_data_type */
int32_t buffer_data_type(int32_t unused_ctx, int32_t value, char direction, uint32_t *result)
{
	uint32_t v;
	uint16_t *d;

	v = GET_API2FRM_IDX();
	*result = 0;

	if ((uint32_t)direction != 1)
		return 1;

	if ((uint32_t)value >= 0x8c) {
		*result = (uint32_t)direction;
		return 5;
	}

	d = ((uint16_t *)GET_API2FRM_IDX())[value];
	*result = get_calibration_description(d);
	return 0;
}

/* register offsets inside the block of one pipe (FR 0x4c0, DS1 0x600, DS2 0x700) */
enum {
	T20_CROP_REG_ENABLE = 0x00,
	T20_CROP_REG_X = 0x04,
	T20_CROP_REG_Y = 0x08,
	T20_CROP_REG_WIDTH = 0x0c,
	T20_CROP_REG_HEIGHT = 0x10,
	T20_SCALER_REG_IN_WIDTH = 0x48,
	T20_SCALER_REG_IN_HEIGHT = 0x4c,
	T20_SCALER_REG_OUT_WIDTH = 0x50,
	T20_SCALER_REG_OUT_HEIGHT = 0x54,
	T20_SCALER_REG_H_RATIO = 0x58,
	T20_SCALER_REG_H_FILTER = 0x5c,
	T20_SCALER_REG_V_RATIO = 0x60,
	T20_SCALER_REG_V_FILTER = 0x64,
};

/*
 * Crop stage of one output pipe (register block at reg: enable, x, y,
 * width, height).  An enabled window is first clamped to the incoming
 * image; width/height then carry the size that leaves the stage.
 */
static void t20_crop_program(uint32_t reg, uint8_t enable, struct t20_crop_window *win,
			     uint16_t *width, uint16_t *height)
{
	if (enable) {
		if (win->x >= *width)
			win->x = *width - 1;
		if (win->y >= *height)
			win->y = *height - 1;
		if (*width < win->x + win->width)
			win->width = *width - win->x;
		if (*height < win->y + win->height)
			win->height = *height - win->y;

		APICAL_WRITE_32(reg + T20_CROP_REG_X, (APICAL_READ_32(reg + T20_CROP_REG_X) & 0xffff0000) | win->x);
		APICAL_WRITE_32(reg + T20_CROP_REG_Y, (APICAL_READ_32(reg + T20_CROP_REG_Y) & 0xffff0000) | win->y);
		APICAL_WRITE_32(reg + T20_CROP_REG_WIDTH, (APICAL_READ_32(reg + T20_CROP_REG_WIDTH) & 0xffff0000) | win->width);
		APICAL_WRITE_32(reg + T20_CROP_REG_HEIGHT, (APICAL_READ_32(reg + T20_CROP_REG_HEIGHT) & 0xffff0000) | win->height);
		*width = win->width;
		*height = win->height;
	}

	APICAL_WRITE_32(reg + T20_CROP_REG_ENABLE,
			(APICAL_READ_32(reg + T20_CROP_REG_ENABLE) & 0xfffffffe) | (enable & 1));
}

/* input/output step of the scaler, 4.20 fixed point in 24 bits */
static uint32_t t20_scaler_ratio(uint32_t in, uint32_t out)
{
	if (in < 0x1000)
		return ((in << 20) / out) & 0xffffff;
	return (((in << 18) / out) << 2) & 0xffffff;
}

/* filter bank: by the down-scaling factor below 3, else the widest one */
static uint32_t t20_scaler_filter(int32_t in, int32_t out)
{
	if (in < out * 3)
		return ((in << 1) / out - 2) & 0xf;
	return 3;
}

/*
 * Down-scaler of a DS pipe (register block at reg: sizes at +0x48,
 * ratios and filters at +0x58).  It never scales up: the target size is
 * limited to the incoming size first.
 */
static void t20_scaler_program(uint32_t reg, struct t20_crop_ds *ds,
			       uint16_t *width, uint16_t *height)
{
	uint16_t in_width = *width;
	uint16_t in_height = *height;

	if (!ds->scaler_enable)
		return;

	if (in_width < ds->scaled_width)
		ds->scaled_width = in_width;
	if (in_height < ds->scaled_height)
		ds->scaled_height = in_height;

	APICAL_WRITE_32(reg + T20_SCALER_REG_IN_WIDTH, (APICAL_READ_32(reg + T20_SCALER_REG_IN_WIDTH) & 0xfffff000) | (in_width & 0xfff));
	APICAL_WRITE_32(reg + T20_SCALER_REG_IN_HEIGHT, (APICAL_READ_32(reg + T20_SCALER_REG_IN_HEIGHT) & 0xfffff000) | (in_height & 0xfff));
	APICAL_WRITE_32(reg + T20_SCALER_REG_OUT_WIDTH, (APICAL_READ_32(reg + T20_SCALER_REG_OUT_WIDTH) & 0xfffff800) | (ds->scaled_width & 0x7ff));
	APICAL_WRITE_32(reg + T20_SCALER_REG_OUT_HEIGHT, (APICAL_READ_32(reg + T20_SCALER_REG_OUT_HEIGHT) & 0xfffff000) | (ds->scaled_height & 0xfff));

	if (ds->scaled_width && ds->scaled_height) {
		APICAL_WRITE_32(reg + T20_SCALER_REG_H_RATIO, (APICAL_READ_32(reg + T20_SCALER_REG_H_RATIO) & 0xff000000) |
				t20_scaler_ratio(in_width, ds->scaled_width));
		APICAL_WRITE_32(reg + T20_SCALER_REG_V_RATIO, (APICAL_READ_32(reg + T20_SCALER_REG_V_RATIO) & 0xff000000) |
				t20_scaler_ratio(in_height, ds->scaled_height));
		APICAL_WRITE_32(reg + T20_SCALER_REG_H_FILTER, (APICAL_READ_32(reg + T20_SCALER_REG_H_FILTER) & 0xfffffff0) |
				t20_scaler_filter(in_width, ds->scaled_width));
		APICAL_WRITE_32(reg + T20_SCALER_REG_V_FILTER, (APICAL_READ_32(reg + T20_SCALER_REG_V_FILTER) & 0xfffffff0) |
				t20_scaler_filter(in_height, ds->scaled_height));
	}
	*width = ds->scaled_width;
	*height = ds->scaled_height;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000022250 origin=model_output original=_update_ds */
/* OEM 0x21a80: first down-scaler pipe (registers 0x600..0x664) */
void _update_ds(struct t20_fsm_crop *fsm)
{
	struct t20_isp_ctx *ctx = fsm->hdr.isp;
	uint16_t width = t20_sensor_ctrl(ctx)->param.active.width;
	uint16_t height = t20_sensor_ctrl(ctx)->param.active.height;

	t20_crop_program(0x600, fsm->ds1.crop_enable, &fsm->ds1.crop, &width, &height);
	t20_scaler_program(0x600, &fsm->ds1, &width, &height);
	fsm->ds1.out_width = width;
	fsm->ds1.out_height = height;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000226b8 origin=model_output original=_update_ds2 */
/* second down-scaler pipe (registers 0x700..0x764); top register 0x44 bit 2 bypasses its scaler */
void _update_ds2(struct t20_fsm_crop *fsm)
{
	struct t20_isp_ctx *ctx = fsm->hdr.isp;
	uint16_t width = t20_sensor_ctrl(ctx)->param.active.width;
	uint16_t height = t20_sensor_ctrl(ctx)->param.active.height;

	t20_crop_program(0x700, fsm->ds2.crop_enable, &fsm->ds2.crop, &width, &height);
	t20_scaler_program(0x700, &fsm->ds2, &width, &height);
	APICAL_WRITE_32(0x44, (APICAL_READ_32(0x44) & 0xfffffffb) |
			((fsm->ds2.scaler_enable ? 0 : 1) << 2));
	fsm->ds2.out_width = width;
	fsm->ds2.out_height = height;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000022b50 origin=model_output original=_update_fr */
/* full-resolution pipe: crop only (registers 0x4c0..0x4d0) */
void _update_fr(struct t20_fsm_crop *fsm)
{
	struct t20_isp_ctx *ctx = fsm->hdr.isp;
	uint16_t width = t20_sensor_ctrl(ctx)->param.active.width;
	uint16_t height = t20_sensor_ctrl(ctx)->param.active.height;

	t20_crop_program(0x4c0, fsm->fr.crop_enable, &fsm->fr.crop, &width, &height);
	fsm->fr.out_width = width;
	fsm->fr.out_height = height;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000022cdc origin=model_output original=crop_fsm_process_interrupt */
int32_t crop_fsm_process_interrupt(int32_t *fsm_ptr, char irq)
{
	struct t20_fsm_crop *fsm = (struct t20_fsm_crop *)fsm_ptr;
	int32_t result = 2;

	if (fsm->hdr.state == 2) {
		result = 5;
		if ((irq & 0xff) == 5) {
			_update_fr(fsm);
			_update_ds(fsm);
			_update_ds2(fsm);
			return apical_isp_raise_event(fsm->hdr.isp, 7);
		}
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000022d68 origin=model_output original=crop_resolution_changed */
int32_t crop_resolution_changed(int32_t *crop)
{
	struct t20_fsm_crop *fsm = (struct t20_fsm_crop *)crop;

	_update_ds(fsm);
	_update_ds2(fsm);
	_update_fr(fsm);
	return apical_isp_raise_event(fsm->hdr.isp, 7);
}

/*
 * Load the horizontal/vertical filter tables of one scaler (256 words
 * each) and read them back; the reload bit of the scaler's control
 * register is pulsed before and after.
 */
static void t20_scaler_load_filters(uint32_t ctrl_reg, uint32_t h_lut, uint32_t v_lut)
{
	uint32_t i;

	APICAL_WRITE_32(ctrl_reg, APICAL_READ_32(ctrl_reg) | 1);
	APICAL_WRITE_32(ctrl_reg, APICAL_READ_32(ctrl_reg) & 0xfffffffe);

	for (i = 0; i != 0x100; i++)
		APICAL_WRITE_32(h_lut + (i << 2), ((uint32_t *)h_filter)[i]);
	for (i = 0; i != 0x100; i++)
		APICAL_WRITE_32(v_lut + (i << 2), ((uint32_t *)v_filter)[i]);
	for (i = 0; i != 0x100; i++)
		APICAL_READ_32(h_lut + (i << 2));
	for (i = 0; i != 0x100; i++)
		APICAL_READ_32(v_lut + (i << 2));

	APICAL_WRITE_32(ctrl_reg, APICAL_READ_32(ctrl_reg) | 1);
	APICAL_WRITE_32(ctrl_reg, APICAL_READ_32(ctrl_reg) & 0xfffffffe);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000022dd0 origin=model_output original=crop_initialize */
int32_t crop_initialize(int32_t *crop)
{
	struct t20_fsm_crop *fsm = (struct t20_fsm_crop *)crop;
	struct t20_isp_ctx *ctx = fsm->hdr.isp;
	uint16_t sensor_height = t20_sensor_ctrl(ctx)->param.active.height;

	fsm->irq_mask = 0x20;

	APICAL_WRITE_32(0x40, APICAL_READ_32(0x40) & 0xfdffffff);
	t20_scaler_load_filters(0x668, 0x14000, 0x16000);
	APICAL_WRITE_32(0x44, APICAL_READ_32(0x44) & 0xfffffffb);
	t20_scaler_load_filters(0x768, 0x18000, 0x1a000);

	/* crop windows off and "as large as possible" (clamped on first use) */
	fsm->fr.crop.width = 0xffff;
	fsm->fr.crop.height = 0xffff;
	fsm->ds1.crop.width = 0xffff;
	fsm->ds1.crop.height = 0xffff;
	fsm->fr.crop_enable = 0;
	fsm->ds1.crop_enable = 0;

	/* DS1 scales down to 1920x1080, DS2 to 1280x720, when the sensor is larger */
	fsm->ds1.scaled_width = 1920;
	fsm->ds1.scaled_height = 1080;
	fsm->ds1.scaler_enable = sensor_height > 1080;

	fsm->ds2.crop_enable = 0;
	fsm->ds2.crop.width = 0xffff;
	fsm->ds2.crop.height = 0xffff;
	fsm->ds2.scaled_width = 1280;
	fsm->ds2.scaled_height = 720;
	fsm->ds2.scaler_enable = sensor_height > 720;

	return crop_request_interrupt(crop, fsm->irq_mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028fc0 origin=model_output original=crop_fsm_clear */
/* stock 0x28660 is an empty function */
int32_t crop_fsm_clear(void)
{
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028fc8 origin=model_output original=crop_request_interrupt */
int32_t crop_request_interrupt(int32_t *fsm, int32_t mask)
{
	return t20_fsm_request_interrupt(fsm, mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002904c origin=model_output original=crop_fsm_switch_state */
int32_t crop_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	/* OEM 0x286ec: the new state is stored (bne delay slot) before
	 * entering state 4 runs crop_initialize() */
	if (new_state != fsm->state) {
		fsm->state = new_state;
		if (new_state == 4)
			return crop_initialize(fsm_ptr);
	}
	return 4;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029078 origin=model_output original=crop_fsm_process_state */
int32_t crop_fsm_process_state(int32_t *fsm)
{
	if (t20_hdr(fsm)->state != 4)
		return 4;
	return crop_fsm_switch_state(fsm, 3);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002909c origin=model_output original=crop_fsm_process_event */
int32_t crop_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if (event == 7) {
		if (fsm->state == 2) {
			((void **)fsm_ptr)[1] = (void *)1;
			crop_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event < 8) {
		if (event != 6)
			return 0;
		if (fsm->state == 1) {
			((void **)fsm_ptr)[1] = (void *)2;
			crop_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event == 0xf) {
		if (fsm->state < 3) {
			((void **)fsm_ptr)[1] = (void *)3;
			crop_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else {
		if (event != 0x10)
			return 0;
		if (fsm->state == 3) {
			crop_initialize(fsm_ptr);
			crop_resolution_changed(fsm_ptr);
			if (fsm->state != 2)
				((void **)fsm_ptr)[1] = (void *)2;
			crop_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000292b0 origin=fragment_seed original=dis_fsm_clear */
int32_t dis_fsm_clear(struct t20_fsm_dis *fsm)
{
	fsm->filter_addr = 0;
	fsm->grid_rows = 0;
	fsm->grid_cols = 0;
	fsm->ds1_wbase_curr = 0;
	fsm->busy = 0;
	fsm->busy_count = 0;
	fsm->block_capacity = 256;	/* 256 x 24-byte motion records */

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000292d4 origin=model_output original=dis_request_interrupt */
int32_t dis_request_interrupt(int32_t *fsm, int32_t mask)
{
	return t20_fsm_request_interrupt(fsm, mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029358 origin=model_output original=dis_fsm_switch_state */
void dis_fsm_switch_state(int32_t *fsm, int32_t new_state)
{
	struct t20_fsm_hdr *hdr = t20_hdr(fsm);

	if (hdr->state == new_state)
		return;

	hdr->state = new_state;

	if (new_state == 0)
		dis_initialize(fsm);
	else if (new_state == 4)
		dis_analyze_stats(fsm);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029398 origin=model_output original=dis_fsm_process_state */
void dis_fsm_process_state(int32_t *fsm)
{
	int32_t state = t20_hdr(fsm)->state;

	for (;;) {
		if (state == 0)
			state = 1;
		else if (state != 4)
			return;
		else
			state = 2;

		dis_fsm_switch_state(fsm, state);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029408 origin=model_output original=dis_fsm_process_event */
int32_t dis_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if (event == 0xf) {
		if (fsm->state == 2) {
			((void **)fsm_ptr)[1] = (void *)1;
			dis_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event == 0x10) {
		if (fsm->state == 1) {
			((void **)fsm_ptr)[1] = (void *)2;
			dis_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event == 0xd) {
		if (fsm->state == 2) {
			dis_fsm_switch_state(fsm_ptr, 4);
			dis_fsm_process_state(fsm_ptr);
			return 1;
		}
	}
	return 0;	/* stock 0x28b48 */
}

int32_t dis_initialize(uintptr_t fsm_addr)
{
	int32_t *fsm = (int32_t *)fsm_addr;
	int32_t settings[8];
	int32_t result;
	uint32_t val;

	dis_get_default_settings(settings);
	t20fw_trace("T20FW dis_init open begin fsm=%p settings=%d,%d,%d,%d,%d,%d,%d,%d\n",
		fsm, settings[0], settings[1], settings[2], settings[3],
		settings[4], settings[5], settings[6], settings[7]);
	result = dis_open((void **)((uint8_t *)fsm + 0x10),
		settings[0], settings[1], settings[2], settings[3],
		settings[4], settings[5], settings[6], settings[7], 1);
	t20fw_trace("T20FW dis_init open done result=%d ctx=%p\n",
		result, *(void **)((uint8_t *)fsm + 0x10));
	if (result != 0)
		return result;

	val = APICAL_READ_32(0x20170);
	APICAL_WRITE_32(0x20170, (val & 0xfffeffff) | 0x10000);
	fsm[3] = 0x60;
	t20fw_trace("T20FW dis_init request begin\n");
	result = dis_request_interrupt(fsm, 0x60);
	t20fw_trace("T20FW dis_init request done result=%d\n", result);
	((struct t20_fsm_dis *)fsm)->enabled = 0;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000303e8 origin=model_output original=dis_update_stats */
int32_t dis_update_stats(struct t20_fsm_dis *dis)
{
	/* 0x908: MVE zone cols in bits 0..4, zone rows in bits 8..12.  The
	 * vendor reads the register twice; keep both reads. */
	int32_t cols_reg = APICAL_READ_32(0x908);
	int32_t rows_reg = APICAL_READ_32(0x908);
	int32_t zone_count;
	/* Stats bank: one two-word record per zone at 0x95c0, 8 bytes per
	 * zone; each word carries two signed bytes / two halfwords. */
	int32_t *stats_index = 0;
	const int32_t *stats = (const int32_t *)0x95c0;

	if (dis->busy != 0) {
		int32_t result = (int32_t)dis->busy_count + 1;

		dis->busy_count = (uint32_t)result;
		return result;
	}

	zone_count = (cols_reg & 0x1f) * ((rows_reg & 0x1f00) >> 8);
	dis->busy = 1;

	if ((int32_t)dis->block_capacity < zone_count) {
		dis->busy = 0;
		return (int32_t)apical_isp_raise_event(dis->hdr.isp, 0xd);
	}

	/* One 24-byte motion record per zone, stored behind the DIS header. */
	struct t20_motion_block *block =
		(struct t20_motion_block *)dis->motion_blocks;

	for (; (uintptr_t)stats_index < (uintptr_t)zone_count * 2;
	     stats += 2) {
		int32_t raw_a = APICAL_READ_32((int32_t)(uintptr_t)stats);
		int32_t raw_b = APICAL_READ_32((int32_t)(uintptr_t)(stats + 1));

		block->f_00 = (int8_t)raw_a;
		block->f_04 = (int8_t)(raw_a >> 0x10);
		block->base = raw_b & 0xffff;
		block->f_0c = raw_b >> 0x10;
		block->value = raw_b >> 0x10;
		block->valid = 1;
		block++;
		stats_index = (int32_t *)((uintptr_t)stats_index + 2);
	}

	dis->busy = 0;
	return (int32_t)apical_isp_raise_event(dis->hdr.isp, 0xd);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000030570 origin=model_output original=dis_update_settings */
int32_t dis_update_settings(struct t20_fsm_dis *dis)
{
	if (dis == NULL)
		return 0;

	if (dis->enabled != 1)
		return 0;

	if (dis->filter_addr == 0)
		return 0;

	/* 0x908: MVE zone cols in bits 0..4, zone rows in bits 8..12.  The
	 * vendor reads the register twice; keep both reads. */
	uint32_t grid_reg_a = APICAL_READ_32(0x908);
	uint32_t grid_cols = grid_reg_a & 0x1f;
	uint32_t grid_reg_b = APICAL_READ_32(0x908);
	uint32_t grid_rows = (grid_reg_b & 0x1f00) >> 8;

	if (grid_cols != dis->grid_cols || grid_rows != dis->grid_rows) {
		dis->grid_rows = grid_rows;
		dis->grid_cols = grid_cols;
		struct t20_dis_settings settings;
		dis_get_settings(dis->filter_addr, &settings);
		uint32_t new_reg_a = APICAL_READ_32(0x908);
		uint32_t new_reg_b = APICAL_READ_32(0x908);
		/* dis_get_settings supplied the other words; refresh only the grid. */
		settings.grid_cols = new_reg_a & 0x1f;
		settings.grid_rows = (new_reg_b & 0x1f00) >> 8;
		dis_set_settings(dis->filter_addr, &settings);
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000306a8 origin=model_output original=dis_analyze_stats */
void dis_analyze_stats(void *fsm)
{
    struct t20_fsm_dis *base = (struct t20_fsm_dis *)fsm;
    int enabled, one;
    int out_a[2], out_b[2];	/* dis_analyze writes two words through each pointer (vendor sp+24/sp+16) */

    if (base == 0)
        return;

    one = 1;
    enabled = base->enabled;
    if (enabled != one) {
        if (base->reset_pending != 0) {
            dis_reset((void *)base->filter_addr);
            base->reset_pending = 0;
        }
        return;
    }

    if (base->filter_addr == 0)
        return;

    if (base->busy != 0) {
        base->busy_count += 1;
        return;
    }

    base->busy = enabled;
    out_a[0] = 0;
    out_a[1] = 0;
    out_b[0] = 0;
    out_b[1] = 0;
    dis_update_settings(base);

    if (dis_analyze((void *)base->filter_addr, base->motion_blocks, out_a, out_b) == 0) {
        base->out_x = out_a[0];
        base->out_y = out_a[1];
        base->out_w = out_b[0];
        base->out_h = out_b[1];
        base->ds1_wbase_curr_copy = base->ds1_wbase_curr;
        /* OEM 0x2ff80: sh at stab+56/+58 (global_dis_x/y); the recovery
         * scaled the byte offsets by 4 and wrote both halves to stab+14 */
        stab.global_dis_x = (unsigned short)out_a[0];
        stab.global_dis_y = (unsigned short)out_a[1];
    }

    base->busy = 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000307a4 origin=model_output original=dis_fsm_process_interrupt */
int32_t dis_fsm_process_interrupt(int32_t *fsm_ptr, char irq)
{
	struct t20_fsm_dis *fsm = (struct t20_fsm_dis *)fsm_ptr;

	if ((irq & 0xff) != 6)
		return 6;

	fsm->ds1_wbase_curr = APICAL_READ_32(0xc28);
	return dis_update_stats(fsm);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000030800 origin=model_output original=dis_get_default_settings */
int32_t dis_get_default_settings(int32_t *settings_ptr)
{
	struct t20_dis_settings *settings = (struct t20_dis_settings *)settings_ptr;

	if (settings == 0)
		return -1;

	settings->grid_cols = 0x10;
	settings->grid_rows = 0x10;
	settings->word_0c = 0xc8;
	settings->word_10 = 0x8c;
	settings->word_14 = 5;
	settings->word_1c = 5;
	settings->enable = 0;
	settings->word_18 = 2;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000030848 origin=model_output original=dis_reset */
int32_t dis_reset(void *filter)
{
	int32_t result;

	if (filter == 0)
		return -1;

	result = iir_filter_reset(filter);

	if (result != 0)
		return -1;

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000030880 origin=model_output original=dis_set_settings */
int32_t dis_set_settings(int32_t dis, struct t20_dis_settings *settings)
{
	if (dis == 0 || settings == NULL)
		return -1;

	memcpy((void *)(dis + 4), settings, sizeof(*settings));
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000308c4 origin=model_output original=dis_get_settings */
int32_t dis_get_settings(int32_t dis, struct t20_dis_settings *settings)
{
	if (dis == 0 || settings == NULL)
		return -1;

	memcpy(settings, (const void *)(dis + 4), sizeof(*settings));
	return 0;
}

/*
 * Private tail of the DIS context.  struct t20_dis_ctx in the header only
 * models 0x00..0x24; these offsets are fixed by dis_open and the
 * get_gmv_gauss_* helpers.  0xdc/0xf4/0xf8 are IEEE-754 coefficients
 * (0.1f and 0.45f); the IIR limits at 0xe0/0xe4 come from t20_iir_filter.
 */
enum {
	DIS_IIR_SMOOTHING_0_1F = 0x3dcccccd,
	DIS_IIR_COEFFICIENT_0_45F = 0x3ee66666,
	DIS_IIR_LIMIT_LO = 20,
	DIS_IIR_LIMIT_HI = 40,
};

struct t20_dis_ctx_tail {
	union {
		struct t20_iir_filter filter;	/* 0x00: clear[] + limits at 0xe0/0xe4 */
		struct {
			uint8_t pad_000[0xdc];
			uint32_t iir_smoothing;	/* 0xdc: 0.1f */
		};
	};
	uint32_t iir_coefficient_x;	/* 0xf4: 0.45f */
	uint32_t iir_coefficient_y;	/* 0xf8: 0.45f */
	union {
		void *words[3];		/* 0xfc: table, count, size */
		struct {
			void *table;	/* 0xfc */
			uint32_t count;	/* 0x100 */
			uint32_t size;	/* 0x104 */
		};
	} gmv_lut;
	uint32_t alloc_mode;		/* 0x108: 1 = dis_global_static */
};
_Static_assert(__builtin_offsetof(struct t20_dis_ctx_tail, filter) == 0x00,
	       "t20_dis_ctx_tail.filter");
_Static_assert(__builtin_offsetof(struct t20_dis_ctx_tail, iir_smoothing) == 0xdc,
	       "t20_dis_ctx_tail.iir_smoothing");
_Static_assert(__builtin_offsetof(struct t20_dis_ctx_tail, iir_coefficient_x) == 0xf4,
	       "t20_dis_ctx_tail.iir_coefficient_x");
_Static_assert(__builtin_offsetof(struct t20_dis_ctx_tail, iir_coefficient_y) == 0xf8,
	       "t20_dis_ctx_tail.iir_coefficient_y");
_Static_assert(__builtin_offsetof(struct t20_dis_ctx_tail, gmv_lut) == 0xfc,
	       "t20_dis_ctx_tail.gmv_lut");
_Static_assert(__builtin_offsetof(struct t20_dis_ctx_tail, alloc_mode) == 0x108,
	       "t20_dis_ctx_tail.alloc_mode");

/* WHOLE_DRIVER_CANDIDATE fn_0000000000030924 origin=model_output original=dis_open */
int32_t dis_open(void **ctx_out, int32_t setting0, int32_t setting1,
		 int32_t setting2, int32_t setting3, int32_t setting4,
		 int32_t setting5, int32_t setting6, int32_t setting7,
		 int32_t use_global)
{
	uint8_t *ctx;
	struct t20_dis_ctx *dis;
	struct t20_dis_ctx_tail *tail;
	int32_t open_settings[8] = {
		setting0, setting1, setting2, setting3,
		setting4, setting5, setting6, setting7,
	};

	if (ctx_out == 0)
		return -1;

	ctx = use_global == 1 ? dis_global_static : NULL;
	dis = (struct t20_dis_ctx *)ctx;
	tail = (struct t20_dis_ctx_tail *)ctx;
	memset(ctx, 0, sizeof(dis_global_static));
	tail->alloc_mode = use_global;
	*ctx_out = ctx;
	dis_get_default_settings((int32_t *)&dis->settings);
	memcpy(&dis->settings, open_settings, sizeof(open_settings));
	tail->iir_coefficient_x = DIS_IIR_COEFFICIENT_0_45F;
	tail->iir_coefficient_y = DIS_IIR_COEFFICIENT_0_45F;
	tail->iir_smoothing = DIS_IIR_SMOOTHING_0_1F;
	tail->filter.limit_lo = DIS_IIR_LIMIT_LO;
	tail->filter.limit_hi = DIS_IIR_LIMIT_HI;
	dis->method = (void *)get_gmv_gauss_method_fast_v2;
	if (setting0 != 0)
		return 0;
	return get_gmv_gauss_init(tail->gmv_lut.words, setting6);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000030a68 origin=model_output original=dis_clip_gmv_vector */
int32_t dis_clip_gmv_vector(void *ctx, int32_t *gmv)
{
	int32_t result = -1;

	if (ctx != 0) {
		struct t20_dis_ctx *dis = ctx;
		int32_t lim_x = dis->settings.word_0c;
		int32_t lim_y = dis->settings.word_10;
		int32_t neg_x = -lim_x;
		int32_t neg_y = -lim_y;

		if (*gmv < neg_x)
			*gmv = neg_x;
		if (lim_x < *gmv)
			*gmv = lim_x;

		if (gmv[1] < neg_y)
			((void **)gmv)[1] = neg_y;
		if (lim_y < gmv[1])
			((void **)gmv)[1] = lim_y;

		result = 0;
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000030acc origin=model_output original=dis_analyze */
int32_t dis_analyze(void *ctx, void *blocks, int32_t *filtered_out, int32_t *raw_out)
{
	/* Vendor 0x302fc: raw and filtered vectors are two-word stack
	 * arrays (sp+32 / sp+24); the method and iir_filter_v2 /
	 * dis_clip_gmv_vector write both words. Separate scalars let the
	 * method's second word miss raw_y (y written 0 to 0x904). */
	struct t20_dis_ctx *dis = ctx;
	int32_t raw[2] = { 0, 0 };
	int32_t filtered[2] = { 0, 0 };
	int32_t cols, rows;
	int32_t ret;

	if (ctx == 0)
		return -1;
	cols = dis->settings.grid_cols;
	rows = dis->settings.grid_rows;
	if (validate_motion_vectors(ctx, blocks, cols, rows) != 0)
		return -1;
	if (dis->method(ctx, blocks, cols, rows, raw) != 0)
		return -1;

	ret = iir_filter_v2((int32_t)(uintptr_t)ctx, raw[0], raw[1], filtered);
	dis_clip_gmv_vector(ctx, filtered);
	filtered_out[0] = filtered[0];
	filtered_out[1] = filtered[1];
	raw_out[0] = raw[0];
	raw_out[1] = raw[1];
	return ret;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000030bd8 origin=model_output original=dis_update_bg_map */
int32_t dis_update_bg_map(void *dis, int32_t entries, int32_t *center)
{
    int32_t *base = (int32_t *)dis;
    int32_t count = base[2] * base[3];

    if (count >= 257)
        count = 256;

    memset(base + 67, 0xff, 32);

    int32_t x_lo_s = 0;
    int32_t x_hi_s = 0;
    int32_t y_lo_s = 0;
    int32_t y_hi_s = 0;

    if (center != NULL) {
        int32_t x = center[0];
        int32_t y = center[1];

        int32_t abs_x = (x >> 31) ^ x;
        abs_x -= (x >> 31);
        abs_x <<= 6;

        int32_t abs_y = (y >> 31) ^ y;
        abs_y -= (y >> 31);
        abs_y <<= 6;

        int32_t x_lo = (x << 8) - abs_x;
        int32_t x_hi = (x << 8) + abs_x;
        int32_t y_lo = (y << 8) - abs_y;
        int32_t y_hi = (y << 8) + abs_y;

        if (x_lo < 0)
            x_lo += 255;
        if (x_hi < 0)
            x_hi += 255;
        if (y_lo < 0)
            y_lo += 255;
        if (y_hi < 0)
            y_hi += 255;

        x_lo_s = x_lo >> 8;
        x_hi_s = x_hi >> 8;
        y_lo_s = y_lo >> 8;
        y_hi_s = y_hi >> 8;
    }

    int32_t remaining = count;
    int32_t *i = 0;

    while (i < count) {
        int32_t *entry = (int32_t *)((uintptr_t)entries + (uintptr_t)i * 24);
        int32_t ex = entry[0];
        int32_t ey = entry[1];
        int32_t idx;

        if (ex < x_lo_s) {
            idx = ((uintptr_t)i >> 5) + 66;
        } else if (x_hi_s < ex) {
            idx = ((uintptr_t)i >> 5) + 66;
        } else if (ey < y_lo_s) {
            idx = ((uintptr_t)i >> 5) + 66;
        } else if (y_hi_s >= ey) {
            i = (void *)(uintptr_t)((uintptr_t)i + (1));
            continue;
        } else {
            idx = ((uintptr_t)i >> 5) + 66;
        }

        int32_t *slot = (void *)((uintptr_t)base + idx);
        slot[1] &= ~(1 << ((uintptr_t)i & 31));
        remaining -= 1;
        i = (void *)(uintptr_t)((uintptr_t)i + (1));
    }

    return remaining;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000030dfc origin=model_output original=validate_complexity_test */
int32_t validate_complexity_test(void *block, int32_t threshold)
{
	struct t20_motion_block *motion = block;
	int32_t value = motion->value;
	int32_t base = motion->base;
	int32_t diff = value - base;
	int32_t scaled = diff * 100;
	int32_t denominator = value + 1;
	int32_t quotient;

	if (denominator == 0)
		return 0;

	quotient = scaled / denominator;

	return threshold < quotient;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000030e7c origin=model_output original=validate_motion_vectors */
int32_t validate_motion_vectors(int32_t ctx, void *blocks, int32_t cols, int32_t rows)
{
    /* each block is a 24-byte motion record (struct t20_motion_block); .valid is the validity flag */
    if (ctx == 0 || blocks == 0)
        return -1;

    struct t20_motion_block *row_ptr = (struct t20_motion_block *)blocks;
    int32_t row_count = rows;
    int32_t col_count = cols;
    int32_t row_stride = col_count * 24;
    int32_t row_idx = 0;

    while (row_idx < row_count) {
        struct t20_motion_block *cur = row_ptr;
        int32_t col_idx = 0;

        while (col_idx < col_count) {
            int32_t val = cur->value;
            int32_t base = cur->base;
            int32_t diff = val - base;

            if (diff >= 11) {
                if (validate_complexity_test((int32_t *)cur, 0x4b) != 0)
                    cur->valid = 1;
                else
                    cur->valid = 0;
            } else {
                cur->valid = 0;
            }

            cur++;	/* vendor: 24-byte block record */
            col_idx++;
        }

        row_ptr = (struct t20_motion_block *)((char *)row_ptr + row_stride);
        row_idx++;
    }

    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000030f80 origin=fragment_seed original=get_exp */
int32_t get_exp(uint32_t index, uintptr_t lut_addr)
{
	/* vendor 0x307b0 (tx-isp-t10.ko, same in tx-isp-t20.ko): entries pointer at +0, count at +4;
	 * index < count (unsigned) -> entries[index], else 0 (openimp #631; ours returned 0 always). */
	const uint32_t *lut = (const uint32_t *)lut_addr;

	if (!(index < lut[1]))
		return 0;
	return ((const int32_t *)(uintptr_t)lut[0])[index];
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000030fa8 origin=model_output original=get_gmv_gauss_init */
int32_t get_gmv_gauss_init(void **gauss, int32_t size)
{
    void *lut;

    if (gauss == NULL)
        return -1;

    if (size == 4) {
        lut = (void *)exp_lut_4fx;
        ((void **)gauss)[0] = lut;
        ((void **)gauss)[2] = size;
        ((void **)gauss)[1] = 16;
        return 0;
    }

    if (size < 5) {
        if (size != 2)
            return -1;
        lut = (void *)exp_lut_2fx;
        ((void **)gauss)[0] = lut;
        ((void **)gauss)[2] = size;
        ((void **)gauss)[1] = 16;
        return 0;
    }

    if (size == 8) {
        lut = (void *)exp_lut_8fx;
        ((void **)gauss)[0] = lut;
        ((void **)gauss)[2] = size;
        ((void **)gauss)[1] = 16;
        return 0;
    }

    if (size != 16)
        return -1;

    lut = (void *)exp_lut_16fx;
    ((void **)gauss)[0] = lut;
    ((void **)gauss)[2] = size;
    ((void **)gauss)[1] = size;
    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000311b0 origin=model_output original=get_gmv_gauss_method_fast_v2 */
int32_t get_gmv_gauss_method_fast_v2(void *ctx, int32_t *blocks, int32_t cols, int32_t rows, int32_t *gmv_out)
{
	/* Vendor 0x309e0: cols/rows/threshold/LUT come from the context
	 * (words 2, 3, 64, 63), the result is the 5th argument; the cols/rows
	 * arguments are not used. Sums and distances compare unsigned. */
	int32_t *base = (int32_t *)ctx;
	int32_t count = base[2] * base[3];
	uint32_t best_sum = 0;
	uint32_t total_sum = 0;
	int32_t best_idx = -1;
	int32_t i;

	(void)cols;
	(void)rows;
	if (count >= 257)
		count = 256;

	for (i = 0; i < count; i++) {
		int32_t *row = (int32_t *)((uintptr_t)blocks + (uintptr_t)i * 24);
		int32_t x0 = row[0];
		int32_t y0 = row[1];
		uint32_t inner_sum = 0;
		uint32_t self_dist;
		int32_t j;

		for (j = 0; j < count; j++) {
			int32_t *other;
			uint32_t dx, dy, dist;

			if (j == i)
				continue;
			other = (int32_t *)((uintptr_t)blocks + (uintptr_t)j * 24);
			dy = (uint32_t)other[1] - (uint32_t)y0;
			dx = (uint32_t)other[0] - (uint32_t)x0;
			dist = dy * dy + dx * dx;
			if (dist < (uint32_t)base[64])
				inner_sum += ((uint32_t *)(uintptr_t)base[63])[dist];
		}

		if (best_sum < inner_sum || best_idx < 0) {
			best_sum = inner_sum;
			best_idx = i;
		}

		self_dist = (uint32_t)y0 * (uint32_t)y0 + (uint32_t)x0 * (uint32_t)x0;
		if (self_dist < (uint32_t)base[64])
			total_sum += ((uint32_t *)(uintptr_t)base[63])[self_dist];
	}

	if (best_sum < (total_sum * 3) >> 1) {
		gmv_out[1] = 0;
		gmv_out[0] = 0;
	} else {
		int32_t *best_row = (int32_t *)((uintptr_t)blocks + (uintptr_t)best_idx * 24);

		gmv_out[0] = best_row[0];
		gmv_out[1] = best_row[1];
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000031520 origin=model_output original=iir_filter_reset */
int32_t iir_filter_reset(void *filter_ptr)
{
	struct t20_iir_filter *filter = filter_ptr;

	if (filter == 0)
		return -1;

	memset(filter->clear, 0, 0xcc);
	filter->limit_lo = 0x14;
	filter->limit_hi = 0x28;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000003157c origin=model_output original=iir_filter_v2 */
int32_t iir_filter_v2(int32_t ctx, int32_t gmv_x, int32_t gmv_y, int32_t *out)
{
    int32_t acc_x = gmv_x + iir_filter_v2_state[5];
    int32_t acc_y = gmv_y + iir_filter_v2_state[6];
    int32_t lp_x, lp_y, avg_x, avg_y;
    int32_t reg_x, reg_y;

    ((void **)iir_filter_v2_state)[5] = acc_x;
    ((void **)iir_filter_v2_state)[6] = acc_y;

    lp_x = 7 * iir_filter_v2_state[0];
    if (lp_x >= 0)
        lp_x = lp_x;
    else
        lp_x = lp_x + 7;
    lp_x = (lp_x >> 3) + acc_x;
    ((void **)iir_filter_v2_state)[0] = lp_x;

    lp_y = 7 * iir_filter_v2_state[1];
    if (lp_y < 0)
        lp_y = lp_y + 7;
    lp_y = (lp_y >> 3) + acc_y;
    ((void **)iir_filter_v2_state)[1] = lp_y;

    avg_x = iir_filter_v2_state[2];
    avg_x = avg_x + lp_x - (((avg_x >> 31) + avg_x) >> 1);
    ((void **)iir_filter_v2_state)[2] = avg_x;

    avg_y = iir_filter_v2_state[3];
    avg_y = avg_y + lp_y - (((avg_y >> 31) + avg_y) >> 1);
    ((void **)iir_filter_v2_state)[3] = avg_y;

    if (avg_x < 0)
        avg_x = avg_x + 15;
    if (avg_y < 0)
        avg_y = avg_y + 15;

    ((void **)out)[1] = acc_y - (avg_y >> 4);
    ((void **)out)[0] = acc_x - (avg_x >> 4);

    reg_x = APICAL_READ_32(2304);
    APICAL_WRITE_32(2304, (reg_x & 0xffff0000) | (gmv_x & 0xffff));
    reg_y = APICAL_READ_32(2308);
    APICAL_WRITE_32(2308, (reg_y & 0xffff0000) | (gmv_y & 0xffff));

    return 0;
}
