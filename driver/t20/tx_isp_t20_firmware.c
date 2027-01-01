/* Apical firmware of the T10 / T20: the rest of the Apical firmware */
#include "tx_isp_t20_int.h"

int32_t system_set_interrupt_handler(int32_t arg1, int32_t arg2, int32_t arg3);
int32_t system_init_interrupt(void);
int32_t init_isp_set(int32_t arg1);
int32_t preview_set_supported(void);
int32_t _GET_SIZE(int32_t arg1);
uint32_t apical_custom_initialization(void);
int32_t apical_custom_sequence(void);
void init_sensor_interface(void);
int32_t reset_sensor_interface(void);
int32_t load_sensor_interface(void);
int32_t* init_semaphore(uintptr_t a0);
int32_t wait_semaphore(uintptr_t a0, uint32_t a1);
int32_t destroy_semaphore(uintptr_t a0);
int32_t sensor_init(int32_t *arg1);
int32_t apical_fw_init(int32_t *arg1);
int32_t apical_fw_process(int32_t *arg1);
int32_t apical_interrupt_frame_end(int32_t *arg1);
uint32_t apical_event_queue_push(int32_t *arg1, char arg2);
uint32_t apical_loop_buffer_read_u8(void *arg1, int32_t arg2);
int32_t apical_loop_buffer_write_u8(int32_t *arg1, int32_t arg2, char arg3);
char * sensor_load_binary_sequence(int32_t *dev, void *base, int32_t idx);
uint32_t apical_api_read_buffer(void *arg1);
int32_t apical_api_calibration(uint32_t a0, uint32_t a1, void *a2, uint32_t a3, int32_t *a4);
int32_t crop_resolution_changed(int32_t *arg1);
int32_t apical_api_init_idx_array(void);
int32_t apical_isp_init(uintptr_t a0);
int32_t apical_isp_process_events(void *arg1, int32_t arg2);
int32_t sensor_fsm_clear(struct t20_fsm_sensor *fsm);
uint32_t sensor_fsm_switch_state(int32_t *arg1, int32_t arg2);
uint32_t sensor_fsm_process_state(int32_t *arg1);
int32_t sensor_fsm_process_event(int32_t *arg1, int32_t arg2);
int32_t flash_fsm_clear(void *arg1);
void flash_fsm_switch_state(int32_t *arg1, int32_t arg2);
void flash_fsm_process_state(int32_t *arg1);
int32_t flash_fsm_process_event(int32_t *fsm, int32_t event);
int32_t crop_fsm_clear(void);
int32_t crop_request_interrupt(int32_t *arg1, int32_t arg2);
int32_t crop_fsm_switch_state(int32_t *arg1, int32_t arg2);
int32_t crop_fsm_process_state(int32_t *arg1);
int32_t crop_fsm_process_event(int32_t *fsm, int32_t event);
int32_t general_fsm_clear(struct t20_fsm_general *fsm);
int32_t general_request_interrupt(int32_t *arg1, int32_t arg2);
void general_fsm_switch_state(int32_t *arg1, int32_t arg2);
int32_t general_fsm_process_state(int32_t *arg1);
int32_t general_fsm_process_event(int32_t *arg1, int32_t arg2);
int32_t dis_fsm_clear(struct t20_fsm_dis *fsm);
void dis_fsm_switch_state(int32_t *fsm, int32_t new_state);
void dis_fsm_process_state(int32_t *fsm);
int32_t dis_fsm_process_event(int32_t *fsm, int32_t event);
int32_t sensor_hw_init(int32_t *arg1);
int32_t sensor_sw_init(int32_t *arg1);
int32_t sensor_load_vars(void);
void sensor_start_calibrate(void);
int32_t sensor_stop_calibrate(void);
int32_t flash_initialize(struct t20_fsm_flash *flash);
int32_t flash_processing(struct t20_fsm_flash *flash);
int32_t dis_initialize(uintptr_t a0);
void dis_analyze_stats(void *arg1);
int32_t dis_fsm_process_interrupt(int32_t *arg1, char arg2);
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

#ifndef TX_ISP_NO_TRACE
int t20_trace_events;
module_param(t20_trace_events, int, 0644);
MODULE_PARM_DESC(t20_trace_events, "trace T20 firmware event dispatch");
#endif

/*
 * The firmware thread may park after its first pass only while the compact
 * AE and AWB own the sensor and the white balance: the OEM AE and AWB graphs
 * run from the firmware events the thread consumes (openimp #609).
 */
bool tx_isp_t20_fw_may_park(void)
{
	return t20_simple_ae && t20_simple_awb;
}
uint32_t fifo_rg_avg;
uint32_t fifo_gb_avg;
static int32_t iir_filter_v2_state[8];
/* set_sensor_fps(): FPS5..FPS60 (6..11) -> sensor fps, the jump table at
 * OEM .rodata+0x1a10 (0x1a230.. li a1, 5/15/25/30/50/60), the inverse of
 * the GET mapping below it. */
static const uint32_t fps_table[6] = { 5, 15, 25, 30, 50, 60 };
static uintptr_t __key_0;
static int32_t flock;
static unsigned char __attribute__((aligned(4))) dis_global_static[0x12c];

typedef int (*sensor_op_t)(void *a0, int a1, void *a2);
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

