/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p1873": tiziano_ae_init (driver/t31/tx_isp_tuning.c, extracted) vs the vendor
 * tx-isp-t31.ko 0x54208 (openimp #1873).  Every callee is a recorded call (the limit / parameter loaders, both
 * statistics-window setters, the sensor setters, the ISP digital-gain registers, the interrupt and event hooks, the
 * anti-flicker table); the vendor's fix_point_mult3_32 runs.  Compared globals: histogram records, tisp_ae_ctrls
 * (start EV in [9]), ae_ctrls, _flicker_t (frame timing in [1..3]), ae_comp_default and the minimum lines the
 * vendor stores through IspAeExp[4] (our ae_exp_th.data[4], moved by the wrapper).
 * The vendor passes the statistics windows it reads from IspAe0WmeanParam[9] / IspAe1WmeanParam[9]; ours passes
 * _ae_parameter directly (tiziano_ae_para_addr points both there): the recorded argument is 1 = "_ae_parameter". */
#include <stdint.h>
#include <stddef.h>
#include "tx_isp_t31_fixvendor.h"
typedef uint32_t u32;
typedef int irqreturn_t;
static inline u32 fix_point_mult3_32(u32 q, u32 a, u32 b, u32 c) { return t31_vendor_fixmul3_u32(q, a, b, c); }
extern void *memset(void *d, int c, size_t n);
extern void *memcpy(void *d, const void *s, size_t n);
#define pr_info(...) do { } while (0)
/* sensor attribute words, as driver/t31/include/tx_isp_core.h (TISP_SI_WORD_FPS 0xb, TISP_SI_WORD_TOTAL_SIZE 0xf) */
struct tisp_sensor_info_blob { u32 words[24]; } sensor_info;
#define tisp_si_fps(i) ((i)->words[0xb])
#define tisp_si_total_width(i) ((i)->words[0xf] & 0xffff)
#define tisp_si_total_height(i) ((i)->words[0xf] >> 16)
extern int tiziano_ae_init_exp_th(void);
extern void tisp_set_sensor_integration_time(uint32_t time);
extern uint32_t tisp_set_sensor_analog_gain(uint32_t gain);
extern void tisp_set_sensor_integration_time_short(uint32_t time);
extern uint32_t tisp_set_sensor_analog_gain_short(uint32_t gain);
extern int system_reg_write_ae(int ae_id, uint32_t reg, uint32_t value);
extern int system_irq_func_set(int index, irqreturn_t (*handler)(int irq, void *dev_id));
extern int tisp_event_set_cb(int event_id, void *callback);
extern int bo_set_hardware_param(int ae_index, int is_ae_parameter, int shortcut);
irqreturn_t ae0_interrupt_hist_wrapper(int irq, void *dev_id) { return 0; }
irqreturn_t ae0_interrupt_static_wrapper(int irq, void *dev_id) { return 0; }
irqreturn_t ae1_interrupt_hist_wrapper(int irq, void *dev_id) { return 0; }
irqreturn_t ae1_interrupt_static_wrapper(int irq, void *dev_id) { return 0; }
int tisp_ae0_process(void) { return 0; }
void tisp_ae1_process(void) { }
struct ae_parameter { uint32_t data[42]; } _ae_parameter;
#define tiziano_ae_set_hardware_param(i, p, s) bo_set_hardware_param(i, (p) == _ae_parameter.data, s)
struct ae_result { uint32_t data[6]; } _ae_result;
struct ae_exp_th { uint32_t data[20]; } ae_exp_th;
struct ae_point_pos { uint32_t data[2]; } _AePointPos;
struct flicker_t { uint32_t data[6]; } _flicker_t;
struct deflick_lut { uint32_t data[120]; } _deflick_lut;
struct nodes_num { uint32_t data[8]; } _nodes_num;
struct ae_comp_param { uint32_t data[4]; } ae_comp_param;
#define data_a0c08 (ae_comp_param.data[2])
uint8_t tisp_ae_hist[0x42c], tisp_ae_hist_last[0x42c];
uint32_t tisp_ae_ctrls[38], ae_ctrls[4];
uint32_t ta_custom_en, ae_wdr_mode, ae_comp_default;
uint32_t *bo_IspAeExp[16];
uint32_t bo_wm0, bo_wm1;	/* stand in for the vendor's window pointers (always "_ae_parameter") */
#include "t31_extract.h"
int bo_tiziano_ae_init(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
	int ret;

	ae_exp_th.data[4] = *bo_IspAeExp[4];
	ret = tiziano_ae_init(a0, a1, a2);
	*bo_IspAeExp[4] = ae_exp_th.data[4];
	return ret;
}
