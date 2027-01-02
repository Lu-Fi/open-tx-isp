/* T10 / T20 firmware, what other topics use of util: fixed point, logarithm, interpolation.  Included by tx_isp_t20_int.h. */
#ifndef TX_ISP_T20_UTIL_H
#define TX_ISP_T20_UTIL_H

extern uint32_t calc_modulation_u16(uint16_t val, uint16_t *table, int32_t count);
extern uint32_t calc_adjust_modulation_u16(uint32_t x, uint32_t target_min,
	uint32_t target_max, uintptr_t table, uint32_t count);
extern uint32_t calc_scaled_modulation_u16(int16_t x, int16_t target_min,
	int16_t target_max, int16_t *table, int32_t count);
extern uint32_t calc_equidistant_modulation_u16(uint16_t pos, uint16_t *table, uint16_t len);
extern uint32_t math_exp2(int32_t value, char in_frac_bits, char out_frac_bits);
extern int32_t sqrt32(int32_t value);
extern uint32_t log16(uint32_t value);
extern int32_t math_log2(uint32_t value, char iter_bits, char out_frac_bits);
extern int32_t interpl(int32_t x0, int32_t x1, int32_t y0, int32_t x2, int32_t y1);
extern struct t20_awb_point *init_interp_2d_point(struct t20_awb_point *point, int32_t x_idx, int32_t y_idx, void *table, int16_t *x_axis, int16_t *y_axis);
extern int32_t get_index(int32_t value, void *axis_ptr);
extern struct t20_awb_point *init_interp_2d_point_LUT(struct t20_awb_point *point, int32_t x_idx, int32_t y_idx, int32_t x_start, int16_t x_end, int16_t x_step, int16_t y_start, int16_t y_end, int16_t y_step, void *table);
extern int32_t compute_weight(int32_t ratio, int32_t offset, void *valid_flags, int32_t *weights, void *factors, void *fsm);

#endif
