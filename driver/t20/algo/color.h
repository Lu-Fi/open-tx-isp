/* T10 / T20 firmware, what other topics use of color: colour matrix, saturation, YUV matrix.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_COLOR_H
#define TX_ISP_T20_COLOR_H

/* light source and colour matrix in use */
static inline uint8_t t20_color_light_source(const struct t20_isp_ctx *isp)
{
	return isp->color_matrix.applied_light_source;
}

static inline uint8_t t20_color_ccm(const struct t20_isp_ctx *isp)
{
	return isp->color_matrix.ccm_to;
}

static inline void t20_color_blend_steps(struct t20_isp_ctx *isp, uint8_t steps)
{
	isp->color_matrix.ccm_steps = steps;
}

/* AWB: another light source, blend to its matrix within so many frames */
static inline void t20_color_change_ccm(struct t20_isp_ctx *isp, uint8_t source, uint8_t ccm, uint8_t frames)
{
	isp->color_matrix.previous_light_source = isp->color_matrix.applied_light_source;
	isp->color_matrix.applied_light_source = source;
	isp->color_matrix.ccm_from = isp->color_matrix.ccm_to;
	isp->color_matrix.ccm_to = ccm;
	isp->color_matrix.ccm_countdown = frames;
}

/* scene mode: a matrix by hand, nine values */
static inline void t20_color_manual(struct t20_isp_ctx *isp, int on)
{
	isp->color_matrix.manual_matrix_enabled = on;
}

static inline void t20_color_manual_set(struct t20_isp_ctx *isp, int i, int value)
{
	isp->color_matrix.manual_matrix[i] = value;
}

extern int32_t system_manual_saturation(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_saturation_target(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t brightness_strength(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t saturation_strength(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t color_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern void color_matrix_fsm_process_interrupt(void);
extern int32_t color_matrix_update(int32_t *fsm_words);
extern int32_t color_matrix_change_CCMs(int32_t *fsm_words);
extern T20_NO_STORE_MERGE int32_t color_matrix_fsm_clear(struct t20_fsm_color_matrix *fsm);
extern int color_matrix_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state);
extern void color_matrix_fsm_process_state(int32_t *fsm_ptr);
extern int32_t color_matrix_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern T20_NO_STORE_MERGE int32_t matrix_yuv_fsm_clear(void *fsm_ptr);
extern int32_t matrix_yuv_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state);
extern void matrix_yuv_fsm_process_state(int32_t *fsm);
extern int32_t matrix_yuv_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern int32_t fr_output_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t ds1_output_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t ds2_output_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t contrast_strength(void *ctx, int32_t value, char direction, int32_t *result);

#endif
