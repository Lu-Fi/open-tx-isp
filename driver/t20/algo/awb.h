/* T10 / T20 firmware, what other topics use of awb: white balance: zone statistics, AWB state machine, compact AWB, manual gains.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_AWB_H
#define TX_ISP_T20_AWB_H

/* openimp #2606: the white balance at the stream-off */
struct t20_awb_kept {
	int32_t wb_log2[4];	/* the frame start writes the gains from here (t20_simple_awb=0) */
	uint32_t red_q8, blue_q8, red_sum, blue_sum;
	bool compact;		/* or from the gains of the compact AWB, with its red / blue result */
	bool manual;		/* these are the manual gains: red / blue are not what they hold */
};
T20_FW_FN void t20_awb_compact_gains(int16_t *wb_gain);
T20_FW_FN void t20_awb_trace_gains(const struct t20_isp_ctx *isp);
T20_FW_FN void t20_awb_ae_frame(bool stable);
T20_FW_FN bool t20_awb_ccm_ran(void);
T20_FW_FN void t20_awb_ccm_frame_done(void);
T20_FW_FN void t20_awb_keep(const struct t20_isp_ctx *isp, struct t20_awb_kept *kept);
T20_FW_FN void t20_awb_resume(struct t20_isp_ctx *isp, const struct t20_awb_kept *kept, const uint32_t *gain, bool filter);

/* filtered colour temperature, K */
static inline int32_t t20_awb_color_temp(const struct t20_isp_ctx *isp)
{
	return isp->awb.color_temp;
}

/* gain of one of the four channels from the OEM graph, log2 Q16 */
static inline int32_t t20_awb_gain_log2(const struct t20_isp_ctx *isp, int channel)
{
	return isp->awb.wb_log2[channel];
}

static inline uint32_t t20_awb_roi(const struct t20_isp_ctx *isp)
{
	return isp->awb.roi;
}

/* flash sequence: how fast the colours follow a new light */
static inline void t20_awb_set_speed(struct t20_isp_ctx *isp, uint32_t ccm_steps, uint32_t hold_frames)
{
	isp->awb.ccm_transition_steps = ccm_steps;
	isp->awb.light_source_hold_frames = hold_frames;
}

extern int32_t apical_interrupt_awb_stats(int32_t *fsm_ptr);
extern int32_t awb_roi_part_2(void *ctx_ptr, int32_t roi, int32_t *ret);
extern int32_t system_manual_awb(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_awb_red_gain(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t system_awb_blue_gain(int32_t unused, char value, char direction, int32_t *ret_value);
extern int32_t awb_mode(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t awb_red_gain(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t awb_blue_gain(void *ctx, int32_t value, char direction, int32_t *result);
extern int32_t awb_temperature(void *ctx, int32_t unused_value, char direction, int32_t *result);
extern int32_t awb_roi(uintptr_t ctx_addr, uint32_t roi, uint32_t direction, uintptr_t ret_addr);
extern int awb_range_low(void *api, int color_temp, char direction, int32_t *result_out);
extern int awb_range_high(void *api, int value, char direction, int32_t *result_out);
extern int32_t awb_freeze(int32_t unused_ctx, int32_t value, char direction, uint32_t *result);
extern int32_t AWB_fsm_clear(uintptr_t fsm_addr);
extern int32_t AWB_request_interrupt(int32_t *fsm, int32_t mask);
extern int32_t AWB_fsm_switch_state(int32_t *fsm, int32_t new_state);
extern int32_t AWB_fsm_process_state(int32_t *fsm_ptr);
extern int32_t AWB_fsm_process_event(int32_t *fsm_ptr, int32_t event);
extern int32_t AWB_fsm_process_interrupt(int32_t *fsm_ptr, char irq);

#endif