static inline void flash_clear_bits(uint32_t addr, uint32_t mask)
{
    APICAL_WRITE_32(addr, APICAL_READ_32(addr) & mask);
}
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
static uintptr_t rg_avg;
unsigned char __fw[12240];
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015800 origin=fragment_seed original=apical_process */
int32_t apical_process(void)
{
	return apical_fw_process((int32_t *)&__fw);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015814 origin=model_output original=apical_init */
int32_t apical_init(void)
{
	int32_t supported;
	int32_t ret;

	supported = preview_set_supported();
	if (supported == 0) {
		ret = 0;
	} else {
		ret = 0;
	}
	init_isp_set(ret);
	load_isp_sequence(2);
	disable_all_frame_buffers();
	t20_compact_ae_reset();
	apical_fw_init((int32_t *)&__fw);
	apical_process();
	apical_api_init_idx_array();
	init_stab();
	return apical_custom_initialization();
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015cc0 origin=model_output original=apical_interrupt_frame_start */
int32_t apical_interrupt_frame_start(int32_t *fsm_ptr)
{
	struct t20_fsm_hdr *fsm = (struct t20_fsm_hdr *)fsm_ptr;
	void *saved;

	fsm->state += 1;
	saved = fsm->isp;
	fsm->isp = 0;
	apical_isp_process_interrupt((int32_t *)((uint8_t *)fsm + 0x18), 7);
	fsm->pending_irq += 1;
	fsm->isp = saved;
	fsm->state -= 1;
	return fsm->state;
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015fb4 origin=model_output original=apical_program_interrupt_event.part.0 */
int32_t apical_program_interrupt_event_part_0(int32_t event, int32_t priority)
{
	uint32_t reg_offset;
	uint32_t reg_mask;
	uint32_t field;

	if ((uint32_t)event >= 16)
		return 0;

	/*
	 * Keep the OEM's explicit 16-way event map.  The arithmetic
	 * (0x80 + event / 2 * 4) form is equivalent, but previously collapsed
	 * this 145-instruction dispatcher to 63 instructions and made a missing
	 * event route indistinguishable from an optimization in the audit.
	 */
	switch (event) {
	case 0:
		reg_offset = 0x80; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 1:
		reg_offset = 0x80; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 2:
		reg_offset = 0x84; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 3:
		reg_offset = 0x84; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 4:
		reg_offset = 0x88; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 5:
		reg_offset = 0x88; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 6:
		reg_offset = 0x8c; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 7:
		reg_offset = 0x8c; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 8:
		reg_offset = 0x90; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 9:
		reg_offset = 0x90; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 10:
		reg_offset = 0x94; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 11:
		reg_offset = 0x94; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 12:
		reg_offset = 0x98; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 13:
		reg_offset = 0x98; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 14:
		reg_offset = 0x9c; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 15:
		reg_offset = 0x9c; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	default:
		return 0;
	}

	APICAL_WRITE_32(reg_offset, (APICAL_READ_32(reg_offset) & reg_mask) | field);
	return 0;
}

/* Non-OEM helper: the firmware context is usable once apical_fw_init() ran
 * apical_isp_init(), which points general_fsm.p_fsm_mgr (context + 0x1500)
 * at the FSM manager.  apical_fw_init() memsets the context first, so this
 * also reads 0 during a re-initialisation. */
int t20_fw_context_ready(void)
{
	return *(volatile uint32_t *)&__fw[0] == 0 &&
	       *(volatile uint32_t *)&__fw[0x1500] != 0;
}

uint32_t t20_fw_context_word(unsigned int offset)
{
	if (offset > sizeof(__fw) - 4u)
		return 0xffffffffu;
	return *(volatile uint32_t *)&__fw[offset & ~3u];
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016284 origin=model_output original=apical_fw_interrupts_init */
int32_t apical_fw_interrupts_init(void *fw)
{
    int32_t *fw_words = (int32_t *)fw;

    system_init_interrupt();
    ((void **)fw_words)[1] = 0;
    apical_program_interrupt_event_part_0(7, 0x18);
    system_set_interrupt_handler(7, (int32_t)apical_interrupt_frame_start, (int32_t)fw);
    apical_program_interrupt_event_part_0(0, 0x17);
    system_set_interrupt_handler(0, (int32_t)apical_interrupt_frame_end, (int32_t)fw);
    apical_program_interrupt_event_part_0(3, 0xb);
    system_set_interrupt_handler(3, (int32_t)apical_interrupt_ae_stats, (int32_t)fw);
    apical_program_interrupt_event_part_0(4, 9);
    system_set_interrupt_handler(4, (int32_t)apical_interrupt_awb_stats, (int32_t)fw);
    apical_program_interrupt_event_part_0(5, 0xe);
    system_set_interrupt_handler(5, (int32_t)apical_interrupt_frame_buffer_fr, (int32_t)fw);
    apical_program_interrupt_event_part_0(6, 0xf);
    system_set_interrupt_handler(6, (int32_t)apical_interrupt_frame_buffer_ds, (int32_t)fw);
    apical_program_interrupt_event_part_0(0xc, 1);
    system_set_interrupt_handler(0xc, (int32_t)apical_interrupt_frame_buffer_ds2, (int32_t)fw);
    return system_set_interrupt_handler(0xa, (int32_t)apical_interrupt_fpga_frame_wdr, (int32_t)fw);
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000163c8 origin=model_output original=apical_fw_init */
int32_t apical_fw_init(int32_t *fw_words)
{
	/* Exact OEM immediates: the firmware object is 0x2fd0 bytes, the
	 * semaphore pointer and the ISP context sit at 0x0c and 0x18. */
	/* Not OEM: every core init (stream restart, day/night re-init) used to
	 * leak the previous semaphore, the memset dropped its only pointer.
	 * The fw thread is stopped here (isp_core_ops_init only re-inits in
	 * STATE_STOP), so nothing waits on it.  The semaphore object is kept
	 * and re-initialised like init_semaphore (sema_init(psem, 1)) instead
	 * of freed: a raiser that read event_sem before the memset (Apical IRQ
	 * apical_fw_raise_event, an API path through apical_isp_raise_event)
	 * still finds valid memory (#231 L5, was a use-after-free window).
	 * Local interrupts are off across the memset and the re-init, so no
	 * Apical handler sees the NULL pointer the vendor leaves there. */
	struct t20_fw_outer *fw = (struct t20_fw_outer *)fw_words;
	/* read as an integer, not a pointer: the compiler predicts
	 * "if (pointer)" as taken and then lays the branches out differently */
	uintptr_t *event_sem = (uintptr_t *)t20_member_ptr(fw, event_sem);
	uintptr_t old_sem = *event_sem;
	unsigned long flags;

	local_irq_save(flags);
	memset(fw, 0, sizeof(*fw));
	if (old_sem) {
		*event_sem = old_sem;
		sema_init((struct semaphore *)old_sem, 1);
	}
	local_irq_restore(flags);
	if (!old_sem)
		init_semaphore((uintptr_t)event_sem);
	apical_fw_interrupts_init(fw);
	fw->irq_locked = 1;
	fw->isp_index = 0;
	fw->isp[0].word_00 = 0;
	fw->isp[0].fw = fw;
	t20fw_trace("T20FW fw_init isp begin fw=%p\n", fw);
	apical_isp_init((uintptr_t)&fw->isp[0]);
	t20fw_trace("T20FW fw_init isp done\n");
	fw->isp[0].sensor.field_f1 = 0x1e;
	fw->irq_locked = 0;
	system_hw_interrupts_enable();
	fw->sw_state = 1;
	APICAL_WRITE_32(0x78, APICAL_READ_32(0x78) | 1);
	return APICAL_WRITE_32(0x78, APICAL_READ_32(0x78) & 0xfffffffe);
}

/* Not OEM (openimp #1951 B-07): apical_fw_init keeps the event semaphore
 * object for the module's life; free it at module exit (tx_isp_exit, after
 * the platform driver and its IRQ are gone and no file is open). */
void tx_isp_t20_fw_free_event_sem(void)
{
	uintptr_t *event_sem = (uintptr_t *)t20_member_ptr((struct t20_fw_outer *)__fw, event_sem);

	if (*event_sem)
		destroy_semaphore((uintptr_t)event_sem);
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000164a0 origin=model_output original=apical_fw_process */
int32_t apical_fw_process(int32_t *fw)
{
	static unsigned int ae_wake_trace_count;
	struct t20_fw_outer *outer = (struct t20_fw_outer *)fw;
	int32_t *queue = (int32_t *)(void *)outer->isp[0].event_queue;

	if (t20_trace_events && queue[0] != queue[1] &&
	    ae_wake_trace_count++ < 12)
		printk(KERN_INFO "T20AE fw_process head=%d tail=%d size=%d enabled=%u stab=%u\n",
		       queue[0], queue[1], queue[3],
		       outer->sw_state, stab.global_freeze_firmware);
	if (stab.global_freeze_firmware == 0 && outer->sw_state == 1) {
		outer->isp_index = 0;
		apical_isp_process_events((void *)&outer->isp[0], 5);
	}
	return wait_semaphore((uintptr_t)&outer->event_sem, 0xa);
}

/*
 * Non-OEM (#540): apical_fw_init() memsets the firmware context and only
 * apical_isp_init() builds the event queue (loop buffer at fw+0x2ebc, data
 * pointer at +8).  An Apical IRQ in that window (ISP re-open while the
 * sensor still streams, e.g. a streamer restart) pushed through the NULL
 * buffer and panicked in apical_loop_buffer_write_u8.  Until the queue
 * exists the context is not built either, so such interrupts are dropped.
 */
static inline int apical_fw_queue_ready(const void *fw)
{
	return ((const int32_t *)((const char *)fw + 0x2ebc))[2] != 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016504 origin=model_output original=apical_fw_raise_event */
uint32_t apical_fw_raise_event(void *fw, int32_t event)
{

    uint8_t stab_val = stab.global_freeze_firmware;
    if (stab_val != 0)
        return stab_val;

    if (!apical_fw_queue_ready(fw))	/* #540 */
        return 0;

    struct t20_fw_outer *outer = (struct t20_fw_outer *)fw;
    int32_t irq_state = outer->irq_locked;
    if (irq_state == 0)
        system_hw_interrupts_disable();

    apical_event_queue_push((int32_t *)(void *)outer->isp[0].event_queue, (char)event);

    if (outer->irq_locked == 0)
        system_hw_interrupts_enable();

    return raise_semaphore((uintptr_t)&outer->event_sem);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016590 origin=model_output original=apical_interrupt_frame_end */
int32_t apical_interrupt_frame_end(int32_t *fw)
{

    struct t20_fw_outer *base = (struct t20_fw_outer *)fw;
    int32_t saved;
    int32_t result;

    if (!apical_fw_queue_ready(fw))	/* #540: context not built yet */
        return 0;

    base->irq_locked += 1;

    if (stab.global_freeze_firmware == 0) {
        saved = base->isp_index;
        base->isp_index = 0;
        apical_isp_process_interrupt((void *)&base->isp[0], 0);
        base->isp_index = saved;
    }

    apical_fw_raise_event((void *)base, 0xb);

    if (base->flip_pending == 1) {
        uint32_t bit = base->hflip;
        uint32_t val;

        base->flip_pending = 0;
        val = APICAL_READ_32(0x40) & 0xfffffffd;
        if (bit < 1)
            val |= 1u << 1;
        APICAL_WRITE_32(0x40, val);
        __key_0 = 0xb4;
    }

    if (__key_0 != 0) {
        uint8_t next = (uint8_t)(__key_0 - 1);
        __key_0 = next;
        if (next == 0) {
            uint32_t val2 = APICAL_READ_32(0x2cc) & 0xfffffff0;
            val2 |= base->saved_2cc & 0xf;
            APICAL_WRITE_32(0x2cc, val2);
        }
    }

    result = base->irq_locked - 1;
    base->irq_locked = result;
    return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000166bc origin=model_output original=apical_isp_raise_event */
uint32_t apical_isp_raise_event(void *isp, int32_t event)
{
	static unsigned int ae_raise_trace_count;
	int trace_ae = t20_trace_events && event == 1 &&
		       ae_raise_trace_count++ < 12;
	struct t20_isp_ctx *ctx = isp;
	struct t20_loop_buffer *queue = (struct t20_loop_buffer *)ctx->event_queue;
	uint8_t freeze = stab.global_freeze_firmware;
	struct t20_fw_outer *fw;
	int32_t irq_state;

	if (freeze != 0)
		return freeze;

	/* #540: isp is the ISP context (fw + 0x18), its queue is fw + 0x2ebc */
	if (!queue->data)
		return 0;

	fw = ctx->fw;
	irq_state = fw->irq_locked;

	if (irq_state == 0)
		system_hw_interrupts_disable();

	if (trace_ae)
		printk(KERN_INFO "T20AE raise before isp=%p fw=%p head=%d tail=%d size=%d irq_depth=%d\n",
		       isp, fw, queue->head, queue->tail, queue->size, irq_state);
	apical_event_queue_push((int32_t *)ctx->event_queue, (char)event);
	if (trace_ae)
		printk(KERN_INFO "T20AE raise after head=%d tail=%d size=%d\n",
		       queue->head, queue->tail, queue->size);

	fw = ctx->fw;
	irq_state = fw->irq_locked;

	if (irq_state == 0)
		system_hw_interrupts_enable();

	if (trace_ae)
		printk(KERN_INFO "T20AE wake sem=%p\n", &fw->event_sem);
	return raise_semaphore((uintptr_t)&fw->event_sem);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017660 origin=model_output original=apical_event_queue_push */
uint32_t apical_event_queue_push(int32_t *queue_ptr, char event)
{
	static uint32_t qlock;
	struct t20_loop_buffer *queue = (struct t20_loop_buffer *)queue_ptr;
	uint32_t lock_val;
	int32_t ret;

	lock_val = qlock + 1;
	qlock = lock_val;
	ret = apical_loop_buffer_write_u8(queue_ptr, 0, event);
	if (ret != queue->tail)
		queue->head = ret;
	lock_val = qlock - 1;
	qlock = lock_val;
	return lock_val;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000176f8 origin=model_output original=apical_event_queue_pop */
uint32_t apical_event_queue_pop(int32_t *queue_ptr)
{
	struct t20_loop_buffer *queue = (struct t20_loop_buffer *)queue_ptr;
	int32_t head = queue->head;
	int32_t tail = queue->tail;

	if (head == tail)
		return 0xffffffff;

	flock++;

	if (head < 0 || head >= queue->size || tail < 0) {
		flock--;
		return 0;
	}

	{
		uint32_t result = apical_loop_buffer_read_u8(queue_ptr, 0);
		int32_t next = tail + 1;
		if (next >= queue->size)
			next -= queue->size;
		queue->tail = next;
		flock--;
		return result;
	}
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018190 origin=model_output original=sensor_write_data */
void sensor_write_data(int32_t *dev, int32_t reg, char *buf, int32_t len)
{
	int32_t offset = reg - (int32_t)(uintptr_t)buf;
	int32_t count = len;
	char *p = buf;

	while (1) {
		int32_t addr = (int32_t)(uintptr_t)p + offset;

		if (count == 0)
			return;

		if ((addr & 1) == 0) {
			int32_t u32_count = count >> 2;
			char *q = p;
			int32_t i;

			for (i = 0; i < u32_count; i++) {
				uint32_t val = (uint32_t)(uint8_t)q[3] << 24 |
					   (uint32_t)(uint8_t)q[2] << 16 |
					   (uint32_t)(uint8_t)q[1] << 8 |
					   (uint32_t)(uint8_t)q[0];
				apical_sbus_write_u32(dev, offset + (int32_t)(uintptr_t)q, val);
				q = (void *)(uintptr_t)((uintptr_t)q + (4));
			}

			if (u32_count < 0)
				u32_count = 0;

			int32_t u32_bytes = u32_count << 2;
			p = (void *)(uintptr_t)((uintptr_t)p + (u32_bytes));
			addr += u32_bytes;
			count -= u32_bytes;

			int32_t u16_count = count >> 1;
			char *q2 = p;
			int32_t j;

			for (j = 0; j < u16_count; j++) {
				uint16_t val = (uint16_t)((uint8_t)q2[1] << 8 | (uint8_t)q2[0]);
				apical_sbus_write_u16(dev, offset + (int32_t)(uintptr_t)q2, val);
				q2 = (void *)(uintptr_t)((uintptr_t)q2 + (2));
			}

			if (u16_count < 0)
				u16_count = 0;

			int32_t u16_bytes = u16_count << 1;
			p = (void *)(uintptr_t)((uintptr_t)p + (u16_bytes));
			addr += u16_bytes;
			count -= u16_bytes;

			int32_t k;
			for (k = 0; k < count; k++) {
				apical_sbus_write_u8(dev, addr + k, (uint8_t)p[k]);
			}
			return;
		}

		apical_sbus_write_u8(dev, addr, (uint8_t)*p);
		p++;
		count--;
	}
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018d08 origin=model_output original=apical_cmd_process */
int32_t apical_cmd_process(void)
{
	/*
	 * OEM 0x183a8 keeps the command-API state in .bss because the protocol
	 * spans several calls: command type/id/direction, the 32-bit value, the
	 * payload size and a 4 KiB command buffer - the fields of the vendor
	 * apical_api_control_t plus its payload buffer.
	 * As stack locals they only survived by stack-slot reuse at -O0.
	 */
	static uint32_t api_buffer[1024];
	static uint8_t api_type;
	static uint8_t api_id;
	static uint8_t api_dir;
	static uint32_t api_value;
	static uint32_t api_data_size;
	uint32_t cmd;
	uint32_t idx;
	uint32_t limit;
	uint32_t reg_val;
	uint32_t write_val;
	uint32_t write_addr;
	uint32_t api_result;
	int32_t (*api_call)(uint8_t, uint8_t, uint32_t, uint32_t, uint32_t *);

	cmd = APICAL_READ_32(0x2048) & 0xff;

	if (cmd >= 14) {
		if (apical_api_read_buffer(api_buffer))
			apical_api_buffer_data_size = 0;
		return 0x50000;
	}

	/*
	 * Protocol stages selected by the low byte of the command register:
	 * 0 reset state; 1..4 stage type/id/direction/value; 5 execute a
	 * command; 7 set the payload size; 9/10 write/read a payload word;
	 * 11 execute a calibration; 12/13 direct GET/SET command.
	 */
	switch (cmd) {
	case 0:
		api_type = 0;
		api_id = 0;
		api_dir = 0;
		api_value = 0;
		api_data_size = 0;
		memset(api_buffer, 0, 0x1000);
		reg_val = APICAL_READ_32(0x2048);
		write_val = reg_val | 0xff00;
		write_addr = 0x2048;
		APICAL_WRITE_32(write_addr, write_val);
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 1:
		api_type = (APICAL_READ_32(0x2048) >> 8) & 0xff;
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 2:
		api_id = (APICAL_READ_32(0x2048) >> 8) & 0xff;
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 3:
		api_dir = (APICAL_READ_32(0x2048) >> 8) & 0xff;
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 4:
		api_value = read_data();
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 5:
		api_call = apical_command;
		api_result = api_call(api_type, api_id, api_value, api_dir, &api_result);
		write_data(api_result);
		reg_val = APICAL_READ_32(0x204c);
		write_val = (api_result << 8) | (reg_val & 0xffff00ff);
		APICAL_WRITE_32(0x204c, write_val);
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 7:
		api_data_size = read_data();
		if (api_data_size >= 0x1001) {
			api_data_size = 0;
			reg_val = APICAL_READ_32(0x2048);
			APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 8);
		} else {
			reg_val = APICAL_READ_32(0x2048);
			APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		}
		break;
	case 9:
		/* the vendor reads the register twice: bits 8..15 of the first, 16..23 of the second (0x17e50, 0x17eb4) */
		reg_val = APICAL_READ_32(0x204c);
		idx = ((APICAL_READ_32(0x204c) >> 16) & 0xff) | (reg_val & 0xff00);
		limit = (api_data_size + 3) >> 2;
		if (idx >= limit) {
			reg_val = APICAL_READ_32(0x2048);
			APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 8);
		} else {
			((uint32_t *)api_buffer)[idx] = read_data();
			reg_val = APICAL_READ_32(0x2048);
			APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		}
		break;
	case 0xa:
		/* the vendor reads the register twice: bits 8..15 of the first, 16..23 of the second (0x17e50, 0x17eb4) */
		reg_val = APICAL_READ_32(0x204c);
		idx = ((APICAL_READ_32(0x204c) >> 16) & 0xff) | (reg_val & 0xff00);
		limit = (api_data_size + 3) >> 2;
		if (idx >= limit) {
			reg_val = APICAL_READ_32(0x2048);
			APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 8);
		} else {
			write_data(api_buffer[idx]);
			reg_val = APICAL_READ_32(0x2048);
			APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		}
		break;
	case 0xb:
		api_call = apical_api_calibration;
		api_result = api_call(api_type, api_dir, api_buffer, api_data_size, &api_result);
		write_data(api_result);
		reg_val = APICAL_READ_32(0x204c);
		write_val = (api_result << 8) | (reg_val & 0xffff00ff);
		APICAL_WRITE_32(0x204c, write_val);
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 0xc:
	case 0xd:
		api_type = (APICAL_READ_32(0x204c) >> 8) & 0xff;
		api_id = (APICAL_READ_32(0x204c) >> 16) & 0xff;
		api_value = read_data();
		api_dir = (cmd == 0xc) ? 1 : 0;
		api_call = apical_command;
		api_result = api_call(api_type, api_id, api_value, api_dir, &api_result);
		write_data(api_result);
		reg_val = APICAL_READ_32(0x204c);
		write_val = (api_result << 8) | (reg_val & 0xffff00ff);
		APICAL_WRITE_32(0x204c, write_val);
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	}

	/* a non-empty read-out consumes the pending buffer size (vendor 0x17ff8) */
	if (apical_api_read_buffer(api_buffer))
		apical_api_buffer_data_size = 0;

	return 0x50000;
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

/*
 * OEM API accessor template (51 functions, e.g. system_manual_awb 0x19150):
 * *ret = 0 first (bne delay slot); dir 1 (GET) returns the stab field,
 * dir 0 (SET) stores it, any other direction returns 2 without a store.
 */
int32_t t20_api_stab_u8(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off)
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

int32_t t20_api_stab_u16(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off)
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

int32_t t20_api_stab_u32(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off)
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019aec origin=model_output original=system_slow_frame_rate_enable */
int32_t system_slow_frame_rate_enable(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_slow_frame_rate_enable));
}
/* WHOLE_DRIVER_CANDIDATE fn_000000000001a444 origin=model_output original=isp_system_state */
#define T20_API_SW_STATE(api) \
	(((struct t20_isp_ctx *)(api))->fw->sw_state)

int32_t isp_system_state(void *api, int32_t value, char direction, int32_t *result_out)
{
    uint32_t state;
    int32_t result;
    uint32_t reg_val;
    uint32_t shift;
    int32_t shifted;
    uint8_t cur;

    state = (uint32_t)(uint8_t)direction;
    *result_out = 0;

	if (t20_trace_events)
		printk(KERN_INFO "T20STATE enter api=%p fw=%p dir=%u value=%d sw=%u hw=%u\n",
		       api, ((struct t20_isp_ctx *)api)->fw, state, value,
		       T20_API_SW_STATE(api),
		       APICAL_READ_32(0x130) & 7);

    if (state == 1) {
        cur = T20_API_SW_STATE(api);
        if (cur == state)
            *result_out = cur;
        return 0;
    }

    result = 2;

    if (state == 0) {
        if (value == 0) {
            cur = T20_API_SW_STATE(api);
            if (cur == 0)
                return 0;
            result = 5;
            if (cur == 1) {
                reg_val = APICAL_READ_32(0x130) & 7;
                if (reg_val >= 6)
                    return 0;
                result = 0;
                shift = reg_val & 0x1f;
                shifted = (int32_t)(0x54000000u << shift);
                if (shifted < 0) {
                    APICAL_WRITE_32(0x130, APICAL_READ_32(0x130) & 0xfffffff8);
                    T20_API_SW_STATE(api) = 0;
			if (t20_trace_events)
				printk(KERN_INFO "T20STATE pause complete sw=%u hw=%u\n",
				       T20_API_SW_STATE(api),
				       APICAL_READ_32(0x130) & 7);
                    return 0;
                }
            }
        } else if (value == 1) {
            cur = T20_API_SW_STATE(api);
            if (cur == value)
                return 0;
            result = 5;
            if (cur == 0) {
                reg_val = APICAL_READ_32(0x130) & 7;
                if (reg_val != 0)
                    result = 0;
                if (reg_val == 0 || reg_val == 2) {
                    APICAL_WRITE_32(0x130, (APICAL_READ_32(0x130) & 0xfffffff8) | 1);
                    T20_API_SW_STATE(api) = 1;
			if (t20_trace_events)
				printk(KERN_INFO "T20STATE run complete sw=%u hw=%u\n",
				       T20_API_SW_STATE(api),
				       APICAL_READ_32(0x130) & 7);
                    return 0;
                }
            }
        }
    }

    return result;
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

/*
 * openimp #1964 (beyond vendor): stock polls the ISP state bits [2:0] without a
 * limit (0x1a0e0, 0x31090); a core that never stops spins the caller for ever.
 * At most 500 ms, then one warning and on with the setup.
 */
void t20_wait_isp_state_clear(uint32_t reg)
{
	uint32_t tries = 50000;

	while (APICAL_READ_32(reg) & 7) {
		if (tries-- == 0) {
			printk(KERN_WARNING "tx-isp: ISP state 0x%x still busy after 500 ms\n", reg);
			return;
		}
		udelay(10);
	}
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
        isp->sensor.sensor_mode = (uint8_t)new_mode;
        val = APICAL_READ_32(0x130);
        APICAL_WRITE_32(0x130, val & 0xfffffff8);
        t20_wait_isp_state_clear(0x130);
        apical_isp_raise_event(isp, 3);
        apical_init_calibrations(new_mode);
        return 0;
    }

    if (dir != 1)
        return 1;

    cur = ((struct t20_isp_ctx *)ctx)->sensor.sensor_mode;
    if (cur == 0) {
        *result = 5;
        return 0;
    }
    if (cur != dir)
        return 5;
    *result = 4;
    return 0;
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

	*result = cmos_get_fps((char *)ctx + 0x100);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ab28 origin=model_output original=set_sensor_fps */
int set_sensor_fps(void *ctx, int32_t value, char direction, int32_t *result)
{
	int32_t ret;
	int32_t fps;
	sensor_op_t op;
	struct t20_isp_ctx *c = ctx;

	*result = 0;

	if (direction == 0) {
		fps = value - 6;
		if ((unsigned)fps >= 6u) {
			*result = 1;
			return 5;
		}
		fps = fps_table[fps];
		op = (sensor_op_t)c->sensor.ctrl.fps_control;
		ret = op(&c->sensor.ctrl.sbus, fps, &c->sensor.ctrl.param);
		cmos_update_exposure_partitioning_lut((int32_t *)&c->cmos);
		/* OEM 0x1a288: SET status from the fps_control result */
		return ret == 0 ? 2 : 0;
	} else if (direction != 1) {
		return 2;
	} else {
		op = (sensor_op_t)c->sensor.ctrl.fps_control;
		ret = op(&c->sensor.ctrl.sbus, 0, &c->sensor.ctrl.param);
		if (ret == 0x19) {
			*result = 8;
		} else if ((unsigned)ret >= 0x1a) {
			if (ret == 0x32) {
				*result = 0xa;
			} else if (ret == 0x3c) {
				*result = 0xb;
			} else if (ret == 0x1e) {
				*result = 9;
			}
		} else if (ret == 5) {
			*result = 6;
		} else if (ret == 0xf) {
			*result = 7;
		}
	}

	return (*result == 0) ? 2 : 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001acac origin=fragment_seed original=dvi_output */
int32_t dvi_output(void)
{
	/* OEM 0x1a34c: status 2 (not supported), not 0 */
	return 2;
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b270 origin=fragment_seed original=sd_capture_frames */
int32_t sd_capture_frames(void)
{
	/* OEM 0x1a910: status 2 (not supported), not 0 */
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b278 origin=fragment_seed original=sd_capture_run */
int32_t sd_capture_run(void)
{
	/* OEM 0x1a918: status 2 (not supported), not 0 */
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001c5f4 origin=model_output original=flash_mode */
int32_t flash_mode(void *ctx, char value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t mode = (uint32_t)(uint8_t)direction;

	*result = 0;

	if (mode == 0) {
		isp->flash.state = (uint8_t)value;
		apical_isp_raise_event(isp->flash.hdr.isp, 9);
		return 0;
	}

	if (mode != 1)
		return 2;

	*result = isp->flash.state;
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

	ctx->color_matrix.manual_matrix_enabled = 0;

	if (apical_command(4, 0x79, 0x80, 0, result_ptr) != 0)
		reset_ok = 0;

	ctx->sharpening.strength_scale = 0x80;

	switch (mode) {
	case 0x40:
		break;
	case 0x45:
		stab.global_max_integration_time =
			ctx->sensor.ctrl.param.total.height << 1;
		break;
	case 0x46:
		stab.global_max_integration_time =
			ctx->sensor.ctrl.param.total.height / 100;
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
			ctx->sensor.ctrl.param.total.height << 1;
		break;
	case 0x4c:
		ctx->sharpening.strength_scale = 0x9a;
		break;
	case 0x4d:
		stab.global_max_integration_time =
			ctx->sensor.ctrl.param.total.height;
		extra_ok = apical_command(3, 0x61, 0x14, 0, result_ptr) == 0;
		if (apical_command(3, 0x62, 0x14, 0, result_ptr) != 0)
			return 5;
		if (!extra_ok)
			return 5;
		break;
	case 0x4e:
		stab.global_max_integration_time =
			ctx->sensor.ctrl.param.total.height;
		/* fall through */
	case 0x43:
		/* manual colour matrix from calibration table 0xe8 */
		ctx->color_matrix.manual_matrix_enabled = 1;
		ctx->color_matrix.manual_matrix[0] =
			((const uint8_t *)_GET_UCHAR_PTR(0xe8))[0];
		ctx->color_matrix.manual_matrix[1] =
			((const uint8_t *)_GET_UCHAR_PTR(0xe8))[1];
		ctx->color_matrix.manual_matrix[2] =
			((const uint8_t *)_GET_UCHAR_PTR(0xe8))[2];
		ctx->color_matrix.manual_matrix[3] =
			((const uint8_t *)_GET_UCHAR_PTR(0xe8))[3];
		ctx->color_matrix.manual_matrix[4] =
			((const uint8_t *)_GET_UCHAR_PTR(0xe8))[4];
		ctx->color_matrix.manual_matrix[5] =
			((const uint8_t *)_GET_UCHAR_PTR(0xe8))[5];
		ctx->color_matrix.manual_matrix[6] =
			((const uint8_t *)_GET_UCHAR_PTR(0xe8))[6];
		ctx->color_matrix.manual_matrix[7] =
			((const uint8_t *)_GET_UCHAR_PTR(0xe8))[7];
		ctx->color_matrix.manual_matrix[8] =
			((const uint8_t *)_GET_UCHAR_PTR(0xe8))[8];
		break;
	default:
		/* 0x41, 0x42, 0x44 and everything outside 0x40..0x4e */
		return 2;
	}

	return reset_ok ? 0 : 5;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d724 origin=model_output original=fr_output_mode */
int32_t fr_output_mode(void *ctx, int32_t value, char direction, int32_t *result)
{
    struct t20_isp_ctx *isp = ctx;
    uint8_t *mode = &isp->matrix_yuv.fr_output_mode;
    uint32_t dir = (uint32_t)(uint8_t)direction;

    *result = 0;

    if (dir == 0) {
        if (value == 0x55) {
            *mode = 1;
        } else if ((uint32_t)value >= 0x56) {
            uint8_t new_mode = 2;
            if (value != 0x56) {
                if (value != 0x57)
                    return 2;
                new_mode = 3;
            }
            *mode = new_mode;
        } else {
            if (value != 0x54)
                return 2;
            *mode = 4;
        }
        matrix_yuv_update((void *)&isp->matrix_yuv);
        return 0;
    }

    if (dir != 1)
        return 1;

    uint32_t cur = (uint32_t)(*mode);

    if (cur == 2) {
        *result = 0x56;
    } else if (cur >= 3) {
        int32_t out = 0x57;
        if (cur != 3) {
            if (cur != 4)
                return 2;
            out = 0x54;
        }
        *result = out;
    } else {
        if (cur != 1)
            return 2;
        *result = 0x55;
    }

    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d818 origin=model_output original=ds1_output_mode */
int32_t ds1_output_mode(void *ctx, int32_t value, char direction, int32_t *result)
{
	unsigned char dir = (unsigned char)direction;
	struct t20_isp_ctx *isp = ctx;
	uint8_t *output_mode = &isp->matrix_yuv.ds1_output_mode;

	/* API values: 0x54 -> mode 4, 0x55 -> 1, 0x56 -> 2, 0x57 -> 3. */
	*result = 0;

	if (dir == 0) {
		if (value == 0x55) {
			*output_mode = 1;
		} else if (value >= 0x56) {
			uint8_t new_mode;
			if (value != 0x56) {
				if (value != 0x57)
					return 2;
				new_mode = 3;
			} else {
				new_mode = 2;
			}
			*output_mode = new_mode;
		} else {
			if (value != 0x54)
				return 2;
			*output_mode = 4;
		}
		matrix_yuv_update((void *)&isp->matrix_yuv);
		return 0;
	}

	if (dir != 1)
		return 1;

	{
		uint8_t current_mode = *output_mode;
		if (current_mode == 2) {
			*result = 0x56;
		} else if (current_mode >= 3) {
			uint8_t api_value;
			if (current_mode != 3) {
				if (current_mode != 4)
					return 2;
				api_value = 0x54;
			} else {
				api_value = 0x57;
			}
			*result = api_value;
		} else {
			if (current_mode != 1)
				return 2;
			*result = 0x55;
		}
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d90c origin=model_output original=ds2_output_mode */
int32_t ds2_output_mode(void *ctx, int32_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint8_t *output_mode = &isp->matrix_yuv.ds2_output_mode;

	/* API values: 0x54 -> mode 4, 0x55 -> 1, 0x56 -> 2, 0x57 -> 3. */
	*result = 0;

	if (direction == 0) {
		if (value == 0x55)
			*output_mode = 1;
		else if (value >= 0x56) {
			uint8_t new_mode = 2;

			if (value != 0x56) {
				if (value != 0x57)
					return 2;
				new_mode = 3;
			}
			*output_mode = new_mode;
		} else {
			if (value != 0x54)
				return 2;
			*output_mode = 4;
		}

		matrix_yuv_update((void *)&isp->matrix_yuv);
		return 0;
	}

	if (direction != 1)
		return 1;

	{
		uint8_t current_mode = *output_mode;

		if (current_mode == 2)
			*result = 0x56;
		else if (current_mode >= 3) {
			int32_t api_value = 0x57;

			if (current_mode != 3) {
				if (current_mode != 4)
					return 2;
				api_value = 0x54;
			}
			*result = api_value;
		} else {
			if (current_mode != 1)
				return 2;
			*result = 0x55;
		}
	}

	return 0;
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

    roi_val = c->ae.roi;
    ae_roi_part_1(ctx, roi_val, &roi_val);

    roi_val = c->awb.roi;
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
#define CAL_WDR_MODE() (*(uint8_t *)(owner + \
				     __builtin_offsetof(struct t20_isp_ctx, general.wdr_mode)))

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
	uint16_t width = ctx->sensor.ctrl.param.active.width;
	uint16_t height = ctx->sensor.ctrl.param.active.height;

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
	uint16_t width = ctx->sensor.ctrl.param.active.width;
	uint16_t height = ctx->sensor.ctrl.param.active.height;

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
	uint16_t width = ctx->sensor.ctrl.param.active.width;
	uint16_t height = ctx->sensor.ctrl.param.active.height;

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
	uint16_t sensor_height = ctx->sensor.ctrl.param.active.height;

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

/* WHOLE_DRIVER_CANDIDATE fn_00000000000239a8 origin=model_output original=general_initialize */
int32_t general_initialize(int32_t *fsm)
{
	struct t20_fsm_general *general = (struct t20_fsm_general *)fsm;

	t20fw_trace("T20FW general_init enter fsm=%p\n", fsm);
	apical_sbus_isp_init((void *)&general->sbus);
	general->sbus.mask = 0x15;
	general->irq_mask = 0x81;
	general->field_10 = 0x4f;
	general->scene_mode = 0x40;
	general->register_source = 0x5b;
	general_set_wdr_mode(fsm);
	t20fw_trace("T20FW general_init wdr done\n");
	return general_request_interrupt(fsm, (int32_t)general->irq_mask);
}

/*
 * Frame-start exposure guard thresholds.  The AE histogram has 256 bins;
 * the guard sums the ten brightest bins (246..255) plus either the 50
 * darkest WDR bins or the 10 darkest linear bins.  If that fraction
 * stays above/below 6.5% of all pixels for 21 consecutive frames, the
 * exposure is nudged by one fixed step.
 */
enum t20_frame_start_guard {
	T20_HIST_BINS = 256,
	T20_HIST_BRIGHT_FIRST = T20_HIST_BINS - 10,
	T20_HIST_BRIGHT_COUNT = 10,
	T20_HIST_DARK_WDR_COUNT = 50,
	T20_HIST_DARK_LINEAR_COUNT = 10,
	T20_EXTREME_PERMILLE = 65,	/* 6.5% of all pixels */
	T20_PERMILLE_SCALE = 1000,
	T20_EXTREME_STREAK_LIMIT = 21,
	T20_EXPOSURE_NUDGE_STEP = 226863,
};

/* WHOLE_DRIVER_CANDIDATE fn_0000000000023a20 origin=model_output original=general_frame_start */
uint32_t general_frame_start(uint32_t *fsm)
{
	struct t20_fsm_general *general = (struct t20_fsm_general *)fsm;
	struct t20_isp_ctx *isp;
	uint32_t pixel_sum = 0;
	uint32_t total_pixels;
	uint32_t extreme_permille;
	uint32_t i;
	uint8_t streak;

	if (general->exposure_guard_ready == 0)
		return 0;

	isp = general->hdr.isp;

	/* Brightest bins: hist[246..255]. */
	for (i = 0; i < T20_HIST_BRIGHT_COUNT; i++)
		pixel_sum += isp->ae.hist[T20_HIST_BRIGHT_FIRST + i];

	if (general->wdr_mode != 0) {
		uint32_t *dark_bins = isp->ae.hist;
		uint32_t *dark_end = dark_bins + T20_HIST_DARK_WDR_COUNT;

		/* WDR: widest dark range, hist[0..49]. */
		do {
			pixel_sum += *dark_bins++;
		} while (dark_end != dark_bins);

		total_pixels = isp->ae.hist_total;
		if (!total_pixels)
			BUG();

		extreme_permille = (pixel_sum * T20_PERMILLE_SCALE) / total_pixels;
		if (extreme_permille >= T20_EXTREME_PERMILLE) {
			general->extreme_streak = 0;
			return 0;
		}

		streak = ++general->extreme_streak;
		if (streak < T20_EXTREME_STREAK_LIMIT)
			return 1;

		general->extreme_streak = 0;
		isp->general.wdr_mode_request = 0;
		return adjust_exposure(isp->fw, -T20_EXPOSURE_NUDGE_STEP);
	}

	/* Linear mode: narrow dark range, hist[0..9]. */
	for (i = 0; i < T20_HIST_DARK_LINEAR_COUNT; i++)
		pixel_sum += isp->ae.hist[i];

	total_pixels = isp->ae.hist_total;
	if (!total_pixels)
		BUG();

	extreme_permille = (pixel_sum * T20_PERMILLE_SCALE) / total_pixels;
	if (extreme_permille < T20_EXTREME_PERMILLE) {
		general->extreme_streak = 0;
		return 1;
	}

	streak = ++general->extreme_streak;
	if (streak < T20_EXTREME_STREAK_LIMIT)
		return 1;

	general->extreme_streak = 0;
	isp->general.wdr_mode_request = 0;
	return adjust_exposure(isp->fw, T20_EXPOSURE_NUDGE_STEP);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000023b4c origin=model_output original=general_frame_end */
uint32_t general_frame_end(uint32_t *fsm)
{
	struct t20_fsm_general *general = (struct t20_fsm_general *)fsm;
	uint32_t new_mode = general->wdr_mode_request;
	uint32_t cur_mode = general->wdr_mode;
	uint32_t result;
	struct t20_isp_ctx *isp;

	if (cur_mode == new_mode)
		return cur_mode;

	isp = general->hdr.isp;
	general->wdr_mode = new_mode;
	isp->sensor.ctrl.set_wdr_mode(&isp->sensor.ctrl.sbus, new_mode,
				      &isp->sensor.ctrl.param);
	isp->sensor.ctrl.param.sensor_ctx.wdr_mode = general->wdr_mode_request;
	general_set_wdr_mode((int32_t *)fsm);
	result = color_matrix_change_CCMs((uintptr_t)&isp->color_matrix);
	general->extreme_streak = 0;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000023bd0 origin=model_output original=general_fsm_process_interrupt */
int32_t general_fsm_process_interrupt(int32_t *fsm, char irq)
{
	uint32_t code = (uint32_t)irq & 0xff;
	uint32_t (*handler)(int32_t *);

	if (code == 0)
		handler = general_frame_end;
	else {
		if (code != 7)
			return 7;
		handler = general_frame_start;
	}

	return handler(fsm);
}
/* WHOLE_DRIVER_CANDIDATE fn_00000000000250d0 origin=fragment_seed original=GET_API2FRM_IDX */

/* T21/T23 keep this API-to-firmware mapping in one dedicated table.  The
 * T20 OEM image does the same at .bss + 0x8290; the recovered fragment had
 * incorrectly spread the 140 entries across unrelated globals. */
uint16_t t20_api2frm_idx[140];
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

/* WHOLE_DRIVER_CANDIDATE fn_00000000000269d0 origin=fragment_seed original=apical_isp_init */
int32_t apical_isp_init(uintptr_t ctx_addr)
{
	struct t20_isp_ctx *isp = (struct t20_isp_ctx *)ctx_addr;

	/* T20 OEM 0x269d0 lays every FSM out within the 0x2fd0-byte
	 * firmware context (struct t20_isp_ctx). */
	apical_loop_buffer_init((int32_t *)isp->event_queue,
		(int32_t)(uintptr_t)isp->event_queue_data,
		sizeof(isp->event_queue_data));

	isp->sensor.hdr.state = 7;
	isp->sensor.hdr.isp = isp;
	sensor_fsm_clear(&isp->sensor);

	isp->cmos.hdr.state = 9;
	isp->cmos.hdr.isp = isp;
	cmos_fsm_clear(&isp->cmos);

	isp->defect_pixel.hdr.state = 4;
	isp->defect_pixel.hdr.isp = isp;
	((int (*)(void *))(void *)defect_pixel_fsm_clear)(&isp->defect_pixel);

	isp->ae.hdr.state = 6;
	isp->ae.hdr.isp = isp;
	AE_fsm_clear((void *)&isp->ae);

	isp->awb.hdr.state = 0x0c;
	isp->awb.hdr.isp = isp;
	AWB_fsm_clear((uintptr_t)&isp->awb);

	isp->color_matrix.hdr.state = 4;
	isp->color_matrix.hdr.isp = isp;
	color_matrix_fsm_clear(&isp->color_matrix);

	isp->iridix.hdr.state = 4;
	isp->iridix.hdr.isp = isp;
	iridix_fsm_clear((void *)&isp->iridix);

	isp->noise_reduction.hdr.state = 3;
	isp->noise_reduction.hdr.isp = isp;
	((int32_t (*)(void *))(void *)noise_reduction_fsm_clear)(&isp->noise_reduction);

	isp->sharpening.hdr.state = 5;
	isp->sharpening.hdr.isp = isp;
	sharpening_fsm_clear(&isp->sharpening);

	isp->flash.hdr.state = 4;
	isp->flash.hdr.isp = isp;
	flash_fsm_clear((void *)&isp->flash);

	isp->crop.hdr.state = 5;
	isp->crop.hdr.isp = isp;
	((int32_t (*)(void *))(void *)crop_fsm_clear)(&isp->crop);

	isp->general.hdr.state = 2;
	isp->general.hdr.isp = isp;
	general_fsm_clear(&isp->general);

	isp->dis.hdr.state = 5;
	isp->dis.hdr.isp = isp;
	dis_fsm_clear(&isp->dis);

	isp->matrix_yuv.hdr.state = 4;
	isp->matrix_yuv.hdr.isp = isp;
	matrix_yuv_fsm_clear((void *)&isp->matrix_yuv);

	t20fw_trace("T20FW isp_init switches begin base=%p\n", isp);
	sensor_fsm_switch_state((int32_t *)&isp->sensor, 4);
	cmos_fsm_switch_state((int32_t *)&isp->cmos, 2);
	defect_pixel_fsm_switch_state((int32_t *)&isp->defect_pixel, 0);
	AE_fsm_switch_state((int32_t *)&isp->ae, 0);
	AWB_fsm_switch_state((int32_t *)&isp->awb, 0);
	color_matrix_fsm_switch_state((int32_t *)&isp->color_matrix, 0);
	iridix_fsm_switch_state((int32_t *)&isp->iridix, 0);
	noise_reduction_fsm_switch_state((void *)&isp->noise_reduction, 2);
	sharpening_fsm_switch_state((int32_t *)&isp->sharpening, 0);
	flash_fsm_switch_state((int32_t *)&isp->flash, 0);
	crop_fsm_switch_state((int32_t *)&isp->crop, 4);
	general_fsm_switch_state((int32_t *)&isp->general, 0);
	t20fw_trace("T20FW isp_init dis switch begin\n");
	dis_fsm_switch_state((int32_t *)&isp->dis, 0);
	t20fw_trace("T20FW isp_init dis switch done\n");
	matrix_yuv_fsm_switch_state((int32_t *)&isp->matrix_yuv, 0);
	t20fw_trace("T20FW isp_init switches done\n");

	t20fw_trace("T20FW process sensor\n"); sensor_fsm_process_state((int32_t *)&isp->sensor);
	t20fw_trace("T20FW process cmos\n"); cmos_fsm_process_state((int32_t *)&isp->cmos);
	t20fw_trace("T20FW process defect_pixel\n"); defect_pixel_fsm_process_state((int32_t *)&isp->defect_pixel);
	t20fw_trace("T20FW process ae\n"); AE_fsm_process_state((int32_t *)&isp->ae);
	t20fw_trace("T20FW process awb\n"); AWB_fsm_process_state((int32_t *)&isp->awb);
	/* The incomplete OEM state graph stops before arming AWB statistics. */
	if (t20_simple_awb)
		AWB_request_interrupt((int32_t *)&isp->awb, 1 << 4);
	t20fw_trace("T20FW process color_matrix\n"); color_matrix_fsm_process_state((int32_t *)&isp->color_matrix);
	t20fw_trace("T20FW process iridix\n"); iridix_fsm_process_state((int32_t *)&isp->iridix);
	t20fw_trace("T20FW process noise_reduction\n"); noise_reduction_fsm_process_state((void *)&isp->noise_reduction);
	t20fw_trace("T20FW process sharpening\n"); sharpening_fsm_process_state((int32_t *)&isp->sharpening);
	t20fw_trace("T20FW process flash\n"); flash_fsm_process_state((int32_t *)&isp->flash);
	t20fw_trace("T20FW process crop\n"); crop_fsm_process_state((int32_t *)&isp->crop);
	t20fw_trace("T20FW process general\n"); general_fsm_process_state((int32_t *)&isp->general);
	t20fw_trace("T20FW isp_init dis process begin\n");
	dis_fsm_process_state((int32_t *)&isp->dis);
	t20fw_trace("T20FW isp_init dis process done\n");
	matrix_yuv_fsm_process_state((int32_t *)&isp->matrix_yuv);
	t20fw_trace("T20FW isp_init process done\n");
	return 0;
}

enum t20_irq_event {
	T20_IRQ_EVENT_MASK = 0x1f,	/* event number is 5 bits */
	T20_IRQ_TRACE_LIMIT = 16,
	T20_IRQ_AE_TRACE_LIMIT = 12,
};

/* WHOLE_DRIVER_CANDIDATE fn_0000000000026e34 origin=model_output original=apical_isp_process_interrupt */
int32_t apical_isp_process_interrupt(void *ctx, char event)
{
	static unsigned int trace_count;
	struct t20_isp_ctx *isp = ctx;
#define IRQ_STATUS(f) (*(int32_t *)t20_member_ptr(isp, f.hdr.pending_irq))
#define IRQ_MASK(f) (((int32_t *)t20_member_ptr(isp, f.hdr.pending_irq))[1])
	uint32_t bit = (uint32_t)event;
	int32_t mask = 1 << (bit & T20_IRQ_EVENT_MASK);
	int32_t v;

	if (t20_trace_events && trace_count++ < T20_IRQ_TRACE_LIMIT)
		printk(KERN_INFO "T20FSMIRQ event=%u status=%08x/%08x/%08x/%08x/%08x/%08x/%08x/%08x\n",
		       bit,
		       (uint32_t)isp->cmos.hdr.pending_irq,
		       (uint32_t)isp->ae.hdr.pending_irq,
		       (uint32_t)isp->awb.hdr.pending_irq,
		       (uint32_t)isp->color_matrix.hdr.pending_irq,
		       (uint32_t)isp->iridix.hdr.pending_irq,
		       (uint32_t)isp->crop.hdr.pending_irq,
		       (uint32_t)isp->general.hdr.pending_irq,
		       (uint32_t)isp->dis.hdr.pending_irq);

	/* Beyond vendor: the Iridix variance word of a safe anti-fog preset is
	 * written at the frame-start interrupt (bit 0), independent of the
	 * Iridix state machine's interrupt mask. */
	if (bit == 0) {
		t20_antifog_hw_apply();
		t20_mesh_scale_hw_apply();
	}

	/* cmos: status 0x108, pending 0x10c, handler arg 0x100 */
	v = IRQ_STATUS(cmos) & mask;
	if (v) {
		IRQ_STATUS(cmos) = (~v | IRQ_MASK(cmos)) & IRQ_STATUS(cmos);
		cmos_fsm_process_interrupt((int32_t *)&isp->cmos, (char)bit);
	}

	/* AE: status 0x310, pending 0x314, handler arg 0x308 */
	v = IRQ_STATUS(ae) & mask;
	if (v) {
		static unsigned int ae_dispatch_trace_count;
		int trace_ae = t20_trace_events &&
			ae_dispatch_trace_count++ < T20_IRQ_AE_TRACE_LIMIT;
		if (trace_ae)
			printk(KERN_INFO "T20AE dispatch before event=%u status=%08x pending=%08x ae=%p isp=%p fw=%p\n",
			       bit, (uint32_t)isp->ae.hdr.pending_irq,
			       isp->ae.word_0c, (char *)&isp->ae,
			       isp->ae.hdr.isp, (void *)isp->fw);
		IRQ_STATUS(ae) = (~v | IRQ_MASK(ae)) & IRQ_STATUS(ae);
		AE_fsm_process_interrupt((int32_t *)&isp->ae, (char)bit);
		if (trace_ae)
			printk(KERN_INFO "T20AE dispatch after status=%08x\n",
			       (uint32_t)isp->ae.hdr.pending_irq);
	}

	/* AWB: status 0x750, pending 0x754, handler arg 0x748 */
	v = IRQ_STATUS(awb) & mask;
	if (v) {
		IRQ_STATUS(awb) = (~v | IRQ_MASK(awb)) & IRQ_STATUS(awb);
		AWB_fsm_process_interrupt((int32_t *)&isp->awb, (char)bit);
	}

	/* color_matrix: status 0xef0, pending 0xef4, handler arg 0xee8 */
	v = IRQ_STATUS(color_matrix) & mask;
	if (v) {
		IRQ_STATUS(color_matrix) = (~v | IRQ_MASK(color_matrix)) & IRQ_STATUS(color_matrix);
		color_matrix_fsm_process_interrupt();
	}

	/* iridix: status 0xfdc, pending 0xfe0, handler arg 0xfd4 */
	v = IRQ_STATUS(iridix) & mask;
	if (v) {
		IRQ_STATUS(iridix) = (~v | IRQ_MASK(iridix)) & IRQ_STATUS(iridix);
		iridix_fsm_process_interrupt(&isp->iridix, (char)bit);
	}

	/* crop: status 0x14a8, pending 0x14ac, handler arg 0x14a0 */
	v = IRQ_STATUS(crop) & mask;
	if (v) {
		IRQ_STATUS(crop) = (~v | IRQ_MASK(crop)) & IRQ_STATUS(crop);
		crop_fsm_process_interrupt((int32_t *)&isp->crop, (char)bit);
	}

	/* general: status 0x14f0, pending 0x14f4, handler arg 0x14e8 */
	v = IRQ_STATUS(general) & mask;
	if (v) {
		IRQ_STATUS(general) = (~v | IRQ_MASK(general)) & IRQ_STATUS(general);
		general_fsm_process_interrupt((int32_t *)&isp->general, (char)bit);
	}

	/* dis: status 0x1534, pending 0x1538, handler arg 0x152c */
	v = IRQ_STATUS(dis) & mask;
	if (v) {
		IRQ_STATUS(dis) = (~v | IRQ_MASK(dis)) & IRQ_STATUS(dis);
		return dis_fsm_process_interrupt((int32_t *)&isp->dis, (char)bit);
	}

	return isp->dis.hdr.pending_irq;
#undef IRQ_STATUS
#undef IRQ_MASK
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027038 origin=model_output original=apical_isp_process_events */
int32_t apical_isp_process_events(void *ctx, int32_t max_events)
{
	static unsigned int trace_count;
	int32_t count = 0;
	int32_t event;
	int32_t result;
	int32_t acc;
	bool trace;
	struct t20_isp_ctx *isp = ctx;

	for (;;) {
		struct t20_fw_outer *fw = isp->fw;

		if (fw->irq_locked == 0)
			system_hw_interrupts_disable();

		event = apical_event_queue_pop((int32_t *)t20_member_ptr(isp, event_queue));

		if (fw->irq_locked == 0)
			result = system_hw_interrupts_enable();
		else
			result = 0;

		if (event < 0)
			return result;

		trace = t20_trace_events && trace_count++ < 64;
		if (trace) printk(KERN_INFO "T20EV event=%d\n", event);
		acc = 0;
		acc |= sensor_fsm_process_event((int32_t *)t20_member_ptr(isp, sensor), event);
		acc |= cmos_fsm_process_event((int32_t *)t20_member_ptr(isp, cmos), event);
		acc |= defect_pixel_fsm_process_event((int32_t *)t20_member_ptr(isp, defect_pixel), event);
		acc |= AE_fsm_process_event((int32_t *)t20_member_ptr(isp, ae), event);
		acc |= AWB_fsm_process_event((int32_t *)t20_member_ptr(isp, awb), event);
		acc |= color_matrix_fsm_process_event((int32_t *)t20_member_ptr(isp, color_matrix), event);
		acc |= iridix_fsm_process_event((int32_t *)t20_member_ptr(isp, iridix), event);
		acc |= noise_reduction_fsm_process_event((int32_t *)t20_member_ptr(isp, noise_reduction), event);
		acc |= sharpening_fsm_process_event((int32_t *)t20_member_ptr(isp, sharpening), event);
		acc |= flash_fsm_process_event((int32_t *)t20_member_ptr(isp, flash), event);
		acc |= crop_fsm_process_event((int32_t *)t20_member_ptr(isp, crop), event);
		acc |= general_fsm_process_event((int32_t *)t20_member_ptr(isp, general), event);
		acc |= dis_fsm_process_event((int32_t *)t20_member_ptr(isp, dis), event);
		acc |= matrix_yuv_fsm_process_event((int32_t *)t20_member_ptr(isp, matrix_yuv), event);
		if (trace) printk(KERN_INFO "T20EV event=%d done acc=%d\n", event, acc);

		/* OEM 0x2679c..0x26964: the handler results are or-ed as a
		 * byte (andi 0xff); a handled event counts towards max_events, and
		 * max_events <= 0 drains the whole queue (blez -> loop).  The
		 * recovery kept all 32 bits and returned after the first
		 * handled event when max_events <= 0. */
		if ((acc & 0xff) == 0)
			continue;

		count++;

		if (max_events <= 0 || count < max_events)
			continue;

		return result;
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027300 origin=model_output original=sensor_fsm_clear */
int32_t sensor_fsm_clear(struct t20_fsm_sensor *fsm)
{
	/* Exact OEM stores at 0x27308-0x27324. */
	fsm->field_e0 = 0x1a5e0;	/* OEM default, semantics unknown */
	fsm->calibrate_count_de = 0;
	fsm->sensor_mode = 0;
	fsm->output_height = 0x438;	/* 1080 lines */
	fsm->field_f0 = 0;
	fsm->field_f2 = 0;
	return 0x438;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000273ac origin=model_output original=sensor_fsm_switch_state */
uint32_t sensor_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state)
{
	struct t20_fsm_sensor *fsm = (struct t20_fsm_sensor *)fsm_ptr;
	int32_t old_state = fsm->hdr.state;
	uint32_t result;

	if (new_state == old_state)
		return old_state;

	fsm->hdr.state = new_state;

	if ((uint32_t)old_state >= 3) {
		if (old_state == 3)
			sensor_stop_calibrate();
		if ((uint32_t)new_state < 3) {
			apical_isp_raise_event(fsm->hdr.isp, 0x10);
			result = 2;
		} else {
			result = 3;
		}
	} else if ((uint32_t)new_state < 3) {
		result = 2;
	} else {
		apical_isp_raise_event(fsm->hdr.isp, 0xf);
		result = 3;
	}

	if ((uint32_t)new_state < 3) {
		uint8_t count;

		if (new_state != 2)
			return result;

		sensor_update_black(fsm_ptr);
		count = fsm->calibrate_count_de;
		if (count)
			fsm->calibrate_count_de = count - 1;
		else
			apical_isp_raise_event(fsm->hdr.isp, 0xc);

		result = 1;
		if (fsm->field_f0 == 1) {
			result = apical_isp_raise_event(fsm->hdr.isp, 0x11);
			fsm->field_f0 = 0;
		}
		return result;
	}

	if (new_state == 3) {
		fsm->calibrate_countdown = 0xa;
		sensor_start_calibrate();
		return 0;
	}

	result = 5;
	if (new_state == 4) {
		result = sensor_hw_init(fsm_ptr);
		fsm->field_d8 = 0;
	} else if (new_state == 5) {
		return sensor_sw_init(fsm_ptr);
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027540 origin=model_output original=sensor_fsm_process_state */
uint32_t sensor_fsm_process_state(int32_t *fsm_ptr)
{
	struct t20_fsm_sensor *fsm = (struct t20_fsm_sensor *)fsm_ptr;
	int32_t state = fsm->hdr.state;
	uint32_t (*switch_fn)(int32_t *, int32_t) = sensor_fsm_switch_state;
	int32_t new_state;

	for (;;) {
		int32_t idx = state - 1;

		if ((uint32_t)idx >= 6u)
			return 0;

		switch (idx) {
		case 0:
			/* Nothing to do until the external flag is raised. */
			if (fsm->field_d8 == 0)
				return 0;
			new_state = 6;
			break;
		case 1:
		case 4:
			new_state = 1;
			break;
		case 2:
			/* Hold in the calibrate state while frames remain. */
			if (fsm->calibrate_countdown != 0)
				return fsm->calibrate_countdown;
			new_state = 1;
			break;
		case 3:
			new_state = 5;
			break;
		case 5:
			/* wait for the next event while the flag is set
			 * (stock 0x26c50 returns, openimp #1957) */
			if (fsm->field_d8 != 0)
				return fsm->field_d8;
			new_state = 1;
			break;
		}

		switch_fn(fsm_ptr, new_state);
		state = new_state;
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027604 origin=model_output original=sensor_fsm_process_event */
int32_t sensor_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	struct t20_fsm_sensor *sfsm = (struct t20_fsm_sensor *)fsm_ptr;
	int32_t state;
	int32_t next;

	/* every handled event leaves the loop with the next state set */
	do {
		if (event == 11) {
			state = fsm->state;
			if (state == 1) {
				sensor_load_vars();
				next = 2;
				continue;
			} else if (state == 3) {
				/* stock 0x26d24: count down and stay in the calibrate state */
				sfsm->calibrate_countdown -= 1;
				sensor_fsm_process_state(fsm_ptr);
				return 1;
			} else {
				return 0;
			}
		} else if ((uint32_t)event < 12u) {
			if (event != 3)
				return 0;
			state = fsm->state;
			if (state == 1) {
				APICAL_WRITE_32(0x130, APICAL_READ_32(0x130) & 0xfffffff8);
				next = 4;
				continue;
			} else {
				return 0;
			}
		} else if (event == 14) {
			state = fsm->state;
			if (state == 1) {
				next = 3;
				continue;
			} else {
				return 0;
			}
		} else {
			if (event != 17)
				return 0;
			state = fsm->state;
			if (state == 1) {
				next = 5;
				continue;
			} else {
				return 0;
			}
		}
	} while (0);

	sensor_fsm_switch_state(fsm_ptr, next);
	sensor_fsm_process_state(fsm_ptr);
	return 1;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028dd0 origin=model_output original=flash_fsm_clear */
int32_t flash_fsm_clear(void *fsm_ptr)
{
	struct t20_fsm_flash *fsm = (struct t20_fsm_flash *)fsm_ptr;

	fsm->sequence_step = 0;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028e5c origin=model_output original=flash_fsm_switch_state */
void flash_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if (new_state == fsm->state)
		return;

	fsm->state = new_state;

	/*
	 * OEM 0x28e5c tail-jumps to the state handler with a0 (= fsm_ptr)
	 * unchanged.  This used to be an inline "jr" that only worked at -O0
	 * (a leaf without frame, a0 still holding fsm_ptr); at -Os the asm
	 * output may be allocated to a0 and the handler would get its own address.
	 */
	if (new_state == 0)
		flash_initialize(fsm_ptr);
	else if (new_state == 2)
		flash_processing((struct t20_fsm_flash *)fsm_ptr);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028e9c origin=model_output original=flash_fsm_process_state */
void flash_fsm_process_state(int32_t *fsm)
{
	volatile int32_t state = t20_hdr(fsm)->state;

	while (1) {
		if (state == 0)
			state = 3;
		else if (state != 2)
			return;
		else
			state = 1;

		flash_fsm_switch_state(fsm, state);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028f0c origin=model_output original=flash_fsm_process_event */
int32_t flash_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t state;

	if (event == 9) {
		state = fsm->state;
		if (state == 3) {
			((void **)fsm_ptr)[1] = (void *)1;
			flash_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event == 10) {
		state = fsm->state;
		if (state == 1) {
			((void **)fsm_ptr)[1] = (void *)3;
			flash_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event == 8) {
		state = fsm->state;
		if (state == 1) {
			flash_fsm_switch_state(fsm_ptr, 2);
			flash_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	}
	return 0;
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

/* WHOLE_DRIVER_CANDIDATE fn_00000000000291a0 origin=fragment_seed original=general_fsm_clear */
T20_NO_STORE_MERGE int32_t general_fsm_clear(struct t20_fsm_general *fsm)
{
	/* Register API idle: address 0, 8-bit access, no source selected. */
	fsm->register_address = 0;
	fsm->register_size = 8;
	fsm->register_source = 0;
	fsm->field_20 = 0;
	fsm->field_22 = 0;
	fsm->wdr_mode = 0;
	fsm->antifog_preset = 0;
	fsm->antifog_on = 0;
	fsm->wdr_mode_request = 0;
	fsm->exposure_guard_ready = 0;
	fsm->extreme_streak = 0;

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000291d4 origin=model_output original=general_request_interrupt */
int32_t general_request_interrupt(int32_t *fsm, int32_t mask)
{
	return t20_fsm_request_interrupt(fsm, mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029258 origin=model_output original=general_fsm_switch_state */
void general_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if (new_state == fsm->state)
		return;

	fsm->state = new_state;

	if (new_state != 0)
		return;

	general_initialize(fsm_ptr);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029284 origin=model_output original=general_fsm_process_state */
int32_t general_fsm_process_state(int32_t *fsm)
{
	int32_t result = t20_hdr(fsm)->state;

	if (result != 0)
		return result;

	general_fsm_switch_state(fsm, 1);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000292a4 origin=fragment_seed original=general_fsm_process_event */
int32_t general_fsm_process_event(int32_t *fsm, int32_t event)
{
	(void)fsm;
	(void)event;
	return 0;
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000002ae78 origin=model_output original=sensor_init_output */
int32_t sensor_init_output(void *sensor, int32_t height)
{
	struct t20_fsm_sensor *s = sensor;
	uint16_t val = s->ctrl.param.active.height;

	if (height != 720) {
		if (height != 1080) {
			height = 1080;
			if (val < 1080)
				height = 720;
		} else {
			height = 1080;
		}
	}

	int32_t result = (int32_t)val < height ? 1 : 0;

	if (result != 0)
		height = 720;

	s->output_height = (uint16_t)height;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002aeb8 origin=model_output original=sensor_hw_init */
int32_t sensor_hw_init(int32_t *sensor_fsm)
{
	struct t20_fsm_sensor *sensor = (struct t20_fsm_sensor *)sensor_fsm;
	struct t20_sensor_control *ctrl;
	struct t20_sensor_param *param;
	int32_t reg;
	int32_t gain;

	reg = APICAL_READ_32(0x130);
	APICAL_WRITE_32(0x130, (reg & 0xfffffff8) | 2);

	ctrl = &sensor->ctrl;
	sensor_init((void *)ctrl);

	sensor->field_d0 = 0;

	ctrl->sbus.p_control = ((struct t20_isp_ctx *)sensor->hdr.isp)->fw;

	init_sensor_interface();

	sensor->isp_sbus.p_control = ((struct t20_isp_ctx *)sensor->hdr.isp)->fw;

	reset_sensor_interface();

	param = &sensor->ctrl.param;

	sensor->ctrl.hw_reset_enable();

	load_sensor_interface();

	usleep_range(0x3e8, 0x44c);

	sensor->ctrl.hw_reset_disable();

	usleep_range(0x3e8, 0x44c);

	sensor->ctrl.set_mode(&ctrl->sbus, sensor->sensor_mode, param);
	sensor->ctrl.set_wdr_mode(&ctrl->sbus, 0, param);
	sensor->ctrl.disable_isp(&ctrl->sbus);

	gain = sensor->ctrl.param.again_log2_max;
	stab.global_max_sensor_analog_gain =
		(uint8_t)(((gain >> 0xa) & 1) + (gain >> 0xb));

	gain = sensor->ctrl.param.dgain_log2_max;
	stab.global_max_sensor_digital_gain =
		(uint8_t)(((gain >> 0xa) & 1) + (gain >> 0xb));

	return (int32_t)(int32_t *)&stab;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b268 origin=model_output original=sensor_sw_init */
int32_t sensor_sw_init(int32_t *fsm)
{
	struct t20_fsm_sensor *s = (struct t20_fsm_sensor *)fsm;
	uint16_t width = s->ctrl.param.active.width;
	uint16_t height = s->ctrl.param.active.height;
	uint32_t (*configure)(void *, int32_t, int32_t);
	uint32_t setup;

	APICAL_WRITE_32(0x10,
		(APICAL_READ_32(0x10) & 0xffff0000) | width);
	APICAL_WRITE_32(0x14,
		(APICAL_READ_32(0x14) & 0xffff0000) | height);
	APICAL_WRITE_32(0x110,
		(APICAL_READ_32(0x110) & 0xffff0000) | width);
	APICAL_WRITE_32(0x118,
		(APICAL_READ_32(0x118) & 0xffff0000) | width);
	APICAL_WRITE_32(0x124,
		(APICAL_READ_32(0x124) & 0xffff0000) | height);

	sensor_init_output(fsm, s->output_height);

	configure = (void *)s->ctrl.read_black_pedestal;
	setup = configure(&s->ctrl, 0, 0);
	apical_wdr_fs_isp_setup(setup);

	APICAL_WRITE_32(0x130,
		(APICAL_READ_32(0x130) & 0xfffffff8) | 1);
	return sensor_update_black(fsm);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b3ac origin=model_output original=sensor_load_vars */
int32_t sensor_load_vars(void)
{
	int32_t status = 0;
	int32_t retry = 0;

	if (status < 0)
		retry = 1;

	return retry;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b3b4 origin=model_output original=sensor_start_calibrate */
void sensor_start_calibrate(void)
{
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b3bc origin=model_output original=sensor_stop_calibrate */
int32_t sensor_stop_calibrate(void)
{
	/* Calibration stop hook: no sensor state to release in this build. */
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002bf2c origin=model_output original=fifo_push */
uint32_t fifo_push(uint32_t rg_in, uint32_t bg_in)
{
	uint32_t rg = rg_in & 0xffff;
	uint32_t bg = bg_in & 0xffff;
	uint32_t depth = *(uint8_t *)(uintptr_t)_GET_UCHAR_PTR(262);

	if (depth == 0) {
		fifo_rg_avg = rg;
		fifo_gb_avg = bg;
	} else if (fifo_rg_avg == 0 && fifo_gb_avg == 0) {
		fifo_rg_avg = depth * rg;
		fifo_gb_avg = depth * bg;
	} else {
		fifo_rg_avg = rg + fifo_rg_avg - fifo_rg_avg / depth;
		fifo_gb_avg = bg + fifo_gb_avg - fifo_gb_avg / depth;
	}
	return depth;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002fed0 origin=model_output original=write_to_flash_output_port */
int32_t write_to_flash_output_port(int32_t value)
{
	return APICAL_WRITE_32(0x2024, (APICAL_READ_32(0x2024) & 0xffff0000) | value);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002ff18 origin=model_output original=flash_initialize */
int32_t flash_initialize(struct t20_fsm_flash *flash)
{
	flash->state = 0x58;

	/*
	 * Clear the upper 16 bits of the eight consecutive global registers
	 * 0x2020..0x203c.  Two read-modify-write steps per register are
	 * intentional (0xffff0000, then bit 16 cleared as well), as in the
	 * OEM routine.
	 */
	flash_clear_bits(0x2020, 0xffff0000);
	flash_clear_bits(0x2020, 0xfffeffff);
	flash_clear_bits(0x2024, 0xffff0000);
	flash_clear_bits(0x2024, 0xfffeffff);
	flash_clear_bits(0x2028, 0xffff0000);
	flash_clear_bits(0x2028, 0xfffeffff);
	flash_clear_bits(0x202c, 0xffff0000);
	flash_clear_bits(0x202c, 0xfffeffff);
	flash_clear_bits(0x2030, 0xffff0000);
	flash_clear_bits(0x2030, 0xfffeffff);
	/* OEM 0x2f6b8: register 0x2034 (the recovery used the address of a
	 * format string here) */
	flash_clear_bits(0x2034, 0xffff0000);
	flash_clear_bits(0x2034, 0xfffeffff);
	flash_clear_bits(0x2038, 0xffff0000);
	flash_clear_bits(0x2038, 0xfffeffff);
	flash_clear_bits(0x203c, 0xffff0000);
	return APICAL_WRITE_32(0x203c, APICAL_READ_32(0x203c) & 0xfffeffff);
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000300ac origin=model_output original=flash_processing */
int32_t flash_processing(struct t20_fsm_flash *fl)
{
uint8_t state = fl->state;
int32_t result;
struct t20_isp_ctx *isp;
uint8_t sequence_step;
int32_t exposure_log2, reference_log2, ref_delta, ref_delta_abs;
int32_t last_log2, last_delta, last_delta_abs;
int32_t delta_limit;
int32_t blend, blend_step;
uint8_t *flash_rg, *flash_bg;
uint8_t old_red, old_blue, target_red, target_blue;
int32_t delta_red, delta_blue;

if (state == 0x59) {
	return write_to_flash_output_port(1);
}

if (state != 0x5a) {
	return write_to_flash_output_port(0);
}

isp = fl->hdr.isp;
sequence_step = fl->sequence_step;

if (sequence_step == 0) {
	fl->sequence_step = 1;
	fl->ref_val = isp->ae.exposure_log2;
	stab.global_manual_awb = 1;
	isp->awb.ccm_transition_steps = 1;
	isp->awb.light_source_hold_frames = 1;
	write_to_flash_output_port(1);
	fl->count = 0;
	result = isp->ae.exposure_log2;
} else if (sequence_step == 1) {
	exposure_log2 = isp->ae.exposure_log2;
	reference_log2 = fl->ref_val;
	ref_delta = exposure_log2 - reference_log2;
	ref_delta_abs = (ref_delta >> 31) ^ ref_delta;
	ref_delta_abs -= (ref_delta >> 31);

	last_log2 = fl->last_val;
	last_delta = last_log2 - exposure_log2;
	last_delta_abs = (last_delta >> 31) ^ last_delta;
	last_delta_abs -= (last_delta >> 31);

	delta_limit = ref_delta_abs / 1000;

	if (delta_limit < last_delta_abs || fl->count >= 0x10) {
		result = isp->ae.exposure_log2;
	} else {
		/* Blend towards the flash white-balance targets. */
		blend = (ref_delta_abs << 8) / 0x61a80;
		blend_step = 0x100;
		if (blend < 0x101)
			blend_step = blend;

		flash_rg = (uint8_t *)_GET_UCHAR_PTR(T20_CAL_FLASH_RG);
		flash_bg = (uint8_t *)_GET_UCHAR_PTR(T20_CAL_FLASH_BG);
		old_red = stab.global_awb_red_gain;
		old_blue = stab.global_awb_blue_gain;
		target_red = *flash_rg;
		target_blue = *flash_bg;

		delta_red = (int32_t)target_red - (int32_t)old_red;
		delta_blue = (int32_t)target_blue - (int32_t)old_blue;

		stab.global_awb_red_gain = (uint8_t)((delta_red * blend_step) >> 8) + old_red;
		stab.global_awb_blue_gain = (uint8_t)((delta_blue * blend_step) >> 8) + old_blue;

		fl->sequence_step = 2;
		result = isp->ae.exposure_log2;
	}
} else if (sequence_step < 6) {
	fl->count += 1;
	fl->sequence_step = sequence_step + 1;
	result = isp->ae.exposure_log2;
} else {
	stab.global_manual_awb = 0;
	fl->sequence_step = 0;
	isp->awb.ccm_transition_steps = 0x23;
	isp->awb.light_source_hold_frames = 0xf;
	apical_isp_raise_event(fl->hdr.isp, 0xa);
	write_to_flash_output_port(0);
	result = isp->ae.exposure_log2;
}

fl->last_val = result;
return result;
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
