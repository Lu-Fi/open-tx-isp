/* T10 / T20 firmware, what other topics use of chan: frame channels: crop, scaler, output modes, flip, image stabilisation (DIS).  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_CHAN_H
#define TX_ISP_T20_CHAN_H

extern int32_t disable_all_frame_buffers(void);
extern int32_t apical_interrupt_frame_buffer_fr(int32_t *fsm_ptr);
extern int32_t apical_interrupt_frame_buffer_ds(int32_t *fsm_ptr);
extern int32_t apical_interrupt_frame_buffer_ds2(int32_t *fsm_ptr);
extern int32_t apical_loop_buffer_init(int32_t *buf, int32_t data, int32_t size);
extern uint32_t apical_loop_buffer_read_u8(void *buffer, int32_t offset);
extern int32_t apical_loop_buffer_write_u8(int32_t *buffer, int32_t offset, char value);
extern int32_t get_apical_api_buffer(void);
T20_FW_FN uintptr_t t20_api_buffer_set(uint32_t size);
extern int32_t system_dis_x(int32_t unused, int16_t value, char direction, int32_t *ret_value);
extern int32_t system_dis_y(int32_t unused, int16_t value, char direction, int32_t *ret_value);
extern int32_t fr_pipe_status(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t ds1_pipe_status(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t ds2_pipe_status(int32_t unused_ctx, int32_t value, char direction, int32_t *result);
extern int32_t resolution_active_image(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t image_resize_enable(void *api, int32_t value, char direction, uint32_t *result_out);
extern int32_t image_resize_width(void *api, int32_t value, char direction, uint32_t *result_out);
extern int32_t image_resize_height(void *api, int32_t value, char direction, uint32_t *result_out);
extern int32_t image_crop_xoffset(void *api, int32_t value, char direction, uint32_t *result);
extern int32_t image_crop_yoffset(void *api, int32_t value, char direction, uint32_t *result);
extern int32_t dis_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t orientation_hflip(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t orientation_vflip(void *api, int32_t value, char direction, int32_t *result_out);
extern uint32_t apical_api_read_buffer(void *dest);
extern int32_t buffer_data_type(int32_t unused_ctx, int32_t value, char direction, uint32_t *result);
extern int32_t crop_fsm_process_interrupt(int32_t *fsm_ptr, char irq);
extern int32_t crop_fsm_clear(void);
extern int32_t crop_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state);
extern int32_t crop_fsm_process_state(int32_t *fsm);
extern int32_t crop_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern int32_t dis_fsm_clear(struct t20_fsm_dis *fsm);
extern void dis_fsm_switch_state(int32_t *fsm, int32_t new_state);
extern void dis_fsm_process_state(int32_t *fsm);
extern int32_t dis_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern int32_t dis_fsm_process_interrupt(int32_t *fsm_ptr, char irq);

#endif
