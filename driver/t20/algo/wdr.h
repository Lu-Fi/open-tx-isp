/* T10 / T20 firmware, what other topics use of wdr: WDR modes and stitching.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_WDR_H
#define TX_ISP_T20_WDR_H

/* 0 linear, 1 frame stitching, 2 native */
static inline uint8_t t20_wdr_mode(const struct t20_isp_ctx *isp)
{
	return isp->general.wdr_mode;
}

extern int32_t apical_interrupt_fpga_frame_wdr(int32_t *fsm_ptr);
extern int32_t wdr_mode(void *ctx, int32_t value, char direction, int32_t *result);
T20_FW_FN int32_t cmos_update_wdr_mode(void);
extern int32_t apical_switch_wdr_mode(uint32_t wdr_mode);
extern int32_t general_set_wdr_mode(int32_t *fsm);
extern uint32_t stitching_error_calculate(int32_t *fsm);
extern int32_t apical_wdr_fs_isp_setup(int32_t black_level);

#endif
