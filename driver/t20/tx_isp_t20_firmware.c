/*
 * Apical firmware of the T10 / T20 ISP: exposure, white balance, IQ tables,
 * state machines.  Read from the stock tx-isp-t20.ko (3.10.14); the SDK parts
 * of the driver are in sdk/.
 */
#include "tx_isp_t20_kernel.h"

#include "../include/tx_isp/tx_isp_math.h"
#include "../include/tx_isp/tx_isp_modulation.h"
#include "tx_isp_t20_ae_max.h"
#include "tx_isp_t20_fsm.h"

/* openimp #2744: isp_clk is a parameter of sdk/source/apical-isp/tx-isp-core.c: a second one of that name stops the module load */

/* Temporary bring-up aid: identify the last completed FSM before a
 * recovered handler stalls the non-preemptible T20 kernel. */
#ifdef TX_ISP_NO_TRACE
#define t20_trace_events 0	/* TX_ISP_TRACE=n: traces compiled out */
#else
static int t20_trace_events;
#endif
/* OEM AWB progress counters, printed with the T20AWB cmos trace line */
static unsigned int t20_awb_ev[20], t20_awb_irq4, t20_awb_switch[12];
#ifndef TX_ISP_NO_TRACE
module_param(t20_trace_events, int, 0644);
MODULE_PARM_DESC(t20_trace_events, "trace T20 firmware event dispatch");
#endif
/* T20FW bring-up progress lines (stream start, mesh/WDR reload): the vendor
 * prints none; compiled out with TX_ISP_NO_TRACE, else behind t20_trace_events. */
#define t20fw_trace(...) do { if (t20_trace_events) printk(KERN_INFO __VA_ARGS__); } while (0)
#ifdef TX_ISP_NO_TRACE
#define t20_fsm_irq_allow_mask 0xffU	/* bring-up switch, a parameter only with TX_ISP_TRACE=y */
#else
static unsigned int t20_fsm_irq_allow_mask = 0xff;
module_param(t20_fsm_irq_allow_mask, uint, 0644);
MODULE_PARM_DESC(t20_fsm_irq_allow_mask,
	"temporary T20 bring-up mask for firmware IRQ consumers");
#endif
#ifdef TX_ISP_NO_TRACE
#define t20_fsm_event_allow_mask 0x3fffU	/* bring-up switch, a parameter only with TX_ISP_TRACE=y */
#else
static unsigned int t20_fsm_event_allow_mask = 0x3fff;
module_param(t20_fsm_event_allow_mask, uint, 0644);
MODULE_PARM_DESC(t20_fsm_event_allow_mask,
	"temporary T20 bring-up mask for queued firmware event consumers");
#endif
#ifdef TX_ISP_NO_TRACE
#define t20_cmos_irq_stage 9U	/* bring-up switch, a parameter only with TX_ISP_TRACE=y */
#else
static unsigned int t20_cmos_irq_stage = 9;
module_param(t20_cmos_irq_stage, uint, 0644);
MODULE_PARM_DESC(t20_cmos_irq_stage,
	"temporary T20 bring-up limit for the CMOS frame-start path");
#endif
static unsigned int t20_cmos_trace_count;
/*
 * t20_simple_ae / t20_simple_awb / t20_park_fw_after_first_pass are load-time
 * only (0444): once the firmware thread has parked after its first pass it
 * leaves its loop, so a later switch to the OEM AE / AWB graph would find no
 * thread consuming the firmware events (stale exposure, openimp #627).  The
 * vendor has no such switch (its isp_fw_process never parks).
 */
/*
 * Default 0 (openimp #609, user decision 2026-11-17): the exposure runs the
 * vendor AE graph (ae_calculate_exposure -> CMOS allocators), as the vendor
 * firmware does; with the compact AWB (t20_simple_awb=1, measured in the
 * light box 2026-11-17 at 3000 / 5000 K) the firmware thread does not park.
 * t20_simple_ae=1 selects the compact histogram AE (the default before).
 */
static bool t20_simple_ae;
module_param(t20_simple_ae, bool, 0444);
MODULE_PARM_DESC(t20_simple_ae,
	"use bounded histogram AE instead of the recovered OEM AE state graph");

/* isp-m0 reports the limits of whichever AE owns the sensor. */
bool tx_isp_t20_compact_ae_enabled(void)
{
	return t20_simple_ae;
}

static bool t20_simple_nr = true;
module_param(t20_simple_nr, bool, 0644);
MODULE_PARM_DESC(t20_simple_nr,
	"apply gain-driven ISP denoise from the active IQ calibration tables");
static bool t20_simple_sharpen;
module_param(t20_simple_sharpen, bool, 0644);
MODULE_PARM_DESC(t20_simple_sharpen,
	"always apply gain-driven ISP sharpening from the compact AE (it already runs whenever the firmware thread is parked)");
extern bool tx_isp_t20_fw_parked(void);
/*
 * Colour-matrix updates since the last AE frame.  The OEM firmware runs
 * color_matrix_update() (CT-blended CCM with the gain-modulated or manual
 * saturation, LSC CT banks/blend and LSC strength) from the colour-matrix
 * FSM on every AE-statistics event 11, whether or not AWB found usable
 * zones.  With the firmware thread parked only the simple AWB called it,
 * after an AWB update with valid zones, so in dark/IR scenes the CCM,
 * saturation and LSC state froze.  The AE frame path below now runs it
 * once per frame unless the AWB already did.
 */
static unsigned int t20_ccm_awb_updates;
static unsigned int t20_ccm_frame_updates;
module_param(t20_ccm_frame_updates, uint, 0444);
static bool t20_simple_awb = true;
module_param(t20_simple_awb, bool, 0444);
MODULE_PARM_DESC(t20_simple_awb,
	"use bounded metering feedback instead of the recovered OEM AWB state graph");

bool tx_isp_t20_simple_awb_enabled(void)
{
	return t20_simple_awb;
}

/*
 * The firmware thread may park after its first pass only while the compact
 * AE and AWB own the sensor and the white balance: the OEM AE and AWB graphs
 * run from the firmware events the thread consumes (openimp #609).
 */
bool tx_isp_t20_fw_may_park(void)
{
	return t20_simple_ae && t20_simple_awb;
}

#ifdef TX_ISP_NO_TRACE
#define t20_simple_awb_static_only false	/* bring-up switch, a parameter only with TX_ISP_TRACE=y */
#else
static bool t20_simple_awb_static_only;
module_param(t20_simple_awb_static_only, bool, 0644);
MODULE_PARM_DESC(t20_simple_awb_static_only,
	"hold the four active IQ static-WB gains for bounded AWB diagnostics");
#endif
/* Read-only controller telemetry for bounded device-side AE experiments. */
static unsigned int t20_ae_last_mean;
module_param(t20_ae_last_mean, uint, 0444);
static unsigned int t20_ae_last_target;
module_param(t20_ae_last_target, uint, 0444);
static unsigned int t20_ae_last_raw_target;
module_param(t20_ae_last_raw_target, uint, 0444);
static unsigned int t20_ae_last_curve;
module_param(t20_ae_last_curve, uint, 0444);
static unsigned int t20_ae_last_population;
module_param(t20_ae_last_population, uint, 0444);
static int t20_ae_last_exposure_log2;
module_param(t20_ae_last_exposure_log2, int, 0444);
/* #246: ISP digital gain of the last compact AE frame (log2 <<16). */
static int t20_ae_last_isp_dgain_log2;
module_param(t20_ae_last_isp_dgain_log2, int, 0444);
static int t20_iridix_last_hist_factor;
module_param(t20_iridix_last_hist_factor, int, 0444);
static int t20_iridix_last_exposure_factor;
module_param(t20_iridix_last_exposure_factor, int, 0444);
static unsigned int t20_iridix_last_target;
module_param(t20_iridix_last_target, uint, 0444);
static unsigned int t20_iridix_last_minimum;
module_param(t20_iridix_last_minimum, uint, 0444);
static unsigned int t20_iridix_last_maximum;
module_param(t20_iridix_last_maximum, uint, 0444);
static unsigned int t20_iridix_last_full_strength_exposure;
module_param(t20_iridix_last_full_strength_exposure, uint, 0444);
static unsigned int t20_iridix_last_no_strength_exposure;
module_param(t20_iridix_last_no_strength_exposure, uint, 0444);
/* Read-only signatures of the three IQ tables uploaded to Iridix.  These are
 * deliberately sensor-agnostic: they report the active calibration payload
 * and never select or alter tuning.  Shape packs width in bits 31:16 and the
 * element count in bits 15:0. */
static unsigned int t20_iridix_rgb2rec709_signature;
module_param(t20_iridix_rgb2rec709_signature, uint, 0444);
static unsigned int t20_iridix_rgb2rec709_shape;
module_param(t20_iridix_rgb2rec709_shape, uint, 0444);
static unsigned int t20_iridix_rec709torgb_signature;
module_param(t20_iridix_rec709torgb_signature, uint, 0444);
static unsigned int t20_iridix_rec709torgb_shape;
module_param(t20_iridix_rec709torgb_shape, uint, 0444);
static unsigned int t20_iridix_asymmetry_signature;
module_param(t20_iridix_asymmetry_signature, uint, 0444);
static unsigned int t20_iridix_asymmetry_shape;
module_param(t20_iridix_asymmetry_shape, uint, 0444);
static unsigned int t20_iridix_lut_mode;
module_param(t20_iridix_lut_mode, uint, 0444);
static unsigned int t20_iridix_lut_init_count;
module_param(t20_iridix_lut_init_count, uint, 0444);
/*
 * The T20 frame-start ISR rewrites the four Bayer gain registers from its
 * exposure history on every frame.  Keep the compact AWB correction separate
 * from that transient hardware image and fold it back into the values written
 * by cmos_fsm_process_interrupt().  This is the same ordering constraint that
 * made AWB bring-up delicate on T31: statistics and frame-start IRQs are both
 * valid writers, so the persistent controller state cannot live in registers.
 */
static u32 t20_simple_awb_red_q8 = 0x100;
static u32 t20_simple_awb_blue_q8 = 0x100;
static u16 t20_simple_awb_gain_00 = 0x100;
static u16 t20_simple_awb_gain_01 = 0x100;
static u16 t20_simple_awb_gain_10 = 0x100;
static u16 t20_simple_awb_gain_11 = 0x100;
static u32 t20_simple_awb_red_target_sum;
static u32 t20_simple_awb_blue_target_sum;
static u16 t20_simple_awb_color_temperature = 5000;
static bool t20_simple_awb_initialized;
/* openimp #1092: AWB zone snapshot (IRQ) for the firmware-thread calculation */
/* own section: the lifted objects keep their .bss/.data offsets (de-lift check) */
#define T20_AWB1092_BSS __attribute__((section(".bss.t20_awb1092")))
static u32 t20_simple_awb_zone_stats[225 * 2] T20_AWB1092_BSS;
static int32_t *t20_simple_awb_pending_fsm T20_AWB1092_BSS;
static unsigned int t20_simple_awb_thread_runs T20_AWB1092_BSS;
module_param(t20_simple_awb_thread_runs, uint, 0444);
MODULE_PARM_DESC(t20_simple_awb_thread_runs,
	"compact AWB calculations run in the firmware thread (openimp #1092)");
/* the last update applied the manual/preset gains, not the AWB result */
static bool t20_simple_awb_manual_applied;
static unsigned int t20_simple_awb_updates;
static unsigned int t20_awb_stable_ae_frames;
module_param(t20_awb_stable_ae_frames, uint, 0444);
static bool t20_awb_feedback_ready;
module_param(t20_awb_feedback_ready, bool, 0444);
static unsigned int t20_awb_last_population;
module_param(t20_awb_last_population, uint, 0444);
static unsigned int t20_awb_last_rg;
module_param(t20_awb_last_rg, uint, 0444);
static unsigned int t20_awb_last_bg;
module_param(t20_awb_last_bg, uint, 0444);
static unsigned int t20_awb_last_red_q8 = 0x100;
module_param(t20_awb_last_red_q8, uint, 0444);
static unsigned int t20_awb_last_blue_q8 = 0x100;
module_param(t20_awb_last_blue_q8, uint, 0444);
static unsigned int t20_awb_last_gain_00 = 0x100;
module_param(t20_awb_last_gain_00, uint, 0444);
static unsigned int t20_awb_last_gain_01 = 0x100;
module_param(t20_awb_last_gain_01, uint, 0444);
static unsigned int t20_awb_last_gain_10 = 0x100;
module_param(t20_awb_last_gain_10, uint, 0444);
static unsigned int t20_awb_last_gain_11 = 0x100;
module_param(t20_awb_last_gain_11, uint, 0444);
static unsigned int t20_awb_last_color_temperature = 5000;
module_param(t20_awb_last_color_temperature, uint, 0444);
/* openimp #358: AWB updates that took the OEM "no zone counted" point */
static unsigned int t20_awb_fallback_updates;
module_param(t20_awb_fallback_updates, uint, 0444);
/*
 * AWB study item A' (openimp #1133, BEYOND VENDOR, default 0 = stock; T10 builds this file too):
 * awb_hold_last = 1 answers a "no zone counted" update with the last good weighted point instead of the
 * OEM calibrated point / 256 (driver/common/tx_isp_awb_hold.h: vendor object and addresses).  The CT stays
 * the filtered one of the held point (no_zone keeps t20_awb_ct_update off, as for the vendor point).
 */
#include "../common/tx_isp_awb_hold.h"
static unsigned int awb_hold_last;
module_param(awb_hold_last, uint, 0644);
MODULE_PARM_DESC(awb_hold_last, "oimp_awb_plus: AWB update without weighted zone: 0 = vendor calibrated fallback point (default), 1 = hold the last good point (beyond vendor)");
static struct tx_isp_awb_hold t20_awb_hold;
module_param_named(awb_hold_held, t20_awb_hold.held, uint, 0444);
/* oimp_awb_plus gray-world fallback and saturation weight on the Apical AWB (openimp #1133 C2 / C, default 0 = stock;
 * driver/common/tx_isp_awb_apical.h) */
#include "../common/tx_isp_awb_apical.h"
static unsigned int awb_gw_fallback;
module_param(awb_gw_fallback, uint, 0644);
MODULE_PARM_DESC(awb_gw_fallback, "oimp_awb_plus: AWB update without weighted zone: 0 = vendor calibrated point (default), 1 = gray world, 2 = hold the last good point, 3 = gray world, else hold (beyond vendor)");
static unsigned int awb_sat_weight;
module_param(awb_sat_weight, uint, 0644);
MODULE_PARM_DESC(awb_sat_weight, "oimp_awb_plus: saturated zones weigh less: 0 = vendor (default), 1 = min/max, 2 = min/mean (beyond vendor)");
static struct tx_isp_awb_apical_gw t20_awb_gw;
module_param_named(awb_gwfb_used, t20_awb_gw.used, uint, 0444);
module_param_named(awb_gwfb_gw_fail, t20_awb_gw.failed, uint, 0444);
/* oimp_dn_plus visible-light figure from the AWB zones (openimp #1307, beyond vendor, default 0 = off; T10 builds this file too) */
#include "../common/tx_isp_dn_vis_apical.h"
TX_ISP_DN_VIS_MODULE("T10/T20")
static struct tx_isp_dn_vis_apical t20_dn_vis_zones;
/* oimp_gamma_plus on the Apical gamma LUT (openimp #1337, beyond vendor, default = vendor LUT; T10 builds this file too) */
#include "../common/tx_isp_gamma_plus_apical.h"
static unsigned int t20_gamma_ev_knot[TX_ISP_GAMMA_PLUS_KNOTS] = TX_ISP_GAMMA_PLUS_KNOT_INIT;
static unsigned int t20_gamma_ev_str[TX_ISP_GAMMA_PLUS_KNOTS] = TX_ISP_GAMMA_PLUS_STR_INIT;
static struct tx_isp_gamma_plus t20_gamma_plus_st;
module_param_array_named(gamma_ev_knot, t20_gamma_ev_knot, uint, NULL, 0644);
MODULE_PARM_DESC(gamma_ev_knot, "oimp_gamma_plus: 10 EV knots (integration lines x gain, strictly increasing)");
module_param_array_named(gamma_ev_str, t20_gamma_ev_str, uint, NULL, 0644);
MODULE_PARM_DESC(gamma_ev_str, "oimp_gamma_plus: 10 gamma strengths 0..255 at the EV knots (all 255 = vendor LUT, default; below 255 beyond vendor)");
module_param_named(gamma_ev_fixed, t20_gamma_plus_st.fixed, uint, 0644);
MODULE_PARM_DESC(gamma_ev_fixed, "oimp_gamma_plus: 1 = a user gamma curve stopped the EV law (write 0 to resume)");
module_param_named(gamma_ev_strength, t20_gamma_plus_st.cur, uint, 0444);
module_param_named(gamma_ev_now, t20_gamma_plus_st.ev, uint, 0444);
module_param_named(gamma_ev_updates, t20_gamma_plus_st.updates, uint, 0444);
/* a user gamma curve (SetGammaAttr with a table) stops the EV law, as the T41 fixed curve */
void t20_gamma_plus_fix(void)
{
	tx_isp_gamma_plus_fix(&t20_gamma_plus_st);
}
/* CCM light source in use (ccm ctx +92: 1 = A, 2 = D40, 3 = D50, 0 = identity at high gain), openimp #246 */
static unsigned int t20_ccm_last_light_source = 3;
module_param(t20_ccm_last_light_source, uint, 0444);

/* The GPL T20 core owns the canonical system table consumed by libimp,
 * tuning ioctls, and /proc/jz/isp/isp_info.  The recovered firmware had
 * accidentally emitted a second private copy, disconnecting every firmware
 * control and exposure update from those consumers. */
/* Layout: Ingenic SDK isp/t20/include/apical-isp/apical.h "system_tab" (copied
 * field by field; this unit does not include the SDK headers). */
typedef struct _sytem_tab {
	uint8_t global_freeze_firmware;
	uint8_t global_manual_exposure;
	uint8_t global_manual_exposure_ratio;
	uint8_t global_manual_integration_time;
	uint8_t global_manual_sensor_analog_gain;
	uint8_t global_manual_sensor_digital_gain;
	uint8_t global_manual_isp_digital_gain;
	uint8_t global_manual_directional_sharpening;
	uint8_t global_manual_un_directional_sharpening;
	uint8_t global_manual_iridix;
	uint8_t global_manual_sinter;
	uint8_t global_manual_temper;
	uint8_t global_manual_awb;
	uint8_t global_antiflicker_enable;
	uint8_t global_slow_frame_rate_enable;
	uint8_t global_manual_saturation;
	uint32_t global_manual_exposure_time;
	uint8_t global_exposure_dark_target;
	uint8_t global_exposure_bright_target;
	uint8_t global_exposure_ratio;
	uint8_t global_max_exposure_ratio;
	uint16_t global_integration_time;
	uint16_t global_max_integration_time;
	uint8_t global_sensor_analog_gain;
	uint8_t global_max_sensor_analog_gain;
	uint8_t global_sensor_digital_gain;
	uint8_t global_max_sensor_digital_gain;
	uint8_t global_isp_digital_gain;
	uint8_t global_max_isp_digital_gain;
	uint8_t global_directional_sharpening_target;
	uint8_t global_maximum_directional_sharpening;
	uint8_t global_minimum_directional_sharpening;
	uint8_t global_un_directional_sharpening_target;
	uint8_t global_maximum_un_directional_sharpening;
	uint8_t global_minimum_un_directional_sharpening;
	uint8_t global_iridix_strength_target;
	uint8_t global_maximum_iridix_strength;
	uint8_t global_minimum_iridix_strength;
	uint8_t global_sinter_threshold_target;
	uint8_t global_maximum_sinter_strength;
	uint8_t global_minimum_sinter_strength;
	uint8_t global_temper_threshold_target;
	uint8_t global_maximum_temper_strength;
	uint8_t global_minimum_temper_strength;
	uint8_t global_awb_red_gain;
	uint8_t global_awb_blue_gain;
	uint8_t global_saturation_target;
	uint8_t global_anti_flicker_frequency;
	uint8_t global_ae_compensation;
	uint8_t global_calibrate_bad_pixels;
	uint16_t global_dis_x;
	uint16_t global_dis_y;
} system_tab;
_Static_assert(sizeof(system_tab) == 60, "system_tab layout (SDK apical.h)");
_Static_assert(__builtin_offsetof(system_tab, global_integration_time) == 24, "system_tab layout");
_Static_assert(__builtin_offsetof(system_tab, global_dis_y) == 58, "system_tab layout");
extern system_tab stab;

/*
 * APICAL firmware ABI views.  These offsets are shared with the proven
 * T30/T31 implementations; all tuning values remain owned by the active IQ
 * calibration tables and the canonical system table above.
 */
struct tx_isp_t20_nr_state {
	void *isp;
	s32 state;
	u8 reserved08[8];
	u16 temper_long;
	u16 temper_short;
	s16 sinter_long;
	s16 sinter_short;
	u8 temper_ratio;
	u8 temper_scaled;
	u8 temper_factor;
	u8 sinter_log_offset;
	u8 sinter_strength;
	u8 reserved1d;
	u16 temper_strength;
	u16 sinter_strength_base;
	u8 update_sinter;
	u8 update_temper;
};

struct tx_isp_t20_nr_owner_view {
	u8 reserved000[0x11c];
	s32 exposure_log2;
	u8 reserved120[0x2ca - 0x120];
	u16 exposure_ratio;
	s32 sensor_analog_gain;
	s32 sensor_digital_gain;
	s32 isp_digital_gain;
	u8 reserved2d8[0x1524 - 0x2d8];
	u8 wdr_mode;
};

enum tx_isp_t20_calibration_abi {
	T20_CAL_AE_CORRECTION_START = 41,
	T20_CAL_SINTER_STRENGTH_START = 46,
	T20_CAL_SINTER_STRENGTH1_START = 51,
	T20_CAL_SINTER_THRESH1_START = 56,
	T20_CAL_SINTER_THRESH4_START = 61,
	T20_CAL_NOISE_PROFILE_START = 81,
	T20_CAL_DP_SLOPE_START = 0x88,
	T20_CAL_DP_THRESHOLD_START = 0x8d,
	T20_CAL_AE_BALANCED_START = 0x92,
	T20_CAL_AE_EXPOSURE_CORRECTION = 206,
	T20_CAL_MESH_COLOR_TEMPERATURE = 214,
	T20_CAL_MESH_LS_WEIGHT = 217,
	T20_CAL_RG_POS = 226,
	T20_CAL_STATIC_WB = 233,
	T20_CAL_MESH_RGBG_WEIGHT = 238,
	T20_CAL_LIGHT_SRC = 239,
	T20_CAL_BG_POS = 251,
	T20_CAL_AWB_AVG_COEF = 262,
	T20_CAL_CCM_ONE_GAIN_THRESHOLD = 265,
	T20_CAL_FLASH_RG = 0x10d,
	T20_CAL_FLASH_BG = 0x10e,
	T20_CAL_IRIDIX_EV_LIM_NO_STR_LINEAR = 0x24,
	T20_CAL_IRIDIX_STRENGTH_MAXIMUM = 0x5b,
	T20_CAL_IRIDIX_RGB2REC709 = 0xcb,
	T20_CAL_IRIDIX_REC709TORGB = 0xcc,
	T20_CAL_TEMPER_STRENGTH = 0xcd,
	T20_CAL_TEMPER_RECURSION_LIMIT = 0x10a,
	T20_CAL_SINTER_WDR_OFFSET = 0x113,
};

#define T20_EXPOSURE_RATIO_Q6_ONE 0x40
static uint32_t fifo_rg_avg;
static uint32_t fifo_gb_avg;
static uint32_t color_matrix_fsm_interrupt_pending;
static int32_t iir_filter_v2_state[8];
/* set_sensor_fps(): FPS5..FPS60 (6..11) -> sensor fps, the jump table at
 * OEM .rodata+0x1a10 (0x1a230.. li a1, 5/15/25/30/50/60), the inverse of
 * the GET mapping below it. */
static const uint32_t fps_table[6] = { 5, 15, 25, 30, 50, 60 };
/* firmware .rodata+204 (get_awb_idx 0x2828): AWB_CLOUDY (0x35) .. AWB_WARM_
 * FLOURESCENT (0x3a) -> preset rows 1..6; DAY_LIGHT (0x34) and anything
 * else -> row 0. The recovered table started at 0, giving each preset the
 * row of the one before (INCANDESCENT got CLOUDY, SHADE got TWILIGHT). */
static const uint8_t awb_idx_table[6] = { 1, 2, 3, 4, 5, 6 };
static uintptr_t __key_0;
static int32_t flock;
static unsigned char apical_ext_sytem_mem[248];
static unsigned char __attribute__((aligned(4))) dis_global_static[0x12c];
int32_t APICAL_READ_32(int32_t addr);
int32_t APICAL_WRITE_32(int32_t arg1, uint32_t arg2);
static inline int32_t write_data_tail(uint32_t addr, uint32_t val)
{
	return APICAL_WRITE_32(addr, val);
}
static uintptr_t sensor_calibration_date;
static unsigned char __attribute__((aligned(4))) sensor_no[1] = {
    0x04,
};
typedef int (*sensor_op_t)(void *a0, int a1, void *a2);
/* (the image_resize_height jump-table stand-ins lived here) */
static uintptr_t apical_api_buffer_data_size;
static unsigned char __attribute__((aligned(4))) exposure_partition_int_priority[20] = {
    0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00,
    0x00, 0x00, 0x01, 0x00,
};
static unsigned char __attribute__((aligned(4))) exposure_partitions_balanced[66] = {
    0x00, 0x0a, 0x01, 0x02, 0x00, 0x1e, 0x01, 0x04, 0x00, 0x3c, 0x01, 0x06, 0x00, 0x64, 0x01, 0x08,
    0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
    0x4c, 0x00, 0x96, 0x00, 0x1d, 0x00, 0x4c, 0x00, 0x96, 0x00, 0x1d, 0x00, 0x4c, 0x00, 0x96, 0x00,
    0x1d, 0x00,
};
static inline uint16_t cmos_get_fps_u16_field(const void *p)
{
	const uint16_t *f = (const uint16_t *)((const uint8_t *)p + 0x50);
	return *f;
}
/*
 * 0x28 bytes of partition LUT + owner accumulators.  The recovered
 * cmos_update_exposure_partitioning_lut() walks its accumulator pointer up to
 * exp_lut + 0x3b; in the -O0 module that spilled into the (unused, zeroed)
 * frame_channel_v4l2_ioctl_ops that follows in .bss.  Reserve those bytes
 * here so the result no longer depends on the data layout (-Os reorders
 * .bss).  The walk itself is left as recovered (see docs: open finding).
 */
static unsigned char exp_lut[64];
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
static unsigned char __attribute__((aligned(4))) v_filter[1312] = {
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
static inline uint32_t apical_byte_swap16(uint32_t x)
{
	/* vendor inline form: andi 0xffff, swap, andi 0xffff */
	x &= 0xffff;
	return ((x << 8) | (x >> 8)) & 0xffff;
}

/* Bus address mapping shared by every vendor apical_sbus_{read,write}_u*
 * (0x2902c..0x29a28): 0x20 clear -> 16-bit swap if 0x410 both set;
 * 0x20|0x400 -> swap both halves (0x800 selects which half goes high);
 * 0x20 only -> half-word rotate if 0x200. All shifts logical. */
static inline uint32_t apical_sbus_map_addr(uint32_t flags, uint32_t addr)
{
	uint32_t lo_sw, hi_sw;

	if (!(flags & 0x20)) {
		if ((flags & 0x410) == 0x410)
			addr = apical_byte_swap16(addr);
		return addr;
	}
	if (!(flags & 0x400)) {
		if (flags & 0x200)
			addr = (addr << 16) | (addr >> 16);
		return addr;
	}
	lo_sw = apical_byte_swap16(addr);
	hi_sw = apical_byte_swap16(addr >> 16);
	if (flags & 0x800)
		return (lo_sw << 16) | hi_sw;
	return (hi_sw << 16) | lo_sw;
}
typedef int32_t (*sbus_write_fn)(int32_t *dev, uint32_t addr, uint32_t val, uint32_t size);
struct apical_sbus_dev {
    volatile uint32_t flags;
    uint32_t pad[4];
    uint32_t write_fn;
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
static unsigned char __fw[12240];
/* Offsets from the OEM __fw symbol at Binary Ninja address 0x46700. */
enum tx_isp_t20_fw_offset {
	TX_ISP_T20_FW_BUSY = 0x004,
	TX_ISP_T20_FW_ISP_CONTEXT = 0x018,
	TX_ISP_T20_FW_FSM_CONTEXT = 0x04c,
	TX_ISP_T20_FW_FSM_CONFIG = 0x064,
	TX_ISP_T20_FW_SENSOR_WIDTH = 0x06a,
	TX_ISP_T20_FW_SENSOR_HEIGHT = 0x06c,
	TX_ISP_T20_FW_STAB_EXPOSURE = 0x090,
	TX_ISP_T20_FW_EXPOSURE_SET = 0x118,
	TX_ISP_T20_FW_FSM_INIT = 0x0dc,
	TX_ISP_T20_FW_FSM_START = 0x0ec,
	TX_ISP_T20_FW_EXPOSURE_TARGET = 0x334,
	TX_ISP_T20_FW_EXPOSURE_PARAM = 0x348,
	TX_ISP_T20_FW_CROP = 0x14b8,
};
static unsigned char apical_api_buffer[1036];

#define AWB_mesh AWB_mesh_isra_1
int32_t system_set_interrupt_handler(int32_t arg1, int32_t arg2, int32_t arg3);
int32_t system_init_interrupt(void);
int32_t system_hw_interrupts_enable(void);
int32_t system_hw_interrupts_disable(void);
int32_t init_isp_set(int32_t arg1);
int32_t preview_set_supported(void);
int32_t _GET_LUT_PTR(uint32_t a0);
int32_t _GET_UCHAR_PTR(int32_t arg1);
int32_t _GET_USHORT_PTR(int32_t arg1);
int32_t _GET_UINT_PTR(int32_t arg1);
int32_t _GET_MOD_ENTRY16_PTR(int32_t arg1);
uint32_t _GET_ROWS(int32_t arg1);
uint32_t _GET_COLS(int32_t arg1);
int32_t _GET_LEN(int32_t arg1);
uint32_t _GET_WIDTH(int32_t arg1);
int32_t _GET_SIZE(int32_t arg1);
int32_t _GET_HDR_TABLE_INDEX(int32_t arg1, int32_t arg2);
uint32_t apical_custom_initialization(void);
int32_t apical_custom_sequence(void);
void init_sensor_interface(void);
int32_t reset_sensor_interface(void);
int32_t load_sensor_interface(void);
int32_t system_isp_read_32(uint32_t offset);
uint32_t system_isp_read_16(uint32_t a0);
uint32_t system_isp_read_8(uint32_t offset);
void system_isp_write_32(uint32_t offset, uint32_t value);
uint32_t spi_rw32(uint32_t sel_mask, uint32_t control, uint32_t data, uint8_t data_size);
uint32_t spi_rw48(uint32_t sel_mask, uint32_t control, uint32_t addr, uint8_t addr_size,
		  uint32_t data, uint8_t data_size);
int32_t spi_init_access(void);
uint32_t system_timer_timestamp(void);
int32_t system_timer_frequency(void);
int32_t system_timer_init(void);
int32_t* init_semaphore(uintptr_t a0);
int32_t raise_semaphore(uintptr_t a0);
int32_t wait_semaphore(uintptr_t a0, uint32_t a1);
int32_t destroy_semaphore(uintptr_t a0);
int32_t sensor_init(int32_t *arg1);
int32_t disable_all_frame_buffers(void);
int32_t apical_get_fw(void);
int32_t apical_init_calibrations(int32_t arg1);
int32_t init_stab(void);
int32_t apical_process(void);
int32_t apical_init(void);
static void t20_compact_ae_reset(void);
int32_t apical_interrupt_frame_start(int32_t *arg1);
int32_t apical_interrupt_ae_stats(int32_t *arg1);
int32_t apical_interrupt_awb_stats(int32_t *arg1);
int32_t apical_interrupt_frame_buffer_fr(int32_t *arg1);
int32_t apical_interrupt_frame_buffer_ds(int32_t *arg1);
int32_t apical_interrupt_frame_buffer_ds2(int32_t *arg1);
int32_t apical_interrupt_fpga_frame_wdr(int32_t *arg1);
int32_t apical_program_interrupt_event_part_0(int32_t arg1, int32_t arg2);
char * load_isp_sequence(char arg1);
int32_t apical_fw_interrupts_init(void *arg1);
int32_t apical_fw_init(int32_t *arg1);
int32_t apical_fw_process(int32_t *arg1);
uint32_t apical_fw_raise_event(void *arg1, int32_t arg2);
int32_t apical_interrupt_frame_end(int32_t *arg1);
uint32_t apical_isp_raise_event(void *arg1, int32_t arg2);
uint32_t calc_modulation_u16(uint16_t val, uint16_t *table, int32_t count);
uint32_t calc_adjust_modulation_u16(uint32_t a0, uint32_t a1, uint32_t a2, uintptr_t a3, uint32_t arg4);
uint32_t calc_scaled_modulation_u16(int16_t arg1, int16_t arg2, int16_t arg3, int16_t *arg4, int32_t arg5);
uint32_t calc_equidistant_modulation_u16(uint16_t pos, uint16_t *table, uint16_t len);
uint32_t calc_inv_equidistant_modulation_u16(uint16_t arg1, uint16_t *arg2, uint16_t arg3);
int32_t leading_one_position(uint32_t arg1);
int32_t log2_fixed_to_fixed(uint32_t arg1, int32_t arg2, char arg3);
uint32_t math_exp2(int32_t arg1, char arg2, char arg3);
int32_t sqrt32(int32_t arg1);
uint32_t log16(uint32_t arg1);
int32_t math_log2(uint32_t arg1, char arg2, char arg3);
uint32_t apical_event_queue_push(int32_t *arg1, char arg2);
uint32_t apical_event_queue_pop(int32_t *arg1);
int32_t apical_loop_buffer_init(int32_t *arg1, int32_t arg2, int32_t arg3);
uint32_t apical_loop_buffer_read_u8(void *arg1, int32_t arg2);
int32_t apical_loop_buffer_write_u8(int32_t *arg1, int32_t arg2, char arg3);
int32_t isp_io_write_sample(int32_t arg1, int32_t arg2, int32_t arg3, char arg4);
uint32_t isp_io_read_sample(int32_t arg1, int32_t arg2, char arg3);
int32_t apical_sbus_isp_init(void *arg1);
uint32_t i2c_io_read_sample(struct t20_sbus *bus, uint32_t addr, uint8_t sample_size);
void i2c_io_write_sample(struct t20_sbus *bus, uint32_t addr, uint32_t sample, uint8_t sample_size);
int32_t apical_sbus_i2c_init(void *arg1);
void spi_io_write_sample(struct t20_sbus *bus, uint32_t addr, uint32_t sample, uint8_t sample_size);
uint32_t spi_io_read_sample(struct t20_sbus *bus, uint32_t addr, uint8_t sample_size);
int32_t apical_sbus_spi_init(void *arg1);
void sensor_write_data(int32_t *dev, int32_t reg, char *buf, int32_t len);
char * sensor_load_binary_sequence(int32_t *dev, void *base, int32_t idx);
int32_t APICAL_READ_32(int32_t addr);
uint32_t APICAL_READ_16(int32_t arg1);
uint32_t APICAL_READ_8(int32_t arg1);
int32_t APICAL_WRITE_32(int32_t arg1, uint32_t arg2);
int32_t read_data(void);
int32_t write_data(int32_t arg1);
int32_t apical_cmd_process(void);
int32_t ae_roi_part_1(void *arg1, int32_t arg2, int32_t *arg3);
int32_t awb_roi_part_2(void *arg1, int32_t arg2, int32_t *arg3);
int32_t get_apical_api_buffer(void);
int32_t selftest_sensor_id(struct t20_isp_ctx *ctx, int32_t unused_value,
			   char direction, int32_t *result);
int32_t selftest_sensor_interface(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t selftest_isp_interface(uint32_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
int32_t system_freeze_firmware(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_manual_exposure(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_manual_exposure_ratio(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_manual_integration_time(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_manual_sensor_analog_gain(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_manual_sensor_digital_gain(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_manual_isp_digital_gain(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_manual_directional_sharpening(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int system_manual_un_directional_sharpening(int arg1, char arg2, char arg3, int *arg4);
int32_t system_manual_iridix(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_dis_x(int32_t arg1, int16_t arg2, char arg3, int32_t *arg4);
int32_t system_dis_y(int32_t arg1, int16_t arg2, char arg3, int32_t *arg4);
int32_t system_manual_sinter(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_manual_temper(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_manual_awb(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_slow_frame_rate_enable(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_manual_saturation(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_manual_exposure_time(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t system_exposure_dark_target(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_exposure_bright_target(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_exposure_ratio(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_max_exposure_ratio(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_integration_time(int32_t arg1, int16_t arg2, char arg3, int32_t *arg4);
int32_t system_max_integration_time(int32_t arg1, int16_t arg2, char arg3, int32_t *arg4);
int32_t system_sensor_analog_gain(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int system_max_sensor_analog_gain(int arg1, char arg2, char arg3, int *arg4);
int32_t system_sensor_digital_gain(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_max_sensor_digital_gain(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_isp_digital_gain(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_max_isp_digital_gain(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_directional_sharpening_target(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_maximum_directional_sharpening(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_minimum_directional_sharpening(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_un_directional_sharpening_target(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_maximum_un_directional_sharpening(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_minimum_un_directional_sharpening(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_iridix_strength_target(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_maximum_iridix_strength(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_minimum_iridix_strength(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_sinter_threshold_target(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_maximum_sinter_strength(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_minimum_sinter_strength(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_temper_threshold_target(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_maximum_temper_strength(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_minimum_temper_strength(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_awb_red_gain(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_awb_blue_gain(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_saturation_target(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_anti_flicker_frequency(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_ae_compensation(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t system_calibrate_bad_pixels(int32_t arg1, char arg2, char arg3, int32_t *arg4);
int32_t selftest_lens_interface(uint32_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
int32_t selftest_isp_revision(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t selftest_fw_revision(int32_t a1, int32_t a2, char arg3, int32_t *arg4);
int32_t selftest_api_revision(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t selftest_calibration_revision(uint32_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
int32_t isp_system_state(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t test_pattern_enable(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t test_pattern(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t fr_pipe_status(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t ds1_pipe_status(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t ds2_pipe_status(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t resolution_active_image(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t fps_mode(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int set_sensor_fps(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t dvi_output(void);
int32_t image_resize_enable(void *arg1, int32_t arg2, char arg3, uint32_t *arg4);
int32_t image_resize_width(void *arg1, int32_t arg2, char arg3, uint32_t *arg4);
int32_t image_resize_height(void *arg1, int32_t arg2, char arg3, uint32_t *arg4);
int32_t image_crop_xoffset(void *arg1, int32_t arg2, char arg3, uint32_t *arg4);
int32_t image_crop_yoffset(void *arg1, int32_t arg2, char arg3, uint32_t *arg4);
int32_t sd_capture_frames(void);
int32_t sd_capture_run(void);
int32_t wdr_mode(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t histogram_lum(uintptr_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
int32_t af_mode(uint32_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
int32_t af_range_low(uint32_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
int32_t af_range_high(uint32_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
int64_t af_roi(uint32_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
int32_t af_status(uint32_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
int32_t ae_mode(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t ae_split_preset(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t ae_gain(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t ae_exposure(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t ae_roi(uintptr_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
int32_t ae_compensation(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t ae_freeze(int32_t arg1, int32_t arg2, char arg3, uint32_t *arg4);
int32_t ae_integrator_set(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
uint32_t get_awb_idx(int32_t arg1);
int32_t awb_mode(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t awb_red_gain(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t awb_blue_gain(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t awb_temperature(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t awb_roi(uintptr_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
int awb_range_low(void *arg1, int arg2, char arg3, int32_t *arg4);
int awb_range_high(void *arg1, int arg2, char arg3, int32_t *arg4);
int32_t flash_mode(void *arg1, char arg2, char arg3, int32_t *arg4);
int32_t flash_time(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t awb_freeze(int32_t arg1, int32_t arg2, char arg3, uint32_t *arg4);
int32_t antiflicker_mode(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t iridix(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t iridix_strength(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t dis_mode(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t sinter(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t sinter_strength(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t temper(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t temper_strength(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t defect_pixel(int32_t arg1, int32_t arg2, char arg3);
int32_t register_address(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t register_size(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t register_source(void *arg1, int16_t arg2, char arg3, int32_t *arg4);
int32_t register_value(void *arg1, uint32_t arg2, char arg3, uint32_t *arg4);
int32_t scene_mode(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t sharpening_strength(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t fr_output_mode(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t ds1_output_mode(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t ds2_output_mode(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t brightness_strength(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t contrast_strength(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t saturation_strength(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t antifog_mode(int32_t arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t antifog_set_preset(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t orientation_hflip(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t orientation_vflip(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t color_mode(void *arg1, int32_t arg2, char arg3, int32_t *arg4);
int32_t exposure_log2(uintptr_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
int32_t gain_log2(uintptr_t a0, uint32_t a1, uint32_t a2, uintptr_t a3);
uint32_t apical_api_read_buffer(void *arg1);
int32_t apical_sensor_calibration_update(uint32_t a0, uint32_t a1, uintptr_t a2, uint32_t a3, uintptr_t arg4);
int32_t get_calibration_description(int32_t arg1);
int32_t buffer_data_type(int32_t arg1, int32_t arg2, char arg3, uint32_t *arg4);
int32_t apical_api_calibration(uint32_t a0, uint32_t a1, void *a2, uint32_t a3, int32_t *a4);
int32_t cmos_store_frame_exposure_set(int32_t *arg1, int32_t *arg2);
uint32_t _process_fps_cnt(uintptr_t cnt_addr, uint32_t average);
int32_t _init_fps_cnt(int32_t *arg1);
uint32_t cmos_get_fps(void *arg1);
uint32_t cmos_alloc_integration_time(int32_t *arg1, int32_t arg2);
int32_t cmos_alloc_sensor_analog_gain(struct t20_fsm_cmos *cmos, uint32_t gain_log2);
int32_t cmos_alloc_sensor_digital_gain(struct t20_fsm_cmos *cmos, uint32_t gain_log2);
uint32_t cmos_alloc_isp_digital_gain(struct t20_fsm_cmos *fsm, int gain_log2);
int32_t cmos_get_manual_again_log2(int32_t *arg1);
int32_t cmos_get_manual_dgain_log2(int32_t *arg1);
int cmos_get_manual_isp_dgain_log2(void *arg1);
uint32_t cmos_convert_integration_time_ms2lines(uint32_t *arg1, uint32_t arg2);
int32_t cmos_update_exposure_partitioning_lut(int32_t *arg1);
int32_t cmos_init(int32_t *arg1);
int32_t cmos_get_lines_per_second(int32_t *arg1);
void * cmos_get_frame_exposure_set(void *arg1, int32_t arg2);
uint32_t cmos_update_exposure_history(int32_t *arg1);
uint32_t cmos_move_exposure_history(uint32_t *arg1);
uint32_t cmos_fsm_process_interrupt(int32_t *arg1, char arg2);
int32_t cmos_inttime_update(int32_t *arg1);
int32_t cmos_analog_gain_update(int32_t *arg1);
uint32_t cmos_digital_gain_update(int32_t *arg1);
int32_t get_quantised_integration_time(uint32_t *arg1, uint32_t arg2);
int32_t get_quantised_long_integration_time(int32_t *arg1, int32_t arg2, int32_t arg3);
int32_t cmos_antiflicker_update(int32_t *arg1);
uint32_t cmos_long_exposure_update(struct t20_fsm_cmos *cmos);
int32_t cmos_calc_target_gain(void *arg1);
static int32_t cmos_update_wdr_mode(void);
int32_t cmos_set_exposure_target(void *arg1, int32_t arg2, int32_t arg3);
int32_t defect_pixel_table_write(uint32_t *table, uint32_t count);
int32_t defect_pixel_initialize(uintptr_t a0);
int32_t defect_pixel_update(int32_t *arg1);
int32_t mesh_shading_modulate_strength(int32_t *arg1);
int32_t saturation_modulate_strength(int32_t *arg1);
void color_matrix_fsm_process_interrupt(void);
int32_t matrix_matrix_multiply(void *arg1, void *arg2, void *arg3, int32_t arg4, int32_t arg5, int32_t arg6);
int32_t complement_to_direct(int32_t arg1);
int32_t direct_to_complement(int32_t arg1);
int32_t color_matrix_recalculate(int32_t *arg1);
int32_t color_matrix_setup(int16_t *arg1, int16_t arg2, int16_t arg3, int16_t arg4, int16_t arg5, int16_t arg6, int16_t arg7, int16_t arg8, int16_t arg9, int16_t arg10);
int32_t shading_mesh_reload(int32_t arg1);
int32_t shading_mesh_load(int32_t arg1);
int32_t color_matrix_write(void *arg1);
int32_t color_matrix_update(int32_t *arg1);
int32_t color_matrix_change_CCMs(int32_t *arg1);
int32_t color_matrix_initialize(int32_t *arg1);
void iridix_fsm_process_interrupt(struct t20_fsm_iridix *arg1, char arg2);
int32_t iridix_init_pre_post_gamma(struct t20_fsm_iridix *fsm);
int32_t iridix_initialize(int32_t *arg1);
unsigned int iridix_control_strength_calculate(int32_t * arg1);
int32_t iridix_update(int32_t *arg1);
extern uint32_t t20_drc_ratio;
extern uint32_t t20_defog_floor;
extern volatile uint32_t t20_antifog_level;
extern volatile uint32_t t20_antifog_gen;
extern volatile uint32_t t20_antifog_hw_want;
static void t20_antifog_apply(void);
static void t20_antifog_hw_apply(void);
static void t20_mesh_scale_hw_apply(void);
void _update_ds(struct t20_fsm_crop *fsm);
void _update_ds2(struct t20_fsm_crop *fsm);
void _update_fr(struct t20_fsm_crop *fsm);
int32_t crop_fsm_process_interrupt(int32_t *arg1, char arg2);
int32_t crop_resolution_changed(int32_t *arg1);
int32_t crop_initialize(int32_t *arg1);
int32_t adjust_exposure(struct t20_fw_outer *fw, int32_t correction);
int32_t apical_switch_wdr_mode(uint32_t arg1);
int32_t general_set_wdr_mode(int32_t *arg1);
int32_t general_initialize(int32_t *arg1);
uint32_t general_frame_start(uint32_t *arg1);
uint32_t general_frame_end(uint32_t *arg1);
int32_t general_fsm_process_interrupt(int32_t *arg1, char arg2);
uint32_t calc_fe_lut_output(int32_t *arg1, int16_t arg2);
int16_t * matrix_compute_hue_saturation(int32_t arg1, int16_t *arg2);
int32_t update_composite_matrix(void *arg1, void *arg2);
uint32_t compute_transfrom_matrix(void *arg1, void *arg2, char arg3);
int32_t matrix_yuv_recompute(void *arg1);
int32_t matrix_yuv_coefft_write_to_hardware(void *arg1);
int32_t matrix_yuv_update(void *arg1);
int32_t matrix_yuv_initialize(uintptr_t fsm_addr);
int32_t GET_API2FRM_IDX(void);
int32_t apical_api_init_idx_array(void);
int32_t apical_command(uint32_t cmd, uint32_t sub, uint32_t val, uint32_t type, uint32_t *data);
int32_t apical_isp_init(uintptr_t a0);
int32_t apical_isp_process_interrupt(void *arg1, char arg2);
int32_t apical_isp_process_events(void *arg1, int32_t arg2);
int32_t sensor_fsm_clear(struct t20_fsm_sensor *fsm);
uint32_t sensor_fsm_switch_state(int32_t *arg1, int32_t arg2);
uint32_t sensor_fsm_process_state(int32_t *arg1);
int32_t sensor_fsm_process_event(int32_t *arg1, int32_t arg2);
void* cmos_fsm_clear(struct t20_fsm_cmos *fsm);
int32_t cmos_request_interrupt(int32_t *arg1, int32_t arg2);
int cmos_fsm_switch_state(int32_t *arg1, int32_t arg2);
int32_t cmos_fsm_process_state(int32_t *arg1);
int32_t cmos_fsm_process_event(int32_t *fsm, int32_t event);
int defect_pixel_fsm_clear(void);
int defect_pixel_fsm_switch_state(int32_t *fsm, int32_t new_state);
void defect_pixel_fsm_process_state(int32_t *fsm);
int32_t defect_pixel_fsm_process_event(int32_t *fsm, int32_t event);
int32_t AE_fsm_clear(void *arg1);
int32_t AE_request_interrupt(int32_t *arg1, int32_t arg2);
int32_t AE_fsm_switch_state(int32_t *arg1, int32_t arg2);
int32_t AE_fsm_process_state(int32_t *arg1);
int32_t AE_fsm_process_event(int32_t *arg1, int32_t arg2);
int32_t AWB_fsm_clear(uintptr_t a0);
int32_t AWB_request_interrupt(int32_t *arg1, int32_t arg2);
int32_t AWB_fsm_switch_state(int32_t *arg1, int32_t arg2);
int32_t AWB_fsm_process_state(int32_t *arg1);
int32_t AWB_fsm_process_event(int32_t *arg1, int32_t arg2);
int32_t color_matrix_fsm_clear(struct t20_fsm_color_matrix *fsm);
int32_t color_matrix_request_interrupt(int32_t *arg1, int32_t arg2);
int color_matrix_fsm_switch_state(int32_t *arg1, int32_t arg2);
void color_matrix_fsm_process_state(int32_t *arg1);
int32_t color_matrix_fsm_process_event(int32_t *fsm, int32_t event);
uint32_t iridix_fsm_clear(void *arg1);
int32_t iridix_request_interrupt(int32_t *arg1, int32_t arg2);
void iridix_fsm_switch_state(int32_t *arg1, int32_t arg2);
void iridix_fsm_process_state(int32_t *arg1);
int32_t iridix_fsm_process_event(int32_t *fsm, int32_t event);
int32_t noise_reduction_fsm_clear(void *arg1);
int32_t noise_reduction_fsm_switch_state(void *arg1, int32_t arg2);
int32_t noise_reduction_fsm_process_state(void *arg1);
int32_t noise_reduction_fsm_process_event(uintptr_t a0, uint32_t a1);
int32_t sharpening_fsm_clear(struct t20_fsm_sharpening *fsm);
int32_t sharpening_fsm_switch_state(int32_t *arg1, int32_t arg2);
void sharpening_fsm_process_state(int32_t *arg1);
int32_t sharpening_fsm_process_event(int32_t *fsm, int32_t event);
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
int32_t dis_request_interrupt(int32_t *arg1, int32_t arg2);
void dis_fsm_switch_state(int32_t *fsm, int32_t new_state);
void dis_fsm_process_state(int32_t *fsm);
int32_t dis_fsm_process_event(int32_t *fsm, int32_t event);
int32_t matrix_yuv_fsm_clear(void *arg1);
int32_t matrix_yuv_request_interrupt(int32_t *arg1, int32_t arg2);
int32_t matrix_yuv_fsm_switch_state(int32_t *arg1, int32_t arg2);
void matrix_yuv_fsm_process_state(int32_t *arg1);
int32_t matrix_yuv_fsm_process_event(int32_t *fsm, int32_t event);
uint32_t mem_read_u16(uintptr_t arg1);
uint32_t mem_read_u32(uint32_t *arg1);
void * mem_write_u16(uint8_t *arg1, int16_t arg2);
void* mem_write_u32(uintptr_t a0, uint32_t a1);
uint32_t apical_sbus_read_u8(int32_t *arg1, uint32_t arg2);
uint32_t apical_sbus_read_u16(uint32_t *dev, uint32_t addr);
uint32_t apical_sbus_read_u32(int32_t *base, uint32_t offset);
int32_t apical_sbus_write_u8(int32_t *arg1, int32_t arg2, char arg3);
int32_t apical_sbus_write_u16(int32_t *arg1, uint32_t arg2, int16_t arg3);
int32_t apical_sbus_write_u32(struct apical_sbus_dev *dev, uint32_t reg, uint32_t val);
int32_t apical_sbus_write_data_u8(int32_t *arg1, int32_t arg2, void *arg3, int32_t arg4);
int32_t apical_sbus_write_data_u16(int32_t *dev, uint32_t addr, void *data, int32_t count);
int32_t apical_sbus_write_data_u32(uint32_t *arg1, uint32_t arg2, void *arg3, int32_t arg4);
int32_t sensor_init_output(void *arg1, int32_t arg2);
int32_t sensor_hw_init(int32_t *arg1);
int32_t sensor_update_black(int32_t *arg1);
int32_t sensor_sw_init(int32_t *arg1);
int32_t sensor_load_vars(void);
void sensor_start_calibrate(void);
int32_t sensor_stop_calibrate(void);
int32_t ae_initialize(int32_t *arg1);
uint32_t ae_read_full_histogram_data(uintptr_t a0);
int32_t AE_fsm_process_interrupt(int32_t *arg1, char arg2);
int tx_isp_t20_simple_ae_apply(int32_t *total_exposure_log2,
	uint32_t *integration_time, int32_t *analog_gain_log2,
	uint32_t *analog_gain_code, int32_t *isp_dgain_log2,
	const uint8_t *partition_steps, uint32_t partition_step_count);
uint32_t ae_calculate_exposure_ratio(int32_t *arg1);
uint16_t* ae_calculate_target(uintptr_t a0);
int32_t ae_calculate_exposure(int32_t *arg1);
int32_t ae_exposure_correction(uintptr_t a0, uint32_t a1);
uint32_t luts_fetch(uint32_t arg1, uint32_t arg2, uint32_t arg3, uint32_t arg4, uint16_t *arg5, uint16_t arg6);
uint32_t fifo_push(uint32_t arg1, uint32_t arg2);
uint16_t * get_point(uint16_t *arg1);
int32_t interpl(int32_t x0, int32_t x1, int32_t y0, int32_t x2, int32_t y1);
struct t20_awb_point;
struct t20_awb_point *init_interp_2d_point(struct t20_awb_point *arg1, int32_t arg2, int32_t arg3, void *arg4, int16_t *arg5, int16_t *arg6);
int32_t get_index(int32_t arg1, void *arg2);
int32_t AWB_mesh_isra_1(uint32_t arg1, uint32_t arg2, int16_t *arg3, int16_t *arg4, void *arg5);
struct t20_awb_point *init_interp_2d_point_LUT(struct t20_awb_point *arg1, int32_t arg2, int32_t arg3, int32_t arg4, int16_t arg5, int16_t arg6, int16_t arg7, int16_t arg8, int16_t arg9, void *arg10);
int32_t AWB_mesh_LUT(int32_t arg1, int32_t arg2, int32_t arg3, int32_t arg4, int16_t arg5, int16_t arg6, int16_t arg7, int16_t arg8, int16_t arg9, void *arg10);
int32_t mesh_AWB_getKnownSourceLight_weight_LUT(int32_t arg1, int16_t arg2, int16_t arg3, int32_t arg4, int32_t arg5);
int32_t awb_coeffs_write(void);
uint32_t awb_init(void *arg1);
int32_t awb_read_statistics(void *arg1);
int32_t AWB_fsm_process_interrupt(int32_t *arg1, char arg2);
int32_t awb_zones_calculate(void);
int32_t compute_weight(int32_t arg1, int32_t arg2, void *arg3, int32_t *arg4, void *arg5, void *arg6);
int32_t awb_calc_avg_weighted_gr_gb_mesh(uintptr_t a0);
int32_t awb_calc_avg_weighted_gr_gb(int32_t *arg1);
void awb_process_temp_and_shift(void);
int32_t awb_detect_light_source(void *arg1);
int32_t awb_process_light_source(int32_t *arg1);
int32_t awb_update(void);
int32_t * awb_normalise(int32_t *arg1);
int32_t dynamic_dpc_strength_calculate(int32_t *arg1);
uint32_t stitching_error_calculate(int32_t *arg1);
int32_t sinter_strength_calculate(struct tx_isp_t20_nr_state *state);
uint32_t temper_strength_calculate(struct tx_isp_t20_nr_state *state);
int32_t noise_reduction_hw_init(void);
int32_t noise_reduction_initialize(void *arg1);
int32_t noise_reduction_update(struct tx_isp_t20_nr_state *state);
uint32_t histogramspace_to_gamma_space(int32_t arg1);
int32_t au_read_histogram(int32_t *arg1);
int32_t setup_parameters_to_default(uintptr_t a0);
uint32_t sharpening_initialize(struct t20_fsm_sharpening *sharp);
int32_t sharpening_update(int32_t *arg1);
int32_t write_to_flash_output_port(int32_t arg1);
int32_t flash_initialize(struct t20_fsm_flash *flash);
int32_t flash_processing(struct t20_fsm_flash *flash);
int32_t dis_initialize(uintptr_t a0);
int32_t dis_update_stats(struct t20_fsm_dis *dis);
int32_t dis_update_settings(struct t20_fsm_dis *fsm);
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
int32_t dis_clip_gmv_vector(void *arg1, int32_t *arg2);
int32_t dis_analyze(void *arg1, void *arg2, int32_t *arg3, int32_t *arg4);
int32_t dis_update_bg_map(void *arg1, int32_t arg2, int32_t *arg3);
int32_t validate_complexity_test(void *arg1, int32_t arg2);
int32_t validate_motion_vectors(int32_t arg1, void *arg2, int32_t arg3, int32_t arg4);
int32_t get_exp(uint32_t a0, uintptr_t a1);
int32_t get_gmv_gauss_init(void **arg1, int32_t arg2);
int32_t get_gmv_gauss_method_fast_v2(void *arg1, int32_t *arg2, int32_t arg3, int32_t arg4, int32_t *arg5);
int32_t iir_filter_reset(void *arg1);
int32_t iir_filter_v2(int32_t arg1, int32_t arg2, int32_t arg3, int32_t *arg4);
int32_t apical_wdr_fs_isp_setup(int32_t arg1);
int32_t I2C_write(int32_t add, char *data, int32_t size);
int32_t I2C_read(int32_t arg1, int32_t arg2, int32_t arg3);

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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015d2c origin=model_output original=apical_interrupt_ae_stats */
int32_t apical_interrupt_ae_stats(int32_t *fsm_ptr)
{
	struct t20_fsm_hdr *fsm = (struct t20_fsm_hdr *)fsm_ptr;

	fsm->state += 1;

	if (stab.global_freeze_firmware == 0) {
		void *saved = fsm->isp;
		fsm->isp = 0;
		apical_isp_process_interrupt((int32_t *)((uint8_t *)fsm + 0x18), 3);
		fsm->isp = saved;
	}

	fsm->state -= 1;
	return fsm->state;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015d98 origin=model_output original=apical_interrupt_awb_stats */
int32_t apical_interrupt_awb_stats(int32_t *fsm_ptr)
{
	struct t20_fsm_hdr *fsm = (struct t20_fsm_hdr *)fsm_ptr;
	int32_t result;

	fsm->state += 1;

	if (stab.global_freeze_firmware == 0) {
		void *saved = fsm->isp;
		fsm->isp = 0;
		apical_isp_process_interrupt((int32_t *)((uint8_t *)fsm + 0x18), 4);
		fsm->isp = saved;
	}

	result = fsm->state - 1;
	fsm->state = result;
	return result;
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015f48 origin=model_output original=apical_interrupt_fpga_frame_wdr */
int32_t apical_interrupt_fpga_frame_wdr(int32_t *fsm_ptr)
{
	struct t20_fsm_hdr *fsm = (struct t20_fsm_hdr *)fsm_ptr;
	int32_t result;

	fsm->state += 1;

	if (stab.global_freeze_firmware == 0) {
		void *saved = fsm->isp;
		fsm->isp = 0;
		apical_isp_process_interrupt((int32_t *)((uint8_t *)fsm + 0x18), 10);
		fsm->isp = saved;
	}

	result = fsm->state - 1;
	fsm->state = result;
	return result;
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016760 origin=model_output original=calc_modulation_u16 */
uint32_t calc_modulation_u16(uint16_t val, uint16_t *table, int32_t count)
{
	/*
	 * The recovered branch conditions were reversed and the upper sample was
	 * dropped from the weighted sum.  T20 uses the same packed { x, y }
	 * modulation ABI as the proven T30 path, so share its host-tested helper.
	 */
	return tx_isp_modulate_pairs_u16(val, table, count);
}

uint32_t calc_adjust_modulation_u16(uint32_t x, uint32_t target_min,
	uint32_t target_max, uintptr_t table, uint32_t count)
{
	return tx_isp_modulate_pairs_adjusted_u16((u16)x, (u16)target_min,
		(u16)target_max, (const u16 *)table, count);
}

uint32_t calc_scaled_modulation_u16(int16_t x, int16_t target_min,
	int16_t target_max, int16_t *table, int32_t count)
{
	return tx_isp_modulate_pairs_scaled_u16((u16)x, (u16)target_min,
		(u16)target_max, (const u16 *)table, count);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016b90 origin=model_output original=calc_equidistant_modulation_u16 */
uint32_t calc_equidistant_modulation_u16(uint16_t pos, uint16_t *table, uint16_t len)
{
    uint32_t *p = pos & 0xffff;
    uint32_t l = len & 0xffff;

    if (p == 0)
        return (uint32_t)table[0];

    if (p == 0xffff)
        return (uint32_t)table[l - 1];

    if (l == 1)
        return (uint32_t)table[0];

    /* OEM 0x16230: the step is used as a u16 (len 2 gives 0x10000 -> 0
     * -> table[0]) and the upper node gets the fractional weight */
    uint32_t step = (0x10000 / (l - 1)) & 0xffff;
    if (step == 0)
        return (uint32_t)table[0];

    uint32_t idx = ((uintptr_t)p / step) & 0xffff;
    int32_t rem = (int32_t)(((uintptr_t)p - idx * step) << 8);
    uint32_t f = (uint32_t)(rem / (int32_t)step) & 0xffff;

    uint32_t lo = (uint32_t)table[idx];
    uint32_t hi = (uint32_t)table[idx + 1];

    int32_t result = (int32_t)(hi * f + lo * (256 - f));
    if (result < 0)
        result += 255;

    return (uint32_t)((uint16_t)(result >> 8));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016d18 origin=model_output original=calc_inv_equidistant_modulation_u16 */
uint32_t calc_inv_equidistant_modulation_u16(uint16_t value, uint16_t *table, uint16_t count)
{
	/* vendor 0x16548 (tx-isp-t10.ko, same in tx-isp-t20.ko), openimp #631: the segment search stops at
	 * the first node above the value (the lift stopped at the first node at or below it), and both
	 * divisions are signed (div). */
	uint32_t v = value;
	uint32_t n = count;
	uint32_t i;
	uint32_t step;
	uint32_t hi;
	uint32_t lo;
	uint32_t frac;
	int32_t interp;

	if (!(table[0] < v))
		return 0;
	if (!(v < table[n - 1]))
		return 0xffff;
	if (n == 1)
		return 0;
	for (i = 1; (int32_t)i < (int32_t)n; i++)
		if (v < table[i])
			break;
	step = (uint32_t)((int32_t)0x10000 / (int32_t)(n - 1));
	hi = table[i];
	lo = table[i - 1];
	if (hi == lo)
		return (step * i) & 0xffff;
	frac = (uint32_t)((int32_t)((v - lo) << 8) / (int32_t)(hi - lo)) & 0xffff;
	step &= 0xffff;
	interp = (int32_t)(step * (i - 1) * (0x100 - frac) + step * i * frac);
	if (interp < 0)
		interp += 0xff;
	return (uint32_t)(interp >> 8) & 0xffff;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016f30 origin=model_output original=leading_one_position */
int32_t leading_one_position(uint32_t value)
{
	int32_t result;

	if (value < 0x10000)
		result = 0;
	else {
		value >>= 16;
		result = 16;
	}

	/* OEM 0x165d0: four independent halving steps (16/8/4/2/1); an
	 * else-if here skipped the 4-bit step after the 8-bit one */
	if (value >= 0x100) {
		value >>= 8;
		result += 8;
	}
	if (value >= 16) {
		value >>= 4;
		result += 4;
	}

	if (value >= 4) {
		value >>= 2;
		result += 2;
	}

	if (value >= 2)
		result += 1;

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000170b4 origin=model_output original=math_exp2 */
uint32_t math_exp2(int32_t value, char in_frac_bits, char out_frac_bits)
{
	/*
	 * OEM 0x16754: 2^x from the 33-entry Q30 _pow2_lut with MIPS shift
	 * semantics (sllv/srlv use the low five bits).  The final right shift
	 * (30 - integer part - out) & 31 makes small negative inputs work:
	 * integer part 0xffff (-1) shifts by one more bit, so 2^-0.1 in Q8 is
	 * 238.  The shared tx_isp_exp2_u32() rejects these inputs and returns
	 * 0; iridix_fsm_process_interrupt() feeds it the (negative) exposure
	 * change of the frame and wrote a gain of 0 to 0x3dc whenever the
	 * exposure went down.
	 */
	static const uint32_t pow2_lut[33] = {
		0x40000000U, 0x4166c34cU, 0x42d561b4U, 0x444c0740U,
		0x45cae0f2U, 0x47521cc6U, 0x48e1e9baU, 0x4a7a77d4U,
		0x4c1bf829U, 0x4dc69cddU, 0x4f7a9930U, 0x51382182U,
		0x52ff6b55U, 0x54d0ad5aU, 0x56ac1f75U, 0x5891fac1U,
		0x5a82799aU, 0x5c7dd7a4U, 0x5e8451d0U, 0x60962665U,
		0x62b39509U, 0x64dcdec3U, 0x6712460bU, 0x69540ec9U,
		0x6ba27e65U, 0x6dfddbccU, 0x70666f76U, 0x72dc8374U,
		0x75606374U, 0x77f25cceU, 0x7a92be8bU, 0x7d41d96eU,
		0x80000000U,
	};
	uint32_t x = (uint32_t)value;
	uint32_t in_bits = (uint8_t)in_frac_bits;
	uint32_t out_bits = (uint8_t)out_frac_bits;
	uint32_t frac = x & ((1U << (in_bits & 31)) - 1);
	uint32_t shift = (30 - (x >> (in_bits & 31)) - out_bits) & 31;
	uint32_t interp_bits, idx, lo, hi;

	if (in_bits < 6)
		return pow2_lut[(frac << ((5 - in_bits) & 31)) & 31] >> shift;

	interp_bits = (in_bits - 5) & 31;
	idx = (frac >> interp_bits) & 31;
	lo = pow2_lut[idx];
	hi = pow2_lut[idx + 1];
	return (lo + (uint32_t)(((uint64_t)(hi - lo) * (frac & ((1U << interp_bits) - 1))) >> interp_bits)) >> shift;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017198 origin=model_output original=sqrt32 */
int32_t sqrt32(int32_t value)
{
	int32_t bit = 0;
	int32_t result = 0;

	do {
		int32_t candidate = (0x8000 >> (bit & 0x1f)) + result;
		bit++;
		if ((uint32_t)value >= (uint32_t)(candidate * candidate))
			result = candidate & 0xffff;
	} while (bit != 0x10);

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001720c origin=model_output original=log16 */
uint32_t log16(uint32_t value)
{
	uint32_t x = value & 0xffff;
	uint32_t x16 = x << 4;
	uint32_t *bit = 0;
	uint32_t result = 0;
	uint32_t pow = 1;

	do {
		uint32_t above = (int32_t)pow < (int32_t)x;
		if (above) {
			uint32_t bitpos = (uintptr_t)bit & 0xff;
			uint32_t lo = (uint32_t)((int32_t)x16 / (int32_t)pow);
			result = (bitpos << 4) - 16 + lo;
			result &= 0xff;
		}
		bit = (void *)(uintptr_t)((uintptr_t)bit + (1));
		pow = 1 << ((uintptr_t)bit & 0x1f);
	} while (bit != 0x10);

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017298 origin=model_output original=math_log2 */
int32_t math_log2(uint32_t value, char iter_bits, char out_frac_bits)
{
	uint32_t iterations = (uint8_t)iter_bits;
	uint32_t out_shift = (uint8_t)out_frac_bits;

	if (value == 0)
		return 0;

	int32_t pos = leading_one_position(value);
	uint32_t mant;

	if (pos >= 0x10)
		mant = value >> ((pos - 0xf) & 0x1f);
	else
		mant = value << ((0xf - pos) & 0x1f);

	int32_t frac_bits = 0;

	for (int32_t i = 0; (uintptr_t)i < (int32_t)iterations; i += 1) {
		int32_t sq = (int32_t)(mant * mant);
		frac_bits <<= 1;

		if (sq >= 0)
			mant = (uint32_t)sq >> 0xf;
		else {
			frac_bits += 1;
			mant = (uint32_t)sq >> 0x10;
		}
	}

	return (int32_t)(((mant & 0x7fff) >> ((0xf - out_shift) & 0x1f)) |
			((uint32_t)(frac_bits + (pos << (iterations & 0x1f))) << (out_shift & 0x1f)));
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017840 origin=model_output original=isp_io_write_sample */
int32_t isp_io_write_sample(int32_t bus, int32_t addr, int32_t value, char sample_size)
{
    uint32_t size = (uint32_t)sample_size & 0xff;
    int32_t word_addr;
    int32_t shift;
    int32_t mask;
    int32_t val;

	if ((uint32_t)bus == 0x2108 || (uint32_t)addr == 0x2108)
		t20fw_trace("T20FW isp_write bus=%p addr=0x%x val=0x%x size=%u\n",
		       (void *)bus, addr, value, size);

    if (size == 2) {
        if ((addr & 1) == 0) {
            word_addr = addr & 0xfffffffc;
            val = APICAL_READ_32(word_addr);
            shift = (addr & 2) << 3;
            mask = 0xffff;
            return APICAL_WRITE_32(word_addr, (val & ~(mask << (shift & 0x1f))) | (value << (shift & 0x1f)));
        }
        return 0;	/* misaligned: no write (stock 0x16f08, openimp #1957) */
    }
    if (size == 4) {
        if ((addr & 3) == 0)
            return APICAL_WRITE_32(addr, value);
        return 0;	/* misaligned: no write (stock 0x16f28) */
    }
    if (size == 1) {
        word_addr = addr & 0xfffffffc;
        val = APICAL_READ_32(word_addr);
        shift = (addr & 3) << 3;
        mask = 0xff;
        return APICAL_WRITE_32(word_addr, (val & ~(mask << (shift & 0x1f))) | (value << (shift & 0x1f)));
    }
    if (size == 2) {
        word_addr = addr & 0xfffffffc;
        val = APICAL_READ_32(word_addr);
        shift = (addr & 2) << 3;
        mask = 0xffff;
        return APICAL_WRITE_32(word_addr, (val & ~(mask << (shift & 0x1f))) | (value << (shift & 0x1f)));
    }
    return APICAL_WRITE_32(addr, value);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001794c origin=model_output original=isp_io_read_sample */
uint32_t isp_io_read_sample(int32_t unused_dev, int32_t addr, char sample_size)
{
    uint32_t size = (uint8_t)sample_size;

    if (size == 2) {
        if (addr & 1)
            return 0xffffffff;
        return APICAL_READ_16(addr);
    }

    if (size == 4) {
        if (addr & 3)
            return 0xffffffff;
        return APICAL_READ_32(addr);
    }

    if (size == 1)
        return APICAL_READ_8(addr);

    /* any other size: 32-bit read, unaligned address unchecked (vendor 0x168ec) */
    return APICAL_READ_32(addr);
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000179e8 origin=model_output original=apical_sbus_isp_init */
int32_t apical_sbus_isp_init(void *bus_ptr)
{
	struct t20_sbus *bus = bus_ptr;

	*(uintptr_t *)&bus->read_sample = (uintptr_t)&isp_io_read_sample;
	*(uintptr_t *)&bus->write_sample = (uintptr_t)&isp_io_write_sample;
	return (int32_t)(uintptr_t)&isp_io_write_sample;
}

/*
 * The bus owner may already run with the ISP interrupts masked
 * (irq_masked set in its control block); only then the sample
 * transfer is not bracketed by disable/enable here.
 */
static inline void t20_sbus_irq_disable(struct t20_sbus_lock *lock)
{
	if (lock && !lock->irq_masked)
		system_hw_interrupts_disable();
}

static inline void t20_sbus_irq_enable(struct t20_sbus_lock *lock)
{
	if (lock && !lock->irq_masked)
		system_hw_interrupts_enable();
}

/* register address bytes on the wire, from the bus mode flags */
static inline uint32_t t20_sbus_i2c_addr_size(uint32_t mask)
{
	if (mask & 0x1000)
		return 0;
	if (mask & 0x10)
		return 2;
	if (mask & 0x20)
		return 4;
	return 1;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017a10 origin=model_output original=i2c_io_read_sample */
/* OEM 0x17240 (apical_sbus_i2c read_sample): 0 on a bus error */
uint32_t i2c_io_read_sample(struct t20_sbus *bus, uint32_t addr,
			    uint8_t sample_size)
{
	uint8_t device = bus->device;
	struct t20_sbus_lock *lock = bus->p_control;
	uint32_t addr_size = t20_sbus_i2c_addr_size(bus->mask);
	uint8_t buf[8];
	uint32_t sample;
	uint32_t i;
	int32_t err;

	/* #1098: callers read 1..4 bytes; never more than buf[] holds */
	if (sample_size > 4)
		return 0;

	/* register address, LSB first */
	for (i = 0; i < addr_size; i++) {
		buf[i] = addr;
		addr >>= 8;
	}

	t20_sbus_irq_disable(lock);
	err = 0;
	if (addr_size)
		err = I2C_write(device, (char *)buf, addr_size);
	if (!err)
		err = I2C_read(device, (uintptr_t)buf, sample_size);
	t20_sbus_irq_enable(lock);

	if (err)
		return 0;

	/* sample bytes arrive LSB first */
	sample = 0;
	while (sample_size--)
		sample = (sample << 8) + buf[sample_size];

	return sample;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017b60 origin=fragment_seed original=i2c_io_write_sample */
/* OEM 0x17390 (apical_sbus_i2c write_sample) */
void i2c_io_write_sample(struct t20_sbus *bus, uint32_t addr, uint32_t sample,
			 uint8_t sample_size)
{
	struct t20_sbus_lock *lock = bus->p_control;
	uint32_t addr_size = t20_sbus_i2c_addr_size(bus->mask);
	uint8_t buf[8];
	uint32_t i;

	/* #1959 N-02: callers write 1..4 bytes; never more than buf[] holds */
	if (sample_size > 4)
		return;

	/* register address, then the sample, both LSB first */
	for (i = 0; i < addr_size; i++) {
		buf[i] = addr;
		addr >>= 8;
	}
	for (i = 0; i < sample_size; i++) {
		buf[addr_size + i] = sample;
		sample >>= 8;
	}

	t20_sbus_irq_disable(lock);
	I2C_write(bus->device, (char *)buf, addr_size + sample_size);
	t20_sbus_irq_enable(lock);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017c6c origin=model_output original=apical_sbus_i2c_init */
int32_t apical_sbus_i2c_init(void *bus_ptr)
{
	struct t20_sbus *bus = bus_ptr;

	bus->read_sample = i2c_io_read_sample;
	bus->write_sample = i2c_io_write_sample;
	return (int32_t)(uintptr_t)&i2c_io_write_sample;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017ca0 origin=fragment_seed original=spi_io_write_sample */
/* OEM 0x174d0 (apical_sbus_spi write_sample) */
void spi_io_write_sample(struct t20_sbus *bus, uint32_t addr, uint32_t sample,
			 uint8_t sample_size)
{
	uint32_t mask = bus->mask;
	uint32_t sel_mask = 1u << bus->device;
	struct t20_sbus_lock *lock = bus->p_control;
	uint8_t addr_size;

	if (sample_size == 4) {
		/* 4-byte sample: address and data go out as two fields */
		if (mask & 0x8)
			addr_size = 1;
		else if (mask & 0x10)
			addr_size = 2;
		else if (mask & 0x20)
			addr_size = 4;
		else
			addr_size = 0;

		t20_sbus_irq_disable(lock);
		spi_rw48(sel_mask, bus->control, addr, addr_size, sample, 4);
	} else {
		/* address and data packed into one 32-bit word */
		if ((mask & 0x8400) == 0x8000)
			addr >>= 1;

		if (mask & 0x10000) {
			if (mask & 0x10)
				sample <<= 16;
			else if (mask & 0x8)
				sample <<= 8;
			else
				return;
		} else if (mask & 0x2) {
			addr <<= 16;
		} else if (mask & 0x1) {
			addr <<= 8;
		} else {
			return;
		}

		addr |= sample;
		if (mask & 0x4000)
			addr = ~addr;

		t20_sbus_irq_disable(lock);
		spi_rw32(sel_mask, bus->control, addr, sample_size);
	}

	t20_sbus_irq_enable(lock);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017e74 origin=model_output original=spi_io_read_sample */
/* OEM 0x176a4 (apical_sbus_spi read_sample); 0xffffffff = unsupported bus mode */
uint32_t spi_io_read_sample(struct t20_sbus *bus, uint32_t addr,
			    uint8_t sample_size)
{
	uint32_t mask = bus->mask;
	uint32_t sel_mask = 1u << bus->device;
	struct t20_sbus_lock *lock = bus->p_control;
	uint8_t addr_size;
	uint32_t data;

	if ((mask & 0x8400) == 0x8000)
		addr >>= 1;

	/* read flag: bit 7 of the address byte, or bit 15 of a 16-bit address */
	if (mask & 0x2000) {
		if (mask & 0x8)
			addr |= 0x80;
		else if ((mask & 0x410) == 0x410)
			addr |= 0x80;
		else if ((mask & 0x410) == 0x10)
			addr |= 0x8000;
	}

	if (sample_size == 4) {
		if (mask & 0x8)
			addr_size = 1;
		else if (mask & 0x10)
			addr_size = 2;
		else if (mask & 0x20)
			addr_size = 4;
		else
			addr_size = 0;

		t20_sbus_irq_disable(lock);
		data = spi_rw48(sel_mask, bus->control, addr, addr_size, 0, 4);
		t20_sbus_irq_enable(lock);
		return data;
	}

	if (mask & 0x10000) {
		/* data comes back in the upper half of the word */
		if (mask & 0x4000)
			addr = ~addr;
		if (!(mask & 0x18))
			return 0xffffffff;

		t20_sbus_irq_disable(lock);
		data = spi_rw32(sel_mask, bus->control, addr, sample_size) >> 16;
		t20_sbus_irq_enable(lock);
	} else {
		if (mask & 0x2)
			addr <<= 16;
		else if (mask & 0x1)
			addr <<= 8;
		else
			return 0xffffffff;

		if (mask & 0x4000)
			addr = ~addr;

		t20_sbus_irq_disable(lock);
		data = spi_rw32(sel_mask, bus->control, addr, sample_size);
		t20_sbus_irq_enable(lock);
		if (data == 0xffffffff)
			return data;
	}

	if (sample_size == 1)
		data &= 0xff;
	else if (sample_size == 2)
		data &= 0xffff;

	return data;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001816c origin=model_output original=apical_sbus_spi_init */
int32_t apical_sbus_spi_init(void *bus_ptr)
{
	struct t20_sbus *bus = bus_ptr;

	bus->read_sample = spi_io_read_sample;
	bus->write_sample = spi_io_write_sample;
	return spi_init_access();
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018930 origin=model_output original=APICAL_READ_32 */
int32_t APICAL_READ_32(int32_t addr)
{
	/* OEM 0x18930 uses the same 0x1ffff MMIO boundary as the
	 * 8/16-bit accessors. */
	if ((uint32_t)addr < 0x1ffffu)
		return system_isp_read_32(addr);

	/* #1098: 4 bytes must fit the 248-byte ext memory (OEM: < 0xf8,
	 * a 3-byte over-read at 0xf5..0xf7) */
	if ((uint32_t)(addr - 0x40100) > 0xf8u - 4u)
		return 0;

	{
		int32_t i = 4;
		int32_t val = 0;
		uint8_t *base = (void *)((uintptr_t)apical_ext_sytem_mem + addr - 0x40100);

		while (i-- > 0)
			val = (val << 8) | base[i];
		return val;
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000189b0 origin=model_output original=APICAL_READ_16 */
uint32_t APICAL_READ_16(int32_t addr)
{
	uint32_t offset;

    if ((uint32_t)addr < 0x1ffffu)
        return system_isp_read_16(addr);

	offset = (uint32_t)(addr - 0x40100);
	/* #1098: 2 bytes must fit (OEM: < 0xf8, 1-byte over-read at 0xf7) */
	if (offset > 0xf8u - 2u)
        return 0;

	return ((uint32_t)apical_ext_sytem_mem[offset + 1] << 8) |
	       (uint32_t)apical_ext_sytem_mem[offset];
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018a20 origin=model_output original=APICAL_READ_8 */
uint32_t APICAL_READ_8(int32_t addr)
{
    if ((uint32_t)addr < 0x1ffffu)
        return system_isp_read_8(addr);

    if ((uint32_t)(addr - 0x40100) >= 0xf8u)
        return 0;

    return (uint32_t)apical_ext_sytem_mem[(uint32_t)(addr - 0x40100)];
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018a70 origin=model_output original=APICAL_WRITE_32 */
int32_t APICAL_WRITE_32(int32_t addr, uint32_t value)
{
	uint32_t offset;
	int32_t i;

	if ((uint32_t)addr == 0x2108)
		t20fw_trace("T20FW apical_write32 addr=0x%x val=0x%x system_write=%p\n",
		       addr, value, system_isp_write_32);

    if ((uint32_t)addr < 0x1ffffu) {
		system_isp_write_32((uint32_t)addr, value);
		return 0;
	}

	offset = (uint32_t)(addr - 0x40100);
	if (offset > 0xf8u - 4u)	/* #1959 N-02: stock writes up to 3 bytes behind */
		return 0;

	for (i = 0; i < 4; i++) {
		apical_ext_sytem_mem[offset + i] = (uint8_t)value;
		value >>= 8;
	}

	return i;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018ba0 origin=model_output original=read_data */
int32_t read_data(void)
{
	int32_t (*fn)(int32_t);
	int32_t r1, r2, r3, r4;

	fn = (int32_t (*)(int32_t))APICAL_READ_32;
	r1 = fn(0x2048);
	r2 = fn(0x2048);
	r3 = fn(0x2048);
	r4 = fn(0x204c);

	/* OEM 0x17ac0: the third 0x2048 read supplies bits 15:8 (>> 0x18 << 8), the 0x204c read bits 7:0 (& 0xff);
	 * the open version had the two swapped and used arithmetic shifts (OEM: srl). */
	return (((uint32_t)r1 >> 8) << 0x18) | (r2 & 0xff0000) | (r4 & 0xff) | (((uint32_t)r3 >> 0x18) << 8);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018c30 origin=model_output original=write_data */
int32_t write_data(int32_t value)
{
	uint32_t v;

	v = APICAL_READ_32(0x2048);
	APICAL_WRITE_32(0x2048, (v & 0xffff00ffu) | (((uint32_t)value >> 24) << 8));

	v = APICAL_READ_32(0x2048);
	APICAL_WRITE_32(0x2048, (v & 0xff00ffffu) | ((uint32_t)value & 0xff0000u));

	v = APICAL_READ_32(0x2048);
	APICAL_WRITE_32(0x2048, (v & 0x00ffffffu) | (((uint32_t)value >> 8) << 24));

	v = APICAL_READ_32(0x204c);
	return write_data_tail(0x204c, (v & 0xffffff00u) | ((uint32_t)value & 0xffu));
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019110 origin=model_output original=ae_roi.part.1 */
int32_t ae_roi_part_1(void *ctx_ptr, int32_t roi, int32_t *ret)
{
	uint32_t x_end = (roi >> 8) & 0xff;
	uint32_t x_start = (uint32_t)roi >> 24;	/* stock: srl (0x187c4) */

	if (x_start >= x_end) {
		*ret = 1;
		return 5;
	}

	uint32_t y_start = (roi >> 16) & 0xff;
	uint32_t y_end = roi & 0xff;

	if (y_start >= y_end) {
		*ret = 1;
		return 5;
	}

	struct t20_isp_ctx *isp = ctx_ptr;
	struct t20_fw_outer *fw = isp->fw;
	isp->ae.roi = roi;

	if (fw->hflip != 0) {
		uint8_t tmp = (~x_start) & 0xff;
		x_start = (~x_end) & 0xff;
		x_end = tmp;
	}

	if (fw->vflip != 0) {
		uint8_t tmp = (~y_start) & 0xff;
		y_start = (~y_end) & 0xff;
		y_end = tmp;
	}

	int32_t zones = APICAL_READ_32(0x830);
	uint32_t cols = zones & 0xff;
	uint32_t rows = (APICAL_READ_32(0x830) & 0xff00) >> 8;
	uint32_t row_count = rows & 0xffff;
	int32_t row = 0;

	uint32_t col_first = (int32_t)((int32_t)(x_start * cols) / 255) & 0xffff;
	uint32_t row_first = (int32_t)((int32_t)(y_start * rows) / 255) & 0xffff;
	uint32_t col_last = (int32_t)((int32_t)(x_end * cols) / 255) & 0xffff;
	uint32_t row_last = (int32_t)((int32_t)(y_end * rows) / 255) & 0xffff;

	while ((row & 0xffff) < row_count) {
		int32_t above = (row & 0xffff) < (int32_t)row_first ? 1 : 0;
		int32_t below = (int32_t)row_last < (row & 0xffff) ? 1 : 0;
		uint32_t col = 0;

		do {
			uint32_t addr = (uintptr_t)col + (uint32_t)row * 15 + 0x1e00;
			uint32_t aligned = addr & 0xfffffffc;
			uint32_t val;

			if (above != 0) {
				val = APICAL_READ_32(aligned) & ~(0xff << ((addr << 3) & 0x1f));
			} else {
				if (below != 0) {
					val = APICAL_READ_32(aligned) & ~(0xff << ((addr << 3) & 0x1f));
				} else {
					if (col < col_first) {
						val = APICAL_READ_32(aligned) & ~(0xff << ((addr << 3) & 0x1f));
					} else {
						if (col_last < col) {
							val = APICAL_READ_32(aligned) & ~(0xff << ((addr << 3) & 0x1f));
						} else {
							uint32_t shift = (addr & 3) << 3;
							val = (APICAL_READ_32(aligned) & ~(0xff << (shift & 0x1f))) | (0xf << (shift & 0x1f));
						}
					}
				}
			}

			APICAL_WRITE_32(aligned, val);
			col++;
		} while (col <= cols);

		row++;
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000193a0 origin=model_output original=awb_roi.part.2 */
int32_t awb_roi_part_2(void *ctx_ptr, int32_t roi, int32_t *ret)
{
	uint32_t x_end = (roi >> 8) & 0xff;
	uint32_t x_start = (uint32_t)roi >> 24;	/* stock: srl (0x18a54) */

	if (x_start >= x_end) {
		*ret = 1;
		return 5;
	}

	uint32_t y_start = (roi >> 16) & 0xff;
	uint32_t y_end = roi & 0xff;

	if (y_start >= y_end) {
		*ret = 1;
		return 5;
	}

	struct t20_isp_ctx *isp = ctx_ptr;
	struct t20_fw_outer *fw = isp->fw;
	isp->awb.roi = roi;

	if (fw->hflip != 0) {
		uint8_t tmp = (~x_start) & 0xff;
		x_start = (~x_end) & 0xff;
		x_end = tmp;
	}

	if (fw->vflip != 0) {
		uint8_t tmp = (~y_start) & 0xff;
		y_start = (~y_end) & 0xff;
		y_end = tmp;
	}

	int32_t zones = APICAL_READ_32(0x870);
	uint32_t cols = zones & 0xff;
	int32_t zones_again = APICAL_READ_32(0x870);
	uint32_t rows = (zones_again & 0xff00) >> 8;
	uint32_t row_count = rows & 0xffff;

	int32_t row = 0;
	uint32_t col_first = (x_start * cols) / 255;
	uint32_t row_first = (y_start * rows) / 255;
	uint32_t col_last = (x_end * cols) / 255;
	uint32_t row_last = (y_end * rows) / 255;

	while ((row & 0xffff) < row_count) {
		int32_t above = ((row & 0xffff) < (int32_t)row_first) ? 1 : 0;
		uint32_t col = 0;
		int32_t above_now = above;

		do {
			uint32_t addr;
			uint32_t word_addr;
			uint32_t write_addr;
			uint32_t word;

			if (above_now != 0) {
				addr = (uintptr_t)col + row * 15 + 0x1f00;
				word_addr = addr & 0xfffffffc;
				write_addr = word_addr;
				word = APICAL_READ_32(word_addr) & ~(0xff << ((addr << 3) & 0x1f));
			} else {
				addr = (uintptr_t)col + row * 15 + 0x1f00;
				if ((uint32_t)row_last >= (row & 0xffff)) {
					word_addr = addr & 0xfffffffc;
					if (col < col_first) {
						write_addr = word_addr;
						word = APICAL_READ_32(word_addr) & ~(0xff << ((addr << 3) & 0x1f));
					} else if ((uint32_t)col_last < col) {
						write_addr = word_addr;
						word = APICAL_READ_32(word_addr) & ~(0xff << ((addr << 3) & 0x1f));
					} else {
						uint32_t addr_in = (uintptr_t)col + row * 15 + 0x1f00;
						uint32_t word_addr_in = addr_in & 0xfffffffc;
						uint32_t shift = (addr_in & 3) << 3;
						word = (APICAL_READ_32(word_addr_in) & ~(0xff << (shift & 0x1f))) | (0xf << (shift & 0x1f));
						write_addr = word_addr_in;
					}
				} else {
					word_addr = addr & 0xfffffffc;
					write_addr = word_addr;
					word = APICAL_READ_32(word_addr) & ~(0xff << ((addr << 3) & 0x1f));
				}
			}

			APICAL_WRITE_32(write_addr, word);
			col = col + 1;
			above_now = above;
		} while (cols >= col);

		row += 1;
	}

	return 0;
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000001963c origin=model_output original=selftest_sensor_id */
int32_t selftest_sensor_id(struct t20_isp_ctx *ctx, int32_t unused_value,
			   char direction, int32_t *result)
{
	uint16_t (*get_id)(struct t20_sbus *bus);
	static bool warned;

	*result = 0;
	if ((direction & 0xff) != 1)
		return 2;
	/*
	 * OEM 0x18cf4: lw v0,208(a0); jalr v0 with a0 + 52 -- the callback
	 * pointer is loaded from sensor.ctrl.get_id.  The recovery called the
	 * address of the field itself (a jump into __fw data).  Refuse an
	 * unset callback instead of calling NULL.
	 */
	get_id = ctx->sensor.ctrl.get_id;
	if (!get_id) {
		if (!warned) {
			warned = true;
			printk(KERN_ERR "T20FW selftest_sensor_id: no sensor get_id callback\n");
		}
		return 2;
	}
	*result = get_id(&ctx->sensor.ctrl.sbus);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019688 origin=model_output original=selftest_sensor_interface */
int32_t selftest_sensor_interface(int32_t unused_a, int32_t unused_b, char mode, int32_t *result)
{
	*result = 0;
	if (((mode & 0xff) ^ 1) == 0)
		return 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000196a0 origin=fragment_seed original=selftest_isp_interface */
int32_t selftest_isp_interface(uint32_t ctx_addr, uint32_t value, uint32_t direction, uintptr_t ret_addr)
{
	/* OEM 0x18ed0: GET only (else 2).  Writes the pattern 0x1234 to the
	 * low half of ISP register 0x10, reads it back, restores the old
	 * value; 0 = the register interface works, 5 = it does not.  The
	 * recovery returned 0 for all of them. */
	uint32_t saved;
	uint32_t readback;

	direction &= 0xff;
	*(uint32_t *)ret_addr = 0;
	if (direction != 1)
		return 2;

	saved = APICAL_READ_32(0x10);
	APICAL_WRITE_32(0x10, (APICAL_READ_32(0x10) & 0xffff0000) | 0x1234);
	readback = APICAL_READ_32(0x10);
	APICAL_WRITE_32(0x10, (APICAL_READ_32(0x10) & 0xffff0000) |
		(saved & 0xffff));
	return (readback & 0xffff) == 0x1234 ? 0 : 5;
}

/*
 * OEM API accessor template (51 functions, e.g. system_manual_awb 0x19150):
 * *ret = 0 first (bne delay slot); dir 1 (GET) returns the stab field,
 * dir 0 (SET) stores it, any other direction returns 2 without a store.
 */
static int32_t t20_api_stab_u8(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off)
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

static int32_t t20_api_stab_u16(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off)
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

static int32_t t20_api_stab_u32(uint32_t val, uint32_t dir, int32_t *ret, uint32_t off)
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

/* WHOLE_DRIVER_CANDIDATE fn_00000000000197a4 origin=model_output original=system_manual_exposure */
int32_t system_manual_exposure(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_exposure));
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000197e0 origin=model_output original=system_manual_exposure_ratio */
int32_t system_manual_exposure_ratio(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_exposure_ratio));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001981c origin=model_output original=system_manual_integration_time */
int32_t system_manual_integration_time(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_integration_time));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019858 origin=model_output original=system_manual_sensor_analog_gain */
int32_t system_manual_sensor_analog_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_sensor_analog_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019894 origin=model_output original=system_manual_sensor_digital_gain */
int32_t system_manual_sensor_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_sensor_digital_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000198d0 origin=model_output original=system_manual_isp_digital_gain */
int32_t system_manual_isp_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_isp_digital_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001990c origin=model_output original=system_manual_directional_sharpening */
int32_t system_manual_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_directional_sharpening));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019948 origin=model_output original=system_manual_un_directional_sharpening */
int system_manual_un_directional_sharpening(int unused, char value, char direction, int *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_un_directional_sharpening));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019984 origin=model_output original=system_manual_iridix */
int32_t system_manual_iridix(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_iridix));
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019a38 origin=model_output original=system_manual_sinter */
int32_t system_manual_sinter(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_sinter));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019a74 origin=model_output original=system_manual_temper */
int32_t system_manual_temper(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_temper));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019ab0 origin=model_output original=system_manual_awb */
int32_t system_manual_awb(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_awb));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019aec origin=model_output original=system_slow_frame_rate_enable */
int32_t system_slow_frame_rate_enable(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_slow_frame_rate_enable));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019b28 origin=model_output original=system_manual_saturation */
int32_t system_manual_saturation(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_saturation));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019b64 origin=model_output original=system_manual_exposure_time */
int32_t system_manual_exposure_time(int32_t unused, int32_t value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u32(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_exposure_time));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019ba0 origin=model_output original=system_exposure_dark_target */
int32_t system_exposure_dark_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_exposure_dark_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019bdc origin=model_output original=system_exposure_bright_target */
int32_t system_exposure_bright_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_exposure_bright_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019c18 origin=model_output original=system_exposure_ratio */
int32_t system_exposure_ratio(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_exposure_ratio));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019c54 origin=model_output original=system_max_exposure_ratio */
int32_t system_max_exposure_ratio(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_max_exposure_ratio));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019c90 origin=model_output original=system_integration_time */
int32_t system_integration_time(int32_t unused, int16_t value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u16(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_integration_time));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019ccc origin=model_output original=system_max_integration_time */
int32_t system_max_integration_time(int32_t unused, int16_t value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u16(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_max_integration_time));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019d08 origin=model_output original=system_sensor_analog_gain */
int32_t system_sensor_analog_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_sensor_analog_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019d44 origin=model_output original=system_max_sensor_analog_gain */
int system_max_sensor_analog_gain(int unused, char value, char direction, int *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_max_sensor_analog_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019d80 origin=model_output original=system_sensor_digital_gain */
int32_t system_sensor_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_sensor_digital_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019dbc origin=model_output original=system_max_sensor_digital_gain */
int32_t system_max_sensor_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_max_sensor_digital_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019df8 origin=model_output original=system_isp_digital_gain */
int32_t system_isp_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_isp_digital_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019e34 origin=model_output original=system_max_isp_digital_gain */
int32_t system_max_isp_digital_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_max_isp_digital_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019e70 origin=model_output original=system_directional_sharpening_target */
int32_t system_directional_sharpening_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_directional_sharpening_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019eac origin=model_output original=system_maximum_directional_sharpening */
int32_t system_maximum_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_maximum_directional_sharpening));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019ee8 origin=model_output original=system_minimum_directional_sharpening */
int32_t system_minimum_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_minimum_directional_sharpening));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019f24 origin=model_output original=system_un_directional_sharpening_target */
int32_t system_un_directional_sharpening_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_un_directional_sharpening_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019f60 origin=model_output original=system_maximum_un_directional_sharpening */
int32_t system_maximum_un_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_maximum_un_directional_sharpening));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019f9c origin=model_output original=system_minimum_un_directional_sharpening */
int32_t system_minimum_un_directional_sharpening(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_minimum_un_directional_sharpening));
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019fd8 origin=model_output original=system_iridix_strength_target */
int32_t system_iridix_strength_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_iridix_strength_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a014 origin=model_output original=system_maximum_iridix_strength */
int32_t system_maximum_iridix_strength(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_maximum_iridix_strength));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a050 origin=model_output original=system_minimum_iridix_strength */
int32_t system_minimum_iridix_strength(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_minimum_iridix_strength));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a08c origin=model_output original=system_sinter_threshold_target */
int32_t system_sinter_threshold_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_sinter_threshold_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a0c8 origin=model_output original=system_maximum_sinter_strength */
int32_t system_maximum_sinter_strength(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_maximum_sinter_strength));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a104 origin=model_output original=system_minimum_sinter_strength */
int32_t system_minimum_sinter_strength(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_minimum_sinter_strength));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a140 origin=model_output original=system_temper_threshold_target */
int32_t system_temper_threshold_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_temper_threshold_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a17c origin=model_output original=system_maximum_temper_strength */
int32_t system_maximum_temper_strength(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_maximum_temper_strength));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a1b8 origin=model_output original=system_minimum_temper_strength */
int32_t system_minimum_temper_strength(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_minimum_temper_strength));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a1f4 origin=model_output original=system_awb_red_gain */
int32_t system_awb_red_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_awb_red_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a230 origin=model_output original=system_awb_blue_gain */
int32_t system_awb_blue_gain(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_awb_blue_gain));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a26c origin=model_output original=system_saturation_target */
int32_t system_saturation_target(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_saturation_target));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a2a8 origin=model_output original=system_anti_flicker_frequency */
int32_t system_anti_flicker_frequency(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_anti_flicker_frequency));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a2e4 origin=model_output original=system_ae_compensation */
int32_t system_ae_compensation(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_ae_compensation));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a320 origin=model_output original=system_calibrate_bad_pixels */
int32_t system_calibrate_bad_pixels(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_calibrate_bad_pixels));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a35c origin=fragment_seed original=selftest_lens_interface */
int32_t selftest_lens_interface(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr)
{
	/* OEM 0x199fc: *ret = 0, status 2 (not supported); the recovery lost
	 * the delay-slot "li v0,2" and reported success */
	*(uint32_t *)ret_ptr = 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a368 origin=model_output original=selftest_isp_revision */
int32_t selftest_isp_revision(int32_t unused_a, int32_t unused_b, char mode, int32_t *result)
{
	*result = 0;
	if ((mode & 0xff) != 1)
		return 2;
	*result = APICAL_READ_32(8);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a3b8 origin=model_output original=selftest_fw_revision */
int32_t selftest_fw_revision(int32_t unused_ctx, int32_t unused_value, char direction, int32_t *result)
{
	int32_t revision;
	int32_t status;

	if ((direction & 0xff) != 1) {
		revision = 0;
		status = 2;
	} else {
		revision = 0x379a1bd;
		status = 0;
	}

	*result = revision;
	return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a3e4 origin=model_output original=selftest_api_revision */
int32_t selftest_api_revision(int32_t unused_ctx, int32_t unused_value, char direction, int32_t *result)
{
	/* OEM 0x19a84: GET (1) reports API revision 100 with status 0, any
	 * other direction *ret = 0 and status 2 (movn/movz on dir ^ 1; the
	 * recovery swapped the two values) */
	if ((uint8_t)direction == 1) {
		*result = 100;
		return 0;
	}
	*result = 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a404 origin=fragment_seed original=selftest_calibration_revision */
int32_t selftest_calibration_revision(uint32_t unused_ctx, uint32_t unused_value, uint32_t direction, uintptr_t result_addr)
{
	uint32_t *result = (uint32_t *)result_addr;

	*result = 0;
	if ((direction & 255) == 1) {
		uint32_t date = *(uint16_t *)&sensor_calibration_date;
		uint32_t no = *(uint8_t *)&sensor_no;

		*result = (date << 8) | (no << 24);
		return 0;
	}
	return 2;	/* stock 0x19ab0 */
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a5b4 origin=model_output original=test_pattern_enable */
int32_t test_pattern_enable(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    uint32_t dir = (uint32_t)direction & 0xff;

    *result = 0;

    if (dir == 0) {
        int32_t val;
        if (value != 2)
            val = APICAL_READ_32(0x9c0) & 0xfffffffe;
        else
            val = APICAL_READ_32(0x9c0) | 1;
        APICAL_WRITE_32(0x9c0, val);
        return 0;
    }

    if (dir != 1)
        return 2;

    if ((APICAL_READ_32(0x9c0) & 1) != dir)
        *result = 3;
    else
        *result = 2;

    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001a67c origin=model_output original=test_pattern */
int32_t test_pattern(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
	uint32_t mode = (uint32_t)direction;

	*result = 0;

	if (mode != 0) {
		if (mode != 1)
			return 2;

		/* OEM 0x19da8: only the pattern byte */
		*result = (uint32_t)APICAL_READ_32(0x9c4) & 0xff;
		return 0;
	}

	/* OEM 0x19d38/0x19d60: the value (a1) selects the pattern, ctx is
	 * the API context */
	if ((uint32_t)value >= 4) {
		*result = 1;
		return 5;
	}

	APICAL_WRITE_32(0x9c4, (APICAL_READ_32(0x9c4) & 0xffffff00) | (uint32_t)value);
	return 0;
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
static void t20_wait_isp_state_clear(uint32_t reg)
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b280 origin=model_output original=wdr_mode */
int32_t wdr_mode(void *ctx, int32_t value, char direction, int32_t *result)
{
    /*
     * OEM T10 module 0x1a1a0 (same Apical 3.12 firmware as T20): ctx is the API context
     * (fw_ctx + 0x18) and ctx + 0x14e8 is general_fsm.p_fsm_mgr, which is
     * *loaded* to reach the FSM manager:
     *
     *     SET 14/15: mgr[0x1527] = 0/1, ctx[0x1528] = 0, return 0
     *     GET:       mgr[0x1524] 0 -> 14, 1 -> 15, else return 5
     *
     * The earlier reconstruction stored 0 to ctx + 0x14e8 instead.  That
     * NULLed general_fsm.p_fsm_mgr on the first WDR_MODE_ID set (tuning
     * open applies the WDR control whenever ispmem leaves room for the WDR
     * buffer, e.g. T10 ispmem=8M), and the next calibration update
     * (day/night) read NULL + 0x1524 in apical_api_calibration().
     */
    uint32_t dir = (uint32_t)(uint8_t)direction;
    struct t20_isp_ctx *c = ctx;
    struct t20_isp_ctx *mgr = c->general.hdr.isp;
    uint8_t cur;

    *result = 0;
    if (dir == 0) {
        if (value != 14 && value != 15) {
            *result = 1;
            return 5;
        }
        if (!mgr)
            return 5;
        mgr->general.wdr_mode_request = value == 15;
        c->general.exposure_guard_ready = 0;
        return 0;
    }
    if (dir != 1) {
        *result = 1;
        return 5;
    }
    if (!mgr)
        return 5;
    cur = mgr->general.wdr_mode;
    if (cur == 0) {
        *result = 14;
        return 0;
    }
    if (cur == 1) {
        *result = 15;
        return 0;
    }
    return 5;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b308 origin=fragment_seed original=histogram_lum */
int32_t histogram_lum(uintptr_t ctx_addr, uint32_t value, uint32_t direction, uintptr_t ret_addr)
{
	/* OEM 0x1a9a8: only GET (1) is valid (else status 1); it requests a
	 * histogram dump (AE hist_request = 1, buffer size 0) with interrupts off
	 * unless fw->irq_locked is set, *ret = 0, status 0 */
	struct t20_isp_ctx *isp = (struct t20_isp_ctx *)ctx_addr;
	struct t20_fw_outer *fw = isp->fw;

	if ((direction & 0xff) != 1)
		return 1;
	if (fw->irq_locked == 0)
		system_hw_interrupts_disable();
	apical_api_buffer_data_size = 0;
	isp->ae.hist_request = 1;
	if (isp->fw->irq_locked == 0)
		system_hw_interrupts_enable();
	*(uint32_t *)ret_addr = 0;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b39c origin=fragment_seed original=af_mode */
int32_t af_mode(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr)
{
	/* OEM 0x1aa3c: *ret = 0, status 2 (not supported); the recovery lost
	 * the delay-slot "li v0,2" and reported success */
	*(uint32_t *)ret_ptr = 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b3a8 origin=fragment_seed original=af_range_low */
int32_t af_range_low(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr)
{
	/* OEM 0x1aa48: *ret = 0, status 2 (not supported); the recovery lost
	 * the delay-slot "li v0,2" and reported success */
	*(uint32_t *)ret_ptr = 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b3b4 origin=fragment_seed original=af_range_high */
int32_t af_range_high(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr)
{
	/* OEM 0x1aa54: *ret = 0, status 2 (not supported); the recovery lost
	 * the delay-slot "li v0,2" and reported success */
	*(uint32_t *)ret_ptr = 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b3c0 origin=fragment_seed original=af_roi */
int64_t af_roi(uint32_t ctx_addr, uint32_t roi, uint32_t direction, uintptr_t ret_addr)
{
	/* OEM 0x1aa60: GET (1) -> 0, other directions -> 2; SET accepts the
	 * ROI only when x1 >= x2 byte order holds ((roi >> 24) < ((roi >> 8) &
	 * 0xff) and ((roi >> 16) & 0xff) < (roi & 0xff)), else *ret = 1 and
	 * status 5.  The recovery fell through all three exits (status 0). */
	uint32_t dir = direction & 0xff;

	if (dir != 0)
		return dir == 1 ? 0 : 2;
	if ((roi >> 24) < ((roi >> 8) & 0xff) && ((roi >> 16) & 0xff) < (roi & 0xff))
		return 0;
	*(uint32_t *)ret_addr = 1;
	return 5;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b424 origin=fragment_seed original=af_status */
int32_t af_status(uint32_t cmd, uint32_t param, uint32_t flags, uintptr_t ret_ptr)
{
	/* OEM 0x1aac4: *ret = 0, status 2 (not supported); the recovery lost
	 * the delay-slot "li v0,2" and reported success */
	*(uint32_t *)ret_ptr = 0;
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b430 origin=model_output original=ae_mode */
int32_t ae_mode(void *ctx, int32_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t mode = (uint32_t)direction & 0xff;

	*result = 0;

	if (mode != 0) {
		if (mode != 1)
			return 2;

		/* Report the current gain/integration-time manual mode. */
		uint32_t gain_is_manual = (uint32_t)isp->cmos.manual_gain;
		int32_t reported_mode;

		if (stab.global_manual_integration_time == 0) {
			if (gain_is_manual == 0)
				reported_mode = T20_API_AE_AUTO;
			else
				reported_mode = T20_API_AE_MANUAL_GAIN;
		} else if (gain_is_manual == 0) {
			reported_mode = T20_API_AE_MANUAL_EXPOSURE_TIME;
		} else {
			reported_mode = T20_API_AE_FULL_MANUAL;
		}

		*result = reported_mode;
		return 0;
	}

	if (value == T20_API_AE_FULL_MANUAL) {
		stab.global_manual_integration_time = 1;
		isp->cmos.manual_gain = 1;
	} else if ((uint32_t)value < T20_API_AE_MANUAL_GAIN) {
		if (value != T20_API_AE_AUTO)
			return 2;

		stab.global_manual_integration_time = 0;
		isp->cmos.manual_gain = 0;
	} else if (value == T20_API_AE_MANUAL_GAIN) {
		stab.global_manual_integration_time = 0;
		isp->cmos.manual_gain = 1;
	} else {
		if (value != T20_API_AE_MANUAL_EXPOSURE_TIME)
			return 2;

		stab.global_manual_integration_time = 1;
		isp->cmos.manual_gain = 0;
	}

	AE_fsm_process_state((void *)&isp->ae);
	cmos_fsm_process_state((void *)&isp->cmos);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b544 origin=model_output original=ae_split_preset */
int32_t ae_split_preset(void *ctx, int32_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t dir = (uint32_t)(uint8_t)direction;

	*result = 0;

	if (dir != 0) {
		if (dir == 1) {
			*result = (int32_t)isp->cmos.field_48;
		}
		return 0;
	}

	if (value != 0x29 && value != 0x2a)
		return 2;

	isp->cmos.field_48 = value;
	cmos_update_exposure_partitioning_lut((int32_t *)&isp->cmos);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b5ac origin=model_output original=ae_gain */
int32_t ae_gain(void *ctx, int32_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t mode = (uint32_t)(uint8_t)direction;
	int32_t status;

	*result = 0;

	if (mode != 0) {
		status = 2;
		if (mode == 1) {
			uint32_t gain = math_exp2(isp->cmos.sensor_again_log2 +
					    isp->cmos.sensor_dgain_log2 +
					    isp->cmos.isp_dgain_log2,
					    16, 8);
			*result = (int32_t)gain;
			isp->cmos.field_14 = (int32_t)gain;
			return 0;
		}
		return status;
	}

	status = 3;
	if (isp->cmos.manual_gain != 0) {
		if ((uint32_t)value < 256u) {
			*result = 1;
			return 5;
		}
		isp->cmos.field_14 = value;
		return 0;
	}
	return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b658 origin=model_output original=ae_exposure */
int32_t ae_exposure(void *ctx, int32_t value, char direction, int32_t *result)
{
	uint32_t mode = (uint32_t)(uint8_t)direction;
	uint16_t *integration_time = &stab.global_integration_time;
	uint32_t lines;
	u64 product;

	/*
	 * OEM libt20-firmware 3.12.0 apical_command_api_impl.c.o ae_exposure
	 * (0x2548): the AE exposure in microseconds is
	 * stab.global_integration_time (stab + 24, u16) * 1e6 / lines per
	 * second.  The recovered body read and wrote "(u16)stab", the low half
	 * of the table's ADDRESS, so GetEVAttr's expr_us was a constant and a
	 * SET overwrote stab bytes 0..1.
	 */
	*result = 0;

	if (mode == 1) {
		lines = (uint32_t)cmos_get_lines_per_second((int32_t *)((char *)ctx + 0x100));
		if (lines)
			*result = (int32_t)div64_u64((u64)*integration_time * 1000000ULL,
						   lines);
		return 0;
	}
	if (mode != 0)
		return 2;

	/* OEM: only with manual integration time (stab.global_manual_integration_time) and a non-zero
	 * current value; the product must leave a 32-bit quotient. */
	if (*integration_time == 0 || stab.global_manual_integration_time == 0)
		return 3;
	lines = (uint32_t)cmos_get_lines_per_second((int32_t *)((char *)ctx + 0x100));
	product = div64_u64((u64)lines * (u32)value, 1000000ULL);
	if (product > 0xffffffffULL)
		return 2;
	*integration_time = (uint16_t)product;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b7b0 origin=fragment_seed original=ae_roi */
int32_t ae_roi(uintptr_t ctx_addr, uint32_t roi, uint32_t direction, uintptr_t ret_addr)
{
	direction &= 0xff;
	if (direction == 0)
		return ae_roi_part_1((void *)ctx_addr, roi, (int32_t *)ret_addr);
	if (direction == 1) {
		*(uint32_t *)ret_addr = ((struct t20_isp_ctx *)ctx_addr)->ae.roi;
		return 0;
	}
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b7ec origin=model_output original=ae_compensation */
int32_t ae_compensation(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    unsigned int dir = (unsigned int)direction & 0xff;

    *result = 0;

    if (dir != 0) {
        if (dir == 1) {
            *result = (int32_t)stab.global_ae_compensation;
            return 0;
        }
        return 2;
    }

    if ((unsigned int)value < 256) {
        stab.global_ae_compensation = (unsigned char)value;
        return 0;
    }
    return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b834 origin=model_output original=ae_freeze */
int32_t ae_freeze(int32_t unused_ctx, int32_t value, char direction, uint32_t *result)
{
	int32_t status;

	if ((uint8_t)direction == 0) {
		uint32_t *state = result;
		int32_t cmd;

		if (value == 43)
			cmd = 38;
		else if (value == 44)
			cmd = 37;
		else
			return 2;

		return apical_command(3, 86, cmd, 0, state);
	}

	status = 2;
	if ((uint8_t)direction == 1) {
		status = apical_command(3, 86, 37, 1, result);
		if (status == 0) {
			uint32_t v = *result;

			if (v == 37)
				v = 44;
			else if (v == 38)
				v = 43;
			else
				return 2;

			*result = v;
		}
	}

	return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b908 origin=model_output original=ae_integrator_set */
int32_t ae_integrator_set(void *ctx, int32_t value, char direction, int32_t *result)
{
	uint32_t *base = (uint32_t *)ctx;

	if ((uint32_t)direction == 0) {
		base[0x328 / 4] = value;
		base[0x32c / 4] = 0;
	} else if ((uint32_t)direction == 1) {
		*result = base[0x320 / 4];
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b938 origin=model_output original=get_awb_idx */
uint32_t get_awb_idx(int32_t mode)
{
	uint32_t idx = (uint32_t)mode - 0x35u;

	if (idx >= 6u)
		return 0;

	return awb_idx_table[idx];
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001b960 origin=model_output original=awb_mode */
int32_t awb_mode(void *ctx, int32_t value, char direction, int32_t *result)
{
    struct t20_isp_ctx *isp = ctx;
    int32_t ret;
    uint8_t mode = (uint8_t)direction;

    *result = 0;

    if (mode != 0) {
        if (mode != 1)
            return 2;

        if (stab.global_manual_awb != 0)
            *result = isp->awb.api_mode;
        else
            *result = 0x32;
        return 0;
    }

    if (value == 0x33) {
        stab.global_manual_awb = 1;
        isp->awb.auto_mode = 0;
        AWB_fsm_process_state((int32_t *)&isp->awb);
        isp->awb.api_mode = value;
        ret = 0;
    } else if ((uint32_t)value >= 0x34) {
        if ((uint32_t)value >= 0x3b)
            ret = 2;
        else {
            int16_t *lut = (int16_t *)_GET_MOD_ENTRY16_PTR(0xff);
            uint32_t idx = get_awb_idx(value) << 2;
            int16_t *entry = (void *)((uintptr_t)lut + idx);
            uint32_t red = (uint32_t)(uint16_t)entry[0];
            uint32_t blue = (uint32_t)(uint16_t)entry[1];

            isp->awb.auto_mode = 0;
            stab.global_manual_awb = 1;
            isp->awb.api_mode = value;
            stab.global_awb_red_gain = (uint8_t)(red >> 1);
            stab.global_awb_blue_gain = (uint8_t)(blue >> 1);
            ret = 0;
        }
    } else {
        if (value != 0x32)
            ret = 2;
        else {
            isp->awb.auto_mode = 1;
            stab.global_manual_awb = 0;
            isp->awb.api_mode = value;
            ret = 0;
        }
    }

    return ret;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001baa4 origin=model_output original=awb_red_gain */
int32_t awb_red_gain(void *ctx, int32_t value, char direction, int32_t *result)
{
    uint32_t mode = (uint32_t)(uint8_t)direction;
    *result = 0;
    if (mode != 0) {
        if (mode == 1) {
            int32_t val;
            if ((int8_t)stab.global_manual_awb == 0)
                val = (int32_t)(*(uint16_t *)((char *)ctx + 0x760) >> 1);
            else
                val = (int32_t)(uint8_t)stab.global_awb_red_gain;
            *result = val;
            return 0;
        }
        return 2;
    }
    if ((uint32_t)value < 256u) {
        if (stab.global_manual_awb != 0) {
            stab.global_awb_red_gain = (uint8_t)value;
            return 0;
        }
    }
    return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001bb14 origin=model_output original=awb_blue_gain */
int32_t awb_blue_gain(void *ctx, int32_t value, char direction, int32_t *result)
{
	uint32_t dir = (uint32_t)(uint8_t)direction;
	uint32_t status;

	*result = 0;

	if (dir != 0) {
		status = 2;
		if (dir == 1) {
			uint32_t gain;
			if ((uint8_t)stab.global_manual_awb == 0)
				gain = (uint32_t)(*(uint16_t *)((char *)ctx + 0x762) >> 1);
			else
				gain = (uint8_t)stab.global_awb_blue_gain;
			*result = gain;
			return 0;
		}
	} else {
		status = 2;
		if ((uint32_t)value < 0x100 && (uint8_t)stab.global_manual_awb != 0) {
			stab.global_awb_blue_gain = (uint8_t)value;
			return 0;
		}
	}

	return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001bb84 origin=model_output original=awb_temperature */
int32_t awb_temperature(void *ctx, int32_t unused_value, char direction, int32_t *result)
{
    struct t20_isp_ctx *isp = ctx;
    int32_t status;

    *result = 0;

    if ((uint8_t)direction == 1) {
        status = 0;
        *result = t20_member(isp, awb.color_temp) / 100;
    } else {
        status = 2;
    }

    return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001bbc0 origin=fragment_seed original=awb_roi */
int32_t awb_roi(uintptr_t ctx_addr, uint32_t roi, uint32_t direction, uintptr_t ret_addr)
{
	direction &= 0xff;
	if (direction == 0)
		return awb_roi_part_2((void *)ctx_addr, roi, (int32_t *)ret_addr);
	if (direction == 1) {
		*(uint32_t *)ret_addr = ((struct t20_isp_ctx *)ctx_addr)->awb.roi;
		return 0;
	}
	return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001bbfc origin=model_output original=awb_range_low */
/*
 * AWB colour-temperature range low setter/getter.  The API value is a
 * colour temperature in units of 100 K; the firmware stores it in kelvin
 * and derives reciprocal RG/BG position factors by interpolating the
 * calibration curves.  The getter returns kelvin / 100.
 */
int awb_range_low(void *api, int color_temp, char direction, int32_t *result_out)
{
	enum {
		CALIBRATION_COLOR_TEMP = 0xeb,
		CALIBRATION_CT_RG_POS_CALC = 0xe0,
		CALIBRATION_CT_BG_POS_CALC = 0xe4,
	};
	struct t20_isp_ctx *isp = api;
	uint32_t cmd_id = (uint32_t)(uint8_t)direction;
	uint32_t mired;
	uint32_t bg_inv_src;
	uint16_t *ct_curve;
	uint16_t *rg_curve;
	uint16_t *bg_curve;
	uint32_t ct_len;
	uint32_t rg_len;
	uint32_t bg_len;
	uint32_t ct_last;
	uint32_t rg_last;
	uint32_t bg_last;
	uint32_t ct_first;
	uint32_t rg_first;
	uint32_t bg_first;
	uint32_t lower_index;
	uint32_t lower_offset;
	uint32_t upper_offset;
	uint32_t rg_hi;
	uint32_t rg_lo;
	uint32_t ct_hi;
	uint32_t ct_lo;
	uint32_t bg_hi;
	uint32_t bg_lo;
	uint32_t ct_span;
	uint32_t interp;
	uint32_t quotient;
	uint32_t bg_interp;
	int16_t rg_interp;
	int16_t bg_base;
	uint32_t rg_interp_u;
	int16_t rg_inv;
	int16_t bg_inv;
	int32_t rg_div;
	int32_t bg_div;
	int32_t high_color_temp;
	int16_t high_rg_inv;
	int32_t low_color_temp;
	int16_t low_rg_inv;
	int32_t high_rg_div;
	int32_t low_rg_div;
	int32_t bg_div_edge;

	*result_out = 0;

	if (cmd_id != 0) {
		if (cmd_id != 1)
			return 2;
		*result_out = isp->awb.color_temp_kelvin / 0x64;
		return 0;
	}

	if (color_temp != 0) {
		int32_t scaled_ct = color_temp * 0x64;
		if (scaled_ct == 0)
			return -1;
		mired = 0xf4240u / (uint32_t)scaled_ct;
	} else {
		ct_curve = _GET_USHORT_PTR(CALIBRATION_COLOR_TEMP);
		ct_len = _GET_LEN(CALIBRATION_COLOR_TEMP);
		mired = (uintptr_t)ct_curve[((ct_len - 1) << 1) / 2];
	}

	ct_curve = _GET_USHORT_PTR(CALIBRATION_COLOR_TEMP);
	ct_first = (uint32_t)ct_curve[0];

	if (ct_first < mired) {
		uint32_t node = 0;
		ct_len = _GET_LEN(CALIBRATION_COLOR_TEMP);
		ct_last = (uint32_t)ct_curve[((ct_len - 1) << 1) / 2];

		if (mired < ct_last) {
			while ((uint32_t)ct_curve[node] < mired)
				node++;

			lower_index = node - 1;
			upper_offset = (lower_index + 1) << 1;
			lower_offset = lower_index << 1;

			rg_curve = _GET_USHORT_PTR(CALIBRATION_CT_RG_POS_CALC);
			ct_curve = _GET_USHORT_PTR(CALIBRATION_COLOR_TEMP);
			bg_curve = _GET_USHORT_PTR(CALIBRATION_CT_BG_POS_CALC);

			rg_hi = (uint32_t)rg_curve[upper_offset / 2];
			rg_lo = (uint32_t)rg_curve[lower_offset / 2];
			ct_hi = (uint32_t)ct_curve[upper_offset / 2];
			ct_lo = (uint32_t)ct_curve[lower_offset / 2];
			bg_hi = (uint32_t)bg_curve[upper_offset / 2];
			bg_lo = (uint32_t)bg_curve[lower_offset / 2];

			ct_span = ct_hi - ct_lo;
			if (ct_span == 0)
				ct_span = 1;

			interp = (rg_hi - rg_lo) * ((uintptr_t)mired - ct_lo);
			quotient = interp / ct_span;
			rg_interp = (int16_t)(rg_lo + (int16_t)quotient);

			bg_base = (int16_t)bg_curve[lower_offset / 2];
			interp = ((uintptr_t)mired - ct_lo) * (int32_t)(bg_lo - bg_hi);
			ct_span = ct_hi - ct_lo;
			if (ct_span != 0)
				quotient = interp / ct_span;
			else
				quotient = 0;

			bg_interp = (uint32_t)(bg_base - (int16_t)quotient);
			isp->awb.color_temp_kelvin = (uint32_t)(color_temp * 0x64);

			rg_interp_u = (uint32_t)(uint16_t)rg_interp;
			rg_inv = 1;
			if (rg_interp_u != 0) {
				rg_div = 0xffff / (int32_t)rg_interp_u;
				rg_inv = (int16_t)rg_div;
			}
			isp->awb.rg_pos_inv = rg_inv;

			bg_inv = 1;
			if (bg_interp != 0) {
				bg_div = 0xffff / (int32_t)bg_interp;
				bg_inv = (int16_t)bg_div;
			}
			isp->awb.bg_pos_inv = bg_inv;
		} else {
			high_color_temp = 1;
			ct_curve = _GET_USHORT_PTR(CALIBRATION_COLOR_TEMP);
			ct_len = _GET_LEN(CALIBRATION_COLOR_TEMP);
			ct_last = (uint32_t)ct_curve[((ct_len - 1) << 1) / 2];
			if (ct_last != 0)
				high_color_temp = 0xf4240 / (int32_t)ct_last;
			isp->awb.color_temp_kelvin = (uint32_t)high_color_temp;

			high_rg_inv = 1;
			rg_curve = _GET_USHORT_PTR(CALIBRATION_CT_RG_POS_CALC);
			rg_len = _GET_LEN(CALIBRATION_CT_RG_POS_CALC);
			rg_last = (uint32_t)rg_curve[((rg_len - 1) << 1) / 2];
			if (rg_last != 0) {
				high_rg_div = 0xffff / (int32_t)rg_last;
				high_rg_inv = (int16_t)high_rg_div;
			}
			isp->awb.rg_pos_inv = high_rg_inv;

			bg_curve = _GET_USHORT_PTR(CALIBRATION_CT_BG_POS_CALC);
			bg_len = _GET_LEN(CALIBRATION_CT_BG_POS_CALC);
			bg_last = (uint32_t)bg_curve[((bg_len - 1) << 1) / 2];
			if (bg_last != 0) {
				bg_inv_src = bg_last;
				bg_div_edge = 0xffff / (int32_t)bg_inv_src;
				isp->awb.bg_pos_inv = (int16_t)bg_div_edge;
			} else {
				isp->awb.bg_pos_inv = 1;
			}
		}
	} else {
		low_color_temp = 1;
		ct_curve = _GET_USHORT_PTR(CALIBRATION_COLOR_TEMP);
		ct_first = (uint32_t)ct_curve[0];
		if (ct_first != 0)
			low_color_temp = 0xf4240 / (int32_t)ct_first;
		isp->awb.color_temp_kelvin = (uint32_t)low_color_temp;

		low_rg_inv = 1;
		rg_curve = _GET_USHORT_PTR(CALIBRATION_CT_RG_POS_CALC);
		rg_first = (uint32_t)rg_curve[0];
		if (rg_first != 0) {
			low_rg_div = 0xffff / (int32_t)rg_first;
			low_rg_inv = (int16_t)low_rg_div;
		}
		isp->awb.rg_pos_inv = low_rg_inv;

		bg_curve = _GET_USHORT_PTR(CALIBRATION_CT_BG_POS_CALC);
		bg_first = (uint32_t)bg_curve[0];
		if (bg_first == 0) {
			isp->awb.bg_pos_inv = 1;
		} else {
			bg_inv_src = bg_first;
			bg_div_edge = 0xffff / (int32_t)bg_inv_src;
			isp->awb.bg_pos_inv = (int16_t)bg_div_edge;
		}
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001c0f8 origin=model_output original=awb_range_high */
int awb_range_high(void *api, int value, char direction, int32_t *result_out)
{
	uint32_t cmd_id = (uint32_t)(uint8_t)direction;
	uint32_t i;
	uint32_t e4_inv_src;
	uint16_t *eb;
	uint16_t *e0;
	uint16_t *e4;
	uint32_t eb_len;
	uint32_t e0_len;
	uint32_t e4_len;
	uint32_t eb_last;
	uint32_t e0_last;
	uint32_t e4_last;
	uint32_t idx;
	uint32_t idx_prev;
	uint32_t off_hi;
	uint32_t off_lo;
	uint32_t e0_hi;
	uint32_t e0_lo;
	uint32_t eb_lo;
	uint32_t eb_diff;
	uint32_t e4_lo;
	uint32_t e4_diff;
	int32_t e4_prod;
	uint32_t e4_quot;
	uint32_t e4_interp;
	int16_t e0_interp;
	int16_t inv_e0;
	int16_t inv_e4;
	int32_t div_e0;
	int32_t div_e4;
	int32_t high_ct;
	int16_t high_inv_e0;
	int32_t high_div_e0;
	int32_t low_ct;
	int16_t low_inv_e0;
	int32_t low_div_e0;
	int32_t div_e4_edge;

	*result_out = 0;

	if (cmd_id != 0) {
		if (cmd_id != 1)
			return 2;
		*result_out = (int32_t)((int32_t *)(api))[0xecc / 4] / 0x64;
		return 0;
	}

	if (value != 0) {
		int32_t scaled_ct = value * 0x64;
		i = 0xf4240u / (uint32_t)scaled_ct;
	} else {
		eb = (uint16_t *)_GET_USHORT_PTR(0xeb);
		eb_len = _GET_LEN(0xeb);
		i = (uintptr_t)eb[(eb_len - 1)];
	}

	eb = (uint16_t *)_GET_USHORT_PTR(0xeb);
	eb_len = _GET_LEN(0xeb);
	eb_last = (uint32_t)eb[(eb_len - 1)];

	if ((uint32_t)eb[0] < i) {
		idx = 0;
		if (i < eb_last) {
			while ((uint32_t)eb[idx] < i)
				idx++;
			idx_prev = idx - 1;
			off_hi = (idx_prev + 1) << 1;
			off_lo = idx_prev << 1;
			e0 = (uint16_t *)_GET_USHORT_PTR(0xe0);
			e4 = (uint16_t *)_GET_USHORT_PTR(0xe4);
			e0_hi = (uint32_t)e0[off_hi / 2];
			e0_lo = (uint32_t)e0[off_lo / 2];
			eb_lo = (uint32_t)eb[off_lo / 2];
			eb_diff = (uint32_t)eb[off_hi / 2] - eb_lo;
			if (eb_diff == 0)
				eb_diff = 1;
			e0_interp = (int16_t)((int16_t)e0[off_lo / 2] + (int16_t)(((int32_t)(e0_hi - e0_lo) * (int32_t)((uintptr_t)i - eb_lo)) / (int32_t)eb_diff));
			e4_lo = (uint32_t)e4[off_lo / 2];
			e4_diff = e4_lo - (uint32_t)e4[off_hi / 2];
			e4_prod = (int32_t)((uintptr_t)i - eb_lo) * (int32_t)e4_diff;
			e4_quot = (uint32_t)e4_prod / (uint32_t)eb_diff;
			e4_interp = (uint32_t)((int16_t)e4[off_lo / 2] - (int16_t)e4_quot);
			((uintptr_t *)(uintptr_t)(api))[0xecc / 4] = value * 0x64;
			inv_e0 = 1;
			if ((uint32_t)e0_interp != 0) {
				div_e0 = 0xffff / (int32_t)(uint32_t)e0_interp;
				inv_e0 = (int16_t)div_e0;
			}
			((int16_t *)api)[0xed4 / 2] = inv_e0;
			inv_e4 = 1;
			if (e4_interp != 0) {
				div_e4 = 0xffff / (int32_t)e4_interp;
				inv_e4 = (int16_t)div_e4;
			}
			((int16_t *)api)[0xed6 / 2] = inv_e4;
		} else {
			high_ct = 1;
			if (eb_last != 0)
				high_ct = 0xf4240 / (int32_t)eb_last;
			((int32_t *)api)[0xecc / 4] = high_ct;
			high_inv_e0 = 1;
			e0 = (uint16_t *)_GET_USHORT_PTR(0xe0);
			e0_len = _GET_LEN(0xe0);
			e0_last = (uint32_t)e0[(e0_len - 1)];
			if (e0_last != 0) {
				high_div_e0 = 0xffff / (int32_t)e0_last;
				high_inv_e0 = (int16_t)high_div_e0;
			}
			((int16_t *)api)[0xed4 / 2] = high_inv_e0;
			e4 = (uint16_t *)_GET_USHORT_PTR(0xe4);
			e4_len = _GET_LEN(0xe4);
			e4_last = (uint32_t)e4[(e4_len - 1)];
			if (e4_last != 0) {
				e4_inv_src = e4_last;
				div_e4_edge = 0xffff / (int32_t)e4_inv_src;
				((int16_t *)api)[0xed6 / 2] = (int16_t)div_e4_edge;
			} else {
				((int16_t *)api)[0xed6 / 2] = 1;
			}
		}
	} else {
		low_ct = 1;
		if ((uint32_t)eb[0] != 0)
			low_ct = 0xf4240 / (int32_t)(uint32_t)eb[0];
		((int32_t *)api)[0xecc / 4] = low_ct;
		low_inv_e0 = 1;
		e0 = (uint16_t *)_GET_USHORT_PTR(0xe0);
		if ((uint32_t)e0[0] != 0) {
			low_div_e0 = 0xffff / (int32_t)(uint32_t)e0[0];
			low_inv_e0 = (int16_t)low_div_e0;
		}
		((int16_t *)api)[0xed4 / 2] = low_inv_e0;
		e4 = (uint16_t *)_GET_USHORT_PTR(0xe4);
		if ((uint32_t)e4[0] == 0) {
			((int16_t *)api)[0xed6 / 2] = 1;
		} else {
			e4_inv_src = (uint32_t)e4[0];
			div_e4_edge = 0xffff / (int32_t)e4_inv_src;
			((int16_t *)api)[0xed6 / 2] = (int16_t)div_e4_edge;
		}
	}
	return 0;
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000001c6a0 origin=model_output original=awb_freeze */
int32_t awb_freeze(int32_t unused_ctx, int32_t value, char direction, uint32_t *result)
{
	uint32_t mode = (uint32_t)direction;
	int32_t status;

	if (mode == 0) {
		uint32_t *ptr;
		int32_t *new_mode;

		if (value == 0x2b) {
			ptr = result;
			new_mode = 0x33;
		} else if (value == 0x2c) {
			ptr = result;
			new_mode = 0x32;
		} else {
			return 1;
		}

		return apical_command(3, 0x60, new_mode, 0, ptr);
	}

	status = 2;

	if (mode == 1) {
		status = apical_command(3, 0x60, 0x32, 1, result);

		if (status == 0) {
			uint32_t *cur = *result;
			uint32_t newv;

			if (cur == 0x32) {
				newv = 0x2c;
			} else if (cur == 0x33) {
				newv = 0x2b;
			} else {
				return 1;
			}

			*result = newv;
		}
	}

	return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001c774 origin=model_output original=antiflicker_mode */
int32_t antiflicker_mode(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    uint32_t mode = (uint32_t)(uint8_t)direction;
    *result = 0;
    int32_t status;

    if (mode != 0) {
        status = 2;
        if (mode == 1) {
            *result = (int32_t)stab.global_anti_flicker_frequency;
            return 0;
        }
    } else {
        status = 2;
        if ((uint32_t)value < 256u) {
            stab.global_anti_flicker_frequency = (uint8_t)value;
            return 0;
        }
    }

    return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001c7bc origin=model_output original=iridix */
int32_t iridix(void *api, int32_t value, char direction, int32_t *result_out)
{
    struct t20_isp_ctx *isp = api;
    int32_t is_get = (uint8_t)direction;
    int32_t reported_mode;
    int32_t *ev_limit;
    uint8_t *max_strength;
    int32_t requested_mode;

    *result_out = 0;

    if (is_get != 0) {
        if (is_get != 1)
            return 2;

        reported_mode = T20_API_OFF;
        if ((APICAL_READ_32(0x3c0) & 1) == is_get) {
            if (stab.global_manual_iridix != 0)
                reported_mode = T20_API_IRIDIX_MANUAL;
            else
                reported_mode = isp->iridix.api_mode;
        }
        *result_out = reported_mode;
        return 0;
    }

    requested_mode = value;

    /*
     * Every auto preset rewrites the first word of the Iridix EV-limit
     * table (0x24) and the first byte of the maximum-strength table (0x5b).
     * The packed curve words are OEM constants.
     */
    if (value == T20_API_IRIDIX_3D) {
        ev_limit = (int32_t *)_GET_UINT_PTR(T20_CAL_IRIDIX_EV_LIM_NO_STR_LINEAR);
        *ev_limit = 0x18be5d;
        max_strength = (uint8_t *)_GET_UCHAR_PTR(T20_CAL_IRIDIX_STRENGTH_MAXIMUM);
        *max_strength = (uint8_t)(-1);
        stab.global_manual_iridix = 0;
        APICAL_WRITE_32(0x3c0, APICAL_READ_32(0x3c0) | 1);
        stab.global_maximum_iridix_strength = *(uint8_t *)_GET_UCHAR_PTR(T20_CAL_IRIDIX_STRENGTH_MAXIMUM);
        isp->iridix.api_mode = requested_mode;
        return 0;
    } else if ((uint32_t)value >= T20_API_IRIDIX_3E) {
        if (value == T20_API_IRIDIX_3F) {
            ev_limit = (int32_t *)_GET_UINT_PTR(T20_CAL_IRIDIX_EV_LIM_NO_STR_LINEAR);
            *ev_limit = 0x12a3dd;
            max_strength = (uint8_t *)_GET_UCHAR_PTR(T20_CAL_IRIDIX_STRENGTH_MAXIMUM);
            *max_strength = 0x6e;
            stab.global_manual_iridix = 0;
            APICAL_WRITE_32(0x3c0, APICAL_READ_32(0x3c0) | 1);
            stab.global_maximum_iridix_strength = *(uint8_t *)_GET_UCHAR_PTR(T20_CAL_IRIDIX_STRENGTH_MAXIMUM);
            isp->iridix.api_mode = requested_mode;
            return 0;
        }
        if ((uint32_t)value < T20_API_IRIDIX_3F) {
            ev_limit = (int32_t *)_GET_UINT_PTR(T20_CAL_IRIDIX_EV_LIM_NO_STR_LINEAR);
            *ev_limit = 0x12a3dd;
            max_strength = (uint8_t *)_GET_UCHAR_PTR(T20_CAL_IRIDIX_STRENGTH_MAXIMUM);
            *max_strength = 0xbe;
            stab.global_manual_iridix = 0;
            APICAL_WRITE_32(0x3c0, APICAL_READ_32(0x3c0) | 1);
            stab.global_maximum_iridix_strength = *(uint8_t *)_GET_UCHAR_PTR(T20_CAL_IRIDIX_STRENGTH_MAXIMUM);
            isp->iridix.api_mode = T20_API_IRIDIX_3E;
            return 0;
        } else {
            if (value != T20_API_IRIDIX_40)
                return 2;
            ev_limit = (int32_t *)_GET_UINT_PTR(T20_CAL_IRIDIX_EV_LIM_NO_STR_LINEAR);
            *ev_limit = 0x18be5d;
            max_strength = (uint8_t *)_GET_UCHAR_PTR(T20_CAL_IRIDIX_STRENGTH_MAXIMUM);
            *max_strength = 0xbe;
            stab.global_maximum_iridix_strength = *(uint8_t *)_GET_UCHAR_PTR(T20_CAL_IRIDIX_STRENGTH_MAXIMUM);
            APICAL_WRITE_32(0x3c0, APICAL_READ_32(0x3c0) | 1);
            stab.global_manual_iridix = 0;
            isp->iridix.api_mode = value;
            return 0;
        }
    } else if (value == T20_API_IRIDIX_MANUAL) {
        APICAL_WRITE_32(0x3c0, APICAL_READ_32(0x3c0) | 1);
        APICAL_WRITE_32(0x3c0, APICAL_READ_32(0x3c0) | 1);
        stab.global_manual_iridix = 1;
        isp->iridix.api_mode = value;
        return 0;
    } else if ((uint32_t)value >= T20_API_IRIDIX_3C) {
        ev_limit = (int32_t *)_GET_UINT_PTR(T20_CAL_IRIDIX_EV_LIM_NO_STR_LINEAR);
        *ev_limit = 0xf76fa2;
        max_strength = (uint8_t *)_GET_UCHAR_PTR(T20_CAL_IRIDIX_STRENGTH_MAXIMUM);
        *max_strength = 0xff;
        stab.global_manual_iridix = 0;
        APICAL_WRITE_32(0x3c0, APICAL_READ_32(0x3c0) | 1);
        stab.global_maximum_iridix_strength = *(uint8_t *)_GET_UCHAR_PTR(T20_CAL_IRIDIX_STRENGTH_MAXIMUM);
        isp->iridix.api_mode = T20_API_IRIDIX_3C;
        return 0;
    } else {
        if (value != T20_API_OFF)
            return 2;
        APICAL_WRITE_32(0x3c0, APICAL_READ_32(0x3c0) & 0xfffffffe);
        isp->iridix.api_mode = value;
        return 0;
    }
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001cb48 origin=model_output original=iridix_strength */
int32_t iridix_strength(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
	uint32_t mode = (uint32_t)direction & 0xff;

	*result = 0;

	if (mode != 0) {
		if (mode != 1)
			return 2;
		*result = (int32_t)stab.global_iridix_strength_target;
		return 0;
	}

	uint32_t enabled = APICAL_READ_32(0x3c0) & 1;

	if (enabled == 0 || (uint32_t)stab.global_manual_iridix != enabled)
		return 3;

	if ((uint32_t)value >= 0x100)
		return 2;

	stab.global_iridix_strength_target = (uint8_t)value;
	return 0;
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000001cc5c origin=model_output original=sinter */
int32_t sinter(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    *result = 0;
    uint32_t dir = (uint32_t)direction;
    int32_t reg_40 = APICAL_READ_32(0x40);

    if ((reg_40 & 0x200) != 0)
        return 2;

    if (dir == 0) {
        if (value == 0x3b) {
            APICAL_WRITE_32(0x280, APICAL_READ_32(0x280) | 0x10);
            stab.global_manual_sinter = 1;
            return 0;
        }
        if (value == 0x40) {
            APICAL_WRITE_32(0x280, APICAL_READ_32(0x280) | 0x10);
            stab.global_manual_sinter = 0;
            return 0;
        }
        if (value == 3) {
            APICAL_WRITE_32(0x280, APICAL_READ_32(0x280) & 0xffffffef);
            stab.global_manual_sinter = 0;
            return 0;
        }
        return 2;
    }

    if (dir == 1) {
        int32_t reg_280 = APICAL_READ_32(0x280);
        int32_t mode;
        if ((reg_280 & 0x10) != 0) {
            if (stab.global_manual_sinter == 0)
                mode = 0x40;
            else
                mode = 0x3b;
        } else {
            mode = 3;
        }
        *result = mode;
        return 0;
    }

    return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001cd94 origin=model_output original=sinter_strength */
int32_t sinter_strength(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    int32_t status;
    uint32_t *dir;
    int32_t enabled;
    uint32_t manual;
    int32_t manual_raw;
    int32_t target_raw;

    *result = 0;
    dir = (uint32_t *)(uint8_t)direction;
    status = 2;

    if ((APICAL_READ_32(0x40) & 0x200) == 0) {
        if (dir == 0) {
            enabled = (APICAL_READ_32(0x280) & 0x10) ? 1 : 0;
            status = 3;

            if (enabled != 0) {
                manual_raw = stab.global_manual_sinter;
                manual = (uint32_t)(uint8_t)manual_raw;

                if (manual == (uint32_t)enabled) {
                    if ((uint32_t)value >= 0x100) {
                        *result = (int32_t)manual;
                        return 5;
                    }
                    stab.global_sinter_threshold_target = (uint8_t)value;
                    return 0;
                }
            }
        } else if (dir == 1) {
            target_raw = stab.global_sinter_threshold_target;
            *result = (int32_t)(uint32_t)(uint8_t)target_raw;
            return 0;
        }
    }

    return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ce5c origin=model_output original=temper */
int32_t temper(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    *result = 0;
    uint32_t mode = (uint8_t)direction;
    int32_t status = APICAL_READ_32(0x40);

    if ((status & 0x400) == 0) {
        if (mode == 0) {
            if (value == 0x3b) {
                APICAL_WRITE_32(0x2c0, APICAL_READ_32(0x2c0) | 1);
                stab.global_manual_temper = 1;
            } else {
                int32_t val;
                if (value == 0x40) {
                    val = APICAL_READ_32(0x2c0) | 1;
                } else {
                    if (value != 3) {
                        *result = 1;
                        return 5;
                    }
                    val = APICAL_READ_32(0x2c0) & 0xfffffffe;
                }
                APICAL_WRITE_32(0x2c0, val);
                stab.global_manual_temper = 0;
            }
            return 0;
        }
        if (mode == 1) {
            int32_t cur_mode;
            if ((APICAL_READ_32(0x2c0) & 1) != 0) {
                cur_mode = 0x3b;
                if (stab.global_manual_temper == 0)
                    cur_mode = 0x40;
            } else {
                cur_mode = 3;
            }
            *result = cur_mode;
            return 0;
        }
        return 2;
    }
    return 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001cfa0 origin=model_output original=temper_strength */
int32_t temper_strength(int32_t unused_ctx, int32_t value, char direction, int32_t *result)
{
    int32_t status;
    uint32_t *dir;
    int32_t enabled;
    uint32_t manual;

    *result = 0;
    dir = (uint32_t *)(uint8_t)direction;
    status = 2;

    if ((APICAL_READ_32(0x40) & 0x400) == 0) {
        if (dir == 0) {
            enabled = APICAL_READ_32(0x2c0) & 1;
            status = 3;

            if (enabled != 0) {
                manual = (uint32_t)stab.global_manual_temper;

                if (manual == (uint32_t)enabled) {
                    if ((uint32_t)value >= 0x100) {
                        *result = (int32_t)manual;
                        return 5;
                    }
                    stab.global_temper_threshold_target = (uint8_t)value;
                    return 0;
                }
            }
        } else if (dir == 1) {
            *result = (int32_t)stab.global_temper_threshold_target;
            return 0;
        }
    }

    return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d064 origin=model_output original=defect_pixel */
int32_t defect_pixel(int32_t unused, int32_t command, char direction)
{
    if ((direction & 0xff) != 0)
        return 2;
    if (command != 66)
        return 2;
    stab.global_calibrate_bad_pixels = 1;
    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d090 origin=model_output original=register_address */
int32_t register_address(void *ctx, int32_t value, char direction, int32_t *result)
{
    uint32_t dir = (uint32_t)direction & 0xff;

    /* OEM T10 module 0x1bfb0: SET (0) stores the address, GET (1) returns it, any
     * other direction returns 2.  The reconstruction had SET and "other"
     * swapped.  The OEM clears *result first on every path (sw zero in the
     * delay slot of the first branch), also for the invalid direction
     * (openimp #621). */
    *result = 0;
    if (dir == 0) {
        ((struct t20_isp_ctx *)ctx)->general.register_address = value;
    } else if (dir == 1) {
        *result = ((struct t20_isp_ctx *)ctx)->general.register_address;
    } else {
        return 2;
    }

    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d0c4 origin=model_output original=register_size */
int32_t register_size(void *ctx, int32_t value, char direction, int32_t *result)
{
    uint32_t type = (uint32_t)(uint8_t)direction;
    *result = 0;

    if (type != 0) {
        if (type != 1)
            return 2;
        *result = ((struct t20_isp_ctx *)ctx)->general.register_size;
        return 0;
    }

    if ((uint32_t)(value - 8) >= 25 || (int32_t)(0x80800080u << ((value - 8) & 0x1f)) >= 0) {
        *result = 1;
        return 5;
    }

    ((struct t20_isp_ctx *)ctx)->general.register_size = (uint16_t)value;
    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d128 origin=model_output original=register_source */
int32_t register_source(void *ctx, int16_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t dir = (uint32_t)direction & 0xff;

	/* OEM clears *result on every path, also for an invalid direction (openimp #621) */
	*result = 0;
	if (dir == 0) {
		isp->general.register_source = value;
	} else if (dir == 1) {
		*result = isp->general.register_source;
	} else {
		return 2;
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d15c origin=model_output original=register_value */
int32_t register_value(void *api, uint32_t data, char direction, uint32_t *result_out)
{
	struct t20_isp_ctx *isp = api;
	uint32_t reg_id;
	struct t20_sbus *bus;
	uint32_t addr;
	uint32_t size;

	reg_id = isp->general.register_source;
	*result_out = 0;

	if (reg_id == 0x5d) {
		bus = &isp->general.sbus;
	} else if (reg_id == 0x5e) {
		bus = &isp->sensor.isp_sbus;
		isp->general.register_size = 0x10;
	} else if (reg_id == 0x5b) {
		bus = &isp->sensor.ctrl.sbus;
	} else {
		*result_out = 1;
		return 5;
	}

	addr = isp->general.register_address;
	if (bus->mask & 0x8000)
		addr <<= 1;

	if (direction != 0) {
		if (direction != 1)
			return 2;

		size = isp->general.register_size;
		if (size == 0x10) {
			*result_out = apical_sbus_read_u16((void *)bus, addr);
			return 0;
		}
		if (size == 0x20) {
			*result_out = apical_sbus_read_u32((void *)bus, addr);
			return 0;
		}
		if (size == 8) {
			*result_out = apical_sbus_read_u8((void *)bus, addr);
			return 0;
		}
		*result_out = (uint32_t)(uint8_t)direction;
		return 5;
	}

	size = isp->general.register_size;
	if (size == 0x10) {
		apical_sbus_write_u16((void *)bus, addr, (uint16_t)data);
		return 0;
	}
	if (size == 0x20) {
		apical_sbus_write_u32((void *)bus, addr, data);
		return 0;
	}
	if (size == 8) {
		apical_sbus_write_u8((void *)bus, addr, (char)data);
		return 0;
	}
	*result_out = 1;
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000001d6c4 origin=model_output original=sharpening_strength */
int32_t sharpening_strength(void *ctx, int32_t value, char direction, int32_t *result)
{
	/* OEM 0x1cd64: *ret = 0 first (delay slot); GET returns the byte at
	 * +0x1036; SET takes values < 256 (unsigned) and, like the OEM,
	 * reports status 2 even when it stored them */
	struct t20_fsm_sharpening *sh = &((struct t20_isp_ctx *)ctx)->sharpening;
	uint32_t strength = (uint32_t)value;

	*result = 0;
	if (direction & 0xff) {
		if ((uint8_t)direction == 1) {
			*result = sh->strength;
			return 0;
		}
		return 2;
	}
	if (strength >= 256)
		return 2;
	sh->strength = (uint8_t)strength;
	if (strength < 129) {
		sh->strength_scale = (uint16_t)strength;
		return 2;
	}
	strength *= strength;
	strength *= strength;
	sh->strength_scale = (uint16_t)(strength >> 21);
	return 2;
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000001da68 origin=model_output original=contrast_strength */
int32_t contrast_strength(void *ctx, int32_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = ctx;
	uint32_t mode = (uint32_t)(uint8_t)direction;

	*result = 0;

	if (mode == 0) {
		isp->matrix_yuv.strength[1] = (uint8_t)value;
		if ((uint32_t)value < 0x100) {
			matrix_yuv_update((void *)&isp->matrix_yuv);
			return 0;
		}
	} else if (mode == 1) {
		*result = isp->matrix_yuv.strength[1];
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000001db38 origin=model_output original=antifog_mode */
int32_t antifog_mode(int32_t ctx, int32_t value, char direction, int32_t *result)
{
	struct t20_isp_ctx *isp = (struct t20_isp_ctx *)ctx;
	uint8_t *antifog_on = t20_member_ptr(isp, general.antifog_on);
	uint8_t is_get = (uint8_t)direction;

	*result = 0;

	if (is_get != 0) {
		if (is_get != 1)
			return 1;
		*result = (*antifog_on != is_get) ?
			T20_API_ANTIFOG_OFF : T20_API_ANTIFOG_ON;
		return 0;
	}

	if (value == T20_API_ANTIFOG_OFF) {
		uint8_t *default_strength = (uint8_t *)_GET_UCHAR_PTR(0x5b);
		uint8_t strength = *default_strength;

		stab.global_maximum_iridix_strength = strength;
		stab.global_manual_iridix = 0;
		*antifog_on = 0;
	} else if (value != T20_API_ANTIFOG_ON) {
		*result = 1;
		return 5;
	} else {
		stab.global_manual_iridix = 1;
		stab.global_maximum_iridix_strength = 0xff;
		*antifog_on = 1;
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001dc08 origin=model_output original=antifog_set_preset */
int32_t antifog_set_preset(void *ctx, int32_t value, char direction, int32_t *result)
{
	/*
	 * OEM 0x4af8 (libt20-firmware 3.12.0).  The lift declared a local
	 * "uint8_t *stab" and wrote through "(char *)&stab + 0x9/0x28", i.e.
	 * into its own stack frame instead of the system table: every preset
	 * corrupted the caller's frame (kernel unaligned access at BadVA
	 * 0xffffffff on cam-E with ANTIFOG_STRONG).  Rewritten from the
	 * disassembly; only applies while antifog is enabled (base+0x1526).
	 */
	uint8_t *base = (uint8_t *)ctx;
	uint32_t nib;
	uint8_t strength;

	*result = 0;
	if ((uint8_t)direction != 0) {
		if ((uint8_t)direction != 1)
			return 1;
		*result = (int32_t)base[0x1525];
		return 0;
	}

	switch (value) {
	case 0x2f:		/* ANTIFOG_STRONG */
		nib = 0x0;
		strength = 0xff;
		break;
	case 0x30:		/* ANTIFOG_MEDIUM */
		nib = 0x4;
		strength = 0xc0;
		break;
	case 0x31:		/* ANTIFOG_WEAK */
		nib = 0x7;
		strength = 0x80;
		break;
	default:
		*result = 1;
		return 5;
	}
	if (!base[0x1526])
		return 0;
	stab.global_manual_iridix = 1;
	APICAL_WRITE_32(0x3c8, (APICAL_READ_32(0x3c8) & 0xfffffff0) | nib);
	APICAL_WRITE_32(0x3c8, (APICAL_READ_32(0x3c8) & 0xffffff0f) | (nib << 4));
	stab.global_iridix_strength_target = strength;
	base[0x1525] = (uint8_t)value;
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e268 origin=fragment_seed original=exposure_log2 */
int32_t exposure_log2(uintptr_t ctx_addr, uint32_t value, uint32_t direction, uintptr_t ret_addr)
{
	/* OEM 0x1da98: read-only value (cmos exposure_log2).  SET returns 3,
	 * any other direction 1; the recovery returned 0 for all of them. */
	struct t20_isp_ctx *isp = (struct t20_isp_ctx *)ctx_addr;

	direction &= 0xff;
	*(uint32_t *)ret_addr = 0;
	if (direction == 0)
		return 3;
	if (direction != 1)
		return 1;
	*(uint32_t *)ret_addr = isp->cmos.exposure_log2;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e298 origin=fragment_seed original=gain_log2 */
int32_t gain_log2(uintptr_t ctx_addr, uint32_t unused_value, uint32_t direction, uintptr_t result_addr)
{
	struct t20_isp_ctx *ctx = (struct t20_isp_ctx *)ctx_addr;
	uint32_t *result = (uint32_t *)result_addr;

	/* OEM 0x1dae0 (tx-isp-t10.ko, same in tx-isp-t20.ko): read-only value; SET returns 3, any
	 * direction other than GET returns 1 (openimp #632, like exposure_log2 #552). */
	*result = 0;
	direction &= 0xff;
	if (direction == 0)
		return 3;
	if (direction != 1)
		return 1;
	{
		uint32_t again = ctx->cmos.sensor_again_log2;
		uint32_t dgain = ctx->cmos.sensor_dgain_log2;
		uint32_t sum = again + dgain;

		sum += ctx->cmos.isp_dgain_log2;
		*result = (int32_t)(sum + 32767) >> 16;
	}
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e760 origin=model_output original=cmos_store_frame_exposure_set */
int32_t cmos_store_frame_exposure_set(int32_t *cmos_words, int32_t *set_words)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_words;
	struct t20_exposure_set *set = (struct t20_exposure_set *)set_words;
	struct t20_isp_ctx *isp = cmos->hdr.isp;
	const struct t20_sensor_context *sensor =
		&isp->sensor.ctrl.param.sensor_ctx;
	uint32_t integration_time = cmos->integration_time;
	uint32_t again_reg = sensor->again;
	int32_t again_log2 = cmos->sensor_again_log2;
	int32_t isp_dgain_log2 = cmos->isp_dgain_log2;
	int32_t dgain_log2 = cmos->sensor_dgain_log2;
	int32_t gain_log2;
	int32_t exposure_log2;

	set->integration_time = (int32_t)integration_time;
	set->dgain_reg = sensor->dgain;
	set->again_log2 = again_log2;
	gain_log2 = again_log2 + dgain_log2 + isp_dgain_log2;
	set->dgain_log2 = dgain_log2;
	set->again_reg = (int32_t)again_reg;
	set->exposure_log2 = gain_log2;
	set->isp_dgain = isp_dgain_log2;
	set->word_0c = isp_dgain_log2;

	exposure_log2 = log2_fixed_to_fixed((int32_t)integration_time, 0, 0x10) +
			gain_log2;
	set->exposure_log2 = exposure_log2;
	return exposure_log2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e7ec origin=fragment_seed original=_process_fps_cnt */
uint32_t _process_fps_cnt(uintptr_t cnt_addr, uint32_t average)
{
	/* OEM 0x1de8c: every path ends with last = now, flag = 0 (0x1dee4/
	 * 0x1dee8); the recovery stored them only when the flag was set, so
	 * the frame-period average integrated since the first frame. */
	struct t20_fps_cnt *cnt = (struct t20_fps_cnt *)cnt_addr;
	uint32_t now = system_timer_timestamp();

	if (average != 0 && cnt->skip_next == 0)
		cnt->period_x16 = cnt->period_x16 - cnt->last_timestamp -
			(cnt->period_x16 >> 4) + now;
	cnt->last_timestamp = now;
	cnt->skip_next = 0;
	return now;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e858 origin=model_output original=_init_fps_cnt */
int32_t _init_fps_cnt(int32_t *fps_cnt)
{
	int32_t freq;
	int32_t fps;

	((void **)fps_cnt)[0] = 0;
	freq = system_timer_frequency();
	fps = freq / 15;
	((void **)fps_cnt)[1] = fps << 4;
	return system_timer_init();
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e8a8 origin=model_output original=cmos_get_fps */
uint32_t cmos_get_fps(void *cmos)
{
    uint32_t *dev = (uint32_t *)cmos;
    uint32_t (*get_freq)(void) = (uint32_t (*)(void))system_timer_frequency;
    uint32_t freq = get_freq();
    uint32_t div = dev[0x1ac / 4];

    if (div == 0)
        return 0xf00;

    return (uint32_t)div64_u64((uint64_t)freq << 12, div) & 0xffff;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e900 origin=model_output original=cmos_alloc_integration_time */
uint32_t cmos_alloc_integration_time(int32_t *cmos_words, int32_t target_log2)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_words;
	struct t20_isp_ctx *isp = cmos->hdr.isp;
	uint32_t sensor_min = isp->sensor.ctrl.param.integration_time_min;
	uint16_t user_max = stab.global_max_integration_time;
	uint32_t limit =
		t20_member(isp, sensor.ctrl.param.integration_time_limit);
	uint32_t wanted;
	uint16_t new_time;
	uint32_t old_time;

	if (stab.global_manual_integration_time == 0)
		wanted = math_exp2(target_log2, 0x10, 0);
	else
		wanted = stab.global_integration_time;

	new_time = (uint16_t)sensor_min;

	if (wanted >= sensor_min) {
		if (limit >= user_max)
			limit = user_max;
		if (wanted >= limit)
			wanted = limit;
		new_time = (uint16_t)wanted;
	}

	if (stab.global_manual_integration_time != 0)
		stab.global_integration_time = new_time;

	old_time = cmos->integration_time;
	cmos->integration_time_prev = old_time;
	cmos->integration_time = new_time;
	if (t20_trace_events && t20_cmos_trace_count < 12)
		printk(KERN_INFO
		       "T20CMOS alloc target_log2=%d raw=%u sensor_max=%u limit=%u old=%u new=%u\n",
		       target_log2, wanted, sensor_min, limit, old_time, (uint32_t)new_time);
	return old_time;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e9c0 origin=model_output original=cmos_alloc_sensor_analog_gain */
int32_t cmos_alloc_sensor_analog_gain(struct t20_fsm_cmos *cmos, uint32_t gain_log2)
{
	struct t20_isp_ctx *isp;
	int32_t gain_limit;

	if ((int32_t)gain_log2 < 0)
		return 0;

	isp = cmos->hdr.isp;
	gain_limit = (int32_t)stab.global_max_sensor_analog_gain << 11;
	if (gain_limit >= (int32_t)gain_log2)
		gain_limit = (int32_t)gain_log2;

	return isp->sensor.ctrl.alloc_analog_gain(gain_limit, &isp->sensor.ctrl.param.sensor_ctx);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001e9f4 origin=model_output original=cmos_alloc_sensor_digital_gain */
int32_t cmos_alloc_sensor_digital_gain(struct t20_fsm_cmos *cmos, uint32_t gain_log2)
{
	struct t20_isp_ctx *isp;
	int32_t gain_limit;
	int32_t requested_gain;
	int32_t result;

	if ((int32_t)gain_log2 < 0)
		return 0;

	isp = cmos->hdr.isp;
	gain_limit = (int32_t)stab.global_max_sensor_digital_gain << 11;
	requested_gain = gain_limit;
	if (gain_limit >= (int32_t)gain_log2)
		requested_gain = (int32_t)gain_log2;

	result = isp->sensor.ctrl.alloc_digital_gain(requested_gain, &isp->sensor.ctrl.param.sensor_ctx);
	if (result < 0)
		return 0;

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ea4c origin=model_output original=cmos_alloc_isp_digital_gain */
uint32_t cmos_alloc_isp_digital_gain(struct t20_fsm_cmos *fsm, int gain_log2)
{
	uint32_t hw_limit;
	uint32_t gain_limit;

	if (gain_log2 < 0)
		return 0;

	gain_limit = (uint32_t)stab.global_max_isp_digital_gain << 11;
	if (gain_log2 < (int)gain_limit)
		gain_limit = (uint32_t)gain_log2;

	hw_limit = fsm->isp_dgain_hw_max_log2;
	if ((int)hw_limit < (int)gain_limit)
		gain_limit = hw_limit;

	return gain_limit;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ea80 origin=model_output original=cmos_get_manual_again_log2 */
int32_t cmos_get_manual_again_log2(int32_t *cmos)
{
	if (stab.global_manual_sensor_analog_gain == 0)
		return -1;
	return cmos_alloc_sensor_analog_gain(cmos, stab.global_sensor_analog_gain << 11);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001eaac origin=model_output original=cmos_get_manual_dgain_log2 */
int32_t cmos_get_manual_dgain_log2(int32_t *cmos)
{
	if (stab.global_manual_sensor_digital_gain == 0)
		return -1;
	return cmos_alloc_sensor_digital_gain(cmos, (int32_t)stab.global_sensor_digital_gain << 11);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ead8 origin=model_output original=cmos_get_manual_isp_dgain_log2 */
int cmos_get_manual_isp_dgain_log2(void *cmos)
{
	if (stab.global_manual_isp_digital_gain == 0)
		return -1;
	return cmos_alloc_isp_digital_gain(cmos, (uint32_t)stab.global_isp_digital_gain << 11);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001eb04 origin=model_output original=cmos_convert_integration_time_ms2lines */
uint32_t cmos_convert_integration_time_ms2lines(uint32_t *cmos_words, uint32_t ms)
{
	struct t20_isp_ctx *isp = (struct t20_isp_ctx *)(uintptr_t)cmos_words[0];
	uint32_t (*get_lines_per_second)(void *, uint32_t) =
		(void *)isp->sensor.ctrl.get_normal_fps;
	uint32_t result = get_lines_per_second(&isp->sensor.ctrl.param, 0);
	uint32_t line_length = isp->sensor.ctrl.param.total.height;

	return ((result * line_length) >> 8) * ms / 1000;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001eb5c origin=model_output original=cmos_update_exposure_partitioning_lut */
int32_t cmos_update_exposure_partitioning_lut(int32_t *cmos_words)
{
	int32_t *sensor = (int32_t *)cmos_words[0];
	int32_t priority = ((struct t20_fsm_cmos *)cmos_words)->partition_mode;
	int32_t *partition;
	int32_t total_log2;
	int32_t *lut_slot;
	int32_t *lut_end;
	int32_t type;
	int32_t limit;
	int32_t log2_limit;
	int32_t acc;
	int32_t slot_value;

	if (priority == 0x2a)
		partition = (int32_t *)&exposure_partition_int_priority;
	else
		partition = (int32_t *)&exposure_partitions_balanced;

	total_log2 = sensor[0x64/4] + sensor[0x68/4] + ((struct t20_fsm_cmos *)cmos_words)->isp_dgain_hw_max_log2;

	/* OEM 0x1e1fc: one accumulator per partition type (0 integration
	 * time, 1 gain) in two stack words sp+16/sp+20, zeroed per call; the
	 * slot gets the part of the type's log2 limit not yet covered by
	 * earlier slots of the same type.  Slots of other types are left
	 * unchanged.  The recovery used one accumulator pointer that walked
	 * along exp_lut with the slot index. */
	int32_t accs[2] = { 0, 0 };

	for (lut_slot = (int32_t *)((char *)&exp_lut), lut_end = (int32_t *)((char *)&exp_lut + 0x28);
	     lut_slot != lut_end; lut_slot++, partition = (int32_t *)((char *)partition + 2)) {
		type = (uint32_t)(*(unsigned char *)partition);
		if (type >= 2)
			continue;
		limit = (uint32_t)(*((unsigned char *)partition + 1));
		if (type == 1) {
			log2_limit = total_log2;
			if (limit != 0)
				log2_limit = log2_fixed_to_fixed(limit, 0, 0x10);
		} else if (limit != 0) {
			int32_t lines = cmos_convert_integration_time_ms2lines(cmos_words, limit);
			int32_t min_lines = sensor[0x6c/4];
			if ((uint32_t)lines >= (uint32_t)min_lines)
				min_lines = lines;
			log2_limit = log2_fixed_to_fixed(min_lines, 0, 0x10);
		} else {
			log2_limit = log2_fixed_to_fixed(sensor[0x78/4], 0, 0x10);
		}
		acc = accs[type];
		slot_value = log2_limit - acc;
		if (slot_value < 0)
			slot_value = 0;
		*lut_slot = slot_value;
		accs[type] = acc + slot_value;
	}

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ecac origin=model_output original=cmos_init */
int32_t cmos_init(int32_t *cmos_ptr)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_ptr;

	cmos_update_exposure_partitioning_lut(cmos_ptr);
	cmos->word_0c = 0x81;
	cmos_request_interrupt(cmos_ptr, 0x81);
	return _init_fps_cnt(&cmos_ptr[0x6a]);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ed00 origin=model_output original=cmos_get_lines_per_second */
int32_t cmos_get_lines_per_second(int32_t *cmos_words)
{
	uint32_t fps = cmos_get_fps(cmos_words);
	const void *sensor = *(const void **)cmos_words;
	uint16_t field;

	if (fps < 1792)
		fps = 1792;

	field = cmos_get_fps_u16_field(sensor);

	return (int32_t)(((uint32_t)fps * (uint32_t)field) >> 8);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ed48 origin=model_output original=cmos_get_frame_exposure_set */
void *cmos_get_frame_exposure_set(void *cmos, int32_t frame)
{
	struct t20_fsm_cmos *fsm = cmos;
	int32_t index;

	index = frame + fsm->history_index;
	if (index < 0)
		index += 8;
	else if (index >= 8)
		index -= 8;
	return t20_member_ptr(fsm, history[index]);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ed7c origin=model_output original=cmos_update_exposure_history */
uint32_t cmos_update_exposure_history(int32_t *cmos_words)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_words;
	struct t20_isp_ctx *isp = cmos->hdr.isp;
	struct t20_fw_outer *fw = isp->fw;
	uint32_t gain;
	uint32_t reg;
	uint32_t result;
	unsigned int i;

	if ((int32_t)cmos->history_index < 0) {
		cmos->history_index = 0;
		for (i = 0; i <= isp->sensor.ctrl.param.integration_time_apply_delay; i++)
			cmos_store_frame_exposure_set(
				cmos_words, cmos_get_frame_exposure_set(cmos_words, i));
	}

	if (fw->irq_locked == 0)
		system_hw_interrupts_disable();
	cmos_store_frame_exposure_set(cmos_words, (int32_t *)&cmos->next);
	if (fw->irq_locked == 0)
		system_hw_interrupts_enable();

	if (stab.global_manual_integration_time == 0)
		stab.global_integration_time = cmos->integration_time;

	gain = math_exp2(cmos->sensor_again_log2, 0x10, 0);
	reg = APICAL_READ_32(0x400a8);
	APICAL_WRITE_32(0x400a8, (gain << 16) | (reg & 0xffff));

	if (stab.global_manual_sensor_analog_gain == 0)
		stab.global_sensor_analog_gain = (uint8_t)(cmos->sensor_again_log2 >> 11);

	gain = math_exp2(cmos->sensor_dgain_log2 + cmos->isp_dgain_log2, 0x10, 0x10);
	reg = APICAL_READ_32(0x400a0);
	APICAL_WRITE_32(0x400a0,
		((gain >> 8) & 0xff00) | (reg & 0xffff00ff));
	reg = APICAL_READ_32(0x400a0);
	APICAL_WRITE_32(0x400a0,
		(((gain & 0xffff) >> 6) << 16) | (reg & 0xfc00ffff));

	if (stab.global_manual_sensor_digital_gain == 0)
		stab.global_sensor_digital_gain = (uint8_t)(cmos->sensor_dgain_log2 >> 11);

	result = stab.global_manual_isp_digital_gain;
	if (result == 0) {
		result = cmos->isp_dgain_log2 >> 11;
		stab.global_isp_digital_gain = (uint8_t)result;
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001efac origin=model_output original=cmos_move_exposure_history */
uint32_t cmos_move_exposure_history(uint32_t *cmos_words)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_words;
	uint32_t index = cmos->history_index + 1;
	struct t20_isp_ctx *isp;
	struct t20_exposure_set *cur;
	struct t20_exposure_set *prev;
	uint32_t wdr_mode;
	uint32_t result;
	uint32_t long_first;
	uint32_t integration_time;
	uint32_t dgain_log2;
	uint32_t again_log2;
	uint32_t gain_ratio;
	uint32_t divisor;

	if (index >= 8)
		index = 0;

	isp = cmos->hdr.isp;
	cmos->history_index = index;
	cur = cmos_get_frame_exposure_set(cmos,
		isp->sensor.ctrl.param.integration_time_apply_delay);
	memcpy(cur, &cmos->next, sizeof(cmos->next));
	wdr_mode = isp->general.wdr_mode;

	if (wdr_mode == 1 || wdr_mode == 3) {
		/* the gains of this frame act on the exposure pair one
		 * integration-time delay later: rescale the ratio */
		prev = cmos_get_frame_exposure_set(cmos,
			isp->sensor.ctrl.param.integration_time_apply_delay - 1);
		result = cmos->exposure_ratio;
		if (result != 0x40) {
			long_first = APICAL_READ_32(0x7c) & 1;
			integration_time = cur->integration_time;
			again_log2 = cur->again_log2;
			dgain_log2 = cur->dgain_log2;

			if (long_first != 0) {
				cur->integration_time_long = integration_time;
				gain_ratio = math_exp2(prev->again_log2 + prev->dgain_log2 -
						       (again_log2 + dgain_log2), 0x10, 6);
				divisor = cur->integration_time_long;

				if (divisor == 0)
					cur->exposure_ratio = 0x40;
				else
					cur->exposure_ratio = gain_ratio *
						(uint32_t)prev->integration_time_long / divisor;
			} else {
				cur->integration_time_long =
					((uint32_t)cmos->exposure_ratio * integration_time) >> 6;
				gain_ratio = math_exp2(again_log2 + dgain_log2 -
						       (prev->again_log2 + prev->dgain_log2), 0x10, 6);
				divisor = cur->integration_time;

				if (divisor == 0)
					cur->exposure_ratio = 0x40;
				else
					cur->exposure_ratio = gain_ratio *
						(uint32_t)cur->integration_time_long / divisor;

				cur->isp_dgain = prev->isp_dgain;
			}

			result = 0;
			if ((uint32_t)cur->exposure_ratio < 0x40) {
				result = 0x40;
				cur->exposure_ratio = 0x40;
			}
		} else {
			cur->integration_time_long = cur->integration_time;
			cur->exposure_ratio = 0x40;
		}
	} else {
		cur->integration_time_long = cur->integration_time;
		result = 0x40;
		cur->exposure_ratio = 0x40;
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001f16c origin=model_output original=cmos_fsm_process_interrupt */

/*
 * The T20 recovery collapsed this ISR to an empty 13-instruction function.
 * T20 and T30 use the same Apical firmware state layout and interrupt
 * protocol here; the body below restores the complete frame-start and
 * exposure-update paths while retaining the T20 register map.
 */
uint32_t cmos_fsm_process_interrupt(int32_t *fsm_ptr, char irq)
{
	uint32_t result = 7;
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)fsm_ptr;
	struct t20_isp_ctx *isp = cmos->hdr.isp;
	uint32_t interrupt = (uint32_t)(uint8_t)irq;

	if (interrupt == 0) {
		uint32_t wdr_mode = isp->general.wdr_mode;
		int32_t isp_dgain = cmos->frame_update.isp_dgain;
		uint32_t value;
		int16_t wb_gain[4];
		int i;

		value = math_exp2(isp_dgain,
			(wdr_mode - 1) < 2 ? 0x11 : 0x10, 8);
		APICAL_WRITE_32(0x1a0,
			(APICAL_READ_32(0x1a0) & 0xfffff000) | (value & 0xfff));

		/*
		 * Firmware cmos_func.c.o 0xd18..0xd8c: the AWB output gains
		 * (AWB fsm wb_log2[0..3]) become the four
		 * channel gains in that order (gain 0 -> 0x300), with 17 bits of
		 * fraction in sensor modes 1 and 2 (16 otherwise), like the
		 * exposure gain above. The recovered loop reversed the order
		 * and the precision.
		 */
		for (i = 4; i != 0; i--) {
			int32_t gain_log2 = isp->awb.wb_log2[4 - i];
			uint32_t mode = isp->general.wdr_mode;

			value = math_exp2(gain_log2,
				(mode - 1) < 2 ? 0x11 : 0x10, 8);
			wb_gain[4 - i] = value >= 0x1000 ?
				0xfff : (int16_t)value;
		}

		wdr_mode = isp->general.wdr_mode;
		/* black-level compensation in sensor modes 1..3 (firmware
		 * 0xd90: skipped when mode - 1 > 2) */
		if ((wdr_mode - 1) <= 2) {
			int16_t black[4];

			black[0] = APICAL_READ_32(0x310) & 0xfff;
			black[1] = APICAL_READ_32(0x314) & 0xfff;
			black[2] = APICAL_READ_32(0x318) & 0xfff;
			black[3] = APICAL_READ_32(0x31c) & 0xfff;
			for (i = 0; i != 4; i++) {
				uint32_t divisor = 0xfff - (uint16_t)black[i];

				if (divisor == 0)
					divisor = 1;
				wb_gain[i] = (int16_t)
					((0xfff00u / divisor *
					  (uint16_t)wb_gain[i]) >> 8);
			}
		}

		if (t20_simple_awb && t20_simple_awb_initialized) {
			/*
			 * AWB owns four normalized IQ-derived gains.  Preserve them across
			 * the frame-start writer instead of multiplying feedback into the
			 * recovered OEM log-domain scratch fields a second time.
			 */
			wb_gain[0] = t20_simple_awb_gain_00;
			wb_gain[1] = t20_simple_awb_gain_01;
			wb_gain[2] = t20_simple_awb_gain_10;
			wb_gain[3] = t20_simple_awb_gain_11;
		}

		APICAL_WRITE_32(0x300, (APICAL_READ_32(0x300) & 0xfffff000) |
			((uint16_t)wb_gain[0] & 0xfff));
		APICAL_WRITE_32(0x304, (APICAL_READ_32(0x304) & 0xfffff000) |
			((uint16_t)wb_gain[1] & 0xfff));
		APICAL_WRITE_32(0x308, (APICAL_READ_32(0x308) & 0xfffff000) |
			((uint16_t)wb_gain[2] & 0xfff));
		APICAL_WRITE_32(0x30c, (APICAL_READ_32(0x30c) & 0xfffff000) |
			((uint16_t)wb_gain[3] & 0xfff));
		if (t20_trace_events) {
			static unsigned int wb_calls, wb_prints;

			if (wb_calls++ % 64 == 0 && wb_prints++ < 40)
			{
				struct t20_fsm_awb *awb = &isp->awb;

				printk(KERN_INFO "T20AWB cmos wb=%03x/%03x/%03x/%03x mode=%u awb state=%d req=%08x pend=%08x irq4=%u ev4=%u ev11=%u ev15=%u ev16=%u sw4=%u sw7=%u sw8=%u sw11=%u sensor state=%d\n",
				       APICAL_READ_32(0x300) & 0xfff,
				       APICAL_READ_32(0x304) & 0xfff,
				       APICAL_READ_32(0x308) & 0xfff,
				       APICAL_READ_32(0x30c) & 0xfff,
				       isp->general.wdr_mode,
				       awb->hdr.state, awb->hdr.pending_irq,
				       awb->word_0c, t20_awb_irq4,
				       t20_awb_ev[4], t20_awb_ev[11], t20_awb_ev[15],
				       t20_awb_ev[16], t20_awb_switch[4],
				       t20_awb_switch[7], t20_awb_switch[8],
				       t20_awb_switch[11],
				       isp->sensor.hdr.state);
			}
		}

		if (wdr_mode == 1 || wdr_mode == 3) {
			int32_t exposure_ratio = cmos->frame_update.exposure_ratio;
			uint32_t reg;

			APICAL_WRITE_32(0x24c,
				(APICAL_READ_32(0x24c) & 0xfffff000) |
				(exposure_ratio & 0xfff));
			/* OEM: 0x400ac, high half replaced (vendor 0x1ed14). */
			reg = APICAL_READ_32(0x400ac);
			APICAL_WRITE_32(0x400ac, (reg & 0xffff) |
				((uint32_t)(uint16_t)exposure_ratio << 16));
		}

		value = t20_cmos_frame_set(cmos, 0)->integration_time;
		return _process_fps_cnt((uintptr_t)&cmos->fps_cnt,
			!(isp->sensor.ctrl.param.integration_time_max < value));
	}

	if (interrupt != 7)
		return result;
	if (t20_cmos_irq_stage == 0)
		return result;

	cmos_move_exposure_history((uint32_t *)cmos);
	/*
	 * Sensor ownership: compact AE queues its own sensor writes through the
	 * SDK I2C bridge and does not fill the CMOS exposure history, so with
	 * t20_simple_ae the history only keeps moving for ABI consumers.  With
	 * the OEM AE (t20_simple_ae=0) the history is complete and vendor-equal
	 * (filled by cmos_update_exposure_history from the exposure event 8);
	 * it needs the firmware thread running, see tx_isp_t20_fw_may_park()
	 * (openimp #609).
	 */
	if (t20_simple_ae || t20_cmos_irq_stage == 1)
		return result;
	{
		struct t20_sensor_control *sensor = &isp->sensor.ctrl;
		uint32_t wdr_mode = isp->general.wdr_mode;
		uint32_t delay = sensor->param.integration_time_apply_delay;
		int32_t exposure;
		int32_t exposure_ratio;
		int32_t analog_gain;
		int32_t digital_gain;
		int32_t isp_gain;
		int32_t long_exposure;
		struct t20_sbus *bus = &sensor->sbus;
		uint32_t reg;

		if (wdr_mode == 1 || wdr_mode == 3) {
			exposure = t20_cmos_frame_set(cmos, delay)->
				integration_time_long;
			exposure_ratio = t20_cmos_frame_set(cmos, 1)->
				exposure_ratio;
			reg = APICAL_READ_32(0x400a4);
			if (APICAL_READ_32(0x7c) & 1)
				reg |= (uint32_t)exposure << 16;
			else
				reg |= (uint16_t)exposure;
			APICAL_WRITE_32(0x400a4, reg);
			long_exposure = exposure;
		} else {
			exposure = t20_cmos_frame_set(cmos, delay)->
				integration_time;
			exposure_ratio = 0x40;
			reg = APICAL_READ_32(0x400a4);
			APICAL_WRITE_32(0x400a4,
				reg | ((uint32_t)exposure << 16));
			long_exposure = exposure;
		}

		analog_gain = t20_cmos_frame_set(cmos,
			sensor->param.analog_gain_apply_delay)->again_reg;
		digital_gain = t20_cmos_frame_set(cmos,
			sensor->param.digital_gain_apply_delay)->dgain_reg;
		isp_gain = t20_cmos_frame_set(cmos, 1)->isp_dgain;
		if (t20_trace_events && t20_cmos_trace_count++ < 12)
			printk(KERN_INFO
			       "T20CMOS irq7 ring=%u it=%d again=%d dgain=%d isp=%d long=%d\n",
			       cmos->history_index, exposure, analog_gain,
			       digital_gain, isp_gain, long_exposure);

		{
			/* OEM 0x1f2f4-0x1f304 copies its stack tuple to the
			 * cmos frame_update.  These six words are the sensor
			 * callback ABI, not an arbitrary exposure tuple. */
			int32_t update[6] = {
				exposure, analog_gain, digital_gain,
				isp_gain, exposure_ratio, long_exposure,
			};
			memcpy(&cmos->frame_update, update, sizeof(update));
		}
		if (t20_cmos_irq_stage == 2)
			return result;

		sensor->start_changes(bus, &sensor->param.sensor_ctx);
		if (t20_cmos_irq_stage == 3)
			return result;
		sensor->set_integration_time(bus, (uint16_t)exposure,
			&sensor->param);
		if (t20_cmos_irq_stage == 4)
			return result;
		sensor->set_analog_gain(bus, analog_gain,
			&sensor->param.sensor_ctx);
		if (t20_cmos_irq_stage == 5)
			return result;
		isp->sensor.black_again_log2 = cmos->sensor_again_log2 >> 12;
		isp->sensor.black_again_reg = analog_gain;
		sensor_update_black((int32_t *)&isp->sensor);
		if (t20_cmos_irq_stage == 6)
			return result;
		sensor->set_digital_gain(bus, digital_gain,
			&sensor->param.sensor_ctx);
		if (t20_cmos_irq_stage == 7)
			return result;
		sensor->end_changes(bus, &sensor->param.sensor_ctx);
		if (t20_cmos_irq_stage == 8)
			return result;
	}

	result = (uint32_t)stab.global_anti_flicker_frequency << 8;
	if (stab.global_antiflicker_enable == 0)
		result = 0;
	if (result != cmos->antiflicker_freq) {
		cmos->antiflicker_freq = (uint16_t)result;
		return apical_isp_raise_event(cmos->hdr.isp, 2);
	}
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001f724 origin=model_output original=cmos_inttime_update */
int32_t cmos_inttime_update(int32_t *cmos_words)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_words;
	int32_t time_log2 = 0;
	int32_t target = cmos->exposure_log2;
	int32_t covered;
	int32_t back;
	int32_t type;
	int32_t part;
	struct t20_isp_ctx *isp;
	uint32_t period;
	uint32_t period_div;
	uint32_t fps;
	const struct t20_exposure_tuning *tuning;
	uint32_t time_up;
	uint32_t time_down;
	uint32_t cur_periods;
	uint32_t new_periods;
	uint32_t up_periods;
	int32_t step;
	const uint8_t *partitions;
	int32_t manual;
	int32_t flicker_log2;
	int32_t antiflicker;

	if (stab.global_manual_integration_time == 0) {
		if (cmos->ratio_mode != 1) {
			/* the manual gains take their share first */
			manual = cmos_get_manual_again_log2(cmos_words);
			if (manual >= 0)
				target -= manual;

			manual = cmos_get_manual_dgain_log2(cmos_words);
			if (manual >= 0)
				target -= manual;

			manual = cmos_get_manual_isp_dgain_log2(cmos_words);
			if (manual >= 0)
				target -= manual;

			if (target < 0)
				target = 0;

			/*
			 * Walk the partition list and sum up the integration
			 * time slots until the target is covered.  "back"
			 * counts 0, -1, .. so entry -back is the current one,
			 * and the antiflicker frequency is read at both loop
			 * exits, as recovered (identical code).
			 */
			covered = 0;
			back = 0;
			while (1) {
				partitions = (cmos->partition_mode == 42) ?
					exposure_partition_int_priority :
					exposure_partitions_balanced;
				type = ((const struct t20_exposure_partition *)partitions)[-back].type;
				part = ((int32_t *)exp_lut)[-back];

				if (type < 2) {
					if (type != 0) {
						covered += part;
					} else {
						if (target < covered + part)
							part = target - covered;
						time_log2 += part;
						covered += part;
					}
					if (covered >= target) {
						antiflicker = cmos->antiflicker_freq;
						break;
					}
				}

				back -= 1;
				if (back == -T20_EXPOSURE_PARTITIONS) {
					antiflicker = cmos->antiflicker_freq;
					break;
				}
			}

			if (antiflicker != 0 && cmos->ratio_mode == 0 &&
			    stab.global_antiflicker_enable != 0) {
				/* lines per half mains period */
				fps = cmos_get_fps(cmos);
				period = fps * ((struct t20_isp_ctx *)cmos->hdr.isp)->sensor.ctrl.param.total.height;
				period_div = (uint32_t)cmos->antiflicker_freq << 1;
				if (period_div == 0)
					__builtin_trap();
				period = period / period_div;

				if (period != 0) {
					/* at least one period, if the target allows */
					flicker_log2 = log2_fixed_to_fixed(period, 0, 0x10);
					isp = cmos->hdr.isp;
					if (time_log2 < flicker_log2) {
						if (target < flicker_log2)
							flicker_log2 = target;
						time_log2 = flicker_log2;
					}

					/* keep the count of flicker periods
					 * when one tuning step is enough */
					tuning = (const struct t20_exposure_tuning *)_GET_UINT_PTR(
						_GET_HDR_TABLE_INDEX(0x92, isp->general.wdr_mode));
					cur_periods = cmos->integration_time / period;
					new_periods = math_exp2(time_log2, 0x10, 0) / period;

					if (new_periods != cur_periods) {
						step = tuning->antiflicker_step;
						time_up = math_exp2(time_log2 + step, 0x10, 0);
						time_down = math_exp2(time_log2 - step, 0x10, 0);

						if (new_periods >= cur_periods) {
							/* one period more than now */
							if (time_down / period >= cur_periods)
								time_log2 -= step;
						} else if ((uint32_t)step < (uint32_t)(target - time_log2)) {
							up_periods = time_up / period;
							if (!(cur_periods < up_periods))
								time_log2 += step;
						}
					}
				}
			}
		} else {
			time_log2 = target -
				log2_fixed_to_fixed(cmos->fixed_ratio, 8, 0x10);
		}
	}

	if (t20_trace_events && t20_cmos_trace_count < 12)
		printk(KERN_INFO "T20CMOS inttime exposure=%d target=%d partition=%d\n",
		       cmos->exposure_log2, target, time_log2);
	return cmos_alloc_integration_time(cmos_words, time_log2);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fa54 origin=model_output original=cmos_analog_gain_update */
int32_t cmos_analog_gain_update(int32_t *cmos_words)
{
	struct t20_fsm_cmos *cmos = (struct t20_fsm_cmos *)cmos_words;
	int32_t target_log2 = cmos->target_gain_log2;
	int32_t manual_log2 = cmos_get_manual_again_log2(cmos_words);
	int32_t gain = manual_log2;

	if (manual_log2 < 0) {
		gain = target_log2 - 0x1000;
		if (gain < 0)
			gain = 0;
	}

	int32_t result = cmos_alloc_sensor_analog_gain(cmos, gain);

	/* OEM 0x1f144..0x1f178: hysteresis -- a new gain within +-0xfff of
	 * the previous one re-allocates the previous gain (a1 = s0[460]);
	 * signed compares.  The recovery allocated gain 0 and compared as
	 * pointers (unsigned). */
	if (stab.global_manual_sensor_analog_gain == 0) {
		int32_t prev_gain = cmos->sensor_again_log2;

		if (result != prev_gain && gain >= prev_gain - 0xfff && prev_gain + 0xfff >= gain)
			result = cmos_alloc_sensor_analog_gain(cmos, prev_gain);
	}

	cmos->sensor_again_log2 = result;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fafc origin=model_output original=cmos_digital_gain_update */
uint32_t cmos_digital_gain_update(int32_t *cmos_words)
{
	int32_t manual_log2;
	int32_t sensor_gain;
	int32_t result;

	manual_log2 = cmos_get_manual_dgain_log2(cmos_words);
	sensor_gain = manual_log2;
	if (manual_log2 < 0) {
		sensor_gain = cmos_alloc_sensor_digital_gain(cmos_words,
			cmos_words[0x1d8 / 4] - cmos_words[0x1cc / 4]);
	}
	((void **)cmos_words)[0x1d0 / 4] = sensor_gain;

	result = cmos_get_manual_isp_dgain_log2(cmos_words);
	if (result < 0) {
		result = cmos_alloc_isp_digital_gain(cmos_words,
			cmos_words[0x1d8 / 4] - cmos_words[0x1cc / 4] - sensor_gain);
	}
	((void **)cmos_words)[0x1d4 / 4] = result;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fb98 origin=model_output original=get_quantised_integration_time */
int32_t get_quantised_integration_time(uint32_t *cmos, uint32_t time)
{
    struct t20_fsm_cmos *fsm = (struct t20_fsm_cmos *)cmos;
    uint32_t *requested = time;
    uint32_t fps;
    uint32_t *sensor;
    uint32_t line_len;
    uint32_t quantum;
    uint32_t result;

    if (fsm->antiflicker_freq == 0)
        return requested;

    if (fsm->manual_gain != 0)
        return requested;

    fps = cmos_get_fps(cmos);
    sensor = *(uint32_t *)cmos;
    line_len = ((struct t20_isp_ctx *)sensor)->sensor.ctrl.param.total.height;
    quantum = (fps * line_len) / (fsm->antiflicker_freq << 1);

    if (quantum == 0)
        return requested;

    result = 1;
    if ((uintptr_t)requested / quantum != 0)
        result = (uintptr_t)requested / quantum;

    return result * quantum;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fc24 origin=model_output original=get_quantised_long_integration_time */
int32_t get_quantised_long_integration_time(int32_t *cmos_words, int32_t time, int32_t limit)
{
	int32_t *params = *(int32_t **)cmos_words;
	uint32_t min_time = params[27]; /* offset 0x6c */
	uint32_t value = time;	/* OEM 0x1f454: both compares unsigned (sltu) */

	if (value >= min_time) {
		if (value >= (uint32_t)limit)
			value = limit;
		min_time = value;
	}

	return get_quantised_integration_time(cmos_words, min_time);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fc54 origin=model_output original=cmos_antiflicker_update */
int32_t cmos_antiflicker_update(int32_t *cmos_words)
{
	uint16_t *field = (uint16_t *)((uintptr_t)cmos_words + 452);
	int32_t result = get_quantised_integration_time(cmos_words, *field);

	if ((uint32_t)result < (uint32_t)*field)
		*field = (uint16_t)result;

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fc94 origin=model_output original=cmos_long_exposure_update */
uint32_t cmos_long_exposure_update(struct t20_fsm_cmos *cmos)
{
	/* OEM 0x1f334.  The sensor alloc_integration_time callback gets the
	 * short integration time (0x1c4) and clamps it; the long integration
	 * time is the u16 at 0x1c8.  Both SHORT and LONG exposures are set
	 * here: the WDR ratio scales the requested exposure, the quantiser
	 * limits the long time and exposure_ratio is the Q6 ratio that was
	 * actually programmed. */
	struct t20_isp_ctx *dev = cmos->hdr.isp;
	uint8_t wdr_mode = dev->general.wdr_mode;
	void (*alloc_integration_time)(uint16_t *, struct t20_sensor_context *) =
		dev->sensor.ctrl.alloc_integration_time;
	uint32_t ratio, max_long_time, long_time;
	uint16_t short_time;

	if (wdr_mode != 1 && wdr_mode != 3) {
		cmos->exposure_ratio = 0x40;	/* Q6 unity */
		alloc_integration_time(&cmos->integration_time,
				       &dev->sensor.ctrl.param.sensor_ctx);
		return 0;
	}

	ratio = cmos->ratio_request;
	if (ratio < 0x40)
		ratio = 0x40;
	max_long_time = dev->sensor.ctrl.param.integration_time_long_max;
	long_time = (ratio * cmos->integration_time) >> 6;
	if (long_time >= 0x10000)
		long_time = 0xffff;

	long_time = get_quantised_long_integration_time((int32_t *)cmos, long_time,
							max_long_time);
	if (!(max_long_time < long_time))
		max_long_time = long_time;
	dev = cmos->hdr.isp;		/* reload: the callback may have changed it */
	cmos->integration_time_long = (uint16_t)max_long_time;
	dev->sensor.ctrl.alloc_integration_time(&cmos->integration_time,
						&dev->sensor.ctrl.param.sensor_ctx);

	short_time = cmos->integration_time;
	/* #1964: stock has GCC's divide trap here (kernel stop); keep the last ratio */
	if (short_time == 0)
		return 0;

	cmos->exposure_ratio = ((uint32_t)cmos->integration_time_long << 6) / short_time;
	return short_time;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fd80 origin=model_output original=cmos_calc_target_gain */
int32_t cmos_calc_target_gain(void *cmos)
{
	int32_t result;
	int32_t delta;
	int32_t prev_gain;
	uint8_t manual;
	struct t20_fsm_cmos *fsm = cmos;

	manual = fsm->manual_gain;
	if (manual != 1) {
		result = fsm->exposure_log2 -
			log2_fixed_to_fixed(fsm->field_1c4, 0, 0x10);
	} else {
		result = log2_fixed_to_fixed((int32_t)fsm->field_14, 8, 0x10);
	}

	if (result < 0)
		result = 0;

	prev_gain = (int32_t)fsm->target_gain_log2;
	delta = result - prev_gain;
	if (delta < 0)
		delta = -delta;

	fsm->target_gain_delta = delta;
	fsm->target_gain_log2 = result;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fe10 origin=model_output original=cmos_update_wdr_mode */
static int32_t cmos_update_wdr_mode(void)
{
	int32_t wdr_mode = 0;
	return wdr_mode;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fe18 origin=model_output original=cmos_set_exposure_target */
int32_t cmos_set_exposure_target(void *cmos_ptr, int32_t target, int32_t ratio)
{
	struct t20_fsm_cmos *cmos = cmos_ptr;
	struct t20_isp_ctx *isp = cmos->hdr.isp;
	const struct t20_exposure_tuning *tuning;
	int32_t exposure;
	int32_t jump;
	int32_t diff;
	int32_t sign;

	if (isp->defect_pixel.field_14 != 0)
		return 0;

	tuning = (const struct t20_exposure_tuning *)_GET_UINT_PTR(
		_GET_HDR_TABLE_INDEX(0x92, isp->general.wdr_mode));
	exposure = cmos->exposure_log2;
	jump = tuning->target_jump;

	/* |exposure - target|, compared unsigned like the vendor (0x1f6b8) */
	diff = exposure - target;
	sign = diff >> 31;
	if ((uint32_t)((sign ^ diff) - sign) >= (uint32_t)jump) {
		/* large change (openimp #594, vendor 0x1f6c4): start half a
		 * jump before the target, on the side of the current value */
		uint32_t half = (uint32_t)jump >> 1;

		cmos->exposure_log2 = (target < exposure) ?
			target + half : target - half;
	}

	cmos->ratio_request = ((uint32_t)ratio > 0x400) ? 0x400 : ratio;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000001ff7c origin=model_output original=defect_pixel_table_write */
int32_t defect_pixel_table_write(uint32_t *table, uint32_t count)
{
    uint32_t i;
    uint32_t limit;
    uint32_t val;

    if (table == 0)
        return -1;

    limit = 0x1000;
    if (count < 0x1001)
        limit = count;

    for (i = 0; i < limit; i++)
		APICAL_WRITE_32(i << 2 | 0xc000, table[i]);

    val = APICAL_READ_32(0x20c);
	APICAL_WRITE_32(0x20c, (val & 0xfffff000) | (i & 0xfff));

    val = APICAL_READ_32(0x200);
    APICAL_WRITE_32(0x200, val | 1);

    val = APICAL_READ_32(0x200);
    APICAL_WRITE_32(0x200, val & 0xfffffffe);

    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002006c origin=fragment_seed original=defect_pixel_initialize */
int32_t defect_pixel_initialize(uintptr_t fsm_addr)
{
	struct t20_fsm_defect_pixel *fsm = (struct t20_fsm_defect_pixel *)fsm_addr;
	int32_t result;
	uint32_t reg;
	uint16_t threshold;

	reg = APICAL_READ_32(0x1c0);
	APICAL_WRITE_32(0x1c0, reg | 1);
	reg = APICAL_READ_32(0x1c0);
	APICAL_WRITE_32(0x1c0, reg | 4);

	threshold = 0x40;
	fsm->threshold = threshold;
	reg = APICAL_READ_32(0x200);
	APICAL_WRITE_32(0x200, reg | 4);
	reg = APICAL_READ_32(0x1cc);
	result = APICAL_WRITE_32(0x1cc,
		(reg & 0xfffff000) | ((uint32_t)threshold & 0xfff));
	fsm->field_14 = 0;

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000020120 origin=model_output original=defect_pixel_update */
int32_t defect_pixel_update(int32_t *fsm_words)
{
	struct t20_fsm_defect_pixel *fsm = (struct t20_fsm_defect_pixel *)fsm_words;
	uint8_t state = stab.global_calibrate_bad_pixels;
	uint8_t phase;
	uint8_t countdown;
	uint16_t threshold;
	uint32_t reg;
	int32_t result = 1;

	if (state != 1)
		return result;

	phase = fsm->field_14;
	if (phase == 0) {
		cmos_set_exposure_target(*fsm_words + 0x100, 0, 0);
		fsm->field_14 = state;
		fsm->countdown = 0x10;
		fsm->saved_target = (int32_t)stab.global_temper_threshold_target;
		stab.global_temper_threshold_target = 0xff;
		fsm->threshold = 0x100;
		reg = APICAL_READ_32(0x1cc);
		return APICAL_WRITE_32(0x1cc,
			(reg & 0xfffff000) | 0x100);
	}

	countdown = fsm->countdown;
	if (countdown < 9) {
		if (phase == state) {
			fsm->field_14 = 2;
			APICAL_WRITE_32(0x200, APICAL_READ_32(0x200) | 4);
			APICAL_WRITE_32(0x200, APICAL_READ_32(0x200) | 1);
			APICAL_WRITE_32(0x200,
				APICAL_READ_32(0x200) & 0xfffffffe);
			APICAL_WRITE_32(0x200,
				APICAL_READ_32(0x200) | 0x10);
		} else if (countdown == 0) {
			/* The OEM read synchronizes the completed detection pass. */
			APICAL_READ_32(0x204);
			threshold = fsm->threshold;
			threshold = (uint16_t)(((uint32_t)threshold * 15) >> 4);
			fsm->threshold = threshold;
			reg = APICAL_READ_32(0x1cc);
			APICAL_WRITE_32(0x1cc,
				(reg & 0xfffff000) | (threshold & 0xfff));
			fsm->countdown = 0x10;
		}
	}

	result = (int32_t)fsm->countdown - 1;
	fsm->countdown = (uint8_t)result;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000202e0 origin=model_output original=mesh_shading_modulate_strength */
int32_t mesh_shading_modulate_strength(int32_t *fsm_ptr)
{
    struct t20_isp_ctx *isp = t20_hdr(fsm_ptr)->isp;
    int32_t sum = isp->cmos.sensor_again_log2
                + isp->cmos.sensor_dgain_log2
                + isp->cmos.isp_dgain_log2;
    int32_t entry = _GET_MOD_ENTRY16_PTR(0xca);
    int32_t rows = _GET_ROWS(0xca);
    int32_t val = (sum >> 8) & 0xffff;
    int32_t mod = calc_modulation_u16(val, entry, rows);
    int32_t cur = APICAL_READ_32(0x39c) & 0xffff0000;
    return APICAL_WRITE_32(0x39c, cur | mod);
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

/*
 * Orientation of the LSC mesh as last written by shading_mesh_reload():
 * the reload mirrors the table columns unless the ISP mirror block is
 * bypassed (top 0x40 bit 1), so it follows the ISP hflip at reload time
 * (mode/WDR switch), like the vendor firmware.  -1 = never loaded.
 * Read-only state for /proc/jz/isp/isp-m0.
 */
int t20_mesh_mirrored = -1;
int t20_mesh_mode = -1;

/* WHOLE_DRIVER_CANDIDATE fn_00000000000207d4 origin=model_output original=shading_mesh_reload */
/*
 * Load the lens-shading mesh: three 32x32 pages (R, G, B), each node a
 * 32-bit word with the four alpha banks taken from the A / TL84 / D65
 * calibration tables.  The columns are mirrored when the ISP mirror
 * block is active (top 0x40 bit 1 clear), matching the sensor readout.
 */
int32_t shading_mesh_reload(int32_t mesh_mode)
{
	uint32_t table_addr[12];
	uint32_t *tables;
	uint32_t page;
	uint32_t row;
	uint32_t column;
	uint32_t node;
	uint32_t src_column;
	uint32_t mirror_bypassed;
	uint32_t top_ctrl;

	t20fw_trace("T20FW mesh_reload enter mode=%d\n", mesh_mode);
	memset(table_addr, 0, sizeof(table_addr));

	top_ctrl = APICAL_READ_32(0x40);
	mirror_bypassed = (top_ctrl & 2) ? 1 : 0;
	t20_mesh_mirrored = mirror_bypassed ? 0 : 1;
	t20_mesh_mode = mesh_mode;
	APICAL_WRITE_32(0x40, APICAL_READ_32(0x40) & 0xffffbfff); /* clear mesh bypass */
	/* Pages R=0, G=1, B=2; 32x32 nodes; mesh scale 1. */
	APICAL_WRITE_32(0x380, APICAL_READ_32(0x380) & 0xfffffcff);
	APICAL_WRITE_32(0x380, (APICAL_READ_32(0x380) & 0xfffff3ff) | 0x400);
	APICAL_WRITE_32(0x380, (APICAL_READ_32(0x380) & 0xffffcfff) | 0x2000);
	APICAL_WRITE_32(0x380, (APICAL_READ_32(0x380) & 0xffc0ffff) | 0x1f0000);
	APICAL_WRITE_32(0x380, (APICAL_READ_32(0x380) & 0xc0ffffff) | 0x1f000000);
	APICAL_WRITE_32(0x380, (APICAL_READ_32(0x380) & 0xffffffe3) | 4);
	APICAL_WRITE_32(0x390, (APICAL_READ_32(0x390) & 0xfffffffc) | 2); /* 4 alpha banks */

	/*
	 * Calibration IDs of the 3x3 R/G/B shading tables
	 * (apical_calibrations_id.h); D65 supplies the fourth alpha bank.
	 */
	table_addr[0] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0x9c, mesh_mode));
	table_addr[1] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xa1, mesh_mode));
	table_addr[2] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xa6, mesh_mode));
	table_addr[3] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xab, mesh_mode));
	table_addr[4] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xb0, mesh_mode));
	table_addr[5] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xb5, mesh_mode));
	table_addr[6] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xba, mesh_mode));
	table_addr[7] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xbf, mesh_mode));
	table_addr[8] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xc4, mesh_mode));
	table_addr[9] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xba, mesh_mode));
	table_addr[10] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xbf, mesh_mode));
	table_addr[11] = (uint32_t)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(0xc4, mesh_mode));
	t20fw_trace("T20FW mesh_reload tables done p0=%p p11=%p\n",
	       (void *)(uintptr_t)table_addr[0], (void *)(uintptr_t)table_addr[11]);

	tables = table_addr;

	for (page = 0; (uintptr_t)page != 0xc00; page += 0x400) {
		for (row = 0; row != 0x400; row += 0x20) {
			for (column = 0; column != 0x20; column++) {
				src_column = 0x1f - column;
				if (mirror_bypassed != 0)
					src_column = column;
				node = (uint32_t)(*(uint8_t *)(tables[3] + column + row) << 8)
				     + (uint32_t)(*(uint8_t *)(tables[6] + column + row) << 0x10)
				     + (uint32_t)(*(uint8_t *)(tables[0] + column + row))
				     + (uint32_t)(*(uint8_t *)(tables[9] + column + row) << 0x18);
				/* Mesh memory lives at 0x4000, one word per node. */
				APICAL_WRITE_32(((row + (uintptr_t)page + src_column) << 2) + 0x4000, node);
			}
		}
		tables = &tables[1];
	}

	APICAL_WRITE_32(0x380, APICAL_READ_32(0x380) | 1);
	t20fw_trace("T20FW mesh_reload data done\n");
	return APICAL_WRITE_32(0x380, APICAL_READ_32(0x380) & 0xfffffffd);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000020b8c origin=model_output original=shading_mesh_load */
int32_t shading_mesh_load(int32_t mode)
{
	if (mode == 0 || mode == 3)
		mode = 0;
	return shading_mesh_reload(mode);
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000021740 origin=model_output original=iridix_fsm_process_interrupt */
void iridix_fsm_process_interrupt(struct t20_fsm_iridix *fsm, char irq)
{
	struct t20_isp_ctx *isp;
	struct t20_fsm_cmos *cmos;
	struct t20_exposure_set *exposure;
	int32_t reg_val;
	int32_t prev_idx;
	int32_t exp_cur;
	int32_t exp_prev;
	int32_t exp_delta;
	int32_t strength;
	uint32_t cur_reg;
	uint32_t avg_frames;
	uint32_t average_q8;
	uint16_t target_strength_q8;
	uint32_t old_sum;
	uint32_t new_sum;
	int32_t cur_lo;

	/* OEM 0x21740 handles Iridix commits only on frame-start IRQ 0. */
	if ((uint8_t)irq != 0)
		return;

	reg_val = APICAL_READ_32(0x2c0);
	isp = fsm->hdr.isp;
	cmos = &isp->cmos;
	prev_idx = (reg_val & 0x80) ? 0 : -1;
	exposure = cmos_get_frame_exposure_set(cmos, (reg_val & 0x80) ? 1 : 0);
	exp_cur = exposure->exposure_log2;
	exposure = cmos_get_frame_exposure_set(cmos, prev_idx);
	exp_prev = exposure->exposure_log2;
	exp_delta = exp_prev - exp_cur;
	strength = (int32_t)math_exp2(exp_delta, 0x10, 8);

	if (strength < 0)
		strength = 0x100;
	else if (strength >= 0x1000)
		strength = 0x1000;

	cur_reg = APICAL_READ_32(0x3dc);
	APICAL_WRITE_32(0x3dc, (strength & 0xfff) | (cur_reg & 0xfffff000));

	if (strength != 0x100)
		return;

	target_strength_q8 = fsm->strength_q8;
	avg_frames = *(uint8_t *)_GET_UCHAR_PTR(0x107);
	average_q8 = target_strength_q8;

	/* unsigned like the vendor (divu at 0x20774) */
	if (avg_frames >= 2) {
		old_sum = fsm->strength_acc;
		new_sum = target_strength_q8 + old_sum - (old_sum / avg_frames);
		fsm->strength_acc = new_sum;
		average_q8 = (new_sum / avg_frames) & 0xffff;
	}

	cur_lo = APICAL_READ_32(0x3c4);
	APICAL_WRITE_32(0x3c4, (average_q8 >> 8) | (cur_lo & 0xffffff00));
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000218e4 origin=model_output original=iridix_init_pre_post_gamma */
/*
 * Program the hidden Iridix pre/post-gamma colour-space conversion curves:
 * table 0xcc is REC709->RGB and 0xcb the matching RGB->REC709 LUT
 * (apical_calibrations_id.h).  Calibrations store 32-bit entries on current
 * sensors and 16-bit entries otherwise; for the two HDR sensor modes
 * (wdr_mode 1/2, i.e. mode-1 < 2 below) the 16-bit curves are square-root
 * encoded.  The loop variables are LUT node numbers, not pointers.
 */
int32_t iridix_init_pre_post_gamma(struct t20_fsm_iridix *fsm)
{
	uint32_t width;
	uint32_t i;
	uint32_t j;
	uint32_t lut_value;
	uint32_t node_offset;
	uint32_t gamma_value;
	uint32_t lut_cc16;
	uint32_t lut_cb16;
	uint32_t lut_cc32;
	uint32_t lut_cb32;
	uint32_t mode;
	uint32_t reg_val;

	APICAL_WRITE_32(0x3e0, APICAL_READ_32(0x3e0) & 0xfffffffe);
	APICAL_WRITE_32(0x3e0, APICAL_READ_32(0x3e0) & 0xfffffffd);

	width = _GET_WIDTH(T20_CAL_IRIDIX_REC709TORGB);

	/* Like the vendor, the loop bound and the table pointers are fetched again on every node (0x20ab8, 0x208dc). */
	if (width == 4) {
		/* 32-bit entries: the vendor loads the low halfword only (lhu at 0x208b0) */
		for (i = 0; i < (uint32_t)_GET_LEN(T20_CAL_IRIDIX_REC709TORGB); i++) {
			lut_cc32 = _GET_UINT_PTR(T20_CAL_IRIDIX_REC709TORGB);
			lut_value = *(uint16_t *)(lut_cc32 + ((uintptr_t)i << 2));
			APICAL_WRITE_32(0x1c20, (uintptr_t)i & 0xff);
			APICAL_WRITE_32(0x1c24, lut_value);
		}

		for (j = 0; j < (uint32_t)_GET_LEN(T20_CAL_IRIDIX_RGB2REC709); j++) {
			lut_cb32 = _GET_UINT_PTR(T20_CAL_IRIDIX_RGB2REC709);
			lut_value = *(uint16_t *)(lut_cb32 + (j << 2));
			APICAL_WRITE_32(0x1c30, j & 0xff);
			APICAL_WRITE_32(0x1c34, lut_value);
		}
	} else {
		for (i = 0; i < (uint32_t)_GET_LEN(T20_CAL_IRIDIX_RGB2REC709); i++) {
			mode = ((struct t20_isp_ctx *)(uintptr_t)fsm->hdr.isp)
				->general.wdr_mode - 1;
			node_offset = (uintptr_t)i << 1;
			if (mode >= 2) {
				lut_cc16 = _GET_USHORT_PTR(T20_CAL_IRIDIX_REC709TORGB);
				lut_value = *(uint16_t *)(lut_cc16 + node_offset);
				APICAL_WRITE_32(0x1c20, (uintptr_t)i & 0xff);
				APICAL_WRITE_32(0x1c24, lut_value);
				lut_cb16 = _GET_USHORT_PTR(T20_CAL_IRIDIX_RGB2REC709);
				gamma_value = *(uint16_t *)(lut_cb16 + node_offset) >> 4;
			} else {
				lut_cc16 = _GET_USHORT_PTR(T20_CAL_IRIDIX_REC709TORGB);
				lut_value = sqrt32(*(uint16_t *)(lut_cc16 + node_offset) << 0x10);
				APICAL_WRITE_32(0x1c20, (uintptr_t)i & 0xff);
				APICAL_WRITE_32(0x1c24, lut_value);
				lut_cb16 = _GET_USHORT_PTR(T20_CAL_IRIDIX_RGB2REC709);
				gamma_value = sqrt32(*(uint16_t *)(lut_cb16 + node_offset) << 8);
			}
			APICAL_WRITE_32(0x1c30, (uintptr_t)i & 0xff);
			APICAL_WRITE_32(0x1c34, gamma_value);
		}
	}

	reg_val = APICAL_READ_32(0x3e0);
	APICAL_WRITE_32(0x3e0, reg_val | 1);
	reg_val = APICAL_READ_32(0x3e0);
	return APICAL_WRITE_32(0x3e0, reg_val | 2);
}

static uint32_t t20_iridix_lut_signature(uint32_t calibration,
					 unsigned int *shape)
{
	const uint8_t *data;
	uint32_t width = _GET_WIDTH(calibration);
	uint32_t count = _GET_LEN(calibration);
	uint32_t bytes;
	uint32_t hash = 2166136261U;
	uint32_t i;

	*shape = ((width & 0xffffU) << 16) | (count & 0xffffU);
	if ((width != 1 && width != 2 && width != 4) || count > 4096U)
		return 0;
	bytes = width * count;
	data = (const uint8_t *)(uintptr_t)_GET_LUT_PTR(calibration);
	if (!data)
		return 0;

	/* FNV-1a over both the table description and its raw IQ bytes. */
	hash ^= width;
	hash *= 16777619U;
	hash ^= count;
	hash *= 16777619U;
	for (i = 0; i < bytes; i++) {
		hash ^= data[i];
		hash *= 16777619U;
	}
	return hash;
}

static void t20_iridix_record_lut_signatures(int32_t *fsm)
{
	uint8_t *fw = (uint8_t *)(uintptr_t)fsm[0];

	t20_iridix_lut_init_count++;
	t20_iridix_lut_mode = fw ? fw[0x1524] : ~0U;
	t20_iridix_rgb2rec709_signature =
		t20_iridix_lut_signature(0xcb, &t20_iridix_rgb2rec709_shape);
	t20_iridix_rec709torgb_signature =
		t20_iridix_lut_signature(0xcc, &t20_iridix_rec709torgb_shape);
	t20_iridix_asymmetry_signature =
		t20_iridix_lut_signature(0xcf, &t20_iridix_asymmetry_shape);

	if (t20_trace_events)
		printk(KERN_INFO
		       "T20IQ iridix-luts init=%u mode=%u rgb2rec709=%08x/%08x rec709torgb=%08x/%08x asymmetry=%08x/%08x\n",
		       t20_iridix_lut_init_count,
		       t20_iridix_lut_mode,
		       t20_iridix_rgb2rec709_shape,
		       t20_iridix_rgb2rec709_signature,
		       t20_iridix_rec709torgb_shape,
		       t20_iridix_rec709torgb_signature,
		       t20_iridix_asymmetry_shape,
		       t20_iridix_asymmetry_signature);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000021bb8 origin=model_output original=iridix_initialize */
int32_t iridix_initialize(int32_t *fsm)
{
	int32_t *iridix_fsm = fsm;
	uint32_t i;
	uint32_t width;
	uint32_t len;
	uint32_t val;
	uint32_t reg;
	uint8_t byte_val;
	uint32_t mode;
	uint32_t table_id;
	uint32_t ctrl_val;
	uint32_t *base_ptr;

	((void **)fsm)[3] = 1;
	t20_iridix_record_lut_signatures(fsm);
	iridix_init_pre_post_gamma((struct t20_fsm_iridix *)fsm);

	width = _GET_WIDTH(0xcf);
	i = 0;

	if (width != 4) {
		uint16_t *lut_ptr = (uint16_t *)_GET_USHORT_PTR(0xcf);
		len = _GET_LEN(0xcf);
		while (i < len) {
			val = lut_ptr[i];
			/* OEM iridix LUT index port; the recovered symbol was a false BSS xref. */
			APICAL_WRITE_32(0x1c00, (uintptr_t)i & 0xff);
			APICAL_WRITE_32(0x1c04, val);
			i++;
		}
		byte_val = ((struct t20_fsm_iridix *)iridix_fsm)->strength_target;
	} else {
		uint32_t *lut_ptr;
		reg = APICAL_READ_32(0x3e0);
		APICAL_WRITE_32(0x3e0, reg | 1);
		len = _GET_LEN(0xcf);
		lut_ptr = (uint32_t *)_GET_UINT_PTR(0xcf);
		while (i < len) {
			val = lut_ptr[i];
			APICAL_WRITE_32(0x1c00, (uintptr_t)i & 0xff);
			APICAL_WRITE_32(0x1c04, val & 0xffff);	/* stock 0x212f0: lhu */
			i++;
		}
		byte_val = ((struct t20_fsm_iridix *)iridix_fsm)->strength_target;
	}

	stab.global_iridix_strength_target = byte_val;

	base_ptr = *(uint32_t **)iridix_fsm;
	mode = ((struct t20_isp_ctx *)base_ptr)->general.wdr_mode;

	if (mode != 0) {
		if (mode == 3) {
			table_id = 0x5c;
			goto common_path;
		}
		if (mode != 1 && mode != 2) {
			table_id = 0x5b;
			goto common_path;
		}
		table_id = 0x5c;
		byte_val = *(uint8_t *)_GET_UCHAR_PTR(table_id);
		stab.global_maximum_iridix_strength = byte_val;
		reg = APICAL_READ_32(0x3e0);
		APICAL_WRITE_32(0x3e0, reg & 0xfffffffe);
		reg = APICAL_READ_32(0x3e0);
		ctrl_val = reg & 0xfffffffd;
		APICAL_WRITE_32(0x3e0, ctrl_val);
		return iridix_request_interrupt(iridix_fsm, iridix_fsm[3]);
	}

	table_id = 0x5b;

common_path:
	byte_val = *(uint8_t *)_GET_UCHAR_PTR(table_id);
	stab.global_maximum_iridix_strength = byte_val;
	reg = APICAL_READ_32(0x3e0);
	APICAL_WRITE_32(0x3e0, reg | 1);
	reg = APICAL_READ_32(0x3e0);
	ctrl_val = reg | 2;
	APICAL_WRITE_32(0x3e0, ctrl_val);
	return iridix_request_interrupt(iridix_fsm, iridix_fsm[3]);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000021e1c origin=model_output original=iridix_control_strength_calculate */
unsigned int iridix_control_strength_calculate(int32_t * fsm) {
#define ISP_CTX ((struct t20_isp_ctx *)isp)
#define ACTIVE_ISP_CTX ((struct t20_isp_ctx *)active_isp)
#define TUNING_U16(id) (*(uint16_t *)_GET_USHORT_PTR(id))
#define TUNING_U32(id) (*(uint32_t *)_GET_UINT_PTR(id))
    enum {
        IRIDIX_HISTOGRAM_TARGET = 0xd0,
        IRIDIX_HISTOGRAM_MAX = 0xd1,
        IRIDIX_MIN_EXPOSURE_FACTOR = 0xd2,
        IRIDIX_NO_STRENGTH_EXPOSURE = 0xd3,
        IRIDIX_STRENGTH_TABLE = 0x105,
        IRIDIX_EXPOSURE_RATIO_REG = 0x24c,
        HISTOGRAM_BINS = 0x100,
        PERCENT_SCALE = 0x64,
    };
    void *isp = *(void **)fsm;
    int32_t weighted_sum = 0;
    uint32_t target_cumulative_count = (uint32_t)TUNING_U16(IRIDIX_HISTOGRAM_TARGET) * (uint32_t)ISP_CTX->ae.hist_total / PERCENT_SCALE;
    int32_t cum_count = 0;
    int32_t *bin_index = 0;

    do {
        int32_t bin_count = ISP_CTX->ae.hist[(uintptr_t)bin_index];
        cum_count += bin_count;
        weighted_sum += bin_count * (uintptr_t)bin_index;

        if (target_cumulative_count < (uint32_t)cum_count)
            break;

        bin_index = (void *)(uintptr_t)((uintptr_t)bin_index + (1));
    } while (bin_index != HISTOGRAM_BINS);

    int32_t percentile_bin;

    {
        uint32_t histogram_scale = (uint32_t)TUNING_U16(IRIDIX_HISTOGRAM_TARGET) << 8;
        uint32_t average_bin_weight = histogram_scale ? (uint32_t)weighted_sum / histogram_scale : 0;

        /* OEM 0x7c0-0x7d0 traps (teq, divide by zero) when the weighted
         * histogram sum is below LUT 208 << 8; that kills the ISP
         * interrupt and, with panic=2, the camera.  Treat it like an
         * empty histogram (OEM s4 == 0 path) instead. */
        if (weighted_sum == 0 || average_bin_weight == 0)
            percentile_bin = (int32_t)TUNING_U16(IRIDIX_HISTOGRAM_MAX);
        else
            percentile_bin = (int32_t)((uint32_t)cum_count / average_bin_weight);
    }

    void *active_isp;

    /* OEM 0x215c0/0x215ec/0x216e0 read the WDR mode at +0x1524 as a byte
     * (lbu); wdr_mode() keeps the requested mode in byte 0x1527, so a
     * 32-bit read sees 0x01000001 in FS-HDR mode, takes the linear branch
     * and asks for HDR table 0x24 + 0x1000001: _GET_LUT_PTR() finds no
     * such table and never returns. */
    if (ISP_CTX->general.wdr_mode != 1) {
        active_isp = *(void **)fsm;
    } else {
        percentile_bin = (int32_t)TUNING_U16(IRIDIX_HISTOGRAM_MAX) << 2;
        active_isp = *(void **)fsm;
    }

    uint32_t wdr_mode = (uint32_t)(ACTIVE_ISP_CTX->general.wdr_mode);
    uint16_t strength_q8;

    if (wdr_mode != 1) {
        if (wdr_mode == 0) {
            if (percentile_bin < 0)
                percentile_bin += 3;
            percentile_bin >>= 2;
        }

        if ((int32_t)TUNING_U16(IRIDIX_HISTOGRAM_MAX) < percentile_bin)
            percentile_bin = (int32_t)TUNING_U16(IRIDIX_HISTOGRAM_MAX);

        int32_t percentile_range = (int32_t)TUNING_U16(IRIDIX_HISTOGRAM_MAX) - 1;

        if (percentile_range == 0)
            percentile_range = 1;

        int32_t histogram_percent = (percentile_bin - 1) * PERCENT_SCALE / percentile_range;
        int32_t full_strength_exposure = *(int32_t *)_GET_UINT_PTR(_GET_HDR_TABLE_INDEX(T20_CAL_IRIDIX_EV_LIM_NO_STR_LINEAR, (int32_t)ISP_CTX->general.wdr_mode));
        /* OEM 0x22028-0x22038 clamps the signed percentile to zero. */
        int32_t histogram_factor = max_t(int32_t, (int16_t)histogram_percent, 0);
        int32_t exposure_factor = PERCENT_SCALE;

        if ((uint32_t)ISP_CTX->cmos.exposure_log2 >= TUNING_U32(IRIDIX_NO_STRENGTH_EXPOSURE)) {
            int32_t current_exposure = ISP_CTX->cmos.exposure_log2;
            exposure_factor = 0;

            if ((uint32_t)full_strength_exposure >= (uint32_t)current_exposure) {
                int32_t exposure_above_limit = current_exposure - (int32_t)TUNING_U32(IRIDIX_NO_STRENGTH_EXPOSURE);
                int32_t exposure_range = full_strength_exposure - (int32_t)TUNING_U32(IRIDIX_NO_STRENGTH_EXPOSURE);

                if (exposure_range == 0)
                    exposure_range = 1;

                exposure_factor = PERCENT_SCALE - (int32_t)((uint32_t)exposure_above_limit * PERCENT_SCALE / (uint32_t)exposure_range);
            }
        }

        int32_t exposure_below_histogram = exposure_factor < histogram_factor ? 1 : 0;

        if (exposure_factor < (int32_t)TUNING_U16(IRIDIX_MIN_EXPOSURE_FACTOR)) {
            if ((uint32_t)ISP_CTX->cmos.exposure_log2 < TUNING_U32(IRIDIX_NO_STRENGTH_EXPOSURE)) {
                exposure_factor = (int32_t)TUNING_U16(IRIDIX_MIN_EXPOSURE_FACTOR);
            } else if (exposure_factor < 0) {
                exposure_factor = 0;
            }

            exposure_below_histogram = exposure_factor < histogram_factor ? 1 : 0;
        }

        if (exposure_below_histogram != 0)
            histogram_factor = exposure_factor << 0x10 >> 0x10;

        uint32_t minimum_strength = (uint32_t)stab.global_minimum_iridix_strength;
        strength_q8 = (uint16_t)(((int32_t)((int32_t)stab.global_maximum_iridix_strength - (int32_t)minimum_strength) << 8) * (uint32_t)histogram_factor / PERCENT_SCALE) + (int32_t)(minimum_strength << 8);
		t20_iridix_last_hist_factor = max_t(int32_t,
			(int16_t)histogram_percent, 0);
		t20_iridix_last_exposure_factor = exposure_factor;
		t20_iridix_last_target = strength_q8 >> 8;
		t20_iridix_last_minimum = stab.global_minimum_iridix_strength;
		t20_iridix_last_maximum = stab.global_maximum_iridix_strength;
		t20_iridix_last_full_strength_exposure = full_strength_exposure;
		t20_iridix_last_no_strength_exposure =
			TUNING_U32(IRIDIX_NO_STRENGTH_EXPOSURE);
    } else {
        int16_t *mod_entry = (int16_t *)_GET_MOD_ENTRY16_PTR(IRIDIX_STRENGTH_TABLE);
        uint32_t mod_rows = _GET_ROWS(IRIDIX_STRENGTH_TABLE);
        strength_q8 = (uint16_t)((int32_t)calc_modulation_u16(APICAL_READ_32(IRIDIX_EXPOSURE_RATIO_REG) & 0xfff, (uintptr_t)mod_entry, mod_rows) << 8);
    }

#undef ISP_CTX
#undef ACTIVE_ISP_CTX
#undef TUNING_U16
#undef TUNING_U32
    return (uint32_t)(uint16_t)strength_q8;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002219c origin=model_output original=iridix_update */
int32_t iridix_update(int32_t *fsm)
{

    uint32_t result;
    uint32_t val;

    /* Beyond vendor: pending safe anti-fog request (see t20_antifog_apply). */
    t20_antifog_apply();
    if (stab.global_manual_iridix) {
        val = (uint32_t)stab.global_iridix_strength_target << 8;
    } else {
        val = (uint32_t)iridix_control_strength_calculate(fsm);
        stab.global_iridix_strength_target = (uint8_t)(val >> 8);
    }

    result = val;	/* full 32-bit value like the vendor (0x21110-0x21148), no 16-bit sign extension */

    uint32_t min_strength = (uint32_t)stab.global_minimum_iridix_strength << 8;
    if (result < (min_strength & 0xff00))
        result = min_strength;

    uint32_t max_strength = (uint32_t)stab.global_maximum_iridix_strength << 8;
    if ((max_strength & 0xff00) < (uint32_t)(uint16_t)result)
        result = max_strength;

    /* Beyond vendor: DRC ratio on the auto strength (see t20_drc_ratio). */
    if (!stab.global_manual_iridix && t20_drc_ratio != 128) {
        uint32_t strength = (uint16_t)result;

        if (t20_drc_ratio < 128)
            strength = (strength * t20_drc_ratio) >> 7;
        else if (strength < 0xff00)
            strength += ((0xff00 - strength) * (t20_drc_ratio - 128)) / 127;
        result = strength > 0xff00 ? 0xff00 : strength;
    }
    /* Beyond vendor: defog strength floor (see t2x_defog_apply()). */
    if (!stab.global_manual_iridix && t20_defog_floor &&
        (uint32_t)(uint16_t)result < (t20_defog_floor << 8))
        result = t20_defog_floor << 8;

    *(int16_t *)((char *)fsm + 0x10) = (int16_t)result;
    return (int32_t)result;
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000023180 origin=model_output original=adjust_exposure */
int32_t adjust_exposure(struct t20_fw_outer *fw, int32_t correction)
{
	struct t20_isp_ctx *ctx = &fw->isp[0];
	struct t20_exposure_set *exposure;
	int32_t *frame;
	int32_t exposure_new;

	/*
	 * Keep the counter pointer-typed and increment it through uintptr_t:
	 * that is what makes GCC compare the old index and schedule the store
	 * in the branch delay slot, exactly like the OEM loop.
	 */
	for (frame = 0; frame != 8; ) {
		exposure = cmos_get_frame_exposure_set(&ctx->cmos,
						      (int32_t)(uintptr_t)frame);
		frame = (int32_t *)((uintptr_t)frame + 1);
		exposure_new = correction + exposure->exposure_log2;
		if (exposure_new < 0)
			exposure_new = 0;
		exposure->exposure_log2 = exposure_new;
	}

	ae_exposure_correction((uintptr_t)&ctx->ae, correction);
	cmos_set_exposure_target(&ctx->cmos, ctx->ae.exposure_log2,
				 ctx->ae.exposure_ratio);
	return apical_fw_raise_event(fw, 8);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000023250 origin=model_output original=apical_switch_wdr_mode */
int32_t apical_switch_wdr_mode(uint32_t wdr_mode)
{
	uint32_t mode = wdr_mode & 0xff;
	uint32_t hdr_idx_11 = _GET_HDR_TABLE_INDEX(11, mode);
	uint16_t *lut_ptr = (uint16_t *)_GET_USHORT_PTR(hdr_idx_11);
	uint32_t lut_len = _GET_LEN(_GET_HDR_TABLE_INDEX(11, mode));
	uint32_t i;
	uint16_t gamma_plus[TX_ISP_GAMMA_PLUS_POINTS];
	const uint16_t *lut_out = tx_isp_gamma_plus_apical_lut(&t20_gamma_plus_st, lut_ptr, lut_len, mode, gamma_plus);

	t20fw_trace("T20FW switch_wdr mode=%u idx11=%u len11=%u lut=%p\n",
	       mode, hdr_idx_11, lut_len, lut_ptr);
	if (lut_out)		/* #1337 oimp_gamma_plus: NULL (default) = the vendor table */
		lut_ptr = (uint16_t *)lut_out;
	/* table 11: the same LUT into three register blocks */
	for (i = 0; i != lut_len; i++) {
		uint32_t off = (uintptr_t)i << 2;
		uint32_t val = lut_ptr[(uintptr_t)i];
		APICAL_WRITE_32(off + 0x10400, val);
		APICAL_WRITE_32(off + 0x11000, val);
		APICAL_WRITE_32(off + 0x12000, val);
	}
	t20fw_trace("T20FW switch_wdr lut11 done\n");

	if (mode != 0 && mode != 3) {
		/* tables 26 and 31 (16 or 32 bit entries) under bit 3 of 0x188 */
		uint32_t hdr_26 = _GET_HDR_TABLE_INDEX(26, mode);
		uint32_t hdr_31 = _GET_HDR_TABLE_INDEX(31, mode);
		uint32_t len_26 = _GET_LEN(hdr_26);
		uint32_t len_31 = _GET_LEN(hdr_31);

		APICAL_WRITE_32(0x188, APICAL_READ_32(0x188) | 8);

		if (_GET_WIDTH(hdr_26) != 4) {
			uint16_t *sptr = (uint16_t *)_GET_USHORT_PTR(hdr_26);
			for (i = 0; i != len_26; i++)
				APICAL_WRITE_32(((uintptr_t)i << 2) + 0x2800, sptr[(uintptr_t)i]);
		} else {
			uint32_t *uptr = (uint32_t *)_GET_UINT_PTR(hdr_26);
			for (i = 0; i != len_26; i++)
				APICAL_WRITE_32(((uintptr_t)i << 2) + 0x2800, uptr[(uintptr_t)i]);
		}

		if (_GET_WIDTH(hdr_31) != 4) {
			uint16_t *sptr2 = (uint16_t *)_GET_USHORT_PTR(hdr_31);
			for (i = 0; i != len_31; i++)
				APICAL_WRITE_32(((uintptr_t)i << 2) + 0x3000, sptr2[(uintptr_t)i]);
		} else {
			uint32_t *uptr2 = (uint32_t *)_GET_UINT_PTR(hdr_31);
			for (i = 0; i != len_31; i++)
				APICAL_WRITE_32(((uintptr_t)i << 2) + 0x3000, uptr2[(uintptr_t)i]);
		}

		APICAL_WRITE_32(0x188, APICAL_READ_32(0x188) & 0xfffffff7);
		APICAL_WRITE_32(0x188, APICAL_READ_32(0x188) | 1);
		APICAL_WRITE_32(0x188, APICAL_READ_32(0x188) | 2);
	}

	{
		/* table 6: bytes packed into the words from 0x1d80 */
		uint8_t *uchar_ptr = (uint8_t *)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(6, mode));
		uint32_t len_6 = _GET_LEN(_GET_HDR_TABLE_INDEX(6, mode));
		t20fw_trace("T20FW switch_wdr table6 len=%u ptr=%p\n", len_6, uchar_ptr);
		for (i = 0; i < len_6; i++) {
			uint32_t shift = ((uintptr_t)i & 3) << 3;
			uint32_t addr = ((uintptr_t)i & 0xfffffffc) + 0x1d80;
			uint32_t mask = ~(0xff << shift);
			APICAL_WRITE_32(addr, (APICAL_READ_32(addr) & mask) | ((uint32_t)uchar_ptr[(uintptr_t)i] << shift));
		}
	}
	t20fw_trace("T20FW switch_wdr table6 done\n");

	{
		/* table 1: bytes packed into the words from 0x1d00 and 0x1c80 */
		uint8_t *uchar_ptr2 = (uint8_t *)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(1, mode));
		uint32_t len_1 = _GET_LEN(_GET_HDR_TABLE_INDEX(1, mode));
		t20fw_trace("T20FW switch_wdr table1 len=%u ptr=%p\n", len_1, uchar_ptr2);
		for (i = 0; i < len_1; i++) {
			uint32_t shift = ((uintptr_t)i & 3) << 3;
			uint32_t word = ((uintptr_t)i & 0xfffffffc);
			uint32_t first = 0x1d00 + word;
			uint32_t second = 0x1c80 + word;
			uint32_t mask = ~(0xff << shift);
			uint32_t val = (uint32_t)uchar_ptr2[(uintptr_t)i];
			APICAL_WRITE_32(first, (APICAL_READ_32(first) & mask) | (val << shift));
			APICAL_WRITE_32(second, (APICAL_READ_32(second) & mask) | (val << shift));
		}
	}
	t20fw_trace("T20FW switch_wdr table1 done mesh begin\n");

	/* OEM 0x22dcc..0x22df4: lui 0x4 | 0x100, the ext_system word at
	 * 0x40100 (APICAL_READ/WRITE_32 shadow block), not ISP register 0x4100 */
	if (mode != 0) {
		uint32_t reg = APICAL_READ_32(0x40100);
		APICAL_WRITE_32(0x40100, reg & 0xffffdfff);
	}

	return shading_mesh_load(mode);
}

/* WDR mode values shared by general_set_wdr_mode, apical_switch_wdr_mode
 * and the sinter calibration tables. */
enum t20_wdr_mode {
	T20_WDR_MODE_LINEAR = 0,
	T20_WDR_MODE_FS_HDR = 1,
	T20_WDR_MODE_NATIVE = 2,
	T20_WDR_MODE_FS_LIN = 3,
};

/* Sinter-strength calibration table selected for each WDR mode
 * (apical_calibrations_id.h: _CALIBRATION_SINTER_STRENGTH_*). */
enum t20_sinter_strength_cal {
	T20_CAL_SINTER_STRENGTH_LINEAR = 0x2e,
	T20_CAL_SINTER_STRENGTH_FS_HDR = 0x2f,
	T20_CAL_SINTER_STRENGTH_NATIVE = 0x30,
	T20_CAL_SINTER_STRENGTH_FS_LIN = 0x31,
};

/*
 * The calibration rows are packed modulation entries { u16 x, u16 y }.
 * general_set_wdr_mode publishes only the low byte of y as the global
 * minimum/maximum sinter strength, i.e. byte 4 * row + 2.
 */
#define T20_MOD_ENTRY_Y_LO(table, row) \
	(*(const uint8_t *)((const char *)(table) + ((row) << 2) + 2))

/* WHOLE_DRIVER_CANDIDATE fn_0000000000023794 origin=model_output original=general_set_wdr_mode */
int32_t general_set_wdr_mode(int32_t *fsm)
{
	struct t20_fsm_general *general = (struct t20_fsm_general *)fsm;
	struct t20_isp_ctx *base = general->hdr.isp;
	uint8_t mode = general->wdr_mode;
	int32_t first_entry;
	int32_t last_entry;
	uint32_t rows;
	uint8_t strength;
	struct t20_isp_ctx *isp;

	t20fw_trace("T20FW general_wdr enter fsm=%p isp=%p mode=%u\n",
	       fsm, (void *)base, mode);
	apical_switch_wdr_mode(mode);
	t20fw_trace("T20FW general_wdr switch done\n");

	if (mode == T20_WDR_MODE_FS_HDR) {
		stab.global_max_integration_time = *(uint16_t *)t20_member_ptr(base, sensor.ctrl.param.integration_time_max);
		first_entry = _GET_MOD_ENTRY16_PTR(T20_CAL_SINTER_STRENGTH_FS_HDR);
		strength = T20_MOD_ENTRY_Y_LO(first_entry, 0);
		stab.global_minimum_sinter_strength = strength;
		last_entry = _GET_MOD_ENTRY16_PTR(T20_CAL_SINTER_STRENGTH_FS_HDR);
		rows = _GET_ROWS(T20_CAL_SINTER_STRENGTH_FS_HDR);
		strength = T20_MOD_ENTRY_Y_LO(last_entry, rows - 1);
		stab.global_maximum_sinter_strength = strength;
		load_isp_sequence(0);
		t20fw_trace("T20FW general_wdr sequence 0 done\n");
		isp = general->hdr.isp;
	} else if (mode == T20_WDR_MODE_LINEAR) {
		stab.global_max_integration_time = *(uint16_t *)t20_member_ptr(base, sensor.ctrl.param.integration_time_limit);
		first_entry = _GET_MOD_ENTRY16_PTR(T20_CAL_SINTER_STRENGTH_LINEAR);
		strength = T20_MOD_ENTRY_Y_LO(first_entry, 0);
		stab.global_minimum_sinter_strength = strength;
		last_entry = _GET_MOD_ENTRY16_PTR(T20_CAL_SINTER_STRENGTH_LINEAR);
		rows = _GET_ROWS(T20_CAL_SINTER_STRENGTH_LINEAR);
		strength = T20_MOD_ENTRY_Y_LO(last_entry, rows - 1);
		stab.global_maximum_sinter_strength = strength;
		load_isp_sequence(1);
		t20fw_trace("T20FW general_wdr sequence 1 done\n");
		isp = general->hdr.isp;
	} else if (mode == T20_WDR_MODE_NATIVE) {
		stab.global_max_integration_time = *(uint16_t *)t20_member_ptr(base, sensor.ctrl.param.integration_time_max);
		rows = _GET_ROWS(T20_CAL_SINTER_STRENGTH_NATIVE);
		first_entry = _GET_MOD_ENTRY16_PTR(T20_CAL_SINTER_STRENGTH_NATIVE);
		strength = T20_MOD_ENTRY_Y_LO(first_entry, 0);
		stab.global_minimum_sinter_strength = strength;
		last_entry = _GET_MOD_ENTRY16_PTR(T20_CAL_SINTER_STRENGTH_NATIVE);
		strength = T20_MOD_ENTRY_Y_LO(last_entry, rows - 1);
		stab.global_maximum_sinter_strength = strength;
		isp = general->hdr.isp;
	} else if (mode != T20_WDR_MODE_FS_LIN) {
		isp = general->hdr.isp;
	} else {
		first_entry = _GET_MOD_ENTRY16_PTR(T20_CAL_SINTER_STRENGTH_FS_LIN);
		strength = T20_MOD_ENTRY_Y_LO(first_entry, 0);
		stab.global_minimum_sinter_strength = strength;
		last_entry = _GET_MOD_ENTRY16_PTR(T20_CAL_SINTER_STRENGTH_FS_LIN);
		rows = _GET_ROWS(T20_CAL_SINTER_STRENGTH_FS_LIN);
		strength = T20_MOD_ENTRY_Y_LO(last_entry, rows - 1);
		stab.global_maximum_sinter_strength = strength;
		isp = general->hdr.isp;
	}

	t20fw_trace("T20FW general_wdr iridix begin\n");
	iridix_initialize((int32_t *)t20_member_ptr(isp, iridix));
	t20fw_trace("T20FW general_wdr iridix done sharpening begin\n");
	return sharpening_initialize(t20_member_ptr(
		(struct t20_isp_ctx *)general->hdr.isp, sharpening));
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000023c04 origin=model_output original=calc_fe_lut_output */
uint32_t calc_fe_lut_output(int32_t *fsm, int16_t value)
{
	uint32_t result = (uint32_t)(uint16_t)value;
	struct t20_isp_ctx *isp = (struct t20_isp_ctx *)(uintptr_t)*(uint32_t *)fsm;
	uint8_t hdr_idx = isp->general.wdr_mode;

	if (hdr_idx == 0)
		return result;

	int32_t idx1 = _GET_HDR_TABLE_INDEX(0x1a, hdr_idx);
	uint16_t *table1 = (uint16_t *)_GET_USHORT_PTR(idx1);
	uint32_t len1 = (uint32_t)_GET_LEN(_GET_HDR_TABLE_INDEX(0x1a, hdr_idx));
	uint32_t mid = calc_equidistant_modulation_u16((uint16_t)result, table1, (uint16_t)len1);

	isp = (struct t20_isp_ctx *)(uintptr_t)*(uint32_t *)fsm;
	hdr_idx = isp->general.wdr_mode;
	int32_t idx2 = _GET_HDR_TABLE_INDEX(0x1f, hdr_idx);
	uint16_t *table2 = (uint16_t *)_GET_USHORT_PTR(idx2);
	uint32_t len2 = (uint32_t)_GET_LEN(_GET_HDR_TABLE_INDEX(0x1f, hdr_idx));

	return calc_equidistant_modulation_u16((uint16_t)mid, table2, (uint16_t)len2);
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

int32_t GET_API2FRM_IDX(void)
{
	return (int32_t)(uintptr_t)t20_api2frm_idx;
}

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

/* Dispatch slots in t20_fsm_irq_allow_mask, in handler order. */
enum t20_irq_fsm {
	T20_IRQ_FSM_CMOS = 0,
	T20_IRQ_FSM_AE,
	T20_IRQ_FSM_AWB,
	T20_IRQ_FSM_COLOR_MATRIX,
	T20_IRQ_FSM_IRIDIX,
	T20_IRQ_FSM_CROP,
	T20_IRQ_FSM_GENERAL,
	T20_IRQ_FSM_DIS,
};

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
		printk(KERN_INFO "T20FSMIRQ event=%u allow=0x%x status=%08x/%08x/%08x/%08x/%08x/%08x/%08x/%08x\n",
		       bit, t20_fsm_irq_allow_mask,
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
	if (!(t20_fsm_irq_allow_mask & (1u << T20_IRQ_FSM_CMOS)))
		v = 0;
	if (v) {
		IRQ_STATUS(cmos) = (~v | IRQ_MASK(cmos)) & IRQ_STATUS(cmos);
		cmos_fsm_process_interrupt((int32_t *)&isp->cmos, (char)bit);
	}

	/* AE: status 0x310, pending 0x314, handler arg 0x308 */
	v = IRQ_STATUS(ae) & mask;
	if (!(t20_fsm_irq_allow_mask & (1u << T20_IRQ_FSM_AE)))
		v = 0;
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
	if (!(t20_fsm_irq_allow_mask & (1u << T20_IRQ_FSM_AWB)))
		v = 0;
	if (v) {
		IRQ_STATUS(awb) = (~v | IRQ_MASK(awb)) & IRQ_STATUS(awb);
		AWB_fsm_process_interrupt((int32_t *)&isp->awb, (char)bit);
	}

	/* color_matrix: status 0xef0, pending 0xef4, handler arg 0xee8 */
	v = IRQ_STATUS(color_matrix) & mask;
	if (!(t20_fsm_irq_allow_mask & (1u << T20_IRQ_FSM_COLOR_MATRIX)))
		v = 0;
	if (v) {
		IRQ_STATUS(color_matrix) = (~v | IRQ_MASK(color_matrix)) & IRQ_STATUS(color_matrix);
		color_matrix_fsm_process_interrupt();
	}

	/* iridix: status 0xfdc, pending 0xfe0, handler arg 0xfd4 */
	v = IRQ_STATUS(iridix) & mask;
	if (!(t20_fsm_irq_allow_mask & (1u << T20_IRQ_FSM_IRIDIX)))
		v = 0;
	if (v) {
		IRQ_STATUS(iridix) = (~v | IRQ_MASK(iridix)) & IRQ_STATUS(iridix);
		iridix_fsm_process_interrupt(&isp->iridix, (char)bit);
	}

	/* crop: status 0x14a8, pending 0x14ac, handler arg 0x14a0 */
	v = IRQ_STATUS(crop) & mask;
	if (!(t20_fsm_irq_allow_mask & (1u << T20_IRQ_FSM_CROP)))
		v = 0;
	if (v) {
		IRQ_STATUS(crop) = (~v | IRQ_MASK(crop)) & IRQ_STATUS(crop);
		crop_fsm_process_interrupt((int32_t *)&isp->crop, (char)bit);
	}

	/* general: status 0x14f0, pending 0x14f4, handler arg 0x14e8 */
	v = IRQ_STATUS(general) & mask;
	if (!(t20_fsm_irq_allow_mask & (1u << T20_IRQ_FSM_GENERAL)))
		v = 0;
	if (v) {
		IRQ_STATUS(general) = (~v | IRQ_MASK(general)) & IRQ_STATUS(general);
		general_fsm_process_interrupt((int32_t *)&isp->general, (char)bit);
	}

	/* dis: status 0x1534, pending 0x1538, handler arg 0x152c */
	v = IRQ_STATUS(dis) & mask;
	if (!(t20_fsm_irq_allow_mask & (1u << T20_IRQ_FSM_DIS)))
		v = 0;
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
		acc = 0;
		if (t20_fsm_event_allow_mask & (1u << 0)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=sensor\n", event);
			acc |= sensor_fsm_process_event((int32_t *)t20_member_ptr(isp, sensor), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 1)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=cmos\n", event);
			acc |= cmos_fsm_process_event((int32_t *)t20_member_ptr(isp, cmos), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 2)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=defect_pixel\n", event);
			acc |= defect_pixel_fsm_process_event((int32_t *)t20_member_ptr(isp, defect_pixel), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 3)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=ae\n", event);
			acc |= AE_fsm_process_event((int32_t *)t20_member_ptr(isp, ae), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 4)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=awb\n", event);
			acc |= AWB_fsm_process_event((int32_t *)t20_member_ptr(isp, awb), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 5)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=color_matrix\n", event);
			acc |= color_matrix_fsm_process_event((int32_t *)t20_member_ptr(isp, color_matrix), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 6)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=iridix\n", event);
			acc |= iridix_fsm_process_event((int32_t *)t20_member_ptr(isp, iridix), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 7)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=noise_reduction\n", event);
			acc |= noise_reduction_fsm_process_event((int32_t *)t20_member_ptr(isp, noise_reduction), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 8)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=sharpening\n", event);
			acc |= sharpening_fsm_process_event((int32_t *)t20_member_ptr(isp, sharpening), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 9)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=flash\n", event);
			acc |= flash_fsm_process_event((int32_t *)t20_member_ptr(isp, flash), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 10)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=crop\n", event);
			acc |= crop_fsm_process_event((int32_t *)t20_member_ptr(isp, crop), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 11)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=general\n", event);
			acc |= general_fsm_process_event((int32_t *)t20_member_ptr(isp, general), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 12)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=dis\n", event);
			acc |= dis_fsm_process_event((int32_t *)t20_member_ptr(isp, dis), event);
		}
		if (t20_fsm_event_allow_mask & (1u << 13)) {
			if (trace) printk(KERN_INFO "T20EV event=%d fsm=matrix_yuv\n", event);
			acc |= matrix_yuv_fsm_process_event((int32_t *)t20_member_ptr(isp, matrix_yuv), event);
		}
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

/* All T20 FSM request helpers use the same OEM pointer chain:
 * fsm[0] -> apical ISP context, context+4 -> outer firmware context,
 * outer+4 -> interrupt nesting state.  T21/T23/T31 use the same
 * disable/update/enable lifecycle, so keep it collapsed in one helper. */
static __always_inline int32_t
t20_fsm_request_interrupt(int32_t *fsm_ptr, int32_t mask)
{
	struct {
		void *isp;
		int32_t state;
		int32_t pending_irq;
	} *fsm = (void *)fsm_ptr;
	uint8_t *isp = (uint8_t *)fsm->isp;
	uint8_t *fw = *(uint8_t **)(isp + 4);
	int32_t nested = *(int32_t *)(fw + 4);

	if (nested == 0)
		system_hw_interrupts_disable();
	fsm->pending_irq |= mask;
	if (nested != 0)
		return nested;
	return system_hw_interrupts_enable();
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027740 origin=fragment_seed original=cmos_fsm_clear */
T20_NO_STORE_MERGE void* cmos_fsm_clear(struct t20_fsm_cmos *fsm)
{
	uintptr_t isp_dgain_limit;

	/* OEM 0x26e1c: reset the manual/exposure state to auto. */
	fsm->field_14 = 1;		/* manual gain value (Q8) */
	fsm->field_18 = 0x100;		/* Q8 unity */
	fsm->exposure_log2 = 0x20000;	/* Q16: exposure 2.0 */
	fsm->partition_mode = 0x29;	/* gain first when splitting a target */
	fsm->history_index = (uint32_t)-1;	/* empty exposure ring */
	fsm->antiflicker_freq = 50 << 8;	/* 50 Hz, Q8 */
	fsm->ratio_request = 0x40;	/* Q6 unity */
	fsm->exposure_ratio = 0x40;	/* Q6 unity */
	fsm->manual_gain = 0;		/* auto gain */
	fsm->integration_time = 0;
	fsm->field_1c6 = 0;
	fsm->integration_time_long = 0;
	fsm->isp_dgain_log2 = 0;
	fsm->target_gain_log2 = 0;

	/* ISP digital-gain hardware limit: Q16 log2 of 4095 plus 4.0
	 * (0x40000), i.e. the AE exposure limit. */
	isp_dgain_limit = (uintptr_t)log2_fixed_to_fixed(4095, 12, 16) + 0x40000;
	fsm->isp_dgain_hw_max_log2 = isp_dgain_limit;

	return (void *)isp_dgain_limit;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000277d8 origin=model_output original=cmos_request_interrupt */
int32_t cmos_request_interrupt(int32_t *fsm, int32_t mask)
{
	return t20_fsm_request_interrupt(fsm, mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002785c origin=model_output original=cmos_fsm_switch_state */
int cmos_fsm_switch_state(int32_t *fsm, int32_t new_state)
{
	/* OEM 0x26efc.  Leaving state 1 updates the WDR mode; leaving the
	 * gain states 3..5 raises event 19; leaving the exposure states 6..8
	 * (for a state outside 6..8) runs the long-exposure update; the
	 * target state then selects the update to run -- independent of the
	 * old state, except that cmos_calc_target_gain() only runs when
	 * entering 3..5 from outside. */
	int32_t old_state = fsm[1];

	if (new_state == old_state)
		return 0;
	((void **)fsm)[1] = new_state;

	if (old_state == 1)
		cmos_update_wdr_mode();
	else if ((uint32_t)(old_state - 3) < 3 && (uint32_t)(new_state - 3) >= 3)
		apical_isp_raise_event(*fsm, 19);

	if ((uint32_t)(old_state - 6) < 3 && (uint32_t)(new_state - 6) >= 3)
		cmos_long_exposure_update((struct t20_fsm_cmos *)fsm);

	if (new_state == 2)
		return cmos_init(fsm);
	if ((uint32_t)(new_state - 3) < 3) {
		if ((uint32_t)(old_state - 3) >= 3)
			cmos_calc_target_gain(fsm);
		if (new_state == 4)
			return cmos_analog_gain_update(fsm);
		if (new_state == 5)
			return cmos_digital_gain_update(fsm);
		return 0;
	}
	if (new_state == 7)
		return cmos_inttime_update(fsm);
	if (new_state == 8)
		return cmos_antiflicker_update(fsm);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000279e0 origin=model_output original=cmos_fsm_process_state */
int32_t cmos_fsm_process_state(int32_t *fsm_ptr)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t state;
	int32_t next_state;

	for (;;) {
		state = fsm->state;
		switch (state) {
		case 2:
			next_state = 0;
			break;
		case 3:
		case 6:
			return 0;
		case 4:
			next_state = 5;
			break;
		case 5:
			cmos_update_exposure_history(fsm_ptr);
			next_state = 1;
			break;
		case 7:
			next_state = 8;
			break;
		case 8:
			next_state = 4;
			break;
		default:
			return 0;
		}

		cmos_fsm_switch_state(fsm_ptr, next_state);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027aa0 origin=model_output original=cmos_fsm_process_event */
int32_t cmos_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if ((uint32_t)(event - 2) >= 0xf)
		return 0;

	switch (event) {
	case 2:
		if (fsm->state != 1)
			return 0;
		cmos_fsm_switch_state(fsm_ptr, 8);
		cmos_fsm_process_state(fsm_ptr);
		return 1;
	case 3:
	case 4:
	case 6:
	case 7:
	case 9:
	case 0xa:
	case 0xb:
	case 0xc:
	case 0xd:
	case 0xe:
		return 0;
	case 5:
		if (fsm->state != 1)
			return 0;
		cmos_request_interrupt(fsm_ptr, 0x80);
		{
			int32_t *dev = *fsm_ptr;
			*(uint8_t *)((uintptr_t)dev + 0xea) += 1;
		}
		cmos_fsm_process_state(fsm_ptr);
		return 1;
	case 8:
		if (fsm->state != 1)
			return 0;
		cmos_fsm_switch_state(fsm_ptr, 7);
		cmos_fsm_process_state(fsm_ptr);
		return 1;
	case 0xf:
		if (fsm->state != 1)
			return 0;
		cmos_fsm_switch_state(fsm_ptr, 0);
		cmos_fsm_process_state(fsm_ptr);
		return 1;
	case 0x10:
		if (fsm->state != 0)
			return 0;
		cmos_fsm_switch_state(fsm_ptr, 7);
		cmos_fsm_process_state(fsm_ptr);
		return 1;
	default:
		return 0;
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027bc0 origin=model_output original=defect_pixel_fsm_clear */
int defect_pixel_fsm_clear(void) {
    return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027c4c origin=model_output original=defect_pixel_fsm_switch_state */
int defect_pixel_fsm_switch_state(int32_t *fsm, int32_t new_state)
{
	struct t20_fsm_hdr *hdr = t20_hdr(fsm);

	if (new_state == hdr->state)
		return 0;

	hdr->state = new_state;

	if (new_state == 0)
		return defect_pixel_initialize(fsm);

	if (new_state == 3)
		return defect_pixel_update(fsm);
	return 0;	/* stock jr ra with v0 unset (no defined value), as the unchanged-state path above (#1603) */
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027c8c origin=model_output original=defect_pixel_fsm_process_state */
void defect_pixel_fsm_process_state(int32_t *fsm)
{
	int32_t state = t20_hdr(fsm)->state;

	while (1) {
		if (state == 0) {
			state = 1;
		} else if (state != 3) {
			return;
		} else {
			state = 2;
		}
		defect_pixel_fsm_switch_state(fsm, state);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027cfc origin=model_output original=defect_pixel_fsm_process_event */
int32_t defect_pixel_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t state;

	if (event == 0xf) {
		state = fsm->state;
		if (state == 2) {
			((void **)fsm_ptr)[1] = (void *)1;
			defect_pixel_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event == 0x10) {
		state = fsm->state;
		if (state == 1) {
			((void **)fsm_ptr)[1] = (void *)2;
			defect_pixel_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event == 0xb) {
		state = fsm->state;
		if (state == 2) {
			defect_pixel_fsm_switch_state(fsm_ptr, 3);
			defect_pixel_fsm_process_state(fsm_ptr);
			return 1;
		}
	}
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027db0 origin=model_output original=AE_fsm_clear */
int32_t AE_fsm_clear(void *fsm_ptr)
{
	struct t20_fsm_ae *fsm = (struct t20_fsm_ae *)fsm_ptr;

	/* Exact OEM word/byte layout at 0x27db0. */
	memset(fsm->clear_10, 0, sizeof(fsm->clear_10));
	fsm->exposure_ratio = 0x40;
	fsm->field_2c = 0x40;
	fsm->roi = 0x4040c0c0;
	fsm->hist_request = 0;
	return 0x4040c0c0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027df0 origin=model_output original=AE_request_interrupt */
int32_t AE_request_interrupt(int32_t *fsm, int32_t mask)
{
	return t20_fsm_request_interrupt(fsm, mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027e74 origin=model_output original=AE_fsm_switch_state */
int32_t AE_fsm_switch_state(int32_t *fsm, int32_t new_state)
{
	int32_t old_state = fsm[1];

	if (new_state == old_state)
		return 5;

	((void **)fsm)[1] = new_state;

	/* OEM 0x27514: event 8 is raised when leaving the busy states 3..5
	 * for a state outside them ((u32)(s - 3) < 3), not for any two
	 * states below 3 */
	if ((uint32_t)(old_state - 3) < 3 && (uint32_t)(new_state - 3) >= 3)
		apical_isp_raise_event(*fsm, 8);

	if (new_state == 0)
		return ae_initialize(fsm);

	if (new_state == 2)
		return AE_request_interrupt(fsm, 8);

	if (new_state == 4)
		return ae_calculate_target(fsm);

	if (new_state == 5)
		return ae_calculate_exposure(fsm);

	return 5;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027f60 origin=model_output original=AE_fsm_process_state */
int32_t AE_fsm_process_state(int32_t *fsm)
{
    int32_t state = t20_hdr(fsm)->state;
    int32_t (*switch_fn)(int32_t *, int32_t) = AE_fsm_switch_state;

    while (1) {
        if (state == 4)
            state = 5;
        else if (state == 5)
            state = 2;
        else {
            if (state != 0)
                return 5;
            state = 1;
        }
        switch_fn(fsm, state);
    }
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027fdc origin=model_output original=AE_fsm_process_event */
int32_t AE_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t new_state;

	if (event == 0xf) {
		if (fsm->state != 2)
			return 0;
		new_state = 1;
	} else if (event == 0x10) {
		if (fsm->state != 1)
			return 0;
		new_state = 2;
	} else {
		if (event != 1)
			return 0;
		if (fsm->state != 2)
			return 0;
		new_state = 4;
	}

	AE_fsm_switch_state(fsm_ptr, new_state);
	AE_fsm_process_state(fsm_ptr);
	return 1;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028090 origin=fragment_seed original=AWB_fsm_clear */
int32_t AWB_fsm_clear(uintptr_t fsm_addr)
{
	struct t20_fsm_awb *awb = (struct t20_fsm_awb *)fsm_addr;
	const uint16_t *static_wb;

	/*
	 * Statistics start before AE has converged.  Reset the compact feedback
	 * owner here so a new stream always begins at the four gains supplied by
	 * CALIBRATION_STATIC_WB, never at a correction learned from a previous
	 * stream or the dark startup ramp.
	 */
	t20_simple_awb_red_q8 = 0x100;
	t20_simple_awb_blue_q8 = 0x100;
	t20_simple_awb_gain_00 = 0x100;
	t20_simple_awb_gain_01 = 0x100;
	t20_simple_awb_gain_10 = 0x100;
	t20_simple_awb_gain_11 = 0x100;
	t20_simple_awb_red_target_sum = 0;
	t20_simple_awb_blue_target_sum = 0;
	t20_simple_awb_color_temperature = 5000;
	t20_simple_awb_initialized = false;
	t20_simple_awb_manual_applied = false;
	t20_simple_awb_updates = 0;
	t20_awb_stable_ae_frames = 0;
	t20_awb_feedback_ready = false;
	t20_awb_last_population = 0;
	t20_awb_last_rg = 0;
	t20_awb_last_bg = 0;
	t20_awb_last_red_q8 = 0x100;
	t20_awb_last_blue_q8 = 0x100;
	t20_awb_last_gain_00 = 0x100;
	t20_awb_last_gain_01 = 0x100;
	t20_awb_last_gain_10 = 0x100;
	t20_awb_last_gain_11 = 0x100;
	t20_awb_last_color_temperature = 5000;

	/*
	 * Vendor defaults for the statistics/gain limits.  The generic
	 * 0x20/0x24 pair is consumed outside this firmware unit; the mesh
	 * point and sum fields are consumed by
	 * awb_calc_avg_weighted_gr_gb_mesh.  Keep the store order unchanged.
	 */
	awb->zone_count = 225;
	awb->field_20 = 50;
	awb->field_24 = 50;
	awb->rg_sum = 256;
	awb->bg_sum = 256;
	awb->auto_mode = 0;
	awb->rg_avg = 128;
	awb->bg_avg = 128;

	static_wb = (const uint16_t *)(uintptr_t)_GET_USHORT_PTR(T20_CAL_STATIC_WB);
	awb->static_gain[0] = static_wb[0];
	static_wb = (const uint16_t *)(uintptr_t)_GET_USHORT_PTR(T20_CAL_STATIC_WB);
	awb->static_gain[1] = static_wb[1];
	static_wb = (const uint16_t *)(uintptr_t)_GET_USHORT_PTR(T20_CAL_STATIC_WB);
	awb->static_gain[2] = static_wb[2];
	static_wb = (const uint16_t *)(uintptr_t)_GET_USHORT_PTR(T20_CAL_STATIC_WB);
	awb->static_gain[3] = static_wb[3];

	awb->color_temp = 5000;
	awb->reported_light_source = 3;
	awb->inv_cct_first = 10000;
	awb->color_temp_kelvin = 2100;
	awb->roi = 65535;
	awb->light_source_hold_frames = 15;
	awb->inv_rg_first = 256;
	awb->inv_bg_first = 256;
	awb->rg_pos_inv = 256;
	awb->bg_pos_inv = 256;
	awb->light_source_hold_counter = 0;
	awb->ccm_transition_steps = 35;

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028184 origin=model_output original=AWB_request_interrupt */
int32_t AWB_request_interrupt(int32_t *fsm, int32_t mask)
{
	return t20_fsm_request_interrupt(fsm, mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028208 origin=model_output original=AWB_fsm_switch_state */
int32_t AWB_fsm_switch_state(int32_t *fsm, int32_t new_state)
{
	int32_t cur_state = fsm[1];

	if (new_state == cur_state)
		return cur_state;

	((void **)fsm)[1] = new_state;
	if ((uint32_t)new_state < 12)
		t20_awb_switch[new_state]++;

	switch (new_state) {
	case 0:
		awb_init(fsm);
		return awb_coeffs_write();
	case 3:
		return awb_calc_avg_weighted_gr_gb(fsm);
	case 4:
		return awb_zones_calculate();
	case 5:
		awb_process_temp_and_shift();
		return 0;
	case 6:
		return awb_update();
	case 7:
		return awb_normalise(fsm);
	case 8:
		AWB_request_interrupt(fsm, 1);
		return apical_isp_raise_event(*fsm, 0);
	case 9:
		return awb_detect_light_source(fsm);
	case 0xa:
		return awb_process_light_source(fsm);
	case 0xb:
		return AWB_request_interrupt(fsm, 0x10);
	default:
		return 0xb;
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028350 origin=model_output original=AWB_fsm_process_state */
/*
 * libt20-firmware 3.12.0 awb_mesh_NBP_fsm.c.o 0x2c0: a jump table on the
 * state, followed until a state without a successor. Per frame the stats
 * event switches to 4 and this runs 4 zones -> 3 grey-world average -> 5
 * temperature/shift -> 9/10 light source -> 6 update -> 7 normalise (the
 * output gains) -> 8 (stop until the next event); from 0 (init) it moves
 * to 1. The recovered version did one step with a wrong successor table
 * (4 -> 10), so awb_normalise never ran from the per-frame chain.
 */
int32_t AWB_fsm_process_state(int32_t *fsm_ptr)
{
	static const int8_t next_state[11] = {
		1, -1, -1, 5, 3, 9, 7, 8, -1, 10, 6,
	};
	int32_t state = t20_hdr(fsm_ptr)->state;

	while ((uint32_t)state < 11u && next_state[state] >= 0) {
		state = next_state[state];
		AWB_fsm_switch_state(fsm_ptr, state);
	}
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002840c origin=model_output original=AWB_fsm_process_event */
int32_t AWB_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t result;

	if ((uint32_t)event < 20)
		t20_awb_ev[event]++;

	if (event == 0xb) {
		result = 0;
		if (fsm->state == 8) {
			event = 0xb;
			AWB_fsm_switch_state(fsm_ptr, event);
			AWB_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if ((unsigned int)event < 0xc) {
		if (event != 4)
			return 0;
		result = 0;
		if (fsm->state == 0xb) {
			AWB_fsm_switch_state(fsm_ptr, event);
			AWB_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event == 0xf) {
		result = 0;
		if ((unsigned int)(fsm->state - 2) < 0xa) {
			((void **)fsm_ptr)[1] = (void *)1;
			AWB_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else {
		result = 0;
		if (event == 0x10) {
			if (fsm->state != 1)
				return 0;
			event = 0xb;
			AWB_fsm_switch_state(fsm_ptr, event);
			AWB_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	}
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028720 origin=model_output original=iridix_fsm_clear */
uint32_t iridix_fsm_clear(void *fsm_ptr)
{
	struct t20_fsm_iridix *fsm = (struct t20_fsm_iridix *)fsm_ptr;
	uint8_t *ptr;
	uint32_t result;

	fsm->strength_q8 = 0x80;
	ptr = (uint8_t *)_GET_UCHAR_PTR(0x107);
	result = (uint32_t)(*ptr) << 7;
	fsm->strength_acc = result;
	fsm->field_18 = 0;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028768 origin=model_output original=iridix_request_interrupt */
int32_t iridix_request_interrupt(int32_t *fsm, int32_t mask)
{
	return t20_fsm_request_interrupt(fsm, mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000287ec origin=model_output original=iridix_fsm_switch_state */
void iridix_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t (*fn)(int32_t *);

	if (new_state == fsm->state)
		return;

	fsm->state = new_state;

	if (new_state == 0)
		fn = iridix_initialize;
	else if (new_state == 3)
		fn = iridix_update;
	else
		return;

	/* The OEM emits a true tail jump here.  A raw jr in C bypasses the
	 * compiler-generated stack epilogue, so call through the selected
	 * function pointer and let this wrapper return normally. */
	(void)fn(fsm_ptr);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002882c origin=model_output original=iridix_fsm_process_state */
void iridix_fsm_process_state(int32_t *fsm)
{
	int32_t state = t20_hdr(fsm)->state;

	for (;;) {
		if (state == 0)
			state = 1;
		else if (state != 3)
			return;
		else
			state = 2;

		iridix_fsm_switch_state(fsm, state);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002889c origin=model_output original=iridix_fsm_process_event */
int32_t iridix_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t state;
	int32_t ret = 0;

	if (event == 0x10) {
		state = fsm->state;
		if (state == 1) {
			((void **)fsm_ptr)[1] = (void *)2;
			iridix_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	}

	if (event == 0x13) {
		state = fsm->state;
		if (state == 2) {
			iridix_fsm_switch_state(fsm_ptr, 3);
			iridix_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	}

	if (event == 0xf) {
		state = fsm->state;
		if (state == 2) {
			((void **)fsm_ptr)[1] = (void *)1;
			iridix_fsm_process_state(fsm_ptr);
			return 1;
		}
	}

	return ret;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028950 origin=model_output original=noise_reduction_fsm_clear */
/* stock 0x27ff0 is an empty function */
int32_t noise_reduction_fsm_clear(void *fsm)
{
	(void)fsm;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000289dc origin=model_output original=noise_reduction_fsm_switch_state */
int32_t noise_reduction_fsm_switch_state(void *fsm_ptr, int32_t new_state)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if (new_state != fsm->state) {
		fsm->state = new_state;
		if (new_state != 1) {
			if (new_state == 2)
				return noise_reduction_hw_init();
			return 2;
		}
		return noise_reduction_initialize(fsm_ptr);
	}
	return 1;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028a1c origin=model_output original=noise_reduction_fsm_process_state */
int32_t noise_reduction_fsm_process_state(void *fsm_ptr)
{
    struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
    if (fsm->state != 2)
        return 2;
    return noise_reduction_fsm_switch_state(fsm_ptr, 0);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028a40 origin=model_output original=noise_reduction_fsm_process_event */
/*
 * libt20-firmware 3.12.0 noise_reduction_fsm.c.o 0xf0. The machine
 * translation had lost its conditional branches: every event but 15 ran
 * the frame-end update, event 16 never initialised the FSM and
 * switch_state was called without its state argument.
 */
int32_t noise_reduction_fsm_process_event(uintptr_t fsm_addr, uint32_t event)
{
	int32_t *fsm_ptr = (int32_t *)fsm_addr;
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if (event == 15) {
		/* sensor reconfiguration: back to idle */
		if (fsm->state != 1)
			return 0;
		fsm->state = 0;
	} else if (event == 16) {
		/* sensor running: initialise */
		if (fsm->state != 0)
			return 0;
		noise_reduction_fsm_switch_state(fsm_ptr, 1);
	} else if (event == 11) {
		/* frame end: update */
		if (fsm->state != 1)
			return 0;
		noise_reduction_update((struct tx_isp_t20_nr_state *)fsm_ptr);
		noise_reduction_fsm_switch_state(fsm_ptr, 1);
	} else {
		return 0;
	}
	noise_reduction_fsm_process_state(fsm_ptr);
	return 1;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028b00 origin=fragment_seed original=sharpening_fsm_clear */
T20_NO_STORE_MERGE int32_t sharpening_fsm_clear(struct t20_fsm_sharpening *fsm)
{
	/* Neutral strength (Q7 0x80 = unity) and its 0..255 API value. */
	fsm->strength_scale = 128;
	fsm->strength = (uint8_t)-128;
	fsm->field_4d = 10;
	fsm->field_4e = (uint8_t)-26;
	/* Histogram thresholds in percent and their default width/height divisor. */
	fsm->hist_thresh1 = 5;
	fsm->hist_thresh2 = 10;
	fsm->hist_thresh3 = 10;
	fsm->hist_thresh4 = 10;
	fsm->hist_width = 1;
	fsm->hist_height = 1;
	fsm->inv_slope = 256;
	fsm->mode = 0;
	fsm->field_60 = 0;
	fsm->offset = 0;
	fsm->gamma_log2 = 12;

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028be8 origin=model_output original=sharpening_fsm_switch_state */
int32_t sharpening_fsm_switch_state(int32_t *fsm, int32_t new_state)
{
	int32_t result = fsm[1];

	if (new_state == result)
		return result;

	((void **)fsm)[1] = new_state;

	if (result == 0)
		apical_isp_raise_event(*fsm, 0x12);

	result = 3;

	if (new_state == 0)
		return sharpening_initialize((struct t20_fsm_sharpening *)fsm);

	if (new_state == result)
		return sharpening_update(fsm);

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028c7c origin=model_output original=sharpening_fsm_process_state */
void sharpening_fsm_process_state(int32_t *fsm)
{
	volatile int32_t state = t20_hdr(fsm)->state;

	for (;;) {
		if (state == 0) {
			state = 1;
		} else {
			if ((unsigned)(state - 3) >= 2)
				return;
			state = 2;
		}
		sharpening_fsm_switch_state(fsm, state);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028ce8 origin=model_output original=sharpening_fsm_process_event */
int32_t sharpening_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t next_state;

	if (event == 15) {
		if (fsm->state != 2)
			return 0;
		next_state = 1;
	} else if (event < 16) {
		if (event != 11)
			return 0;
		if (fsm->state != 2)
			return 0;
		next_state = 3;
	} else if (event == 16) {
		if (fsm->state != 1)
			return 0;
		next_state = 2;
	} else {
		if (event != 20)
			return 0;
		if (fsm->state != 2)
			return 0;
		next_state = 4;
	}

	sharpening_fsm_switch_state(fsm_ptr, next_state);
	sharpening_fsm_process_state(fsm_ptr);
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

/* Aligned halfword / word access through a byte pointer (the pieces of the unaligned helpers below). */
static inline uint16_t t20_load_u16(const uint8_t *addr)
{
	return *(const uint16_t *)addr;
}

static inline void t20_store_u16(uint8_t *addr, uint16_t value)
{
	*(uint16_t *)addr = value;
}

static inline void t20_store_u32(uint8_t *addr, uint32_t value)
{
	*(uint32_t *)addr = value;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029700 origin=model_output original=mem_read_u16 */
uint32_t mem_read_u16(uintptr_t addr)
{
    if ((addr & 1) == 0)
        return *(uint16_t *)addr;
    return ((uint32_t)(*(uint8_t *)(addr + 1)) << 8) | (uint32_t)(*(uint8_t *)addr);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029728 origin=model_output original=mem_read_u32 */
/*
 * Read a little-endian 32-bit word from a possibly unaligned address.  The
 * T10/T20 core has no unaligned word load, so the vendor (T10 0x28648, T20
 * 0x28dc8) combines the largest aligned pieces: one word at offset 0, two
 * halfwords at offset 2, byte + halfword + byte at the odd offsets.
 */
uint32_t mem_read_u32(uint32_t *word)
{
	const uint8_t *addr = (const uint8_t *)word;
	unsigned int offset = (uintptr_t)word & 3;

	if (offset == 0)
		return *word;

	if (offset == 2)
		return t20_load_u16(addr) | (uint32_t)t20_load_u16(addr + 2) << 16;

	return addr[0] | (uint32_t)t20_load_u16(addr + 1) << 8 | (uint32_t)addr[3] << 24;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029788 origin=model_output original=mem_write_u16 */
void *mem_write_u16(uint8_t *addr, int16_t value)
{
	uint32_t val = (uint32_t)value & 0xffff;
	uint32_t result = (uint32_t)addr & 1;

	if (result == 0) {
		*(uint16_t *)addr = (uint16_t)val;
	} else {
		addr[0] = (uint8_t)val;	/* vendor 0x28e28 (T10 0x286a8): sb 0(a0), sb 1(a0) (openimp #1536) */
		addr[1] = (uint8_t)(val >> 8);
	}

	return (void *)result;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000297ac origin=fragment_seed original=mem_write_u32 */
/*
 * Store a little-endian 32-bit word at a possibly unaligned address, in the
 * same aligned pieces as mem_read_u32 (vendor T10 0x286cc, T20 0x28e4c;
 * openimp #631).  The return value is a leftover register of the vendor
 * code that no caller reads: value >> 8, or the offset on the offset 2 path.
 */
void *mem_write_u32(uintptr_t dest, uint32_t value)
{
	uint8_t *addr = (uint8_t *)dest;
	unsigned int offset = dest & 3;

	if (offset == 0) {
		t20_store_u32(addr, value);
	} else if (offset == 2) {
		t20_store_u16(addr, value);
		t20_store_u16(addr + 2, value >> 16);
		return (void *)(uintptr_t)offset;
	} else {
		addr[0] = value;
		t20_store_u16(addr + 1, value >> 8);
		addr[3] = value >> 24;
	}

	return (void *)(uintptr_t)(value >> 8);
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000297fc origin=model_output original=apical_sbus_read_u8 */
uint32_t apical_sbus_read_u8(int32_t *bus, uint32_t addr)
{
	int32_t flags = *bus;
	uint32_t (*read_fn)(int32_t *, uint32_t, uint32_t);

	if (!(flags & 1))
		return 0xff;

	read_fn = (uint32_t (*)(int32_t *, uint32_t, uint32_t))bus[4];

	if (!(flags & 0x20)) {
		if ((flags & 0x410) == 0x410)
			addr = apical_byte_swap16(addr);
	} else if (!(flags & 0x400)) {
		if (flags & 0x200)
			addr = (addr << 0x10) | (addr >> 0x10);
	} else {
		uint32_t lo = addr & 0xffff;
		uint32_t hi = addr >> 0x10;
		uint32_t lo_sw = apical_byte_swap16(lo);
		uint32_t hi_sw = apical_byte_swap16(hi);

		if (!(flags & 0x800))
			addr = (hi_sw << 0x10) | lo_sw;
		else
			addr = hi_sw | (lo_sw << 0x10);
	}

	return ((uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t))read_fn)((uintptr_t)(bus), (uintptr_t)(addr), (uintptr_t)(1)) & 0xff;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000298c0 origin=model_output original=apical_sbus_read_u16 */
uint32_t apical_sbus_read_u16(uint32_t *dev, uint32_t addr)
{
    uint32_t flags = *dev;
    uint32_t val;

    if (!(flags & 2)) {
        if (!(flags & 0xc0)) {
            uint32_t lo = apical_sbus_read_u8(dev, addr);
            uint32_t hi = apical_sbus_read_u8(dev, addr + 1);
            if (!(*dev & 0x100))
                hi <<= 8;
            else
                lo <<= 8;
            return (hi | lo) & 0xffff;
        }
        return 0xffff;
    }

    if (!(flags & 0x20)) {
        if ((flags & 0x410) == 0x410) {
            uint32_t t = addr & 0xffff;
            val = ((t << 8) | (t >> 8)) & 0xffff;
        } else {
            val = addr;
        }
    } else if (!(flags & 0x400)) {
        if (flags & 0x200)
            val = (addr >> 16) | (addr << 16);
        else
            val = addr;
    } else {
        uint32_t lo = addr & 0xffff;
        uint32_t hi = addr >> 16;
        uint32_t lo_sw = ((lo << 8) | (lo >> 8)) & 0xffff;
        uint32_t hi_sw = ((hi << 8) | (hi >> 8)) & 0xffff;
        if (flags & 0x800)
            lo_sw <<= 16;
        else
            hi_sw <<= 16;
        val = hi_sw | lo_sw;
    }

    uint32_t result = ((uint32_t (*)(uint32_t *, uint32_t, uint32_t))
                       (dev[4]))(dev, val, 2);

    /* vendor 0x291d0: andi 0xffff before the optional byte swap */
    result &= 0xffff;
    if (*dev & 0x100)
        return ((result << 8) | (result >> 8)) & 0xffff;

    return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029a20 origin=model_output original=apical_sbus_read_u32 */
uint32_t apical_sbus_read_u32(int32_t *base, uint32_t offset)
{
	int32_t flags = *base;
	uint32_t *reg = offset;
	uint32_t result;

	if (offset == 0x2108)
		t20fw_trace("T20FW sbus_read32 bus=%p flags=0x%x read=%p\n",
		       base, flags, (void *)base[4]);

	if ((flags & 4) == 0) {
		uint32_t lo;
		uint32_t hi;
		uint32_t hi_off;

		if ((flags & 0x80) == 0) {
			lo = apical_sbus_read_u16(base, offset);
			hi_off = 1;
			if ((*base & 0x40) == 0)
				hi_off = 2;
			hi = apical_sbus_read_u16(base, hi_off + (uintptr_t)reg);
			if ((*base & 0x200) == 0)
				hi <<= 16;
			else
				lo <<= 16;
			return hi | lo;
		}
		result = 0xffffffff;
	} else {
		uint32_t bus_tmp;

		if ((flags & 0x20) == 0) {
			bus_tmp = (uint32_t)base;
			if ((flags & 0x410) == 0x410) {
				uint32_t t = (uintptr_t)reg & 0xffff;
				reg = ((t << 8) | (t >> 8)) & 0xffff;
				bus_tmp = (uint32_t)base;
			}
		} else if ((flags & 0x400) == 0) {
			bus_tmp = (uint32_t)base;
			if ((flags & 0x200) != 0)
				reg = ((uintptr_t)reg >> 16) | ((uintptr_t)reg << 16);
		} else {
			uint32_t addr_lo = (uintptr_t)reg & 0xffff;
			uint32_t addr_hi = (uintptr_t)reg >> 16;
			uint32_t swap_lo = ((addr_lo << 8) | (addr_lo >> 8)) & 0xffff;
			uint32_t swap_hi = ((addr_hi << 8) | (addr_hi >> 8)) & 0xffff;

			if ((flags & 0x800) == 0)
				swap_hi <<= 16;
			else
				swap_lo <<= 16;

			reg = swap_hi | swap_lo;
			bus_tmp = (uint32_t)base;
		}

		result = ((uint32_t (*)(int32_t *, uint32_t, uint32_t))(*(int32_t *)(base + 4)))(base, reg, 4);
		flags = *base;

		if ((flags & 0x100) != 0) {
			uint32_t res_lo = result & 0xffff;
			uint32_t res_hi = result >> 16;
			uint32_t res_swap_lo = ((res_lo << 8) | (res_lo >> 8)) & 0xffff;
			uint32_t res_swap_hi = ((res_hi << 8) | (res_hi >> 8)) & 0xffff;

			if ((flags & 0x200) == 0)
				res_swap_hi <<= 16;
			else
				res_swap_lo <<= 16;

			return res_swap_hi | res_swap_lo;
		}

		if ((flags & 0x200) != 0)
			return (result << 16) | (result >> 16);

		return result;
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029e74 origin=model_output original=apical_sbus_write_u8 */
int32_t apical_sbus_write_u8(int32_t *bus, int32_t addr, char value)
{
	/* Vendor 0x296a4: every enabled path tail-calls the bus write
	 * callback (bus + 0x14) with (bus, mapped address, sample, 1). */
	uint32_t flags = (uint32_t)*bus;
	int32_t write_fn = bus[5];
	uint32_t mapped;

	if (!(flags & 1))
		return (int32_t)flags;

	mapped = apical_sbus_map_addr(flags, (uint32_t)addr);
	if (mapped == 0x2108 || write_fn == 0)
		t20fw_trace("T20FW sbus_write8 bus=%p addr=0x%x val=0x%x fn=%p\n",
		       bus, mapped, (uint32_t)(uint8_t)value, (void *)write_fn);

	return ((sbus_write_fn)write_fn)(bus, mapped, (uint32_t)(uint8_t)value, 1);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029f28 origin=model_output original=apical_sbus_write_u16 */
int32_t apical_sbus_write_u16(int32_t *bus, uint32_t addr_in, int16_t value)
{
	/* Vendor 0x29758. */
	uint32_t flags = (uint32_t)*bus;
	uint32_t val = (uint32_t)(uint16_t)value;

	if (addr_in == 0x2108 || bus[5] == 0)
		t20fw_trace("T20FW sbus_write16 bus=%p addr=0x%x val=0x%x fn=%p\n",
		       bus, addr_in, val, (void *)bus[5]);

	if (!(flags & 0x2)) {
		uint32_t first = val & 0xff;
		uint32_t second = (val >> 8) & 0xff;

		if (flags & 0xc0)
			return (int32_t)flags;
		if (flags & 0x100) {
			first = (val >> 8) & 0xff;
			second = val & 0xff;
		}
		apical_sbus_write_u8(bus, (int32_t)addr_in, (char)first);
		return apical_sbus_write_u8(bus, (int32_t)(addr_in + 1), (char)second);
	}

	if (flags & 0x100)
		val = apical_byte_swap16(val);

	return ((sbus_write_fn)bus[5])(bus, apical_sbus_map_addr(flags, addr_in), val, 2);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002a0b0 origin=model_output original=apical_sbus_write_u32 */
int32_t apical_sbus_write_u32(struct apical_sbus_dev *dev, uint32_t reg, uint32_t val)
{
	/* Vendor 0x298e0. */
	uint32_t flags = dev->flags;

	if (reg == 0x2108 || dev->write_fn == 0)
		t20fw_trace("T20FW sbus_write32 bus=%p reg=0x%x val=0x%x fn=%p\n",
		       dev, reg, val, (void *)dev->write_fn);

	if ((flags & 0x4) == 0) {
		uint32_t first = val & 0xffff;
		uint32_t second = val >> 16;
		uint32_t off;

		if (flags & 0x80)
			return (int32_t)flags;
		if (flags & 0x200) {
			first = val >> 16;
			second = val & 0xffff;
		}
		apical_sbus_write_u16((int32_t *)dev, reg, (int16_t)first);
		off = (dev->flags & 0x40) ? 1 : 2;
		return apical_sbus_write_u16((int32_t *)dev, reg + off, (int16_t)second);
	}

	if (flags & 0x100) {
		uint32_t lo_sw = apical_byte_swap16(val);
		uint32_t hi_sw = apical_byte_swap16(val >> 16);

		if (flags & 0x200)
			val = (lo_sw << 16) | hi_sw;
		else
			val = (hi_sw << 16) | lo_sw;
	} else if (flags & 0x200) {
		val = (val << 16) | (val >> 16);
	}

	return ((uint32_t (*)(struct apical_sbus_dev *, uint32_t, uint32_t, uint32_t))dev->write_fn)(
		dev, apical_sbus_map_addr(flags, reg), val, 4);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002a28c origin=model_output original=apical_sbus_write_data_u8 */
int32_t apical_sbus_write_data_u8(int32_t *dev, int32_t addr, void *buf, int32_t count)
{
	/* The OEM index is a pointer-typed counter (int32_t *). */
	int32_t *i = 0;
	int32_t result;

	while (i < count) {
		apical_sbus_write_u8(dev, (uintptr_t)i + addr, *(uint8_t *)((char *)buf + (uintptr_t)i));
		i++;
	}
	result = (i < count) ? 1 : 0;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002a310 origin=model_output original=apical_sbus_write_data_u16 */
int32_t apical_sbus_write_data_u16(int32_t *dev, uint32_t addr, void *data, int32_t count)
{
	int32_t flags = *dev;
	uint32_t step = (flags & 0x40) ? 1 : 2;
	uint32_t cur_addr = addr;
	int32_t *i = 0;
	int32_t result;
	uint16_t val;

	if ((int32_t)(uintptr_t)data & 1) {
		while (i < count) {
			result = 1;
			val = *(uint16_t *)((char *)data + ((uintptr_t)i << 1));
			apical_sbus_write_u16(dev, cur_addr, val);
			cur_addr += step;
			i++;
		}
	} else {
		while (i < count) {
			result = (uintptr_t)i << 1;
			val = *(uint16_t *)((char *)data + ((uintptr_t)i << 1));
			apical_sbus_write_u16(dev, cur_addr, val);
			cur_addr += step;
			i++;
		}
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002a410 origin=model_output original=apical_sbus_write_data_u32 */
int32_t apical_sbus_write_data_u32(uint32_t *dev, uint32_t reg, void *buf, int32_t count)
{
	uint32_t flags = *dev;
	uint32_t step;
	int32_t i;
	uint32_t result;

	if ((flags & 0x80) == 0) {
		step = 2;
		if ((flags & 0x40) == 0)
			step = 4;
	} else {
		step = 1;
	}

	i = 0;

	if (((uintptr_t)buf & 3) != 0) {
		while (i < count) {
			uint32_t val = mem_read_u32((uint32_t *)((char *)buf + ((uintptr_t)i << 2)));
			apical_sbus_write_u32(dev, reg, val);
			reg += step;
			i++;
		}
		result = (i < count) ? 1 : 0;
	} else {
		while (i < count) {
			uint32_t val = *(uint32_t *)((char *)buf + ((uintptr_t)i << 2));
			apical_sbus_write_u32(dev, reg, val);
			reg += step;
			i++;
		}
		result = (uint32_t)i << 2;
	}

	return (int32_t)result;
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b024 origin=model_output original=sensor_update_black */
int32_t sensor_update_black(int32_t *fsm)
{
	struct t20_isp_ctx *dev = (struct t20_isp_ctx *)(uintptr_t)*fsm;
	uint8_t idx = dev->general.wdr_mode;
	int32_t val = dev->cmos.sensor_again_log2;
	int32_t hdr1 = _GET_HDR_TABLE_INDEX(0x74, idx);
	int32_t hdr2 = _GET_HDR_TABLE_INDEX(0x79, idx);
	int32_t hdr3 = _GET_HDR_TABLE_INDEX(0x83, idx);
	int32_t hdr4 = _GET_HDR_TABLE_INDEX(0x7e, idx);
	int16_t mod = (int16_t)(val >> 0xb);
	uint32_t m;

	m = calc_modulation_u16(mod, _GET_MOD_ENTRY16_PTR(hdr1), _GET_ROWS(hdr1));
	APICAL_WRITE_32(0x310, (m & 0xfff) | (APICAL_READ_32(0x310) & 0xfffff000));

	m = calc_modulation_u16(mod, _GET_MOD_ENTRY16_PTR(hdr3), _GET_ROWS(hdr3));
	APICAL_WRITE_32(0x314, (m & 0xfff) | (APICAL_READ_32(0x314) & 0xfffff000));

	m = calc_modulation_u16(mod, _GET_MOD_ENTRY16_PTR(hdr4), _GET_ROWS(hdr4));
	APICAL_WRITE_32(0x318, (m & 0xfff) | (APICAL_READ_32(0x318) & 0xfffff000));

	m = calc_modulation_u16(mod, _GET_MOD_ENTRY16_PTR(hdr2), _GET_ROWS(hdr2));
	APICAL_WRITE_32(0x31c, (m & 0xfff) | (APICAL_READ_32(0x31c) & 0xfffff000));

	m = calc_modulation_u16(mod, _GET_MOD_ENTRY16_PTR(hdr3), _GET_ROWS(hdr3));
	return APICAL_WRITE_32(0x1a4, ((uint32_t)(int16_t)(m << 4) & 0xffff) | (APICAL_READ_32(0x1a4) & 0xffff0000));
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b3e0 origin=model_output original=ae_initialize */
int32_t ae_initialize(int32_t *fsm)
{
    uint32_t i = 0x1e00;
    uint32_t row_end;
    uint32_t word_addr;
    uint32_t shift;
    uint32_t mask;
    uint32_t val;
    uint32_t new_val;

    do {
        row_end = i + 0xf;
        word_addr = i & 0xfffffffc;
        do {
            shift = (i & 3) << 3;
            i++;
            val = APICAL_READ_32(word_addr);
            mask = ~(0xff << (shift & 0x1f));
            new_val = (val & mask) | (0xf << (shift & 0x1f));
            APICAL_WRITE_32(word_addr, new_val);
            word_addr = i & 0xfffffffc;
        } while (i != row_end);
    } while (i != 0x1ee1);

    fsm[3] = 8;
    return AE_request_interrupt(fsm, 8);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b4c8 origin=fragment_seed original=ae_read_full_histogram_data */
uint32_t ae_read_full_histogram_data(uintptr_t ae_addr)
{
	/* OEM 0x2b4c8.  The OEM function is void; the value it leaves in v0
	 * (the dump request flag, or the address of the size variable after a
	 * dump) is returned unchanged because the AE trace prints it. */
	struct t20_fsm_ae *ae = (struct t20_fsm_ae *)ae_addr;
	uint32_t *api_buffer = (uint32_t *)(uintptr_t)get_apical_api_buffer();
	uint32_t total = 0;
	uint32_t result;
	uint32_t bin;

	/* statistics memory at 0x10000: 12-bit mantissa, 4-bit exponent */
	for (bin = 0; bin != 256; bin++) {
		uint32_t word = APICAL_READ_32((bin << 2) + 0x10000);
		uint32_t exponent = (word >> 12) & 15;
		uint32_t count = word & 4095;

		if (exponent != 0)
			count = (count | 4096) << (exponent - 1);
		ae->hist[bin] = count;
		total += count;
	}

	result = ae->hist_request;
	ae->hist_total = total;
	if (result != 0) {
		/* histogram_lum() asked for a copy in the API buffer */
		ae->hist_request = 0;
		for (bin = 0; bin != 256; bin++)
			api_buffer[bin] = ae->hist[bin];
		apical_api_buffer_data_size = sizeof(ae->hist);
		result = (uintptr_t)&apical_api_buffer_data_size;
	}
	return result;
}

static u32 t20_ae_metered_mean(int32_t *ae, u32 highlight_tail)
{
	u64 weighted = 0;
	u32 population = 0;
	u32 tail_start;
	u32 i;

	highlight_tail = min_t(u32, highlight_tail, 256);
	tail_start = 256 - highlight_tail;
	for (i = 0; i < 256; i++) {
		u32 count = *(u32 *)((u8 *)ae + 0x30 + i * sizeof(u32));
		u32 weight = 1;

		/* Match the OEM half-step bin centres and IQ-selected highlight tail. */
		if (i >= tail_start) {
			weight = (i + highlight_tail - 254) >> 1;
			if (!weight)
				weight = 1;
		}
		population += count;
		weighted += (u64)count * (2 * i + 1) * weight;
	}
	if (!population)
		return 0;
	return (u32)div64_u64(weighted, (u64)population * 2);
}

static u8 t20_ae_exposure_correction(u8 wdr_mode, u32 exposure_q6)
{
	int correction_index = _GET_HDR_TABLE_INDEX(
		T20_CAL_AE_CORRECTION_START, wdr_mode);
	u32 correction_len = _GET_LEN(correction_index);
	u32 exposure_len = _GET_LEN(T20_CAL_AE_EXPOSURE_CORRECTION);
	const u8 *correction;
	const u32 *exposure;
	u32 i;

	if (_GET_WIDTH(correction_index) != sizeof(*correction) ||
	    _GET_WIDTH(T20_CAL_AE_EXPOSURE_CORRECTION) != sizeof(*exposure) ||
	    !correction_len || correction_len != exposure_len)
		return 0x80;
	correction = (void *)(uintptr_t)_GET_UCHAR_PTR(correction_index);
	exposure = (void *)(uintptr_t)_GET_UINT_PTR(
		T20_CAL_AE_EXPOSURE_CORRECTION);
	if (!correction || !exposure)
		return 0x80;
	if (exposure_q6 <= exposure[0])
		return correction[0];
	for (i = 1; i < exposure_len; i++) {
		u32 low = exposure[i - 1];
		u32 high = exposure[i];
		s32 value = correction[i - 1];

		if (exposure_q6 >= high)
			continue;
		if (high != low) {
			s32 span = high - low;
			s32 position = exposure_q6 - low;
			s32 slope = (s32)correction[i] - value;

			/* Keep a falling IQ curve in signed arithmetic. */
			value += slope * position / span;
		}
		return clamp_t(s32, value, 0, 0xff);
	}
	return correction[exposure_len - 1];
}

/*
 * #267: optional guard against a one-LSB flip of the AE correction curve
 * (t20_ae_curve_hysteresis(), tx_isp_t20_ae_max.h).  Not OEM behaviour:
 * BEYOND VENDOR, default on by user decision 2026-11-11 (docs/BEYOND_VENDOR.md);
 * t20_ae_flip_guard=0 restores the vendor behaviour.
 */
static bool t20_ae_flip_guard = true;
module_param(t20_ae_flip_guard, bool, 0644);
MODULE_PARM_DESC(t20_ae_flip_guard,
	"hold a one-step AE correction-curve change until the exposure moved 1/16 stop (beyond vendor, default on; 0 = vendor)");
static struct t20_ae_curve_hold t20_ae_curve_held;

static u32 t20_ae_corrected_target(u32 target, s32 exposure_log2,
				   u8 wdr_mode, u8 *curve_value)
{
	u32 exposure_q6 = math_exp2(exposure_log2, 16, 6);
	u8 curve = t20_ae_exposure_correction(wdr_mode, exposure_q6);
	s32 target_log2;

	if (t20_ae_flip_guard)
		curve = t20_ae_curve_hysteresis(&t20_ae_curve_held, curve,
						exposure_log2);
	else
		t20_ae_curve_held.valid = 0;
	if (curve_value)
		*curve_value = curve;
	/* Both signed offsets are IQ/system-table values in 1/32-stop units. */
	target_log2 = log2_fixed_to_fixed(target, 0, 16) +
		(((s32)stab.global_ae_compensation - 0x80) << 11) +
		(((s32)curve - 0x80) << 11);
	return max_t(u32, 1, math_exp2(target_log2, 16, 0));
}

/*
 * Compact AE/NR/Iridix controller state.  It must follow the firmware context:
 * apical_init() rebuilds that context (and the ISP register defaults) on every
 * core init, i.e. on every streamer start, while these values used to survive
 * until the module was unloaded.  A restart then resumed the previous stream's
 * exposure, cooldown and "already initialised" flags against a reset context.
 */
static unsigned int ae_irq_trace_count;
static int32_t simple_exposure_log2 = -1;
static uint8_t simple_cooldown;
static unsigned int simple_updates;
static bool simple_nr_initialized;
static bool simple_iridix_initialized;
static unsigned int simple_trace_count;
static unsigned int iq_trace_count;

/*
 * openimp #284 L5: a day/night IQ swap loads a new correction curve; the
 * held value of the old curve must not survive it (the hold would keep the
 * old one-LSB value until the exposure moves 1/16 stop, at night with the
 * exposure at its cap possibly for good).  Called after the swap.
 */
void tx_isp_t20_ae_curve_hold_reset(void)
{
	t20_ae_curve_held.valid = 0;
}

#include "../common/tx_isp_ae_start.h"
static bool t20_ae_new_session;	/* openimp #2533 */
static struct tx_isp_ae_start t20_ae_start;	/* #2591 */

static void t20_compact_ae_reset(void)
{
	t20_ae_new_session = true;
	t20_ae_start.armed = 0;
	ae_irq_trace_count = 0;
	simple_exposure_log2 = -1;
	t20_ae_curve_held.valid = 0;
	simple_cooldown = 0;
	simple_updates = 0;
	simple_nr_initialized = false;
	simple_iridix_initialized = false;
	simple_trace_count = 0;
	iq_trace_count = 0;
	t20_ae_last_mean = 0;
	t20_ae_last_target = 0;
	t20_ae_last_raw_target = 0;
	t20_ae_last_curve = 0;
	t20_ae_last_population = 0;
	t20_ae_last_exposure_log2 = 0;
	t20_ae_last_isp_dgain_log2 = 0;
	t20_ccm_awb_updates = 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b5bc origin=model_output original=AE_fsm_process_interrupt */
int32_t AE_fsm_process_interrupt(int32_t *fsm_ptr, char irq)
{
	struct t20_fsm_ae *ae = (struct t20_fsm_ae *)fsm_ptr;
	int trace_ae = t20_trace_events && ae_irq_trace_count++ < 12;
	uint32_t result;

	if ((irq & 0xff) != 3)
		return 3;

	if (trace_ae)
		printk(KERN_INFO "T20AE irq before ae=%p isp=%p total=%u state=%d status=%08x pending=%08x\n",
		       ae, ae->hdr.isp, ae->hist_total, ae->hdr.state,
		       ae->hdr.pending_irq, ae->word_0c);
	result = ae_read_full_histogram_data((uintptr_t)ae);
	if (trace_ae)
		printk(KERN_INFO "T20AE histogram result=%08x total=%u first=%u last=%u\n",
		       result, ae->hist_total, ae->hist[0], ae->hist[255]);
	if (t20_simple_ae) {
		struct t20_isp_ctx *isp = ae->hdr.isp;
		uint32_t total = ae->hist_total;
		uint32_t integration = 0;
		uint32_t again_code = 0;
		int32_t again_log2 = 0;
		int32_t isp_dgain_log2 = 0;
		uint32_t mean = 0;
		uint32_t target = 0;
		uint32_t raw_target = 0;
		uint32_t highlight_tail = 0;
		uint32_t pi_coefficient = 0;
		uint32_t gain_accuracy = 0;
		int32_t correction;
		u8 curve_value = 0x80;
		int32_t error = 0;
		int target_table;
		bool tuning_feedback = false;

		/*
		 * The controller owns policy, not tuning.  Select the active linear/WDR
		 * AE-balanced bank and consume its PI coefficient, target, highlight-tail
		 * weighting, and gain accuracy.  If the IQ payload is absent or malformed,
		 * leave the seeded sensor exposure unchanged.
		 */
		target_table = _GET_HDR_TABLE_INDEX(T20_CAL_AE_BALANCED_START,
			isp->general.wdr_mode);
		if (_GET_WIDTH(target_table) == sizeof(u32) &&
		    _GET_ROWS(target_table) * _GET_COLS(target_table) >= 7) {
			const u32 *balanced = (void *)(uintptr_t)
				_GET_UINT_PTR(target_table);

			if (balanced) {
				pi_coefficient = balanced[0];
				raw_target = clamp_t(u32, balanced[1], 1, 255);
				highlight_tail = balanced[2];
				gain_accuracy = balanced[6];
				mean = t20_ae_metered_mean(fsm_ptr, highlight_tail);
			}
		}

		/* Seed from the active sensor attribute before applying feedback. */
		result = tx_isp_t20_simple_ae_apply(&simple_exposure_log2,
			&integration, &again_log2, &again_code, &isp_dgain_log2,
			exposure_partitions_balanced,
			ARRAY_SIZE(exposure_partition_int_priority) / 2);
		if (result == 0 && raw_target && pi_coefficient && gain_accuracy)
			target = t20_ae_corrected_target(raw_target,
				simple_exposure_log2, isp->general.wdr_mode, &curve_value);
		/*
		 * #252: the error is log2(target) - log2(mean) in Q16 like the
		 * OEM ae_calculate_target() (ae_balanced_func.c.o 0x37c-0x820),
		 * integrated with K = AE_PI_COEFF like ae_calculate_exposure()
		 * (0x928-0x9e8, (err + acc) / K per frame); the step per
		 * update, the 1-stop clamp and the deadband are in
		 * t20_ae_log2_correction() (tx_isp_t20_ae_max.h).  A black
		 * frame (mean 0) meters as 1.
		 */
		if (result == 0 && target)
			error = (int32_t)log2_fixed_to_fixed(target, 0, 16) -
				(int32_t)log2_fixed_to_fixed(max_t(u32, mean, 1),
					0, 16);
		if (result == 0 && target && simple_cooldown == 0) {
			correction = t20_ae_log2_correction(error,
				pi_coefficient);
			simple_exposure_log2 += correction;
			result = tx_isp_t20_simple_ae_apply(
				&simple_exposure_log2, &integration,
				&again_log2, &again_code, &isp_dgain_log2,
				exposure_partitions_balanced,
				ARRAY_SIZE(exposure_partition_int_priority) / 2);
			tuning_feedback = result == 0;
			simple_cooldown = 2;
			simple_updates++;
		} else if (simple_cooldown) {
			simple_cooldown--;
		}

		if (result == 0) {
			/* re-read like the OEM: the calls above may change it */
			struct t20_isp_ctx *ctx = ae->hdr.isp;
			struct tx_isp_t20_nr_state *nr =
				t20_fsm_sibling(ae, ae, noise_reduction);
			struct t20_fsm_sharpening *sharpening = &ctx->sharpening;

			/* openimp #285: like the OEM cmos_update_exposure_
			 * history(), a manual time (stab.global_manual_integration_time) / analog gain
			 * (stab.global_manual_sensor_analog_gain) keeps the value the user set in stab.global_integration_time /
			 * stab.global_sensor_analog_gain. */
			if (!stab.global_manual_integration_time)
				stab.global_integration_time = (uint16_t)integration;
			if (!stab.global_manual_sensor_analog_gain)
				stab.global_sensor_analog_gain = (uint8_t)clamp_t(int32_t,
					again_log2 >> 11, 0, 255);
			ctx->sensor.black_again_reg = again_code;
			ctx->sensor.black_again_log2 = again_log2 >> 12;
			isp->cmos.exposure_log2 = simple_exposure_log2;

			/*
			 * Publish the compact AE result through the same owner ABI used
			 * by the OEM tuning FSM.  The NR update consumes only active IQ
			 * tables; it has no sensor-name or device-specific branches.
			 */
			isp->cmos.sensor_again_log2 = again_log2;
			isp->cmos.sensor_dgain_log2 = 0;
			/*
			 * #246: publish and apply the ISP digital gain like the
			 * OEM cmos_digital_gain_update() + cmos_update_exposure_
			 * history(): the owner view feeds the NR/sharpen/LSC/
			 * saturation gain modulation, stab.global_isp_digital_gain is what isp-m0 and
			 * GetTotalGain report (OEM only when not manual, stab.global_manual_isp_digital_gain),
			 * and the cmos frame-start interrupt writes register 0x1a0
			 * (4.8) from the frame_update.isp_dgain slot of the sensor callback
			 * tuple (OEM cmos_func.c.o 0xcb8-0xd14; the interrupt-7
			 * copy into that tuple is skipped in compact mode).
			 */
			isp->cmos.isp_dgain_log2 = isp_dgain_log2;
			ctx->cmos.frame_update.isp_dgain = isp_dgain_log2;
			if (!stab.global_manual_isp_digital_gain)
				stab.global_isp_digital_gain = (uint8_t)clamp_t(int32_t,
					isp_dgain_log2 >> 11, 0, 255);
			if (isp->general.wdr_mode == 0 && !isp->cmos.exposure_ratio)
				isp->cmos.exposure_ratio = T20_EXPOSURE_RATIO_Q6_ONE;
			if (t20_simple_nr) {
				int nr_result = 0;

				nr->isp = (void *)isp;
				if (!simple_nr_initialized) {
					nr_result = noise_reduction_initialize(nr);
					if (!nr_result)
						simple_nr_initialized = true;
				}
				if (simple_nr_initialized)
					nr_result = noise_reduction_update(nr);
				if (nr_result && t20_trace_events)
					printk(KERN_WARNING
					       "T20NR update failed rc=%d\n",
					       nr_result);
			}
			/*
			 * The OEM firmware runs sharpening_update() from the
			 * sharpening FSM on every frame-end event 11, which is what
			 * applies the strength stored by SHARPENING_STRENGTH_ID
			 * (V4L2_CID_SHARPNESS) together with the gain modulation.
			 * With the firmware thread parked (default simple AWB) that
			 * event is never consumed, so the sharpness control had no
			 * effect; run the same update from here instead.
			 */
			if (t20_simple_sharpen || tx_isp_t20_fw_parked())
				sharpening_update((int32_t *)sharpening);

			/*
			 * The quarantined event worker no longer fans AE gain changes out to
			 * the tuning FSMs.  Run bounded lens-shading modulation directly and
			 * update the Iridix target from the fresh AE histogram.  The OEM
			 * frame-start IRQ owns its temporal average and hardware commit.
			 */
			{
				struct t20_fsm_color_matrix *color = &ctx->color_matrix;
				struct t20_fsm_iridix *iridix = &ctx->iridix;
				int iridix_result;

				if (tx_isp_t20_fw_parked() && !t20_ccm_awb_updates) {
					/* OEM: color_matrix_update() per event 11;
					 * includes mesh_shading_modulate_strength() */
					color_matrix_update((int32_t *)color);
					t20_ccm_frame_updates++;
				} else if (tuning_feedback) {
					mesh_shading_modulate_strength((int32_t *)color);
				}
				t20_ccm_awb_updates = 0;
				if (!simple_iridix_initialized) {
					iridix_initialize((int32_t *)iridix);
					simple_iridix_initialized = true;
				}
				/* Fresh AE histograms own the target; frame-start owns its EMA. */
				iridix_result = iridix_update((int32_t *)iridix);
				if (t20_trace_events && tuning_feedback &&
				    iq_trace_count++ < 16)
					printk(KERN_INFO
					       "T20IQ gain=%u exposure=%d lsc=%u iridix=%u target=%u state=%d event=%d\n",
					       (isp->cmos.sensor_again_log2 +
						isp->cmos.sensor_dgain_log2 +
						isp->cmos.isp_dgain_log2) >> 8,
					       isp->cmos.exposure_log2,
					       APICAL_READ_32(0x39c) & 0xffff,
					       APICAL_READ_32(0x3c4) & 0xff,
					       iridix->strength_q8 >> 8,
					       iridix->hdr.state, iridix_result);
			}
		}
		if (t20_trace_events && simple_trace_count++ < 32)
			printk(KERN_INFO
			       "T20AE simple mean=%u target=%u raw=%u curve=%u contrast=%u tail=%u total=%u exposure=%d int=%u again=%d code=0x%x cooldown=%u rc=%d\n",
			       mean, target, raw_target, curve_value, stab.global_ae_compensation,
			       highlight_tail, total, simple_exposure_log2, integration,
			       again_log2, again_code, simple_cooldown, result);
		t20_ae_last_mean = mean;
		t20_ae_last_target = target;
		t20_ae_last_raw_target = raw_target;
		t20_ae_last_curve = curve_value;
		t20_ae_last_population = total;
		t20_ae_last_exposure_log2 = simple_exposure_log2;
		t20_ae_last_isp_dgain_log2 = isp_dgain_log2;
		if (!t20_awb_feedback_ready) {
			/* #252: "AE stable" = inside the log2 deadband (was
			 * +-1 linear, i.e. +-10 % at comp 40, +-1.25 % at night) */
			if (target && mean && t20_ae_log2_stable(error)) {
				if (t20_awb_stable_ae_frames < 4)
					t20_awb_stable_ae_frames++;
				if (t20_awb_stable_ae_frames >= 4)
					t20_awb_feedback_ready = true;
			} else {
				t20_awb_stable_ae_frames = 0;
			}
		}
		return AE_request_interrupt(fsm_ptr, 1 << 3);
	}

	result = apical_isp_raise_event(ae->hdr.isp, 1);
	if (trace_ae)
		printk(KERN_INFO "T20AE irq raised result=%08x\n", result);
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b610 origin=model_output original=ae_calculate_exposure_ratio */
uint32_t ae_calculate_exposure_ratio(int32_t *ae_words)
{
	struct t20_fsm_ae *ae = (struct t20_fsm_ae *)ae_words;
	struct t20_isp_ctx *isp = ae->hdr.isp;
	const struct t20_exposure_tuning *tuning;
	uint32_t manual;
	uint32_t ratio_out;
	uint32_t ratio;
	uint32_t hist_total;
	uint32_t scale;
	uint32_t *pixels;
	uint32_t bin;
	uint32_t filter;
	uint32_t damping;
	uint32_t filtered;

	tuning = (const struct t20_exposure_tuning *)_GET_UINT_PTR(
		_GET_HDR_TABLE_INDEX(0x92, isp->general.wdr_mode));

	manual = (uint8_t)stab.global_manual_exposure_ratio;
	ratio_out = (uint8_t)stab.global_max_exposure_ratio << 6;

	if (manual == 0) {
		/* the brightest hist_ratio_scale / 256 of all pixels: walk
		 * down from the top bin until they are covered */
		hist_total = ae->hist_total;
		scale = tuning->hist_ratio_scale;
		bin = 0xff;

		{
			uint64_t prod = (uint64_t)scale * (uint64_t)hist_total;
			uint32_t hi = (uint32_t)(prod >> 32);
			uint32_t lo = (uint32_t)prod;
			uint32_t threshold = (hi << 24) | (lo >> 8);

			/* the pixel count lives in a pointer-typed
			 * variable (and is compared as one) as in the
			 * recovered code: the compiler allocates its
			 * registers by that type */
			pixels = (void *)(uintptr_t)ae->hist[0xff];
			while ((uint32_t *)(uintptr_t)threshold >= pixels) {
				/* #1964: stop below bin 0 (empty histogram, scale >= 256);
				 * bin = -1 gives ratio 0 like any lower stock index */
				if (bin-- == 0)
					break;
				pixels = (void *)((uintptr_t)pixels + ae->hist[bin]);
			}
		}

		ratio = 0x7f80 / ((bin << 1) + 1);

		/* WDR modes 1 and 2 only: unsigned compare like the vendor
		 * (0x2af10, openimp #595); linear mode keeps the plain ratio */
		if ((uint32_t)(isp->general.wdr_mode - 1) < 2)
			ratio = (ratio * ratio) >> 6;
	} else {
		ratio = (uint8_t)stab.global_exposure_ratio << 3;
	}

	if (ratio < 0x40)
		ratio = 0x40;

	if (ratio_out >= ratio)
		ratio_out = ratio;

	/* first-order low pass, field_2c holds damping * ratio */
	damping = tuning->ratio_damping;
	if (damping != 0) {
		filter = ae->field_2c;
		filtered = (filter - filter / damping) + ratio_out;
		ae->field_2c = filtered;
		ratio_out = filtered / damping;
	}

	if (manual == 0)
		stab.global_exposure_ratio = (uint8_t)(ratio_out >> 3);

	return ratio_out;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002b75c origin=fragment_seed original=ae_calculate_target */
uint16_t* ae_calculate_target(uintptr_t ae_addr)
{
	/*
	 * OEM 0x2adfc, rewritten from the vendor code (the fragment recovery
	 * dropped the histogram products and the correction-table search):
	 *
	 *   AE fsm: hist[i], population = hist_total
	 *   tbl146 = _GET_UINT_PTR(_GET_HDR_TABLE_INDEX(146, mode)),
	 *   knee = tbl146[2], level = tbl146[1]
	 *   linear (mode != 1,2):
	 *     mean = sum hist[i]*(2i+1)*w(i) / (2*population)
	 *   mode 1/2:
	 *     mean = sqrt32(sum hist[i]*(2i+1)^2*w(i) / population) >> 1
	 *   w(i) = 1 below bin 256-knee, (i + knee - 254) >> 1 from there
	 *   target = log2(level) - log2(mean) + (stab.global_ae_compensation-128)*2048
	 *            + (corr(exp2(ae->exposure_log2)) - 128)*2048
	 *   corr = u8 table _GET_HDR_TABLE_INDEX(41, mode) interpolated over
	 *   the u32 nodes of table 206.
	 *   Stored in ae->target_log2; nothing is written for an empty histogram.
	 */
	struct t20_fsm_ae *ae = (struct t20_fsm_ae *)ae_addr;
	struct t20_isp_ctx *isp = ae->hdr.isp;
	uint32_t mode = isp->general.wdr_mode;
	uint32_t *tbl = (uint32_t *)_GET_UINT_PTR(_GET_HDR_TABLE_INDEX(146, mode));
	uint32_t pop = ae->hist_total;
	uint32_t comp = stab.global_ae_compensation;
	uint32_t knee, start, i, mean, exp_lin, n, corr;
	uint32_t *nodes;
	uint8_t *ctab;
	uint64_t sum = 0;
	int32_t target;

	if (pop == 0)
		return 0;

	knee = tbl[2];
	start = 256 - knee;
	if (mode - 1 < 2) {
		for (i = 0; i < start && i < 256; i++) {
			uint64_t w = 2 * (uint64_t)i + 1;
			sum += w * w * ae->hist[i];
		}
		for (i = start; i < 256; i++) {
			uint64_t w = 2 * (uint64_t)i + 1;
			sum += w * w * ae->hist[i] *
			       (uint32_t)((knee - 254 + i) >> 1);
		}
		mean = ((uint32_t)sqrt32((int32_t)div64_u64(sum, pop)) >> 1) & 0xffff;
	} else {
		for (i = 0; i < start && i < 256; i++)
			sum += (2 * (uint64_t)i + 1) * ae->hist[i];
		for (i = start; i < 256; i++)
			sum += (2 * (uint64_t)i + 1) * ae->hist[i] *
			       (uint32_t)((knee - 254 + i) >> 1);
		mean = (uint32_t)div64_u64(sum, (uint32_t)(pop << 1));
	}

	target = (int32_t)(log2_fixed_to_fixed(tbl[1], 0, 16) -
			   log2_fixed_to_fixed(mean, 0, 16)) +
		 (int32_t)((comp - 128) << 11);

	exp_lin = math_exp2(ae->exposure_log2, 16, 6);
	ctab = (uint8_t *)_GET_UCHAR_PTR(_GET_HDR_TABLE_INDEX(41, mode));
	nodes = (uint32_t *)_GET_UINT_PTR(206);
	if (!(nodes[0] < exp_lin)) {
		corr = ctab[0];
	} else {
		n = _GET_LEN(206);
		if (!(exp_lin < nodes[n - 1])) {
			corr = ctab[n - 1];
		} else {
			corr = 0;
			for (i = 1; i < (uint32_t)_GET_LEN(206); i++) {
				uint32_t x0, x1;
				if (!(exp_lin < nodes[i]))
					continue;
				x0 = nodes[i - 1];
				x1 = nodes[i];
				corr = ctab[i - 1];
				if (x1 != x0)
					corr = (uint8_t)((int32_t)((ctab[i] - corr) * (exp_lin - x0)) /
							 (int32_t)(x1 - x0) + corr);
				break;
			}
		}
	}

	target += (int32_t)((corr - 128) << 11);
	ae->target_log2 = target;
	return 0;
}

/*
 * oimp_ae_plus (openimp #1188, OIMP Plus, beyond vendor, default 0 = vendor): ae_speed on the Apical AE,
 * driver/common/tx_isp_ae_speed_apical.h.  T10 builds this file too (driver/t10/tx_isp_t10_firmware.c).
 */
#include "../common/tx_isp_ae_speed_apical.h"
/*
 * openimp #2533 (beyond vendor): a new session goes on from the exposure of the last one.  Stock: apical_init clears the
 * AE FSM (AE_fsm_clear) in every core init, so the integrator starts at exposure 1 and the picture stays black for half a
 * second in a dim scene.  Here the first ae_calculate_exposure of a session presets the integrator (as the stock
 * set_integrator_ae does) with the last exposure of the same sensor mode, and waits until the sensor delivers it.
 * ae_session_keep=0: stock start.
 */
#define T20_AE_HOLD	4U	/* session start: frames until the kept exposure shows in the histogram */
#define T20_AES_WAIT	3U	/* the same after a step (.107: the third frame) */
#define T20_AES_FIRST	2U	/* openimp #2591: wait counter of the run that judges a short start */
static unsigned int t20_ae_session_keep = 1;
module_param_named(ae_session_keep, t20_ae_session_keep, uint, 0644);
MODULE_PARM_DESC(ae_session_keep, "1: a new session goes on from the last exposure (openimp #2533; default), 0: stock start");
static struct {
	int32_t exposure_log2;
	uint32_t key[3];	/* active size, lines per second, maximum analog gain */
	struct t20_exposure_set set;	/* its time and gains, taken at the stream-off */
	uint32_t look[14];	/* t20_ae_look_reg[] at the stream-off */
	int32_t wb_log2[4];	/* the frame start writes the gains from here (t20_simple_awb=0) */
	uint16_t iridix_q8;
	bool wb;		/* or from the gains of the compact AWB: look[1..4], with its red / blue result */
	bool wb_manual;		/* these are the manual gains: red / blue are not what they hold */
	uint32_t red_q8, blue_q8, red_sum, blue_sum;
} t20_ae_last;
/* openimp #2606: written from the first frame start on, so the first picture had their init values */
static const uint16_t t20_ae_look_reg[14] = {
	0x3c4,						/* iridix strength */
	0x300, 0x304, 0x308, 0x30c,			/* white balance */
	0x480, 0x484, 0x488, 0x48c, 0x490, 0x494, 0x498, 0x49c, 0x4a0,	/* colour matrix */
};
static int32_t t20_ae_first;	/* the session starts with this exposure */

static void t20_ae_session_key(const struct t20_isp_ctx *isp, uint32_t *key)
{
	const struct t20_sensor_param *p = &isp->sensor.ctrl.param;

	key[0] = (uint32_t)p->active.width << 16 | p->active.height;
	key[1] = p->lines_per_second;
	key[2] = (uint32_t)p->again_log2_max;
}

/* the integrator as the stock set_integrator_ae: the exposure of this frame */
static void t20_ae_preset(struct t20_fsm_ae *ae, int32_t pi_coeff, int32_t exposure_log2)
{
	int64_t acc = (int64_t)exposure_log2 * pi_coeff;

	ae->integrator_a = (int32_t)acc;
	ae->integrator_b = (int32_t)(acc >> 32);
}

/*
 * openimp #2606 (beyond vendor): the first picture has the local tone mapping, white balance and colour matrix of the last
 * session (stock: strength 0x46, gains 1.0 and the default matrix: 1.4 x too bright, green).
 */
static void t20_ae_look(struct t20_isp_ctx *isp, bool save)
{
	struct t20_fsm_iridix *iridix = &isp->iridix;
	uint32_t i;

	if (save) {
		t20_ae_last.wb = t20_simple_awb_initialized;
		t20_ae_last.wb_manual = t20_simple_awb_manual_applied;
		t20_ae_last.red_q8 = t20_simple_awb_red_q8;
		t20_ae_last.blue_q8 = t20_simple_awb_blue_q8;
		t20_ae_last.red_sum = t20_simple_awb_red_target_sum;
		t20_ae_last.blue_sum = t20_simple_awb_blue_target_sum;
		t20_ae_last.iridix_q8 = iridix->strength_q8;
		memcpy(t20_ae_last.wb_log2, isp->awb.wb_log2, sizeof(t20_ae_last.wb_log2));
	} else {
		if (t20_ae_last.wb) {	/* the statistics are taken behind these gains */
			/* after manual gains the first AWB run applies red / blue and skips its statistics, as inside a session */
			t20_simple_awb_manual_applied = t20_ae_last.wb_manual;
			t20_simple_awb_red_q8 = t20_ae_last.red_q8;
			t20_simple_awb_blue_q8 = t20_ae_last.blue_q8;
			if (t20_ae_start.quick) {	/* after a longer pause the first statistics fill the filter */
				t20_simple_awb_red_target_sum = t20_ae_last.red_sum;
				t20_simple_awb_blue_target_sum = t20_ae_last.blue_sum;
			}
			t20_simple_awb_gain_00 = t20_ae_last.look[1] & 0xfff;
			t20_simple_awb_gain_01 = t20_ae_last.look[2] & 0xfff;
			t20_simple_awb_gain_10 = t20_ae_last.look[3] & 0xfff;
			t20_simple_awb_gain_11 = t20_ae_last.look[4] & 0xfff;
			t20_simple_awb_initialized = true;
		}
		memcpy(isp->awb.wb_log2, t20_ae_last.wb_log2, sizeof(t20_ae_last.wb_log2));
		iridix->strength_q8 = t20_ae_last.iridix_q8;
		iridix->strength_acc = t20_ae_last.iridix_q8 * *(uint8_t *)_GET_UCHAR_PTR(0x107);
	}
	for (i = 0; i < ARRAY_SIZE(t20_ae_look_reg); i++) {
		if (save)
			t20_ae_last.look[i] = APICAL_READ_32(t20_ae_look_reg[i]);
		else
			APICAL_WRITE_32(t20_ae_look_reg[i], t20_ae_last.look[i]);
	}
}

/* log2 (Q16) of the exposure lines x gain */
static int32_t t20_ae_log2(uint32_t ev)
{
	return log2_fixed_to_fixed(ev, 0, 16);
}

/*
 * openimp #2591 (beyond vendor): the core starts / stops to stream, the sensor follows.  The first pictures of a session had
 * the exposure of the sensor's mode table, then the empty exposure ring.  The kept exposure goes into the ring and to the
 * sensor registers here; true: the caller sends them.  After a night exposure and a long pause: the longest integration
 * time at gain 1, the first statistics decide (../common/tx_isp_ae_start.h).
 */
bool t20_ae_session_stream(int on)
{
	struct t20_isp_ctx *isp = ((struct t20_fw_outer *)(void *)__fw)->isp;
	struct t20_sensor_control *c = &isp->sensor.ctrl;
	struct t20_exposure_set set = t20_ae_last.set;
	uint16_t lines = 0xffff;
	uint32_t key[3], i;
	int32_t diff;

	if (!on) {
		tx_isp_ae_start_off(&t20_ae_start, jiffies);
		t20_ae_last.set = isp->cmos.next;
		t20_ae_look(isp, true);
		return false;
	}
	tx_isp_ae_start_on(&t20_ae_start, jiffies, HZ);
	t20_ae_session_key(isp, key);
	diff = set.exposure_log2 - t20_ae_last.exposure_log2;
	if (!t20_ae_new_session || !t20_ae_session_keep || t20_ae_last.exposure_log2 <= 0 || !set.integration_time ||
	    memcmp(key, t20_ae_last.key, sizeof(key)))
		return false;
	t20_ae_first = t20_ae_last.exposure_log2;
	tx_isp_ae_start_arm(&t20_ae_start, T20_AE_HOLD);
	c->alloc_integration_time(&lines, &c->param.sensor_ctx);	/* the longest one */
	if (tx_isp_ae_start_probe(&t20_ae_start, lines, 1, math_exp2(t20_ae_first, 16, 0))) {
		memset(&set, 0, sizeof(set));
		set.again_log2 = c->alloc_analog_gain(0, &c->param.sensor_ctx);
		set.again_reg = c->param.sensor_ctx.again;
		set.dgain_reg = c->param.sensor_ctx.dgain;
		set.integration_time = lines;
		set.exposure_ratio = 0x40;
		set.exposure_log2 = t20_ae_first = t20_ae_log2(lines);
	} else if (diff < -(1 << 15) || diff > 1 << 15) {
		return false;	/* a manual time or gain: the AE splits the exposure again */
	} else {
		t20_ae_look(isp, false);
	}
	/*
	 * openimp #2606: a cmos event before the first AE run splits the exposure again: this one, not exposure 2.0 of
	 * cmos_fsm_clear, and with these lines, not the 4 lines of its split (a black picture in one of four starts)
	 */
	isp->cmos.exposure_log2 = t20_ae_first;
	isp->cmos.integration_time = set.integration_time;
	isp->cmos.next = set;
	for (i = 0; i < ARRAY_SIZE(isp->cmos.history); i++)
		isp->cmos.history[i] = set;
	c->set_integration_time(&c->sbus, set.integration_time, &c->param);
	c->set_analog_gain(&c->sbus, set.again_reg, &c->param.sensor_ctx);
	c->set_digital_gain(&c->sbus, set.dgain_reg, &c->param.sensor_ctx);
	return true;
}

/*
 * The first exposures of a session; returns the AE step of this frame.  step = log2(target / mean), Q16.  openimp #2591: the
 * stock integrator takes step / pi_coeff per frame and the step of a clipped picture is about 1 stop: a night exposure in a
 * lit room stayed white for more than 20 frames.  Here the exposure moves by the whole step (../common/tx_isp_ae_start.h).
 */
static int32_t t20_ae_session_start(struct t20_fsm_ae *ae, int32_t pi_coeff, int32_t step, int32_t max_it_log2)
{
	uint32_t key[3], i, top = 0, num, den, ev;
	int32_t e, lim = 3 << 16;
	bool clip;

	if (t20_ae_new_session) {
		t20_ae_new_session = false;
		t20_ae_session_key(ae->hdr.isp, key);
		if ((ae->integrator_a | ae->integrator_b) || memcmp(key, t20_ae_last.key, sizeof(key)))
			t20_ae_start.armed = 0;		/* a preset (API) wins */
		if (t20_ae_start.armed)
			t20_ae_preset(ae, pi_coeff, t20_ae_first);
	}
	if (!t20_ae_start.armed)
		return step;
	for (i = 256 - TX_ISP_AE_APICAL_TOP_BINS; i < 256; i++)
		top += ae->hist[i];
	clip = top > ae->hist_total / 2;
	if (t20_ae_start.probe) {
		if (t20_ae_start.wait > T20_AES_FIRST) {
			t20_ae_start.wait--;
			return 0;
		}
		/* the step of a black picture is about 5.8 stops (.31): the room is still dark, take the kept exposure */
		e = step < -(7 << 16) ? -(7 << 16) : step > 5 << 16 ? 7 << 16 : step;
		ev = tx_isp_ae_start_judge(&t20_ae_start, math_exp2((7 << 16) - e + (clip ? 1 << 16 : 0), 16, 0), 128, ~0U, T20_AES_WAIT);
		t20_ae_preset(ae, pi_coeff, t20_ae_log2(ev));
		return 0;
	}
	e = step < -(7 << 16) ? -(7 << 16) : step > lim ? lim : step;
	switch (tx_isp_ae_start_step(&t20_ae_start, math_exp2((7 << 16) - e + (clip ? 1 << 16 : 0), 16, 0), 128, ~0U,
				     t20_ae_last.exposure_log2 >= max_it_log2, T20_AES_WAIT, &num, &den)) {
	case TX_ISP_AES_SCALE:
		e += t20_ae_last.exposure_log2 - (clip ? 1 << 16 : 0);	/* clip: TX_ISP_AES_CLIP = 2 */
		t20_ae_preset(ae, pi_coeff, e > 1 ? e : 1);
		return 0;
	case TX_ISP_AES_HOLD:
		return 0;
	}
	return step;
}

static int t20_ae_speed;
module_param_named(ae_speed, t20_ae_speed, int, 0644);
MODULE_PARM_DESC(ae_speed, "oimp_ae_plus: AE fall speed: 0 = vendor (default), 1 = clipped pictures fall faster, 2 = fast, 3 = custom (ae_speed_dn / ae_speed_boost), other values (also 4) = 0; beyond vendor");
static unsigned int t20_ae_speed_custom[2];
module_param_named(ae_speed_dn, t20_ae_speed_custom[0], uint, 0644);
MODULE_PARM_DESC(ae_speed_dn, "oimp_ae_plus set 3: fall step gain Q8 (256 = vendor, 256..2048, 0 = 256)");
module_param_named(ae_speed_boost, t20_ae_speed_custom[1], uint, 0644);
MODULE_PARM_DESC(ae_speed_boost, "oimp_ae_plus set 3: extra fall gain Q8 at a fully clipped picture (x top-bin share^2, <= 4096, 0 = 512)");
static struct tx_isp_ae_apical t20_ae_apical;
module_param_named(ae_speed_runs, t20_ae_apical.runs, uint, 0444);
module_param_named(ae_speed_boosted, t20_ae_apical.boosted, uint, 0444);
module_param_named(ae_speed_clamped, t20_ae_apical.clamped, uint, 0444);
module_param_named(ae_speed_k, t20_ae_apical.k, int, 0444);

/* openimp #1337 oimp_gamma_plus: EV event from the AE exposure, rewrites the three LUT blocks only when the strength changed */
static noinline void t20_gamma_plus_hook(int32_t exposure_log2, uint32_t wdr_mode)
{
	uint16_t buf[TX_ISP_GAMMA_PLUS_POINTS];
	const uint16_t *lut, *lut_out;
	uint32_t len, i, ev;

	if (exposure_log2 < 0)
		exposure_log2 = 0;
	if (exposure_log2 > (30 << 16))
		exposure_log2 = 30 << 16;
	ev = math_exp2(exposure_log2, 16, 0);
	if (!tx_isp_gamma_plus_apical_ev(&t20_gamma_plus_st, t20_gamma_ev_knot, t20_gamma_ev_str, ev))
		return;
	lut = (const uint16_t *)_GET_USHORT_PTR(_GET_HDR_TABLE_INDEX(11, wdr_mode));
	len = _GET_LEN(_GET_HDR_TABLE_INDEX(11, wdr_mode));
	lut_out = tx_isp_gamma_plus_apical_lut(&t20_gamma_plus_st, lut, len, wdr_mode, buf);
	if (!lut_out)
		lut_out = lut;
	if (!lut_out || len != TX_ISP_GAMMA_PLUS_APICAL_LEN)
		return;
	for (i = 0; i != len; i++) {
		APICAL_WRITE_32((i << 2) + 0x10400, lut_out[i]);
		APICAL_WRITE_32((i << 2) + 0x11000, lut_out[i]);
		APICAL_WRITE_32((i << 2) + 0x12000, lut_out[i]);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002bc0c origin=model_output original=ae_calculate_exposure */
int32_t ae_calculate_exposure(int32_t *ae_fsm)
{
	struct t20_fsm_ae *ae = (struct t20_fsm_ae *)ae_fsm;
	struct t20_isp_ctx *isp = ae->hdr.isp;
	int32_t manual_exposure = stab.global_manual_exposure;
	int32_t exposure_log2;

	if (manual_exposure == 0) {
		int32_t hdr_byte = isp->general.wdr_mode;
		int32_t hdr_idx = _GET_HDR_TABLE_INDEX(0x92, hdr_byte);
		int32_t tuning_addr = _GET_UINT_PTR(hdr_idx);
		int32_t pi_coeff = *(int32_t *)(uintptr_t)tuning_addr;
		int32_t again_log2 = isp->sensor.ctrl.param.again_log2_max;
		int32_t dgain_log2 = isp->sensor.ctrl.param.dgain_log2_max;
		int32_t isp_dgain_log2 = isp->cmos.isp_dgain_hw_max_log2;
		int32_t max_inttime_word = APICAL_READ_32(0x40114); /* OEM: ext max_integration_time word (vendor 0x2b348) */
		int32_t max_inttime_log2 = log2_fixed_to_fixed((uint32_t)max_inttime_word >> 0x10, 0, 0x10);
		int32_t corr_lo;
		int32_t corr_hi;
		int32_t lut_sign;
		/* openimp #1188 oimp_ae_plus: fall-only step boost, ae_speed 0 = vendor step */
		int32_t ae_step = tx_isp_ae_apical_step(t20_ae_speed, t20_ae_speed_custom[0], t20_ae_speed_custom[1],
			ae->target_log2, ae->hist, ae->hist_total, pi_coeff, &t20_ae_apical);

		ae_step = t20_ae_session_start(ae, pi_coeff, ae_step, max_inttime_log2);	/* openimp #2533 */
		corr_lo = ae->integrator_a;
		corr_hi = ae->integrator_b;
		lut_sign = pi_coeff >> 31;

		if ((corr_lo | corr_hi) == 0) {
			int32_t gain_sum = max_inttime_log2 + again_log2 + dgain_log2 + isp_dgain_log2;
			uint64_t prod = (uint64_t)(uint32_t)pi_coeff * (uint64_t)(uint32_t)gain_sum;
			int32_t prod_lo = (int32_t)prod;
			int32_t prod_hi = (int32_t)(prod >> 32);
			int32_t target_log2 = ae_step;
			int32_t hi_adj = lut_sign * gain_sum + prod_hi;
			int32_t sum_lo = target_log2 + (int32_t)ae->exposure_correction_lo;
			int32_t sum_hi = ((uint32_t)sum_lo < (uint32_t)target_log2 ? 1 : 0) + (target_log2 >> 31) + (int32_t)ae->exposure_correction_hi;

			if (hi_adj < sum_hi) {
				ae->exposure_correction_lo = (uint32_t)prod_lo;
				ae->exposure_correction_hi = (uint32_t)hi_adj;
			} else if (sum_hi != hi_adj) {
				ae->exposure_correction_lo = (uint32_t)sum_lo;
				ae->exposure_correction_hi = (uint32_t)sum_hi;
			} else if ((uint32_t)prod_lo < (uint32_t)sum_lo) {
				ae->exposure_correction_lo = (uint32_t)prod_lo;
				ae->exposure_correction_hi = (uint32_t)hi_adj;
			} else {
				ae->exposure_correction_lo = (uint32_t)sum_lo;
				ae->exposure_correction_hi = (uint32_t)sum_hi;
			}
		} else {
			ae->exposure_correction_hi = (uint32_t)corr_hi;
			ae->exposure_correction_lo = (uint32_t)corr_lo;
			ae->integrator_a = 0;
			ae->integrator_b = 0;
		}

		if (ae_fsm[7] < 0) {
			ae->exposure_correction_lo = 0;
			ae->exposure_correction_hi = 0;
		}

		/* OEM 0x2b434..0x2b460: div64_s64(a1:a0, a3:a2) with the 64-bit
		 * sum target + accumulator in a0/a1 and the sign-extended
		 * tbl146[0] (s2/s5) as divisor.  The recovery divided the low
		 * word by the high word (0 -> division by zero, exposure 0:
		 * OEM AE stuck at minimum exposure). */
		int32_t target_log2_2 = ae_step;
		int32_t total_lo = target_log2_2 + ae_fsm[6];
		int32_t total_hi = ((uint32_t)total_lo < (uint32_t)target_log2_2 ? 1 : 0) + (target_log2_2 >> 31) + ae_fsm[7];
		int64_t numerator = (int64_t)(((uint64_t)(uint32_t)total_hi << 32) | (uint32_t)total_lo);
		int64_t denominator = (int64_t)pi_coeff;
		int32_t quotient = (int32_t)div64_s64(numerator, denominator);

		if (quotient < 0)
			quotient = 0;

		exposure_log2 = quotient;
		t20_ae_last.exposure_log2 = exposure_log2;
		t20_ae_session_key(isp, t20_ae_last.key);
		stab.global_manual_exposure_time = math_exp2(quotient, 0x10, 6);
	} else {
		int32_t manual_log2 = log2_fixed_to_fixed(stab.global_manual_exposure_time, 6, 0x10);
		if (manual_log2 < 0)
			manual_log2 = 0;
		exposure_log2 = manual_log2;
	}

	ae->exposure_log2 = (uint32_t)exposure_log2;
	t20_gamma_plus_hook(exposure_log2, isp->general.wdr_mode);	/* #1337 oimp_gamma_plus (default: no write) */
	uint32_t exposure_ratio = ae_calculate_exposure_ratio(ae_fsm);
	ae->exposure_ratio = exposure_ratio;
	return cmos_set_exposure_target(&isp->cmos, exposure_log2, (int32_t)exposure_ratio);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002be50 origin=fragment_seed original=ae_exposure_correction */
int32_t ae_exposure_correction(uintptr_t fsm_addr, uint32_t scale)
{
	struct t20_fsm_ae *ae = (struct t20_fsm_ae *)fsm_addr;
	struct t20_isp_ctx *ctx = ae->hdr.isp;
	uint32_t weight = scale;
	uintptr_t table;
	uintptr_t carry;
	uint32_t lo, hi;

	/* fsm_addr/scale are reused as scratch (OEM register reuse). */
	table = _GET_UINT_PTR(_GET_HDR_TABLE_INDEX(146, ctx->general.wdr_mode));
	scale = *(uint32_t *)table;
	lo = ae->exposure_correction_lo;
	fsm_addr = weight * scale;
	hi = ae->exposure_correction_hi;
	scale = fsm_addr + lo;
	carry = scale < lo;
	carry = carry + hi;
	ae->exposure_correction_lo = scale;
	ae->exposure_correction_hi = carry;
	return 0;
}

/*
 * awb_mesh_NBP_func helpers, written from libt20-firmware 3.12.0
 * (awb_mesh_NBP_func.c.o 0x0..0xb44).  A mesh point is {u16 x; u16 y;
 * s32 value}, as on the firmware's stack.
 */
struct t20_awb_point {
	uint16_t x;
	uint16_t y;
	int32_t value;
};

/* WHOLE_DRIVER_CANDIDATE fn_000000000002bed0 origin=model_output original=luts_fetch */
uint32_t luts_fetch(uint32_t pos, uint32_t start, uint32_t end, uint32_t step, uint16_t *lut, uint16_t count)
{
	if (step == 0)
		return pos;
	if (pos < start)
		return lut[0];
	if (end < pos)
		return lut[count - 1];
	return lut[(int32_t)(pos - start) / (int32_t)step];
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

/* WHOLE_DRIVER_CANDIDATE fn_000000000002bfdc origin=model_output original=get_point */
uint16_t *get_point(uint16_t *out)
{
	struct t20_awb_point *point = (struct t20_awb_point *)out;
	uint32_t depth = *(uint8_t *)(uintptr_t)_GET_UCHAR_PTR(262);

	if (depth) {
		point->x = (uint16_t)(fifo_rg_avg / depth);
		point->y = (uint16_t)(fifo_gb_avg / depth);
	} else {
		point->x = (uint16_t)fifo_rg_avg;
		point->y = (uint16_t)fifo_gb_avg;
	}
	point->value = 0;
	return out;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002c060 origin=model_output original=interpl */
int32_t interpl(int32_t x0, int32_t x1, int32_t y0, int32_t x2, int32_t y1)
{
	if (x2 == x1)
		return y0;
	return y0 + (y1 - y0) * (x0 - x1) / (x2 - x1);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002c09c origin=model_output original=init_interp_2d_point */
struct t20_awb_point *init_interp_2d_point(struct t20_awb_point *point, int32_t x_idx, int32_t y_idx, void *table, int16_t *x_axis, int16_t *y_axis)
{
	uint32_t len = _GET_LEN(226);
	/* 0: below the axis, 1: on it, 2: above it.  As in the firmware a
	 * negative index compares as unsigned and lands above the axis. */
	uint32_t where_x = len < (uint32_t)x_idx ? 2 : x_idx >= 0;
	uint32_t where_y = len < (uint32_t)y_idx ? 2 : y_idx >= 0;
	uint16_t x;
	uint16_t y;

	if (where_x == 0) {
		x_idx = 0;
		x = (uint16_t)x_axis[0] - 20;
	} else if (where_x == 2) {
		x_idx = len - 1;
		x = (uint16_t)x_axis[x_idx] + 20;
	} else {
		x = (uint16_t)x_axis[x_idx];
	}
	if (where_y == 0) {
		y_idx = 0;
		y = (uint16_t)y_axis[0] - 20;
	} else if (where_y == 2) {
		y_idx = len - 1;
		y = (uint16_t)y_axis[y_idx] + 20;
	} else {
		y = (uint16_t)y_axis[y_idx];
	}
	point->value = ((int16_t *)table)[y_idx * len + x_idx];
	point->x = x;
	point->y = y;
	return point;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002c1fc origin=model_output original=get_index */
int32_t get_index(int32_t value, void *axis_ptr)
{
	uint32_t len = _GET_LEN(226);
	int16_t *axis = axis_ptr;
	uint32_t i;

	for (i = 1; i < len; i++)
		if (value < axis[i])
			return i - 1;
	return len - 2;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002c26c origin=model_output original=AWB_mesh.isra.1 */
int32_t AWB_mesh(uint32_t rg, uint32_t bg, int16_t *rg_axis, int16_t *bg_axis, void *mesh)
{
	int32_t ix = get_index(rg, rg_axis);
	int32_t iy = get_index(bg, bg_axis);
	struct t20_awb_point p00, p10, p01, p11;
	uint16_t *axis;
	uint32_t len;
	int32_t r0;
	int32_t r1;

	init_interp_2d_point(&p00, ix, iy, mesh, rg_axis, bg_axis);
	init_interp_2d_point(&p10, ix + 1, iy, mesh, rg_axis, bg_axis);
	init_interp_2d_point(&p01, ix, iy + 1, mesh, rg_axis, bg_axis);
	init_interp_2d_point(&p11, ix + 1, iy + 1, mesh, rg_axis, bg_axis);

	axis = (uint16_t *)(uintptr_t)_GET_USHORT_PTR(226);
	len = _GET_LEN(226);
	if (rg < axis[0])
		rg = axis[0];
	if (!(rg < axis[len - 1]))
		rg = axis[len - 1];
	axis = (uint16_t *)(uintptr_t)_GET_USHORT_PTR(251);
	len = _GET_LEN(251);
	if (bg < axis[0])
		bg = axis[0];
	if (!(bg < axis[len - 1]))
		bg = axis[len - 1];

	r0 = interpl(rg, p00.x, p00.value, p10.x, p10.value);
	r1 = interpl(rg, p01.x, p01.value, p11.x, p11.value);
	return interpl(bg, p00.y, r0, p01.y, r1);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002c4ec origin=model_output original=init_interp_2d_point_LUT */
struct t20_awb_point *init_interp_2d_point_LUT(struct t20_awb_point *point, int32_t x_idx, int32_t y_idx, int32_t x_start, int16_t x_end, int16_t x_step, int16_t y_start, int16_t y_end, int16_t y_step, void *table)
{
	uint32_t len = _GET_LEN(226);
	int16_t x0 = (int16_t)x_start;
	uint16_t x;
	uint16_t y;

	if (x_idx < 0) {
		x = x0 - 20;
		x_idx = 0;
	} else if ((uint32_t)x_idx < len) {
		x = x_step * x_idx + x0;
	} else {
		x_idx = len - 1;
		x = x_end + 20;
	}
	if (y_idx < 0) {
		y = y_start - 20;
		y_idx = 0;
	} else if ((uint32_t)y_idx < len) {
		y = y_step * y_idx + y_start;
	} else {
		y_idx = len - 1;
		y = y_end + 20;
	}
	point->value = ((int16_t *)table)[y_idx * len + x_idx];
	point->x = x;
	point->y = y;
	return point;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002c600 origin=model_output original=AWB_mesh_LUT */
int32_t AWB_mesh_LUT(int32_t unused, int32_t rg, int32_t bg, int32_t rg_first, int16_t rg_last, int16_t rg_step, int16_t bg_first, int16_t bg_last, int16_t bg_step, void *lut)
{
	uint32_t last = _GET_LEN(226) - 1;
	int16_t x0 = (int16_t)rg_first;
	struct t20_awb_point p00, p10, p01, p11;
	int32_t ix;
	int32_t iy;
	int32_t r0;
	int32_t r1;

	(void)unused;
	if (rg_step == 0 || bg_step == 0)
		return rg;

	ix = (rg - x0) / rg_step;
	if (ix < 0) {
		rg = x0;
		ix = 0;
	} else if (last < (uint32_t)ix) {
		ix = last;
		rg = rg_last;
	}
	iy = (bg - bg_first) / bg_step;
	if (iy < 0) {
		bg = bg_first;
		iy = 0;
	} else if (last < (uint32_t)iy) {
		iy = last;
		bg = bg_last;
	}

	init_interp_2d_point_LUT(&p00, ix, iy, x0, rg_last, rg_step, bg_first, bg_last, bg_step, lut);
	init_interp_2d_point_LUT(&p10, ix + 1, iy, x0, rg_last, rg_step, bg_first, bg_last, bg_step, lut);
	init_interp_2d_point_LUT(&p01, ix, iy + 1, x0, rg_last, rg_step, bg_first, bg_last, bg_step, lut);
	init_interp_2d_point_LUT(&p11, ix + 1, iy + 1, x0, rg_last, rg_step, bg_first, bg_last, bg_step, lut);

	r0 = interpl(rg, p00.x, p00.value, p10.x, p10.value);
	r1 = interpl(rg, p01.x, p01.value, p11.x, p11.value);
	return interpl(bg, p00.y, r0, p01.y, r1);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002c8e0 origin=model_output original=mesh_AWB_getKnownSourceLight_weight_LUT */
int32_t mesh_AWB_getKnownSourceLight_weight_LUT(int32_t unused, int16_t rg_in, int16_t bg_in, int32_t source_rg, int32_t source_bg)
{
	int32_t rg = (uint16_t)rg_in;
	int32_t bg = (uint16_t)bg_in;
	uint32_t len = _GET_LEN(226);
	uint32_t step;

	/* only within +-30 of the known light source */
	if (rg < source_rg - 30 || source_rg + 30 < rg || bg < source_bg - 30 || source_bg + 30 < bg)
		return 0;
	step = 60u / (len - 1);
	return AWB_mesh_LUT(unused, rg, bg, (int16_t)(source_rg - 30),
			    (int16_t)(source_rg + 30), (int16_t)step,
			    (int16_t)(source_bg - 30), (int16_t)(source_bg + 30),
			    (int16_t)step,
			    (void *)(uintptr_t)_GET_USHORT_PTR(217));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002ca14 origin=model_output original=awb_coeffs_write */
int32_t awb_coeffs_write(void)
{
	int32_t ret = 0;
	return ret;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002ca1c origin=model_output original=awb_init */
uint32_t awb_init(void *awb_fsm)
{
#define AWB_FIELD(type, field) \
	((type *)((char *)awb_fsm + __builtin_offsetof(struct t20_fsm_awb, field)))
	uint16_t *red_gain = AWB_FIELD(uint16_t, red_gain);
	uint16_t *blue_gain = AWB_FIELD(uint16_t, blue_gain);
	uint32_t *statistics_scale = AWB_FIELD(uint32_t, field_40);
	uint32_t *wb_log2_0 = AWB_FIELD(uint32_t, wb_log2[0]);
	uint32_t *wb_log2_1 = AWB_FIELD(uint32_t, wb_log2[1]);
	uint32_t *wb_log2_2 = AWB_FIELD(uint32_t, wb_log2[2]);
	uint32_t *wb_log2_3 = AWB_FIELD(uint32_t, wb_log2[3]);
	uint32_t *inv_cct_first = AWB_FIELD(uint32_t, inv_cct_first);
	uint32_t *inv_cct_last = AWB_FIELD(uint32_t, color_temp_kelvin);
	uint16_t *inv_rg_first = AWB_FIELD(uint16_t, inv_rg_first);
	uint16_t *inv_bg_first = AWB_FIELD(uint16_t, inv_bg_first);
	uint16_t *inv_rg_last = AWB_FIELD(uint16_t, rg_pos_inv);
	uint16_t *inv_bg_last = AWB_FIELD(uint16_t, bg_pos_inv);
	uint16_t *zone_count = AWB_FIELD(uint16_t, zone_count);
#undef AWB_FIELD
	enum {
		CAL_COLOR_TEMP = 0xeb,
		CAL_CT_RG_POS = 0xe0,
		CAL_CT_BG_POS = 0xe4,
		AWB_ZONE_DIVISOR = 10,
		MIRED_SCALE = 1000000,
		RECIPROCAL_SCALE = 0xffff,
	};
	uint32_t calibration_word_a;
	uint32_t calibration_word_b;
	uint32_t *lut;
	uint32_t lut_length;
	uint32_t lut_end_addr;
	uint32_t lut_value;
	uint32_t table_value;

	*red_gain = 0x100;
	*blue_gain = 0x100;
	APICAL_READ_32(0x870);
	APICAL_READ_32(0x870);
	*wb_log2_0 = 0;
	*wb_log2_1 = 0;
	*wb_log2_2 = 0;
	*wb_log2_3 = 0;
	/* OEM reads 0x40008 here (vendor 0x2c104), not a data symbol. */
	calibration_word_a = APICAL_READ_32(0x40008);
	calibration_word_b = APICAL_READ_32(0x40008);

	if (*zone_count == 0) {
		*statistics_scale = 0;
	} else {
		uint32_t zone_total = *zone_count;
		uint32_t zone_divisor = zone_total * AWB_ZONE_DIVISOR;
		uint32_t calibration_product = (calibration_word_b >> 0x10) *
			(calibration_word_a & 0xffff);
		*statistics_scale = calibration_product / zone_divisor;
	}

	/* every LUT end point must be non-zero before it is inverted */
	lut = _GET_USHORT_PTR(CAL_COLOR_TEMP);
	table_value = *(uint16_t *)lut;
	if (table_value == 0)
		return table_value;

	lut = _GET_USHORT_PTR(CAL_COLOR_TEMP);
	lut_length = _GET_LEN(CAL_COLOR_TEMP);
	lut_end_addr = (uintptr_t)lut + ((lut_length - 1) << 1);
	table_value = *(uint16_t *)lut_end_addr;
	if (table_value == 0)
		return table_value;

	lut = _GET_USHORT_PTR(CAL_CT_RG_POS);
	table_value = *(uint16_t *)lut;
	if (table_value == 0)
		return table_value;

	lut = _GET_USHORT_PTR(CAL_CT_BG_POS);
	table_value = *(uint16_t *)lut;
	if (table_value == 0)
		return table_value;

	lut = _GET_USHORT_PTR(CAL_CT_RG_POS);
	lut_length = _GET_LEN(CAL_CT_RG_POS);
	lut_end_addr = (uintptr_t)lut + ((lut_length - 1) << 1);
	table_value = *(uint16_t *)lut_end_addr;
	if (table_value == 0)
		return table_value;

	lut = _GET_USHORT_PTR(CAL_CT_BG_POS);
	lut_length = _GET_LEN(CAL_CT_BG_POS);
	lut_end_addr = (uintptr_t)lut + ((lut_length - 1) << 1);
	table_value = *(uint16_t *)lut_end_addr;
	if (table_value == 0)
		return table_value;

	lut = _GET_USHORT_PTR(CAL_COLOR_TEMP);
	lut_length = _GET_LEN(CAL_COLOR_TEMP);
	lut_end_addr = (uintptr_t)lut + ((lut_length - 1) << 1);
	lut_value = *(uint16_t *)lut_end_addr;
	*inv_cct_last = MIRED_SCALE / lut_value;

	lut = _GET_USHORT_PTR(CAL_COLOR_TEMP);
	lut_value = *(uint16_t *)lut;
	*inv_cct_first = MIRED_SCALE / lut_value;

	lut = _GET_USHORT_PTR(CAL_CT_RG_POS);
	lut_value = *(uint16_t *)lut;
	*inv_rg_first = (uint16_t)(RECIPROCAL_SCALE / lut_value);

	lut = _GET_USHORT_PTR(CAL_CT_BG_POS);
	lut_value = *(uint16_t *)lut;
	*inv_bg_first = (uint16_t)(RECIPROCAL_SCALE / lut_value);

	lut = _GET_USHORT_PTR(CAL_CT_RG_POS);
	lut_length = _GET_LEN(CAL_CT_RG_POS);
	lut_end_addr = (uintptr_t)lut + ((lut_length - 1) << 1);
	lut_value = *(uint16_t *)lut_end_addr;
	*inv_rg_last = (uint16_t)(RECIPROCAL_SCALE / lut_value);

	lut = _GET_USHORT_PTR(CAL_CT_BG_POS);
	lut_length = _GET_LEN(CAL_CT_BG_POS);
	lut_end_addr = (uintptr_t)lut + ((lut_length - 1) << 1);
	lut_value = *(uint16_t *)lut_end_addr;
	*inv_bg_last = (uint16_t)(RECIPROCAL_SCALE / lut_value);
	table_value = lut_value;
	tx_isp_awb_hold_invalidate(&t20_awb_hold);	/* #1133 M5: no hold point across an AWB re-init */
	return table_value;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002ccd0 origin=model_output original=awb_read_statistics */
int32_t awb_read_statistics(void *fsm)
{
    struct t20_awb_stats_view *base = (struct t20_awb_stats_view *)fsm;
    uint32_t count = base->zone_count;
    uint32_t i = 0;
    uint32_t val_r;
    uint32_t val_b;
    uint32_t raw;
    uint32_t raw_count;
    uint32_t sum;

    base->count_sum = 0;

    while (i < count) {
        /* firmware 0xe4c: statistics bank at 0x8000 */
        raw = APICAL_READ_32(((((uintptr_t)i << 1) + 0x1d0) << 2) + 0x8000);
        /* firmware 0xe60/0xe74: R/B scales are the u16 at bytes 24/26 */
        val_r = (base->r_scale * (raw & 0xfff)) >> 8;
        val_r &= 0xffff;
        if (val_r == 0)
            val_r = 1;

        val_b = ((raw >> 16 & 0xfff) * base->b_scale) >> 8;
        val_b &= 0xffff;
        if (val_b == 0)
            val_b = 1;

        struct t20_awb_stat_zone *dst = &base->zones[i];
        dst->inv_r = (uint16_t)(0xffff / val_r);
        dst->inv_b = (uint16_t)(0xffff / val_b);

        raw_count = APICAL_READ_32(((((uintptr_t)i << 1) + 0x1d1) << 2) + 0x8000);
        sum = base->count_sum;
        dst->count = raw_count;
        base->count_sum = sum + raw_count;

        i++;
    }

    if (unlikely(ACCESS_ONCE(dn_vis))) {	/* #1307 oimp_dn_plus observer (read-only), default off */
        for (i = 0; i < count && i < 225; i++)
            tx_isp_dn_vis_apical_zone(&t20_dn_vis_zones, i, base->zones[i].inv_r, base->zones[i].inv_b,
                                      base->zones[i].count);
        tx_isp_dn_vis_apical_frame(&t20_dn_vis_zones, count);
    }

    return 0;
}

/*
 * The recovered OEM AWB state graph depends on the firmware event worker,
 * which is not yet a safe owner of the T20 statistics queue.  T20 hardware
 * already publishes closed-loop R/G and B/G ratios in Q8 at 0x858/0x85c.
 * Apply the same compact-controller pattern proven by T30: consume those
 * ratios in the statistics IRQ, update the static Bayer gains, then re-arm
 * source 4 directly instead of enqueueing work into the quarantined graph.
 *
 * The register naming is independent of the sensor's physical Bayer order:
 * Apical defines gain 00 as R and gain 11 as B.  The baseline gains written
 * by the frame-start path remain sourced from the active calibration state.
 */
static const u16 *tx_isp_t20_awb_u16_table(u32 id, u16 rows, u16 cols)
{
	if (_GET_ROWS(id) != rows || _GET_COLS(id) != cols ||
	    _GET_WIDTH(id) != sizeof(u16))
		return NULL;
	return (const u16 *)(uintptr_t)_GET_USHORT_PTR(id);
}

static const u8 *tx_isp_t20_awb_u8_vector(u32 id, u16 min_cols)
{
	if (_GET_ROWS(id) != 1 || _GET_COLS(id) < min_cols ||
	    _GET_WIDTH(id) != sizeof(u8))
		return NULL;
	return (const u8 *)(uintptr_t)_GET_UCHAR_PTR(id);
}

static u32 tx_isp_t20_awb_mesh_lookup(const u16 *x_axis,
				      const u16 *y_axis,
				      const u16 *mesh,
				      u32 x, u32 y)
{
	u32 xi = 13;
	u32 yi = 13;
	u32 xf;
	u32 yf;
	u32 row0;
	u32 row1;
	u32 i;

	x = clamp_t(u32, x, x_axis[0], x_axis[14]);
	y = clamp_t(u32, y, y_axis[0], y_axis[14]);
	for (i = 0; i < 14; i++) {
		if (x <= x_axis[i + 1]) {
			xi = i;
			break;
		}
	}
	for (i = 0; i < 14; i++) {
		if (y <= y_axis[i + 1]) {
			yi = i;
			break;
		}
	}
	xf = ((x - x_axis[xi]) << 8) /
		max_t(u32, 1, x_axis[xi + 1] - x_axis[xi]);
	yf = ((y - y_axis[yi]) << 8) /
		max_t(u32, 1, y_axis[yi + 1] - y_axis[yi]);
	row0 = (mesh[yi * 15 + xi] * (256 - xf) +
		 mesh[yi * 15 + xi + 1] * xf + 128) >> 8;
	row1 = (mesh[(yi + 1) * 15 + xi] * (256 - xf) +
		 mesh[(yi + 1) * 15 + xi + 1] * xf + 128) >> 8;
	return (row0 * (256 - yf) + row1 * yf + 128) >> 8;
}

/*
 * OEM mesh_AWB_getKnownSourceLight_weight_LUT() lays the 15x15 light-source
 * mesh over a 60-by-60 box around each CALIBRATION_LIGHT_SRC point.  Its
 * integer step is 60 / 14 == 4; the final mesh element saturates the small
 * four-unit remainder at the positive edge.
 */
static u32 tx_isp_t20_awb_known_source_weight(const u16 *mesh,
					       u32 x, u32 y,
					       u32 center_x,
					       u32 center_y)
{
	s32 low_x = (s32)center_x - 30;
	s32 low_y = (s32)center_y - 30;
	u32 dx;
	u32 dy;
	u32 xi;
	u32 yi;
	u32 xf;
	u32 yf;
	u32 row0;
	u32 row1;

	if ((s32)x < low_x || (s32)x > (s32)center_x + 30 ||
	    (s32)y < low_y || (s32)y > (s32)center_y + 30)
		return 0;
	dx = x - low_x;
	dy = y - low_y;
	xi = min_t(u32, dx / 4, 13);
	yi = min_t(u32, dy / 4, 13);
	xf = min_t(u32, (dx - xi * 4) << 6, 256);
	yf = min_t(u32, (dy - yi * 4) << 6, 256);
	row0 = (mesh[yi * 15 + xi] * (256 - xf) +
		 mesh[yi * 15 + xi + 1] * xf + 128) >> 8;
	row1 = (mesh[(yi + 1) * 15 + xi] * (256 - xf) +
		 mesh[(yi + 1) * 15 + xi + 1] * xf + 128) >> 8;
	return (row0 * (256 - yf) + row1 * yf + 128) >> 8;
}

static void tx_isp_t20_awb_write_gains(void)
{
	APICAL_WRITE_32(0x300, (APICAL_READ_32(0x300) & ~0xfffU) |
			t20_simple_awb_gain_00);
	APICAL_WRITE_32(0x304, (APICAL_READ_32(0x304) & ~0xfffU) |
			t20_simple_awb_gain_01);
	APICAL_WRITE_32(0x308, (APICAL_READ_32(0x308) & ~0xfffU) |
			t20_simple_awb_gain_10);
	APICAL_WRITE_32(0x30c, (APICAL_READ_32(0x30c) & ~0xfffU) |
			t20_simple_awb_gain_11);
}

static bool tx_isp_t20_awb_apply_static_gains(void)
{
	const u16 *gain = tx_isp_t20_awb_u16_table(
		T20_CAL_STATIC_WB, 1, 4);

	if (!gain || gain[0] < 0x40 || gain[0] > 0xfff ||
	    gain[1] < 0x40 || gain[1] > 0xfff ||
	    gain[2] < 0x40 || gain[2] > 0xfff ||
	    gain[3] < 0x40 || gain[3] > 0xfff)
		return false;
	if (!t20_simple_awb_initialized) {
		t20_simple_awb_gain_00 = gain[0];
		t20_simple_awb_gain_01 = gain[1];
		t20_simple_awb_gain_10 = gain[2];
		t20_simple_awb_gain_11 = gain[3];
		t20_simple_awb_initialized = true;
	}
	t20_awb_last_gain_00 = t20_simple_awb_gain_00;
	t20_awb_last_gain_01 = t20_simple_awb_gain_01;
	t20_awb_last_gain_10 = t20_simple_awb_gain_10;
	t20_awb_last_gain_11 = t20_simple_awb_gain_11;
	tx_isp_t20_awb_write_gains();
	return true;
}

/*
 * openimp #246: pick the CCM pair for the colour temperature ct like the OEM
 * AWB state machine (AWB_fsm_process_state steps 9/0xa):
 * awb_detect_light_source (libt20-firmware 0x25a0: CT at fsm+1912 < 3426 -> A,
 * < 4501 -> D40, else D50) and awb_process_light_source (0x25d0: after
 * fsm+1944 = 15 stable calls it writes the CCM ctx dev+3908..3913 =
 * ccm +92..+97: new/old light, to/from matrix, 35-step blend).  The compact
 * AWB skipped both, so the CCM stayed on the D50 matrix of
 * color_matrix_fsm_clear() (ccm +94 = 3) at every CT.
 */
static inline uint16_t *t20_awb_lut16(int32_t id);

static void tx_isp_t20_awb_light_source(int32_t *awb_fsm, u32 ct)
{
	if (!awb_fsm[0])
		return;
	*(s32 *)((u8 *)(uintptr_t)awb_fsm[0] + 0xec0) = ct;
	*(s32 *)((u8 *)awb_fsm + 1912) = ct;
	awb_detect_light_source(awb_fsm);
	awb_process_light_source(awb_fsm);
	t20_ccm_last_light_source = *((u8 *)(uintptr_t)awb_fsm[0] + 0xee8 + 92);
}

/*
 * openimp #262: colour temperature of the manual / preset gains as the OEM
 * awb_calc_avg_weighted_gr_gb_mesh in MANUAL (libt20-firmware 0x248c..0x2524):
 * CT = 1e6 / AWB_mesh(0xffff / R, 0xffff / B) over the RG_POS (226) / BG_POS
 * (251) axes and the CT mesh (214), R/B = the manual gains in Q8
 * (fsm+24/+26 = stab.global_awb_red_gain/[50] << 1, awb_normalise), 0 -> 0xffff.
 */
static u32 tx_isp_t20_awb_manual_ct(u32 red_q8, u32 blue_q8)
{
	u32 red = red_q8 ? 0xffffU / red_q8 : 0xffffU;
	u32 blue = blue_q8 ? 0xffffU / blue_q8 : 0xffffU;
	int32_t mesh = AWB_mesh(red, blue, (int16_t *)t20_awb_lut16(226),
				(int16_t *)t20_awb_lut16(251), t20_awb_lut16(214));

	return mesh > 0 ? 1000000U / (u32)mesh : 0;
}

/*
 * CT of an AWB point (mesh R/G, B/G) from the IQ CT mesh, and the CCM/shading
 * light source for it.
 */
static void t20_awb_ct_update(int32_t *awb_fsm, const u16 *rg_pos,
			      const u16 *bg_pos, const u16 *ct_mesh,
			      u32 average_rg, u32 average_bg)
{
	u32 x_index = 13;
	u32 y_index = 13;
	u32 x_fraction;
	u32 y_fraction;
	u32 row0;
	u32 row1;
	u32 mired;
	u32 i;

	/*
	 * #1954: a point outside the axes takes the value at the axis end, as
	 * stock AWB_mesh.isra.1 does (sltu clamps at 0x2ba04, 0x2ba4c, 0x2ba8c,
	 * 0x2bad0).  Unclamped, the u32 fractions below wrapped and the CT
	 * became 0 or 0xffff.
	 */
	if (average_rg < rg_pos[0])
		average_rg = rg_pos[0];
	if (average_rg > rg_pos[14])
		average_rg = rg_pos[14];
	if (average_bg < bg_pos[0])
		average_bg = bg_pos[0];
	if (average_bg > bg_pos[14])
		average_bg = bg_pos[14];

	for (i = 0; i < 14; i++) {
		if (average_rg <= rg_pos[i + 1]) {
			x_index = i;
			break;
		}
	}
	for (i = 0; i < 14; i++) {
		if (average_bg <= bg_pos[i + 1]) {
			y_index = i;
			break;
		}
	}
	x_fraction = ((average_rg - rg_pos[x_index]) << 8) /
		max_t(u32, 1, rg_pos[x_index + 1] - rg_pos[x_index]);
	y_fraction = ((average_bg - bg_pos[y_index]) << 8) /
		max_t(u32, 1, bg_pos[y_index + 1] - bg_pos[y_index]);
	row0 = (ct_mesh[y_index * 15 + x_index] *
		 (256 - x_fraction) +
		 ct_mesh[y_index * 15 + x_index + 1] * x_fraction +
		 128) >> 8;
	row1 = (ct_mesh[(y_index + 1) * 15 + x_index] *
		 (256 - x_fraction) +
		 ct_mesh[(y_index + 1) * 15 + x_index + 1] *
		 x_fraction + 128) >> 8;
	mired = (row0 * (256 - y_fraction) +
		 row1 * y_fraction + 128) >> 8;
	if (mired)
		t20_simple_awb_color_temperature = min_t(u32,
			1000000U / mired, 0xffff);
	tx_isp_t20_awb_light_source(awb_fsm, t20_simple_awb_color_temperature);
}

/*
 * openimp #1092: as the vendor, the AWB-statistics interrupt only reads the
 * statistics (OEM awb_read_statistics: 225 zones, two words each) and the
 * calculation runs in the firmware thread.  The compact AWB did its whole
 * zone calculation (mesh lookups, divisions, CT, gains) in hard IRQ.  The
 * IRQ now snapshots the zones and wakes the thread, which runs
 * tx_isp_t20_simple_awb_thread() after each apical_process() pass and
 * re-arms the statistics interrupt afterwards, so the snapshot cannot be
 * overwritten while it is used.  With a parked firmware thread
 * (t20_simple_ae=1 and t20_simple_awb=1) the calculation stays in the IRQ.
 */

/* dn_vis on the compact AWB: the same zone read as its loop below (ratio inverse of the scaled raw, population) */
static noinline void t20_dn_vis_simple(const u32 *zone_stats)
{
	unsigned int zone;

	for (zone = 0; zone < 225; zone++) {
		u32 packed = zone_stats ? zone_stats[zone * 2] : APICAL_READ_32(0x8740 + zone * 8);
		u32 population = zone_stats ? zone_stats[zone * 2 + 1] : APICAL_READ_32(0x8744 + zone * 8);
		u32 raw_rg = packed & 0xfff, raw_bg = (packed >> 16) & 0xfff;
		u32 srg = (raw_rg * t20_simple_awb_red_q8) >> 8, sbg = (raw_bg * t20_simple_awb_blue_q8) >> 8;

		if (!raw_rg || !raw_bg || raw_rg == 0xfff || raw_bg == 0xfff || !srg || !sbg)
			population = 0;
		tx_isp_dn_vis_apical_zone(&t20_dn_vis_zones, zone, population ? 0xffffU / srg : 0,
					  population ? 0xffffU / sbg : 0, population);
	}
	tx_isp_dn_vis_apical_frame(&t20_dn_vis_zones, 225);
}

static void tx_isp_t20_simple_awb_update(int32_t *awb_fsm, const u32 *zone_stats)
{
	unsigned long irq_flags;
	bool static_ok;
	const u16 *static_wb;
	const u16 *rg_pos;
	const u16 *bg_pos;
	const u16 *weight_mesh;
	const u16 *light_source_mesh;
	const u16 *light_sources;
	const u16 *ct_mesh;
	const u8 *average_coefficient;
	u32 light_source_count;
	u32 low_rg, high_rg, low_bg, high_bg;
	u64 weighted_rg = 0;
	u64 weighted_bg = 0;
	u64 total_weight = 0;
	u32 accepted_population = 0;
	u32 active_zones = 0;
	u32 all_zone_rg = 0;
	bool no_zone = false;
	u32 average_rg;
	u32 average_bg;
	u32 coefficient;
	u32 desired_red_scale;
	u32 desired_blue_scale;
	u32 red_scale;
	u32 blue_scale;
	u32 gains[4];
	u32 minimum_gain;
	u32 zone;

	/* Static gains are the safe IQ-owned state during AE convergence.
	 * #1092: gain variables and registers are shared with the frame-start
	 * writer in the IRQ: publish them with interrupts off. */
	local_irq_save(irq_flags);
	static_ok = tx_isp_t20_awb_apply_static_gains();
	local_irq_restore(irq_flags);
	if (!static_ok)
		return;
	if (t20_simple_awb_static_only)
		return;
	/*
	 * Manual white balance and the presets (awb_mode, SYSTEM_AWB_RED/
	 * BLUE_GAIN: stab.global_manual_awb and global_awb_red/blue_gain).
	 * As OEM awb_normalise, the manual R/B gains (Q7, 128 = 1.0) replace
	 * the AWB result on top of the static gains, without statistics.
	 * The AWB result itself (red/blue_q8 and the filter sums) is kept
	 * apart, as OEM keeps its AWB gains at fsm+0x18/0x1a: it used to be
	 * overwritten with the manual gains, so back in AUTO a scene without
	 * usable zones (night/IR) held the manual gains until a module reload.
	 */
	if (stab.global_manual_awb != 0) {
		static_wb = tx_isp_t20_awb_u16_table(T20_CAL_STATIC_WB, 1, 4);
		if (!static_wb)
			return;
		red_scale = clamp_t(u32, (u32)stab.global_awb_red_gain << 1, 0x40, 0x400);
		blue_scale = clamp_t(u32, (u32)stab.global_awb_blue_gain << 1, 0x40, 0x400);
		t20_simple_awb_manual_applied = true;
		accepted_population = 0;
		average_rg = 0;
		average_bg = 0;
		/* openimp #262: the CCM follows the CT of the manual gains (OEM) */
		tx_isp_t20_awb_light_source(awb_fsm, tx_isp_t20_awb_manual_ct(
			(u32)stab.global_awb_red_gain << 1, (u32)stab.global_awb_blue_gain << 1));
		goto apply_gains;
	}
	if (t20_simple_awb_manual_applied) {
		/*
		 * Back in AUTO: as OEM awb_normalise, the AWB result applies and
		 * is reported again at once, statistics or not.  This frame's
		 * statistics were taken with the manual gains, so skip them.
		 */
		static_wb = tx_isp_t20_awb_u16_table(T20_CAL_STATIC_WB, 1, 4);
		if (!static_wb)
			return;
		t20_simple_awb_manual_applied = false;
		red_scale = t20_simple_awb_red_q8;
		blue_scale = t20_simple_awb_blue_q8;
		stab.global_awb_red_gain = (uint8_t)min_t(u32, red_scale >> 1, 0xff);
		stab.global_awb_blue_gain = (uint8_t)min_t(u32, blue_scale >> 1, 0xff);
		accepted_population = 0;
		average_rg = 0;
		average_bg = 0;
		goto apply_gains;
	}
	/*
	 * The "AE stable" start gate belongs to the compact AE only: that is
	 * the only path that sets t20_awb_feedback_ready.  The vendor AWB has
	 * no such gate, so with the OEM AE (t20_simple_ae=0) the AWB runs from
	 * the first statistics frame (openimp #609: the gate stayed closed,
	 * static WB, CT/CCM/LSC frozen).
	 */
	if (!t20_awb_feedback_ready && t20_simple_ae)
		return;

	static_wb = tx_isp_t20_awb_u16_table(T20_CAL_STATIC_WB, 1, 4);
	average_coefficient = tx_isp_t20_awb_u8_vector(
		T20_CAL_AWB_AVG_COEF, 1);
	rg_pos = tx_isp_t20_awb_u16_table(T20_CAL_RG_POS, 1, 15);
	bg_pos = tx_isp_t20_awb_u16_table(T20_CAL_BG_POS, 1, 15);
	weight_mesh = tx_isp_t20_awb_u16_table(
		T20_CAL_MESH_RGBG_WEIGHT, 15, 15);
	light_source_mesh = tx_isp_t20_awb_u16_table(
		T20_CAL_MESH_LS_WEIGHT, 15, 15);
	/*
	 * openimp #353: CALIBRATION_LIGHT_SRC is one (R/G, B/G) row per known
	 * light source; OEM awb_calc_avg_weighted_gr_gb_mesh loops over
	 * _GET_ROWS(239) rows of _GET_COLS(239) entries.  The jxf23 bin has 2
	 * rows, the jxf22 bin 4: requiring exactly 2x2 left the AWB without
	 * tables on jxf22, so the gains stayed at the static WB.
	 */
	light_source_count = _GET_ROWS(T20_CAL_LIGHT_SRC);
	light_sources = _GET_COLS(T20_CAL_LIGHT_SRC) == 2 &&
		_GET_WIDTH(T20_CAL_LIGHT_SRC) == sizeof(u16) &&
		light_source_count ?
		(const u16 *)(uintptr_t)_GET_USHORT_PTR(T20_CAL_LIGHT_SRC) :
		NULL;
	ct_mesh = tx_isp_t20_awb_u16_table(
		T20_CAL_MESH_COLOR_TEMPERATURE, 15, 15);
	if (!static_wb || !average_coefficient || !average_coefficient[0] ||
	    !rg_pos || !bg_pos || !weight_mesh || !light_source_mesh ||
	    !light_sources || !ct_mesh)
		return;
	coefficient = average_coefficient[0];
	/* OEM: the accepted box spans the mesh axes and every light source */
	low_rg = rg_pos[0];
	high_rg = rg_pos[14];
	low_bg = bg_pos[0];
	high_bg = bg_pos[14];
	for (zone = 0; zone < light_source_count; zone++) {
		low_rg = min_t(u32, low_rg, light_sources[zone * 2]);
		high_rg = max_t(u32, high_rg, light_sources[zone * 2]);
		low_bg = min_t(u32, low_bg, light_sources[zone * 2 + 1]);
		high_bg = max_t(u32, high_bg, light_sources[zone * 2 + 1]);
	}

	/*
	 * OEM T20 awb_read_statistics() adds the 0x8000 statistics-bank base
	 * before reading 225 two-word zones.  The recovered C lost that term;
	 * 0x740 is configuration space, while live AWB zones begin at 0x8740.
	 */
	if (unlikely(ACCESS_ONCE(dn_vis)))	/* #1307 oimp_dn_plus observer (read-only), default off */
		t20_dn_vis_simple(zone_stats);
	tx_isp_awb_apical_gw_begin(&t20_awb_gw);
	for (zone = 0; zone < 225; zone++) {
		u32 packed = zone_stats ? zone_stats[zone * 2] :
			APICAL_READ_32(0x8740 + zone * 8);
		u32 population = zone_stats ? zone_stats[zone * 2 + 1] :
			APICAL_READ_32(0x8744 + zone * 8);
		u32 raw_rg = packed & 0xfff;
		u32 raw_bg = (packed >> 16) & 0xfff;
		u32 scaled_rg;
		u32 scaled_bg;
		u32 mesh_rg;
		u32 mesh_bg;
		u32 mesh_weight;
		u32 i;

		/* #358: OEM awb_read_statistics() inverse of every zone, for
		 * the no-zone fallback below (a 0 product reads as 1) */
		all_zone_rg += 0xffffU / max_t(u32, 1,
			((raw_rg * t20_simple_awb_red_q8) >> 8) & 0xffff);
		if (population <= 0x100 || !raw_rg || !raw_bg ||
		    raw_rg == 0xfff || raw_bg == 0xfff)
			continue;
		scaled_rg = (raw_rg * t20_simple_awb_red_q8) >> 8;
		scaled_bg = (raw_bg * t20_simple_awb_blue_q8) >> 8;
		if (!scaled_rg || !scaled_bg)
			continue;
		mesh_rg = 0xffffU / scaled_rg;
		mesh_bg = 0xffffU / scaled_bg;
		if (awb_gw_fallback & 1)	/* #1133 C2, default off */
			tx_isp_awb_apical_gw_zone(&t20_awb_gw, mesh_rg, mesh_bg,
				mesh_rg >= low_rg && mesh_rg <= high_rg && mesh_bg >= low_bg && mesh_bg <= high_bg);
		if (mesh_rg < low_rg || mesh_rg > high_rg ||
		    mesh_bg < low_bg || mesh_bg > high_bg)
			continue;

		mesh_weight = tx_isp_t20_awb_mesh_lookup(rg_pos, bg_pos,
			weight_mesh, mesh_rg, mesh_bg);
		for (i = 0; i < light_source_count; i++) {
			u32 source_weight = tx_isp_t20_awb_known_source_weight(
				light_source_mesh, mesh_rg, mesh_bg,
				light_sources[i * 2], light_sources[i * 2 + 1]);

			/* Match OEM's minimum and +15 replacement hysteresis. */
			if (source_weight >= 20 && source_weight > mesh_weight + 15)
				mesh_weight = source_weight;
		}
		if (mesh_weight < 0x3c)
			continue;
		mesh_weight = tx_isp_awb_apical_satw(awb_sat_weight, mesh_weight, mesh_rg, mesh_bg);	/* #1133 C, default off */
		/* OEM uses population as a validity gate, not an averaging weight. */
		weighted_rg += (u64)mesh_weight * mesh_rg;
		weighted_bg += (u64)mesh_weight * mesh_bg;
		total_weight += mesh_weight;
		accepted_population += population;
		active_zones++;
	}
	if (!active_zones || !total_weight) {
		/*
		 * openimp #358: no zone counted (IR night: every zone outside the
		 * light-source box or under the mesh weight).  This returned and
		 * held the gains of whatever scene came before, so the IR scene
		 * ran at a history-dependent WB (and CT-selected shading bank);
		 * the AE histogram is taken after both, and the AE settled
		 * 7-17 % off the vendor.  OEM awb_calc_avg_weighted_gr_gb_mesh
		 * (libt20-firmware 3.12.0, weight sum 0): the mean inverse R/G
		 * of all zones above the IQ point table 224[row] (row = table
		 * 216[0]) takes that point (with table 228[row] for B/G), else
		 * 256/256, and the gains follow it as for counted zones.
		 */
		const u16 *row_table = (const u16 *)(uintptr_t)
			_GET_USHORT_PTR(216);
		const u16 *point_rg = (const u16 *)(uintptr_t)
			_GET_USHORT_PTR(224);
		const u16 *point_bg = (const u16 *)(uintptr_t)
			_GET_USHORT_PTR(228);
		u32 row = row_table && _GET_WIDTH(216) == sizeof(u16) &&
			_GET_LEN(216) ? row_table[0] : 0xffff;

		average_rg = 256;
		average_bg = 256;
		if (point_rg && point_bg &&
		    _GET_WIDTH(224) == sizeof(u16) &&
		    _GET_WIDTH(228) == sizeof(u16) &&
		    row < _GET_LEN(224) && row < _GET_LEN(228) &&
		    point_rg[row] < all_zone_rg / 225) {
			average_rg = point_rg[row];
			average_bg = point_bg[row];
		}
		accepted_population = 0;
		no_zone = true;
		t20_awb_fallback_updates++;
	} else {
		average_rg = div64_u64(weighted_rg + total_weight / 2,
				       total_weight);
		average_bg = div64_u64(weighted_bg + total_weight / 2,
				       total_weight);
	}
	{
		/* #1133 C2: gray world first (awb_gw_fallback bit 0), else the hold point (bit 1 or awb_hold_last) */
		bool gw_ok = no_zone && tx_isp_awb_apical_gw_point(awb_gw_fallback, &t20_awb_gw, &average_rg, &average_bg);

		tx_isp_awb_hold_point(awb_hold_last || (awb_gw_fallback & 2), no_zone && !gw_ok, &average_rg, &average_bg,
				      &t20_awb_hold);	/* #1133 A' */
	}
	/* #358: as OEM (CT from the fifo-smoothed point, get_point()), the
	 * fallback point takes its CT after the filter below: per update it
	 * flips with the zone mean around table 224[row] (2865 K / 5000 K on
	 * jxh42 IR), which toggled the CCM and the shading bank every frame. */
	if (!no_zone)
		t20_awb_ct_update(awb_fsm, rg_pos, bg_pos, ct_mesh,
				  average_rg, average_bg);

	desired_red_scale = clamp_t(u32,
		0xffffU / max_t(u32, 1, average_rg), 0x40, 0x400);
	desired_blue_scale = clamp_t(u32,
		0xffffU / max_t(u32, 1, average_bg), 0x40, 0x400);
	if (!t20_simple_awb_red_target_sum &&
	    !t20_simple_awb_blue_target_sum) {
		t20_simple_awb_red_target_sum =
			coefficient * desired_red_scale;
		t20_simple_awb_blue_target_sum =
			coefficient * desired_blue_scale;
	} else {
		t20_simple_awb_red_target_sum += desired_red_scale -
			t20_simple_awb_red_target_sum / coefficient;
		t20_simple_awb_blue_target_sum += desired_blue_scale -
			t20_simple_awb_blue_target_sum / coefficient;
	}
	t20_simple_awb_red_q8 = clamp_t(u32,
		(t20_simple_awb_red_target_sum + coefficient / 2) / coefficient,
		0x40, 0x400);
	t20_simple_awb_blue_q8 = clamp_t(u32,
		(t20_simple_awb_blue_target_sum + coefficient / 2) / coefficient,
		0x40, 0x400);
	/* As OEM awb_normalise in AUTO: report the AWB R/B gains (Q7) where
	 * SYSTEM_AWB_RED/BLUE_GAIN and GetWB read them. */
	stab.global_awb_red_gain = (uint8_t)min_t(u32, t20_simple_awb_red_q8 >> 1, 0xff);
	stab.global_awb_blue_gain = (uint8_t)min_t(u32, t20_simple_awb_blue_q8 >> 1, 0xff);
	if (no_zone)
		t20_awb_ct_update(awb_fsm, rg_pos, bg_pos, ct_mesh,
				  0xffffU / t20_simple_awb_red_q8,
				  0xffffU / t20_simple_awb_blue_q8);
	red_scale = t20_simple_awb_red_q8;
	blue_scale = t20_simple_awb_blue_q8;

apply_gains:
	gains[0] = ((u32)static_wb[0] * red_scale + 0x80) >> 8;
	gains[1] = static_wb[1];
	gains[2] = static_wb[2];
	gains[3] = ((u32)static_wb[3] * blue_scale + 0x80) >> 8;
	minimum_gain = min(min(gains[0], gains[1]), min(gains[2], gains[3]));
	if (!minimum_gain)
		return;
	gains[0] = clamp_t(u32,
		(gains[0] * 0x100U + minimum_gain / 2) / minimum_gain,
		0x40, 0xfff);
	gains[1] = clamp_t(u32,
		(gains[1] * 0x100U + minimum_gain / 2) / minimum_gain,
		0x40, 0xfff);
	gains[2] = clamp_t(u32,
		(gains[2] * 0x100U + minimum_gain / 2) / minimum_gain,
		0x40, 0xfff);
	gains[3] = clamp_t(u32,
		(gains[3] * 0x100U + minimum_gain / 2) / minimum_gain,
		0x40, 0xfff);
	local_irq_save(irq_flags);	/* #1092: one consistent set of four */
	t20_simple_awb_gain_00 = gains[0];
	t20_simple_awb_gain_01 = gains[1];
	t20_simple_awb_gain_10 = gains[2];
	t20_simple_awb_gain_11 = gains[3];
	t20_awb_last_population = accepted_population;
	t20_awb_last_rg = average_rg;
	t20_awb_last_bg = average_bg;
	t20_awb_last_red_q8 = red_scale;
	t20_awb_last_blue_q8 = blue_scale;
	t20_awb_last_gain_00 = gains[0];
	t20_awb_last_gain_01 = gains[1];
	t20_awb_last_gain_10 = gains[2];
	t20_awb_last_gain_11 = gains[3];
	t20_awb_last_color_temperature = t20_simple_awb_color_temperature;
	tx_isp_t20_awb_write_gains();
	local_irq_restore(irq_flags);
	/*
	 * Consume the active saturation and CCM calibrations for this CT.
	 * OEM AWB_fsm_process_interrupt only reads the statistics; the CCM
	 * update runs in the firmware thread (colour-matrix FSM, frame-end
	 * event 11).  Only a parked thread leaves it to this interrupt path;
	 * otherwise the irq would preempt the thread's color_matrix_update
	 * and tear the CCM / LSC state (openimp #657).
	 */
	if (awb_fsm[0] && tx_isp_t20_fw_parked()) {
		color_matrix_update((int32_t *)((u8 *)(uintptr_t)awb_fsm[0] +
			0xee8));
		t20_ccm_awb_updates++;
	}
	t20_simple_awb_updates++;
	if (t20_trace_events && (t20_simple_awb_updates <= 12 ||
				 !(t20_simple_awb_updates & 0x1f)))
		printk(KERN_INFO
		       "T20AWB calibrated zones=%u population=%u mesh=%u/%u ct=%u scale=%u/%u gain=%u/%u/%u/%u update=%u\n",
		       active_zones, accepted_population, average_rg, average_bg,
		       t20_simple_awb_color_temperature,
		       red_scale, blue_scale,
		       gains[0], gains[1], gains[2], gains[3],
		       t20_simple_awb_updates);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002cdf8 origin=model_output original=AWB_fsm_process_interrupt */
int32_t AWB_fsm_process_interrupt(int32_t *fsm_ptr, char irq)
{
	struct t20_fsm_awb *fsm = (struct t20_fsm_awb *)fsm_ptr;
	int32_t isp;

	if ((irq & 0xff) != 4)
		return 4;
	t20_awb_irq4++;
	if (t20_simple_awb) {
		if (!tx_isp_t20_fw_may_park()) {
			/* #1092: read here, calculate in the firmware thread */
			struct t20_isp_ctx *ctx = (struct t20_isp_ctx *)fsm->hdr.isp;
			u32 zone;

			for (zone = 0; zone < 225; zone++) {
				t20_simple_awb_zone_stats[zone * 2] =
					APICAL_READ_32(0x8740 + zone * 8);
				t20_simple_awb_zone_stats[zone * 2 + 1] =
					APICAL_READ_32(0x8744 + zone * 8);
			}
			t20_simple_awb_pending_fsm = fsm_ptr;
			return raise_semaphore((uintptr_t)&ctx->fw->event_sem);
		}
		tx_isp_t20_simple_awb_update(fsm_ptr, NULL);
		return AWB_request_interrupt(fsm_ptr, 1 << 4);
	}

	awb_read_statistics(fsm_ptr);
	isp = (int32_t)(uintptr_t)fsm->hdr.isp;
	return apical_isp_raise_event((void *)(uintptr_t)isp, 4);
}

/*
 * openimp #1092: the compact AWB calculation for the statistics the IRQ
 * took; called by the firmware thread after every apical_process() pass.
 * A frozen firmware keeps the request until it runs again (the vendor
 * thread does not process events while frozen either).
 * openimp #1123 F4 (vendor-equal, kept): compact AWB and the statistics
 * IRQ re-arm stop while global_freeze_firmware is set.  Stock
 * tx-isp-t10.ko: apical_fw_process 0x153c4 lbu of the freeze flag, 0x153d4
 * bnez skips apical_isp_process_events; the AWB statistics IRQ is only
 * re-armed by AWB_request_interrupt from AWB_fsm_switch_state
 * (0x271e8/0x2724c), i.e. from that event processing.  So the vendor AWB
 * also stops while frozen; the pre-#1092 IRQ-side calculation was the
 * deviation.
 */
void tx_isp_t20_simple_awb_thread(void)
{
	int32_t *fsm = ACCESS_ONCE(t20_simple_awb_pending_fsm);

	if (!fsm || stab.global_freeze_firmware)
		return;
	t20_simple_awb_pending_fsm = NULL;
	tx_isp_t20_simple_awb_update(fsm, t20_simple_awb_zone_stats);
	t20_simple_awb_thread_runs++;
	AWB_request_interrupt(fsm, 1 << 4);
}

/* #1092: drop a request of a previous run (called before the thread starts) */
void tx_isp_t20_simple_awb_thread_reset(void)
{
	t20_simple_awb_pending_fsm = NULL;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002ce4c origin=model_output original=awb_zones_calculate */
/* stock 0x2c4ec is an empty function: no zone work in software */
int32_t awb_zones_calculate(void)
{
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002ce54 origin=model_output original=compute_weight */
int32_t compute_weight(int32_t ratio, int32_t offset, void *valid_flags, int32_t *weights, void *factors, void *fsm)
{
	uint16_t count = *(uint16_t *)((char *)fsm + 16);
	uint16_t *zone = (uint16_t *)((char *)fsm + 88);
	uint8_t *valid = valid_flags;
	uint8_t *factor = factors;
	int32_t i;

	for (i = 0; (uint16_t)i < count; i++, zone += 4, weights++) {
		int32_t product;
		int32_t sign;
		int32_t limit;

		if (zone[0] == 0 || zone[1] == 0 || offset == 0x100)
			continue;
		product = (zone[0] - ratio) * (ratio - 0x100);
		sign = product < 0 ? -1 : 1;
		if (!valid[i]) {
			*weights = 0;
			continue;
		}
		/* firmware 0xff8: |product| / (256 - offset), unsigned */
		limit = sign * (int32_t)((uint32_t)((product ^ (product >> 31)) -
				(product >> 31)) / (uint32_t)(0x100 - offset)) + offset;
		if ((uint32_t)zone[1] < (uint32_t)limit)
			*weights = 0;
		else
			*weights *= factor[i];
	}
	return i;
}

/*
 * awb_calc_avg_weighted_gr_gb_mesh, written from libt20-firmware 3.12.0
 * (0x1064..0x2588).  The firmware keeps the per-zone arrays in a 3 KiB
 * stack frame; they live here in static storage (the AWB state machine
 * runs in the single firmware event worker), indexed and initialised
 * exactly like the firmware's.
 */
static uint32_t t20_awb_weight[225];		/* sp+24 */
static uint16_t t20_awb_zone_bg[225];		/* sp+924 */
static uint16_t t20_awb_zone_rg[225];		/* sp+1376 */
static uint8_t t20_awb_in_box[225];		/* sp+1828 */
static uint8_t t20_awb_share_b[225];		/* sp+2056 */
static uint8_t t20_awb_share_a[225];		/* sp+2284 */
static uint8_t t20_awb_near_source0[225];	/* sp+2512 */
static uint8_t t20_awb_valid[225];		/* sp+2740 */

static inline uint16_t *t20_awb_lut16(int32_t id)
{
	return (uint16_t *)(uintptr_t)_GET_USHORT_PTR(id);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002cf34 origin=model_output original=awb_calc_avg_weighted_gr_gb_mesh */
T20_NO_STORE_MERGE int32_t awb_calc_avg_weighted_gr_gb_mesh(uintptr_t awb_fsm)
{
	uint8_t *fsm = (uint8_t *)awb_fsm;
	uint8_t *isp = *(uint8_t **)fsm;
	struct t20_fsm_awb *awb = (void *)fsm;
	struct t20_isp_ctx *isp_ctx = (void *)isp;
	uint32_t *weight = t20_awb_weight;
	uint8_t *valid = t20_awb_valid;
	uint32_t stat0 = APICAL_READ_32(0x870);
	uint32_t stat1 = APICAL_READ_32(0x870);
	uint32_t cols = _GET_COLS(239);
	uint16_t *sources = t20_awb_lut16(239);
	uint32_t gain, ct, scale_a, scale_b, zones, sum_a, sum_b, sum, near0;
	uint32_t counted;
	uint32_t avg_a, avg_b, rg_sum, bg_sum, i, k;
	int32_t lo_rg, lo_bg, hi_rg, hi_bg;
	int high_ct_shift = 0;
	int mode;
	struct t20_awb_point point;
	uint16_t *axis;
	uint32_t *gains;
	uint32_t *cts;
	uint32_t len;
	uint8_t idx;
	enum {
		AWB_ZONE_BYTES = sizeof(struct t20_awb_stat_zone),
		AWB_ZONE_FIRST = offsetof(struct t20_awb_stats_view, zones) /
				 AWB_ZONE_BYTES,
		AWB_TRACE_ZONE = 112,
	};
#define AWB_ZONE(i) \
	((struct t20_awb_stat_zone *)(fsm + \
	 ((i) + AWB_ZONE_FIRST) * AWB_ZONE_BYTES))
#define AWB_ZONE_RG(i) \
	(*(uint16_t *)(fsm + offsetof(struct t20_awb_stats_view, zones) + \
	 offsetof(struct t20_awb_stat_zone, inv_r) + \
	 (i) * AWB_ZONE_BYTES))
#define AWB_ZONE_BG(i) \
	(*(uint16_t *)(fsm + offsetof(struct t20_awb_stats_view, zones) + \
	 offsetof(struct t20_awb_stat_zone, inv_b) + \
	 (i) * AWB_ZONE_BYTES))
#define AWB_ZONE_COUNT(i) \
	(*(uint32_t *)(fsm + offsetof(struct t20_awb_stats_view, zones) + \
	 offsetof(struct t20_awb_stat_zone, count) + \
	 (i) * AWB_ZONE_BYTES))
#define AWB_FIELD(type, field) \
	(*(type *)(fsm + offsetof(struct t20_fsm_awb, field)))
#define AWB_BYTE(field) \
	(*(uint8_t *)(fsm + offsetof(struct t20_fsm_awb, field)))

	awb->zone_count = (uint16_t)(((stat1 & 0xff00) >> 8) * (stat0 & 0xff));
	zones = awb->zone_count;
	if (zones >= 226)
		return 0;
	for (i = 0; (uint16_t)i < zones; i++) {
		weight[i] = 0;
		valid[i] = 0;
		t20_awb_near_source0[i] = 0;
		t20_awb_in_box[i] = 1;
		t20_awb_share_b[i] = 0;
		t20_awb_share_a[i] = 0;
	}

	/* colour-temperature limit from the sensor gain (tables 151 -> 243) */
	gain = (uint32_t)isp_ctx->cmos.exposure_log2;
	idx = (uint8_t)_GET_HDR_TABLE_INDEX(151, isp_ctx->general.wdr_mode);
	gains = (uint32_t *)(uintptr_t)_GET_UINT_PTR(idx);
	cts = (uint32_t *)(uintptr_t)_GET_UINT_PTR(243);
	len = _GET_LEN(idx);
	if (gain < gains[0]) {
		ct = (uint16_t)cts[0];
	} else if (!(gain < gains[len - 1])) {
		ct = (uint16_t)cts[len - 1];
	} else {
		for (k = 1; k < len; k = (uint16_t)(k + 1))
			if (gain < gains[k])
				break;
		ct = (uint16_t)interpl(gain, gains[k - 1], cts[k - 1],
				       gains[k], cts[k]);
	}
	if (ct < 5001) {
		scale_a = luts_fetch(ct, t20_awb_lut16(250)[0],
				     t20_awb_lut16(252)[0],
				     t20_awb_lut16(244)[0], t20_awb_lut16(253),
				     (uint16_t)_GET_LEN(253));
		scale_b = luts_fetch(ct, t20_awb_lut16(231)[0],
				     t20_awb_lut16(246)[0],
				     t20_awb_lut16(227)[0], t20_awb_lut16(212),
				     (uint16_t)_GET_LEN(212));
	} else {
		scale_a = 99;
		scale_b = 1;
	}

	/* box around the mesh axes and the known light sources */
	axis = t20_awb_lut16(226);
	len = _GET_LEN(226);
	lo_rg = axis[0] < sources[0] ? axis[0] : sources[0];
	hi_rg = axis[len - 1] < sources[0] ? sources[0] : axis[len - 1];
	axis = t20_awb_lut16(251);
	len = _GET_LEN(251);
	lo_bg = axis[0] < sources[1] ? axis[0] : sources[1];
	hi_bg = axis[len - 1] < sources[1] ? sources[1] : axis[len - 1];
	for (k = 1; k < _GET_ROWS(239); k = (uint16_t)(k + 1)) {
		int32_t rg = sources[k * cols];
		int32_t bg = sources[k * cols + 1];

		if (rg < lo_rg)
			lo_rg = rg;
		if (bg < lo_bg)
			lo_bg = bg;
		if (hi_rg < rg)
			hi_rg = rg;
		if (hi_bg < bg)
			hi_bg = bg;
	}

	/* per-zone mesh weight and light-source shares */
	counted = 0;
	sum_a = 0;
	sum_b = 0;
	for (i = 0; i < awb->zone_count; i = (uint16_t)(i + 1)) {
		struct t20_awb_stat_zone *zone =
			(struct t20_awb_stat_zone *)(fsm +
				(i + AWB_ZONE_FIRST) * AWB_ZONE_BYTES);
		int32_t rg = zone->inv_r;
		int32_t bg = zone->inv_b;
		int32_t best;
		uint32_t part_a, part_b, total;

		valid[i] = rg >= lo_rg && rg <= hi_rg && bg >= lo_bg &&
			   bg <= hi_bg && zone->count > 256;
		if (!valid[i])
			continue;
		best = AWB_mesh(rg, bg, (int16_t *)t20_awb_lut16(226),
				(int16_t *)t20_awb_lut16(251),
				t20_awb_lut16(238));
		for (k = 0; k < _GET_ROWS(239); k = (uint16_t)(k + 1)) {
			int32_t known = mesh_AWB_getKnownSourceLight_weight_LUT(
				(int32_t)awb_fsm, rg, bg, sources[k * cols],
				sources[k * cols + 1]);

			if (known >= 20 && best + 15 < known) {
				if (k == 0)
					t20_awb_near_source0[i] = 1;
				best = known;
			}
		}
		if (best < 0)
			best = 0;
		if (best < 60) {
			valid[i] = 0;
			continue;
		}
		weight[i] = best;
		part_a = luts_fetch(rg, t20_awb_lut16(215)[0],
				    t20_awb_lut16(225)[0],
				    t20_awb_lut16(254)[0], t20_awb_lut16(245),
				    (uint16_t)_GET_LEN(245)) * 50 * scale_a;
		part_b = luts_fetch(rg, t20_awb_lut16(236)[0],
				    t20_awb_lut16(240)[0],
				    t20_awb_lut16(229)[0], t20_awb_lut16(248),
				    (uint16_t)_GET_LEN(248)) * 50 * scale_b;
		total = part_b + part_a;
		if (total) {
			t20_awb_share_a[i] = part_a * 100 / total;
			t20_awb_share_b[i] = part_b * 100 / total;
		} else {
			t20_awb_share_a[i] = part_a * 100;
			t20_awb_share_b[i] = part_b * 100;
		}
		sum_a += t20_awb_share_a[i];
		sum_b += t20_awb_share_b[i];
		counted = (uint16_t)(counted + 1);
	}
	if (counted) {
		avg_a = (uint8_t)(sum_a / counted);
		avg_b = (uint8_t)(sum_b / counted);
	} else {
		avg_a = 50;
		avg_b = 50;
	}
	if (*(uint8_t *)(uintptr_t)_GET_UCHAR_PTR(267) == 0) {
		avg_a = 50;
		avg_b = 50;
		ct = 500;
	}
	/* Mesh share bytes overlay light_source and its first pad byte. */
	AWB_BYTE(light_source) = avg_a;
	AWB_BYTE(pad_1d) = avg_b;

	zones = awb->zone_count;
	if ((avg_a < avg_b ? avg_b - avg_a : avg_a - avg_b) < 15) {
		if (ct < 80) {
			uint16_t *lim_rg = t20_awb_lut16(224);
			uint16_t *lim_bg = t20_awb_lut16(228);
			uint32_t row = t20_awb_lut16(221)[0];

			for (i = 0; i < zones; i++) {
				struct t20_awb_stat_zone *zone = AWB_ZONE(i);

				if (valid[i] && !(zone->inv_r < lim_rg[row]) &&
				    !(lim_bg[row] < zone->inv_b))
					weight[i] *= t20_awb_share_b[i];
				else
					weight[i] = 0;
			}
		} else if (ct < 1851) {
			for (i = 0; i < zones; i++)
				weight[i] = valid[i] ? 100 * weight[i] : 0;
		} else {
			uint32_t row = t20_awb_lut16(241)[0];

			compute_weight((int32_t)(t20_awb_lut16(224)[row] + 256) >> 1,
				       (t20_awb_lut16(228)[row] + 256) >> 1,
				       valid, (int32_t *)weight,
				       t20_awb_share_a, fsm);
		}
	} else if (avg_a < avg_b) {
		for (i = 0; i < zones; i++)
			weight[i] = valid[i] ? t20_awb_share_b[i] * weight[i] : 0;
	} else {
		uint32_t bg_avg = 0;

		high_ct_shift = t20_awb_lut16(247)[0] < ct;
		for (i = 0; i != zones; i = (uint16_t)(i + 1))
			bg_avg += AWB_ZONE_BG(i);
		if (i)
			bg_avg /= i;
		if (t20_awb_lut16(247)[0] < ct && bg_avg > 256) {
			uint32_t row = t20_awb_lut16(221)[0];
			uint32_t lo = t20_awb_lut16(224)[row];
			int32_t permille;

			for (permille = 975;; ) {
				uint32_t hi = (uint16_t)(permille *
					(((int32_t)t20_awb_lut16(224)[t20_awb_lut16(241)[0]] +
					  256) >> 1) / 1000);
				uint32_t bg_hi = permille - 950 < 51 ?
					(uint16_t)(permille *
						   t20_awb_lut16(228)[row] / 1000) :
					t20_awb_lut16(228)[row];
				uint32_t acc = 0;

				for (i = 0; i < zones; i++) {
					struct t20_awb_stat_zone *zone = AWB_ZONE(i);

					t20_awb_in_box[i] = !(zone->inv_r < lo) &&
						!(hi < zone->inv_r) &&
						!(bg_hi < zone->inv_b);
					acc += valid[i] * weight[i] *
					       t20_awb_share_a[i] * t20_awb_in_box[i];
				}
				if (acc)
					break;
				permille += 20;
				if (permille == 1035)
					break;
			}
			for (i = 0; i < zones; i++)
				weight[i] = valid[i] * weight[i] *
					    t20_awb_share_a[i] * t20_awb_in_box[i];
		} else if (ct < 1851) {
			for (i = 0; i < zones; i++)
				weight[i] = valid[i] ? t20_awb_share_a[i] * weight[i] : 0;
		} else {
			uint32_t row = t20_awb_lut16(241)[0];

			compute_weight((int32_t)(t20_awb_lut16(224)[row] + 256) >> 1,
				       (t20_awb_lut16(228)[row] + 256) >> 1,
				       valid, (int32_t *)weight,
				       t20_awb_share_a, fsm);
		}
	}

	/* which zones count, and their ratios */
	zones = awb->zone_count;
	near0 = 0;
	for (i = 0; (uint16_t)i < zones; i++)
		near0 += t20_awb_near_source0[i];
	/* firmware 0x1f50: 5 keeps the zones near light source 0 only, 6
	 * drops them, 7 takes every zone in the box */
	if ((zones >> 3) < near0) {
		if (avg_a < avg_b)
			mode = ct < 901 ? 7 : 6;
		else
			mode = ct < 101 ? 7 : ct < 901 ? 5 : 6;
	} else {
		mode = near0 == 0 || ct < 901 ? 7 : 6;
	}
	for (i = 0; (uint16_t)i < zones; i++) {
		struct t20_awb_stat_zone *zone = AWB_ZONE(i);

		if (mode == 5) {
			uint32_t keep = t20_awb_near_source0[i] * valid[i];

			t20_awb_zone_rg[i] = keep * zone->inv_r;
			t20_awb_zone_bg[i] = keep * zone->inv_b;
			weight[i] *= t20_awb_near_source0[i];
		} else if (mode == 6) {
			uint32_t keep = (uint16_t)(t20_awb_in_box[i] * valid[i]);
			int32_t other = 1 - t20_awb_near_source0[i];

			t20_awb_zone_rg[i] = (uint16_t)other *
				(keep * zone->inv_r);
			t20_awb_zone_bg[i] = (uint16_t)other *
				(keep * zone->inv_b);
			weight[i] *= other;
		} else {
			uint32_t keep = (uint16_t)(t20_awb_in_box[i] * valid[i]);

			t20_awb_zone_rg[i] = keep * zone->inv_r;
			t20_awb_zone_bg[i] = keep * zone->inv_b;
		}
	}

	sum = 0;
	for (i = 0; (uint16_t)i < zones; i++)
		sum += weight[i];
	if (sum) {
		rg_sum = 0;
		bg_sum = 0;
		for (i = 0; (uint16_t)i < zones; i++) {
			rg_sum += t20_awb_zone_rg[i] * weight[i];
			bg_sum += t20_awb_zone_bg[i] * weight[i];
		}
		bg_sum /= sum;
		rg_sum /= sum;
		awb->bg_sum = bg_sum;
		awb->rg_sum = rg_sum;
	} else {
		uint32_t row = t20_awb_lut16(216)[0];

		rg_sum = 0;
		for (i = 0; i != zones; i = (uint16_t)(i + 1))
			rg_sum += AWB_ZONE_RG(i);
		if (i)
			rg_sum /= i;
		if (t20_awb_lut16(224)[row] < rg_sum) {
			rg_sum = t20_awb_lut16(224)[row];
			bg_sum = t20_awb_lut16(228)[row];
		} else {
			rg_sum = 256;
			bg_sum = 256;
		}
	}

	if (high_ct_shift && t20_awb_lut16(230)[2]) {
		rg_sum = t20_awb_lut16(230)[0] * rg_sum / t20_awb_lut16(230)[2];
		bg_sum = t20_awb_lut16(230)[1] * bg_sum / t20_awb_lut16(230)[2];
	}
	if (!rg_sum)
		rg_sum = awb->rg_sum;
	if (!bg_sum)
		bg_sum = awb->bg_sum;
	if (rg_sum && bg_sum)
		fifo_push(0xffff / rg_sum, 0xffff / bg_sum);
	else
		fifo_push(0, 0);

	get_point((uint16_t *)&point);
	awb->rg_avg = point.x;
	awb->bg_avg = point.y;
	if (stab.global_manual_awb == 0) {
		int32_t temperature = 0;

		if (point.x && point.y) {
			int32_t mesh = AWB_mesh(0xffff / point.x, 0xffff / point.y,
						(int16_t *)t20_awb_lut16(226),
						(int16_t *)t20_awb_lut16(251),
						t20_awb_lut16(214));

			if (mesh)
				temperature = 1000000 / mesh;
			if (high_ct_shift && temperature < 5000)
				temperature = 10000 - temperature;
			if (temperature < (int32_t)awb->color_temp_kelvin) {
				awb->red_gain = awb->rg_pos_inv;
				awb->blue_gain = awb->bg_pos_inv;
				temperature = (int32_t)awb->color_temp_kelvin;
			} else if ((int32_t)awb->inv_cct_first < temperature) {
				awb->red_gain = awb->inv_rg_first;
				awb->blue_gain = awb->inv_bg_first;
				temperature = (int32_t)awb->inv_cct_first;
			} else {
				awb->red_gain = (uint16_t)awb->rg_avg;
				awb->blue_gain = (uint16_t)awb->bg_avg;
			}
		}
		awb->color_temp = temperature;
	} else {
		int32_t red = awb->red_gain ?
			0xffff / awb->red_gain : 0xffff;
		int32_t blue = awb->blue_gain ?
			0xffff / awb->blue_gain : 0xffff;
		int32_t mesh = AWB_mesh(red, blue, (int16_t *)t20_awb_lut16(226),
					(int16_t *)t20_awb_lut16(251),
					t20_awb_lut16(214));

		awb->color_temp = mesh ? 1000000 / mesh : 0;
	}
	if (t20_trace_events) {
		static unsigned int calls, prints;

		if (calls++ % 16 == 0 && prints++ < 40) {
			uint32_t valid_zones = 0;

			for (i = 0; (uint16_t)i < zones; i++)
				valid_zones += valid[i];
			printk(KERN_INFO "T20AWB mesh zones=%u valid=%u counted=%u near0=%u share=%u/%u ctlim=%u mode=%d wsum=%u avg=%u/%u pt=%u/%u gain=%u/%u ct=%d ctrange=%d..%d manual=%u stab=%u/%u\n",
			       zones, valid_zones, counted, near0, avg_a, avg_b,
			       ct, mode, sum, rg_sum, bg_sum, point.x, point.y,
			       AWB_FIELD(uint16_t, red_gain),
			       AWB_FIELD(uint16_t, blue_gain),
			       AWB_FIELD(int32_t, color_temp),
			       AWB_FIELD(int32_t, color_temp_kelvin),
			       AWB_FIELD(int32_t, inv_cct_first),
			       stab.global_manual_awb, stab.global_awb_red_gain, stab.global_awb_blue_gain);
			printk(KERN_INFO "T20AWB zone0 rg=%u bg=%u pop=%u zone112 rg=%u bg=%u pop=%u\n",
			       AWB_ZONE_RG(0), AWB_ZONE_BG(0),
			       AWB_ZONE_COUNT(0),
			       AWB_ZONE_RG(AWB_TRACE_ZONE),
			       AWB_ZONE_BG(AWB_TRACE_ZONE),
			       AWB_ZONE_COUNT(AWB_TRACE_ZONE));
		}
	}
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002e458 origin=model_output original=awb_calc_avg_weighted_gr_gb */
int32_t awb_calc_avg_weighted_gr_gb(int32_t *stats)
{
	/* firmware 0x2588: tail call */
	return awb_calc_avg_weighted_gr_gb_mesh((uintptr_t)stats);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002e468 origin=model_output original=awb_process_temp_and_shift */
void awb_process_temp_and_shift(void)
{
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002e470 origin=model_output original=awb_detect_light_source */
int32_t awb_detect_light_source(void *fsm)
{
    struct t20_fsm_awb *awb = fsm;
    uint8_t *flag = t20_member_ptr(awb, light_source_cand);
    int32_t *color_temp = t20_member_ptr(awb, color_temp);
    int32_t temp;
    int32_t result;

    *flag = 1;
    temp = *color_temp;
    if (temp >= 3426) {
        result = (temp >= 4501) ? 3 : 2;
        *flag = (uint8_t)result;
    } else {
        result = 1;
    }
    return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002e4a0 origin=model_output original=awb_process_light_source */
int32_t awb_process_light_source(int32_t *awb_fsm)
{
#define AWB(type, field) \
	(*(type *)((char *)awb_fsm + __builtin_offsetof(struct t20_fsm_awb, field)))
#define CTX(type, field) \
	(*(type *)((char *)isp + __builtin_offsetof(struct t20_isp_ctx, field)))
	int32_t *isp = *(int32_t **)awb_fsm;	/* awb->hdr.isp */
	int32_t gain_log2 = CTX(int32_t, cmos.sensor_again_log2);
	int32_t gain_part = CTX(int32_t, cmos.sensor_dgain_log2);
	gain_log2 += gain_part;
	gain_part = CTX(int32_t, cmos.isp_dgain_log2);
	gain_log2 += gain_part;
	int32_t *threshold_ptr = _GET_USHORT_PTR(T20_CAL_CCM_ONE_GAIN_THRESHOLD);
	uint16_t threshold = *(uint16_t *)threshold_ptr;
	uint8_t light_source = AWB(uint8_t, light_source);
	int32_t gain_shifted = (int32_t)gain_log2 >> 16;
	int32_t is_bright = (gain_shifted < (int32_t)threshold) ^ 1;
	int32_t result;
	int32_t hold_frames = AWB(int32_t, light_source_hold_frames);
	uint8_t new_counter = 0;
	uint8_t new_ccm = 0;

	if (light_source < 0x3d) {
		uint8_t candidate = AWB(uint8_t, light_source_cand);
		uint8_t reported = AWB(uint8_t, reported_light_source);

		if (candidate != reported) {
			AWB(uint8_t, light_source_hold_counter) = 0;
			result = candidate;
		} else {
			uint8_t applied_source = CTX(uint8_t, color_matrix.applied_light_source);
			uint8_t applied_ccm;
			uint8_t counter;

			/* a "break" keeps the applied source: nothing to count */
			do {
				if (applied_source != candidate) {
					counter = AWB(uint8_t, light_source_hold_counter);
				} else {
					applied_ccm = CTX(uint8_t, color_matrix.ccm_to);
					if (is_bright == 0) {
						if (applied_ccm == 0) {
							counter = AWB(uint8_t, light_source_hold_counter);
						} else {
							result = candidate;
							break;
						}
					} else {
						if (applied_ccm != 0) {
							counter = AWB(uint8_t, light_source_hold_counter);
						} else {
							result = candidate;
							break;
						}
					}
				}

				new_counter = (uint8_t)(counter + 1);
				AWB(uint8_t, light_source_hold_counter) = new_counter;

				if ((uint32_t)new_counter < (uint32_t)hold_frames) {
					result = AWB(uint8_t, light_source_cand);
				} else {
					CTX(uint8_t, color_matrix.previous_light_source) = CTX(uint8_t, color_matrix.applied_light_source);
					CTX(uint8_t, color_matrix.applied_light_source) = AWB(uint8_t, light_source_cand);
					CTX(uint8_t, color_matrix.ccm_from) = CTX(uint8_t, color_matrix.ccm_to);
					if (is_bright == 0)
						new_ccm = AWB(uint8_t, light_source_cand);
					CTX(uint8_t, color_matrix.ccm_to) = new_ccm;
					CTX(uint8_t, color_matrix.ccm_steps) = (uint8_t)(AWB(int32_t, ccm_transition_steps));
					CTX(uint8_t, color_matrix.ccm_countdown) = (uint8_t)(AWB(int32_t, ccm_transition_steps));
					result = AWB(uint8_t, light_source_cand);
				}
			} while (0);
		}
	} else {
		/* firmware 0x262c: the hold counter counts up here as well */
		new_counter = (uint8_t)(AWB(uint8_t, light_source_hold_counter) + 1);
		AWB(uint8_t, light_source_hold_counter) = new_counter;

		if ((uint32_t)new_counter < (uint32_t)hold_frames) {
			result = AWB(uint8_t, light_source_cand);
		} else {
			CTX(uint8_t, color_matrix.previous_light_source) = CTX(uint8_t, color_matrix.applied_light_source);
			CTX(uint8_t, color_matrix.applied_light_source) = AWB(uint8_t, light_source_cand);
			CTX(uint8_t, color_matrix.ccm_from) = CTX(uint8_t, color_matrix.ccm_to);
			if (is_bright == 0)
				new_ccm = AWB(uint8_t, light_source_cand);
			CTX(uint8_t, color_matrix.ccm_to) = new_ccm;
			CTX(uint8_t, color_matrix.ccm_countdown) = (uint8_t)(AWB(int32_t, ccm_transition_steps));
			result = AWB(uint8_t, light_source_cand);
		}
	}

	AWB(uint8_t, reported_light_source) = (uint8_t)result;
	return result;
#undef CTX
#undef AWB
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002e5fc origin=model_output original=awb_update */
int32_t awb_update(void)
{
	int32_t status = 0;

	if (status)
		status = 1;

	return status;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002e604 origin=model_output original=awb_normalise */
/*
 * As libt20-firmware 3.12.0 awb_mesh_NBP_func.c.o awb_normalise (0x2734).
 * The recovered version shadowed the global stab with a local pointer
 * (&stab + 0xc pointed into the stack), took the gain offsets 0x31/0x32
 * relative to that instead of to stab and did byte offsets in int32_t
 * units, so the manual AWB flag (stab.global_manual_awb, +12) was never
 * seen: MANUAL and the presets 2..8 left the auto gains in place.
 *
 * arg1 is the AWB fsm: u16 sensor/static gains at +0x770..+0x776, the AWB
 * R/B gains (Q8, u16) at +0x18/+0x1a, the output gains (log2 Q16) at
 * +0x760..+0x76c. In manual mode stab.global_awb_red/blue_gain (+49/+50,
 * Q7) replace the AWB result; otherwise the AWB result is reported there.
 */
int32_t *awb_normalise(int32_t *fsm_words)
{
	struct t20_fsm_awb *awb = (struct t20_fsm_awb *)fsm_words;
	struct t20_isp_ctx *isp;
	int32_t gain[4];
	int32_t lowest;
	int32_t offset;
	int i;

	for (i = 0; i < 4; i++)
		gain[i] = log2_fixed_to_fixed(awb->static_gain[i], 8, 0x10);

	if (stab.global_manual_awb != 0) {
		gain[0] += log2_fixed_to_fixed(stab.global_awb_red_gain, 7, 0x10);
		gain[3] += log2_fixed_to_fixed(stab.global_awb_blue_gain, 7, 0x10);
		awb->red_gain = (uint16_t)(stab.global_awb_red_gain << 1);
		awb->blue_gain = (uint16_t)(stab.global_awb_blue_gain << 1);
	} else {
		gain[0] += log2_fixed_to_fixed(awb->red_gain, 8, 0x10);
		gain[3] += log2_fixed_to_fixed(awb->blue_gain, 8, 0x10);
		stab.global_awb_red_gain = (uint8_t)(awb->red_gain >> 1);
		stab.global_awb_blue_gain = (uint8_t)(awb->blue_gain >> 1);
	}

	/* shift all four so that the lowest gain lands on the sensor's
	 * black-level headroom */
	lowest = gain[0] < gain[3] ? gain[0] : gain[3];
	if (gain[1] < lowest)
		lowest = gain[1];
	if (gain[2] < lowest)
		lowest = gain[2];
	isp = awb->hdr.isp;
	offset = 0xc0000 - lowest -
		 log2_fixed_to_fixed(0x1000 - isp->sensor.field_da, 0, 0x10);
	for (i = 0; i < 4; i++)
		t20_member(awb, wb_log2[i]) = gain[i] + offset;
	if (t20_trace_events) {
		static unsigned int calls, prints;

		if (calls++ % 16 == 0 && prints++ < 40)
			printk(KERN_INFO "T20AWB normalise static=%u/%u/%u/%u awb=%u/%u out=%d/%d/%d/%d\n",
			       awb->static_gain[0], awb->static_gain[1],
			       awb->static_gain[2], awb->static_gain[3],
			       awb->red_gain, awb->blue_gain,
			       awb->wb_log2[0], awb->wb_log2[1],
			       awb->wb_log2[2], awb->wb_log2[3]);
	}
	return awb->wb_log2;
}

/*
 * Beyond vendor (T10/T20): safe anti-fog preset (V4L2 CUSTOM_ANTI_FOG
 * 0x98e903, IMP_ISP_Tuning_SetAntiFogAttr).
 *
 * Why the vendor path is not used.  The stock firmware command pair
 * (antifog_set_preset + antifog_mode, TALGORITHMS ids 0xe / 0xd) runs in the
 * ioctl thread and, in one go,
 *   - writes global_manual_iridix (stab.global_manual_iridix) and the strength (stab.global_iridix_strength_target)
 *     while the frame processing reads them,
 *   - rewrites the Iridix variance word 0x3c8 (two nibbles) with the block
 *     running, mid-frame,
 *   - on "off" restores the upper strength clamp (stab.global_maximum_iridix_strength) from the
 *     calibration table 0x5b through the table lookup (a lookup that does not
 *     find its table never returns, see iridix_control_strength_calculate),
 *     and never restores 0x3c8.
 * Bisected on the cameras: going back from manual to auto Iridix, and
 * restoring 0x3c8 with Iridix active, each hung a camera.  The lifted
 * preset also wrote into its own stack frame (fixed above).
 *
 * This path instead:
 *   - validates the level (0 off, 1 strong, 2 medium, 3 weak, else -EINVAL)
 *     and only stores it (two 32-bit words, no register or table access in
 *     the caller's context);
 *   - applies it in iridix_update(), the one owner of stab.global_manual_iridix/stab.global_iridix_strength_target,
 *     between two AE statistics runs: strength 0xff / 0xc0 / 0x80 as manual
 *     Iridix, the upper clamp raised to 0xff and remembered (restored from
 *     the remembered value, never from a table);
 *   - leaves the hardware alone when the Iridix block is off (the request
 *     is kept and counted, no effect);
 *   - "off" only undoes what this path did (manual Iridix back to the auto
 *     strength), and a manual Iridix the application chose itself is left
 *     as it was;
 *   - writes the variance nibbles (opt-in, module parameter
 *     t20_antifog_variance, default 0) from the frame-start commit of
 *     Iridix, the point that already writes the Iridix strength register,
 *     and puts the original value back on "off".
 * Device test pending (the host harness cannot reproduce the hangs).
 */
volatile uint32_t t20_antifog_level;
volatile uint32_t t20_antifog_gen;
volatile uint32_t t20_antifog_hw_want;	/* bit 8 pending, bit 9 enable, bits 0..7 value */
static uint32_t t20_antifog_seen_gen;
static uint32_t t20_antifog_on;		/* level applied by this path, 0 = none */
static uint8_t t20_antifog_saved_max;	/* stab.global_maximum_iridix_strength before the preset */
static uint8_t t20_antifog_prev_manual;	/* stab.global_manual_iridix before the preset */
static uint8_t t20_antifog_var_saved;
static uint8_t t20_antifog_var_valid;
uint32_t t20_antifog_variance;
uint32_t t20_antifog_ignored;		/* requests with the Iridix block off */
module_param(t20_antifog_variance, uint, 0644);
MODULE_PARM_DESC(t20_antifog_variance,
	"1: the anti-fog presets also write the Iridix variance nibbles (0x3c8) at the frame-start commit; 0 (default): strength only");
module_param(t20_antifog_ignored, uint, 0444);
MODULE_PARM_DESC(t20_antifog_ignored,
	"anti-fog requests that found the Iridix block disabled");
module_param_named(t20_antifog_level, t20_antifog_level, uint, 0444);
MODULE_PARM_DESC(t20_antifog_level,
	"last accepted anti-fog level (0 off, 1 strong, 2 medium, 3 weak)");

/* 0 on success, -EINVAL for a level above 3; the value is applied by the AE path */
int t20_antifog_request(uint32_t level)
{
	if (level > 3)
		return -EINVAL;
	t20_antifog_level = level;
	t20_antifog_gen++;
	return 0;
}

static void t20_antifog_apply(void)
{
	static const uint8_t strength[4] = { 0, 0xff, 0xc0, 0x80 };
	static const uint8_t variance[4] = { 0, 0x00, 0x44, 0x77 };
	uint32_t gen = t20_antifog_gen;
	uint32_t level;

	if (gen == t20_antifog_seen_gen)
		return;
	level = t20_antifog_level;
	t20_antifog_seen_gen = gen;
	if (level > 3)
		level = 0;

	if (level == 0) {
		if (!t20_antifog_on)
			return;
		/* manual Iridix only if this path switched it on */
		if (!t20_antifog_prev_manual)
			stab.global_manual_iridix = 0;
		if (stab.global_maximum_iridix_strength == 0xff)
			stab.global_maximum_iridix_strength = t20_antifog_saved_max;
		t20_antifog_on = 0;
		if (t20_antifog_variance)
			t20_antifog_hw_want = 0x100 | 0x00;
		return;
	}

	if (!(APICAL_READ_32(0x3c0) & 1)) {
		t20_antifog_ignored++;
		return;
	}
	if (!t20_antifog_on) {
		t20_antifog_prev_manual = stab.global_manual_iridix;
		t20_antifog_saved_max = stab.global_maximum_iridix_strength;
	}
	stab.global_iridix_strength_target = strength[level];
	stab.global_maximum_iridix_strength = 0xff;
	stab.global_manual_iridix = 1;
	t20_antifog_on = level;
	if (t20_antifog_variance)
		t20_antifog_hw_want = 0x300 | variance[level];
}

/* frame-start IRQ 0 (apical_isp_process_interrupt) */
static void t20_antifog_hw_apply(void)
{
	uint32_t want = t20_antifog_hw_want;
	uint32_t cur;

	if (!(want & 0x100))
		return;
	t20_antifog_hw_want = 0;
	if (!(APICAL_READ_32(0x3c0) & 1))
		return;
	cur = APICAL_READ_32(0x3c8);
	if (want & 0x200) {
		if (!t20_antifog_var_valid) {
			t20_antifog_var_saved = (uint8_t)cur;
			t20_antifog_var_valid = 1;
		}
		APICAL_WRITE_32(0x3c8, (cur & 0xffffff00) | (want & 0xff));
	} else if (t20_antifog_var_valid) {
		APICAL_WRITE_32(0x3c8, (cur & 0xffffff00) | t20_antifog_var_saved);
		t20_antifog_var_valid = 0;
	}
}

/*
 * Beyond vendor (T10/T20): lens-shading scale (IMP_ISP_Tuning_
 * SetMeshShadingScale, vendor libimp 3.12.0 0x62930).  The vendor function
 * writes the 3-bit "mesh scale" field of the mesh-shading register 0x380
 * (bits 2..4: reg = (reg & ~0x1c) | ((scale << 2) & 0x1c)) straight through
 * its userspace register mapping, returns 0, and -1 when tuning is not
 * enabled.  The public enum is 0..3 (L, M, H, U); the hardware field takes
 * 0..7 (default 1), larger values are refused here instead of being masked.
 *
 * The control validates the value and stores it; the write itself is done
 * at the frame-end interrupt (apical_isp_process_interrupt, bit 0), i.e.
 * between two frames, and only the 3-bit field is touched.  Like the vendor
 * register write it is lost when the firmware reloads its register sequence
 * (resolution or WDR switch): the application sends it again.
 * Device test pending (host harness: tests/t20_fw "lens-shading scale").
 */
volatile uint32_t t20_mesh_scale_req;	/* bit 8 pending, bits 0..2 value */
uint32_t t20_mesh_scale_cur = 0xff;	/* last value written, 0xff = none */
module_param(t20_mesh_scale_cur, uint, 0444);
MODULE_PARM_DESC(t20_mesh_scale_cur,
	"lens-shading scale last written by SetMeshShadingScale (255 = none)");

/* 0 on success, -EINVAL above 7 */
int t20_mesh_scale_request(uint32_t scale)
{
	if (scale > 7)
		return -EINVAL;
	t20_mesh_scale_req = 0x100 | scale;
	return 0;
}

static void t20_mesh_scale_hw_apply(void)
{
	uint32_t req = t20_mesh_scale_req;
	uint32_t cur;

	if (!(req & 0x100))
		return;
	t20_mesh_scale_req = 0;
	cur = APICAL_READ_32(0x380);
	APICAL_WRITE_32(0x380, (cur & 0xffffffe3) | ((req & 7) << 2));
	t20_mesh_scale_cur = req & 7;
}

/*
 * Beyond vendor (T10/T20): DPC and DRC strength.  The stock tuning switch
 * has no case for the TISP DPC-ratio and DRC-ratio controls the T21/T23/
 * T31 libimp sends; the hardware blocks exist (raw-frontend dynamic defect
 * pixel: threshold 0x1cc, HP-mask slope 0x1d4; Iridix: strength from
 * iridix_update()).  128 is neutral (the IQ-driven values, identical to
 * stock), so nothing changes until a ratio is set.
 *
 *  - DPC: below 128 the threshold moves towards 4095 and the slope towards
 *    0 (0 = no correction), above 128 the threshold moves towards 1 and the
 *    slope towards 4095 (same shape as the OEM T23 tisp_s_dpc_str_internal
 *    threshold scaling).
 *  - DRC: the auto Iridix strength (after the IQ min/max clamp) is scaled
 *    by ratio/128 below 128 (0 = no local tone mapping) and moves linearly
 *    towards full strength (255) above 128.  Manual Iridix (antifog/defog,
 *    DRC MANUAL) is left alone.
 */
uint32_t t20_dpc_ratio = 128;
uint32_t t20_drc_ratio = 128;
uint32_t t20_defog_floor;	/* 0 = off, else minimum auto Iridix strength */
uint16_t t20_dpc_raw_slope;
uint16_t t20_dpc_raw_thresh;
int t20_dpc_raw_valid;

static int32_t t20_dpc_scale_thresh(uint32_t v)
{
	uint32_t s = t20_dpc_ratio;

	if (s == 128)
		return v;
	if (s < 128)
		return v + ((0xfff - v) * (128 - s) >> 7);
	v = (v * (256 - s)) >> 7;
	return v ? v : 1;
}

static int32_t t20_dpc_scale_slope(uint32_t v)
{
	uint32_t s = t20_dpc_ratio;

	if (s == 128)
		return v;
	if (s < 128)
		return (v * s) >> 7;
	return v + ((0xfff - v) * (s - 128) >> 7);
}

/* Called from the tuning ioctl: re-write the registers from the last
 * gain-interpolated values so the new ratio acts before the next gain
 * change. */
void t20_dpc_apply_ratio(void)
{
	unsigned long flags;

	if (!t20_dpc_raw_valid)
		return;
	/*
	 * dynamic_dpc_strength_calculate rewrites the same two registers from
	 * the firmware's frame path: keep the read-modify-writes in one piece
	 * (interrupts off, uniprocessor), so neither tears the other's word.
	 */
	local_irq_save(flags);
	APICAL_WRITE_32(0x1d4, (APICAL_READ_32(0x1d4) & 0xfffff000) |
		(t20_dpc_scale_slope(t20_dpc_raw_slope) & 0xfff));
	APICAL_WRITE_32(0x1cc, (APICAL_READ_32(0x1cc) & 0xfffff000) |
		(t20_dpc_scale_thresh(t20_dpc_raw_thresh) & 0xfff));
	local_irq_restore(flags);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002e7e0 origin=model_output original=dynamic_dpc_strength_calculate */
int32_t dynamic_dpc_strength_calculate(int32_t *fsm)
{
    struct t20_isp_ctx *isp = (struct t20_isp_ctx *)(uintptr_t)*fsm;
    int32_t gain_again = isp->cmos.sensor_again_log2;
    int32_t gain_dgain = isp->cmos.sensor_dgain_log2;
    int32_t gain_isp = isp->cmos.isp_dgain_log2;
    int32_t reg_slope = APICAL_READ_32(0x1d4);
    int32_t reg_thresh = APICAL_READ_32(0x1cc);
    struct t20_isp_ctx *isp_now = (struct t20_isp_ctx *)(uintptr_t)*fsm;
    uint32_t wdr_mode = (uint32_t)isp_now->general.wdr_mode;
    int32_t slope;
    int32_t thresh;

    if (wdr_mode != 3) {
        int32_t slope_hdr = _GET_HDR_TABLE_INDEX(0x88, (int32_t)wdr_mode);
        struct t20_isp_ctx *isp_again = (struct t20_isp_ctx *)(uintptr_t)*fsm;
        uint32_t wdr_mode2 = (uint32_t)isp_again->general.wdr_mode;
        int32_t thresh_hdr = _GET_HDR_TABLE_INDEX(0x8d, (int32_t)wdr_mode2);
        int16_t *slope_table = (int16_t *)_GET_MOD_ENTRY16_PTR(slope_hdr);
        int32_t slope_rows = _GET_ROWS(slope_hdr);
        int16_t *thresh_table = (int16_t *)_GET_MOD_ENTRY16_PTR(thresh_hdr);
        int32_t thresh_rows = _GET_ROWS(thresh_hdr);
        int32_t sum = gain_again + gain_dgain + gain_isp;
        uint16_t shifted = (uint16_t)(sum >> 8);
        slope = (int32_t)calc_modulation_u16(shifted, slope_table, slope_rows);
        thresh = (int32_t)calc_modulation_u16(shifted, thresh_table, thresh_rows);
    } else {
        slope = reg_slope;
        thresh = reg_thresh;
    }

    t20_dpc_raw_slope = (uint16_t)(slope & 0xfff);
    t20_dpc_raw_thresh = (uint16_t)(thresh & 0xfff);
    t20_dpc_raw_valid = 1;
    slope = t20_dpc_scale_slope(t20_dpc_raw_slope);
    thresh = t20_dpc_scale_thresh(t20_dpc_raw_thresh);

    int32_t cur_slope = APICAL_READ_32(0x1d4);
    int32_t new_slope = (slope & 0xfff) | (cur_slope & 0xfffff000);
    APICAL_WRITE_32(0x1d4, (uint32_t)new_slope);

    int32_t cur_thresh = APICAL_READ_32(0x1cc);
    int32_t new_thresh = (thresh & 0xfff) | (cur_thresh & 0xfffff000);
    return APICAL_WRITE_32(0x1cc, (uint32_t)new_thresh);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002e974 origin=model_output original=stitching_error_calculate */
uint32_t stitching_error_calculate(int32_t *fsm)
{
    int32_t *base = *(int32_t **)fsm;
    uint32_t sum;
    uint32_t *entry;
    uint32_t rows;
    uint32_t mod;
    uint32_t status;

    sum = (uint32_t)base[0x2cc / 4] + (uint32_t)base[0x2d0 / 4] + (uint32_t)base[0x2d4 / 4];
    entry = _GET_MOD_ENTRY16_PTR(0xc9);
    rows = _GET_ROWS(0xc9);
    sum = (sum >> 8) & 0xffff;
    mod = calc_modulation_u16(sum, entry, rows);

    status = (uint32_t)(uint8_t)base[0x1524 / 4];

    if (status == 1 || status == 3) {
        uint32_t cur = APICAL_READ_32(0x254);
        return APICAL_WRITE_32(0x254, (cur & 0xffff0000u) | mod);
    }
    return status;
}

/* T20 APICAL spatial-denoise modulation, reconstructed from the OEM image. */
int32_t sinter_strength_calculate(struct tx_isp_t20_nr_state *state)
{
	struct tx_isp_t20_nr_owner_view *owner = state->isp;
	u16 strength;
	u16 gain = (u16)((owner->sensor_analog_gain +
		owner->sensor_digital_gain + owner->isp_digital_gain) >> 8);
	u8 log_ratio = log16(owner->exposure_ratio);

	if (stab.global_manual_sinter) {
		strength = stab.global_sinter_threshold_target;
	} else {
		int strength_idx = _GET_HDR_TABLE_INDEX(
			T20_CAL_SINTER_STRENGTH_START, owner->wdr_mode);
		int strength1_idx = _GET_HDR_TABLE_INDEX(
			T20_CAL_SINTER_STRENGTH1_START, owner->wdr_mode);
		int thresh1_idx = _GET_HDR_TABLE_INDEX(
			T20_CAL_SINTER_THRESH1_START, owner->wdr_mode);
		int thresh4_idx = _GET_HDR_TABLE_INDEX(
			T20_CAL_SINTER_THRESH4_START, owner->wdr_mode);
		const u16 *table;
		u32 value;

		table = (void *)(uintptr_t)_GET_MOD_ENTRY16_PTR(strength_idx);
		value = calc_adjust_modulation_u16(gain, stab.global_minimum_sinter_strength, stab.global_maximum_sinter_strength,
			(uintptr_t)table, _GET_ROWS(strength_idx));
		strength = min_t(u32, value, 0xff);
		stab.global_sinter_threshold_target = strength;

		table = (void *)(uintptr_t)_GET_MOD_ENTRY16_PTR(strength1_idx);
		value = calc_modulation_u16(gain, (u16 *)table,
			_GET_ROWS(strength1_idx));
		APICAL_WRITE_32(0x2b0,
			(APICAL_READ_32(0x2b0) & 0xffffff00) | (value & 0xff));

		table = (void *)(uintptr_t)_GET_MOD_ENTRY16_PTR(thresh1_idx);
		value = calc_modulation_u16(gain, (u16 *)table,
			_GET_ROWS(thresh1_idx));
		APICAL_WRITE_32(0x290,
			(APICAL_READ_32(0x290) & 0xff00ffff) |
			((value & 0xff) << 16));
		APICAL_WRITE_32(0x298,
			(APICAL_READ_32(0x298) & 0xff00ffff) |
			((value & 0xff) << 16));

		table = (void *)(uintptr_t)_GET_MOD_ENTRY16_PTR(thresh4_idx);
		value = calc_modulation_u16(gain, (u16 *)table,
			_GET_ROWS(thresh4_idx));
		APICAL_WRITE_32(0x294,
			(APICAL_READ_32(0x294) & 0xff00ffff) |
			((value & 0xff) << 16));
		APICAL_WRITE_32(0x29c,
			(APICAL_READ_32(0x29c) & 0xff00ffff) |
			((value & 0xff) << 16));
	}

	state->sinter_strength_base = strength;
	state->sinter_long = strength;
	if (owner->wdr_mode != 3)
		state->sinter_long = (s16)strength - (s16)log_ratio + 0x60;
	if (state->sinter_long < 0)
		state->sinter_long = 0;
	state->sinter_short = strength;
	return state->sinter_long;
}

uint32_t temper_strength_calculate(struct tx_isp_t20_nr_state *state)
{
	struct tx_isp_t20_nr_owner_view *owner = state->isp;
	s16 log_delta = (s16)((u16)log16(owner->exposure_ratio) - 0x60);
	u16 strength;

	if (stab.global_manual_temper) {
		strength = stab.global_temper_threshold_target;
	} else {
		const u16 *table = (void *)(uintptr_t)
			_GET_MOD_ENTRY16_PTR(T20_CAL_TEMPER_STRENGTH);
		u16 gain = (u16)((owner->sensor_analog_gain +
			owner->sensor_digital_gain + owner->isp_digital_gain) >> 8);
		u32 value = calc_adjust_modulation_u16(gain, stab.global_minimum_temper_strength, stab.global_maximum_temper_strength,
			(uintptr_t)table, _GET_ROWS(T20_CAL_TEMPER_STRENGTH));

		stab.global_temper_threshold_target = value;
		strength = min_t(u32, value, 0xff);
	}

	state->temper_strength = strength;
	state->temper_short = strength;
	state->temper_long =
		(u32)(s32)log_delta < strength ? strength - log_delta : 0;
	state->temper_scaled =
		(u8)(((u32)state->temper_factor * owner->exposure_ratio) >> 6);
	if (owner->exposure_ratio)
		state->temper_ratio = 0x3000 / owner->exposure_ratio;

	return owner->exposure_ratio;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002ee9c origin=model_output original=noise_reduction_hw_init */
int32_t noise_reduction_hw_init(void)
{
	uint32_t (*read_fn)(uint32_t) = APICAL_READ_32;
	uint32_t (*write_fn)(uint32_t, uint32_t) = APICAL_WRITE_32;
	uint32_t v;

	v = read_fn(0x2c0);
	write_fn(0x2c0, v & 0xfffffffe);
	v = read_fn(0xa00);
	return write_fn(0xa00, v & 0xfffeffff);
}

int32_t noise_reduction_initialize(void *fsm)
{
	struct tx_isp_t20_nr_state *state = fsm;
	const u16 *table = (void *)(uintptr_t)
		_GET_MOD_ENTRY16_PTR(T20_CAL_TEMPER_STRENGTH);
	const u16 *temper_recursion = (void *)(uintptr_t)
		_GET_USHORT_PTR(T20_CAL_TEMPER_RECURSION_LIMIT);
	u32 rows = _GET_ROWS(T20_CAL_TEMPER_STRENGTH);
	u32 value;

	BUILD_BUG_ON(sizeof(*state) != 0x24);
	BUILD_BUG_ON(offsetof(struct tx_isp_t20_nr_owner_view,
		sensor_analog_gain) != 0x2cc);
	BUILD_BUG_ON(offsetof(struct tx_isp_t20_nr_owner_view, wdr_mode) !=
		0x1524);
	if (!table || !temper_recursion || !rows)
		return -EINVAL;

	state->update_sinter = 1;
	state->update_temper = 1;
	state->sinter_log_offset = 0xf;
	state->sinter_strength = 0xf;
	state->temper_strength = 0xf;
	state->sinter_strength_base = 0xf;

	/* Modulation entries are packed { u16 gain, u16 value }. */
	stab.global_minimum_temper_strength = table[1];
	stab.global_maximum_temper_strength = table[(rows - 1) * 2 + 1];

	value = APICAL_READ_32(0x448) & 0xffffff00;
	return APICAL_WRITE_32(0x448,
		value | (*(const u8 *)temper_recursion & 0xff));
}

/* OEM T20 gain-driven spatial/temporal denoise update. */
int32_t noise_reduction_update(struct tx_isp_t20_nr_state *state)
{
	static unsigned int trace_count;
	struct tx_isp_t20_nr_owner_view *owner = state->isp;
	u32 total_gain = owner->sensor_analog_gain + owner->sensor_digital_gain +
		owner->isp_digital_gain;
	int table_idx = _GET_HDR_TABLE_INDEX(T20_CAL_NOISE_PROFILE_START,
		owner->wdr_mode);
	const u16 *table = (void *)(uintptr_t)_GET_MOD_ENTRY16_PTR(table_idx);
	u32 value;

	/* stock 0x2e6f8: the row count is always that of table 0x51 */
	value = calc_modulation_u16((u16)(total_gain >> 8), (u16 *)table,
		_GET_ROWS(T20_CAL_NOISE_PROFILE_START));
	APICAL_WRITE_32(0x448,
		(APICAL_READ_32(0x448) & 0xffffff00) | (value & 0xff));

	if (owner->wdr_mode == 1 || owner->wdr_mode == 3)
		stitching_error_calculate((int32_t *)state);

	if (state->update_sinter == 1) {
		s32 long_threshold;
		s32 short_threshold;

		state->sinter_strength = stab.global_sinter_threshold_target;
		sinter_strength_calculate(state);

		if (!owner->exposure_ratio || owner->wdr_mode != 1) {
			APICAL_WRITE_32(0x2e0, APICAL_READ_32(0x2e0) | 0xffff);
			APICAL_WRITE_32(0x2e4,
				(APICAL_READ_32(0x2e4) & 0xffffff00) | 0x20);
			APICAL_WRITE_32(0x2e8,
				(APICAL_READ_32(0x2e8) & 0xffffff00) | 4);
		} else {
			const u32 *offset = (void *)(uintptr_t)
				_GET_UINT_PTR(T20_CAL_SINTER_WDR_OFFSET);
			const u16 *recursion = (void *)(uintptr_t)
				_GET_USHORT_PTR(T20_CAL_TEMPER_RECURSION_LIMIT);
			int32_t *general = (void *)t20_member_ptr((struct t20_isp_ctx *)owner, general);
			u32 ratio = owner->exposure_ratio;
			u32 fe_long;
			u32 fe_short;
			u32 divisor;
			u32 ratio_offset;
			s32 alpha;

			if (!offset || !recursion)
				return -EINVAL;
			fe_long = calc_fe_lut_output(general,
				(u16)((((APICAL_READ_32(0x248) & 0xfff) << 10) /
					ratio) + *offset));
			fe_short = calc_fe_lut_output(general,
				(u16)((((APICAL_READ_32(0x244) & 0xfff) << 10) /
					ratio) + *offset));
			ratio_offset = ((u32)*recursion << 6) / ratio;

			APICAL_WRITE_32(0x2e0,
				(APICAL_READ_32(0x2e0) & 0xffff0000) |
				(fe_short & 0xffff));
			APICAL_WRITE_32(0x2e4,
				(APICAL_READ_32(0x2e4) & 0xffffff00) | 3);
			divisor = fe_long >> 4;
			if (!divisor)
				divisor = 1;
			APICAL_WRITE_32(0x2e8,
				(APICAL_READ_32(0x2e8) & 0xffffff00) |
				(((0x3f80 / divisor) + 1) & 0xff));

			alpha = (s32)*recursion + 15 + ((ratio + 32) >> 6) -
				(s32)ratio_offset;
			APICAL_WRITE_32(0x1d7c,
				(APICAL_READ_32(0x1d7c) & 0x00ffffff) |
				((alpha & 0xff) << 24));
			state->sinter_long = state->sinter_strength_base +
				ratio_offset;
			state->sinter_short = state->sinter_strength_base +
				*recursion;
		}

		long_threshold = clamp_t(s32, state->sinter_long, 0, 0xff);
		short_threshold = clamp_t(s32, state->sinter_short, 0, 0xff);
		APICAL_WRITE_32(0x2a8,
			(APICAL_READ_32(0x2a8) & 0xffffff00) | long_threshold);
		APICAL_WRITE_32(0x2a4,
			(APICAL_READ_32(0x2a4) & 0xffffff00) | short_threshold);
	}

	if (state->update_temper == 1) {
		temper_strength_calculate(state);
		dynamic_dpc_strength_calculate((int32_t *)state);
		APICAL_WRITE_32(0x2c8,
			(APICAL_READ_32(0x2c8) & 0xffffff00) |
			(state->temper_long & 0xff));
		APICAL_WRITE_32(0x2c4,
			(APICAL_READ_32(0x2c4) & 0xffffff00) |
			(state->temper_short & 0xff));
	}

	if (t20_trace_events && trace_count++ < 12)
		printk(KERN_INFO
		       "T20NR gain=%u sinter=%u/%u temper=%u/%u enable=%u/%u\n",
		       total_gain >> 8,
		       APICAL_READ_32(0x2a4) & 0xff,
		       APICAL_READ_32(0x2a8) & 0xff,
		       APICAL_READ_32(0x2c4) & 0xff,
		       APICAL_READ_32(0x2c8) & 0xff,
		       (APICAL_READ_32(0x280) >> 4) & 1,
		       APICAL_READ_32(0x2c0) & 1);

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002f430 origin=model_output original=histogramspace_to_gamma_space */
uint32_t histogramspace_to_gamma_space(int32_t value)
{
	int32_t len;
	int32_t len_minus_1;
	uint32_t divisor;
	int32_t quotient;
	uint32_t result;

	/* the vendor reads the length again for every use (0x2e370, 0x2e380, 0x2e398, 0x2e3d0, 0x2e3e8) */
	len = _GET_LEN(11);
	if (len != 0) {
		len_minus_1 = _GET_LEN(11) - 1;
		if ((uint32_t)len_minus_1 < 257) {
			len_minus_1 = _GET_LEN(11) - 1;
			divisor = 256 / len_minus_1;
			quotient = value / (int32_t)(divisor & 0xff);
			result = (uint32_t)quotient & 0xffff;
			return result;
		}
	}

	len = _GET_LEN(11);
	len_minus_1 = len - 1;
	if ((uint32_t)len_minus_1 < 257)
		return 0;

	len = _GET_LEN(11);
	result = (uint32_t)value * (uint32_t)((len >> 8) & 0xff);
	return result & 0xffff;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002f4f8 origin=model_output original=au_read_histogram */
int32_t au_read_histogram(int32_t *fsm)
{
	/* Vendor 0x2ed28: cumulative histogram of the 256 AE bins at isp+0x338
	 * scaled by 10000000 / isp[0x738]: fsm[26] = bin 0, fsm[27 + n] =
	 * fsm[26 + n] + bin n+1 for 255 bins (byte counter 0..1020, step 4). */
	uint32_t *isp = (uint32_t *)(uintptr_t)fsm[0];
	uint32_t scale = 10000000u / isp[0x738 / 4];
	uint32_t *bins = (uint32_t *)((char *)isp + 0x338);
	uint32_t *cum = (uint32_t *)&fsm[26];
	int32_t off;

	cum[0] = scale * bins[0];
	for (off = 0; off != 1020; off += 4) {
		cum[1] = scale * bins[1] + cum[0];
		bins++;
		cum++;
	}

	return off;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002f558 origin=fragment_seed original=setup_parameters_to_default */
int32_t setup_parameters_to_default(uintptr_t fsm_addr)
{
	struct t20_fsm_sharpening *fsm = (struct t20_fsm_sharpening *)fsm_addr;

	fsm->offset = 0;
	fsm->inv_slope = 256;

	return sensor_update_black((int32_t *)((char *)fsm->hdr.isp + 12));
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002f578 origin=model_output original=sharpening_initialize */
uint32_t sharpening_initialize(struct t20_fsm_sharpening *sharp)
{
	enum {
		CALIBRATION_GAMMA_LINEAR = 0xb,
		CALIBRATION_GAMMA_FS_HDR = 0xc,
		CALIBRATION_GAMMA_NATIVE = 0xd,
		CALIBRATION_GAMMA_FS_LIN = 0xe,
	};
	struct t20_isp_ctx *owner = sharp->hdr.isp;
	uint8_t wdr_mode = owner->general.wdr_mode;
	const uint16_t *gamma;
	int32_t gamma_idx;
	uint32_t result;
	int32_t rows;
	int32_t *entry;
	int32_t *entry2;

	if (wdr_mode == 1)
		gamma_idx = CALIBRATION_GAMMA_FS_HDR;
	else if (wdr_mode == 0)
		gamma_idx = CALIBRATION_GAMMA_LINEAR;
	else if (wdr_mode == 2)
		gamma_idx = CALIBRATION_GAMMA_NATIVE;
	else if (wdr_mode == 3)
		gamma_idx = CALIBRATION_GAMMA_FS_LIN;
	else
		gamma_idx = 0;

	sharp->mode = 0x2d;
	sharp->inv_slope = 0x3ff;
	sharp->offset = 0;

	gamma = (const uint16_t *)(uintptr_t)_GET_USHORT_PTR(gamma_idx);

	/* The last gamma entry defines the fixed-point range used by the
	 * sharpening curve. */
	{
		int32_t len = _GET_LEN(CALIBRATION_GAMMA_LINEAR);
		int32_t off = (len - 1) << 1;
		uint16_t last = *(const uint16_t *)((const char *)gamma + off);
		sharp->gamma_log2 = (uint8_t)math_log2(last + 1, 0, 0);
	}

	sharp->field_1c = 1;

	result = owner->general.wdr_mode;

	/* OEM 0x2ecec..0x2eefc: for WDR modes 0..3 publish the first/last
	 * values of the directional table 0x42+mode and of the
	 * un-directional table 0x47+mode as the global sharpening limits. */
	if (result <= 3) {
		static const uint8_t mod_tab[4][2] = {
			{ 0x42, 0x47 }, { 0x43, 0x48 }, { 0x44, 0x49 }, { 0x45, 0x4a },
		};
		int32_t mod_idx = mod_tab[result][0];
		int32_t mod_idx2 = mod_tab[result][1];

		/* Packed rows are { u16 gain, u16 value }: the value of row n
		 * is at byte offset 4*n + 2. */
		entry = (int32_t *)_GET_MOD_ENTRY16_PTR(mod_idx);
		stab.global_maximum_directional_sharpening = (uint8_t)(*(uint16_t *)((char *)entry + 2));
		rows = _GET_ROWS(mod_idx);
		entry2 = (int32_t *)_GET_MOD_ENTRY16_PTR(mod_idx);
		stab.global_minimum_directional_sharpening = (uint8_t)(*(uint16_t *)((uintptr_t)entry2 + ((rows - 1) << 2) + 2));
		entry = (int32_t *)_GET_MOD_ENTRY16_PTR(mod_idx2);
		stab.global_maximum_un_directional_sharpening = (uint8_t)(*(uint16_t *)((char *)entry + 2));
		rows = _GET_ROWS(mod_idx2);
		result = (uint32_t)(*(uint16_t *)((uintptr_t)entry + ((rows - 1) << 2) + 2));
		stab.global_minimum_un_directional_sharpening = (uint8_t)result;
	}

	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002f87c origin=model_output original=sharpening_update */
int32_t sharpening_update(int32_t *fsm)
{
	int32_t *base;
	uint32_t mode;
	uint16_t *lut;
	int32_t hist_val;
	int32_t width;
	int32_t height;
	int32_t thresh1;
	int32_t thresh2;
	int32_t thresh3;
	int32_t thresh4;
	uint32_t idx1;
	uint32_t idx2;
	uint32_t idx3;
	uint32_t idx4;
	uint32_t flag;
	uint32_t val;
	uint32_t gamma_lo;
	uint32_t gamma_hi;
	uint32_t avg_lo;
	uint32_t avg_hi;
	int32_t shift;
	uint32_t scaled_lo;
	uint32_t scaled_hi;
	uint32_t max_val;
	uint32_t diff;
	uint32_t inv;
	uint32_t result;
	int32_t neg_result;
	uint32_t hdr_idx;
	int32_t mod_val;
	int16_t *mod_ptr;
	int32_t mod_idx;
	int16_t *mod_ptr2;
	uint32_t s1_val;
	uint32_t fp_val;
	uint32_t mask;
	uint32_t calc_val;
	uint32_t rows;
	uint32_t scale;
	uint32_t hdr_byte;

	mode = ((struct t20_fsm_sharpening *)fsm)->mode;
	base = (int32_t *)*fsm;

	if (mode == 0x2d) {
		setup_parameters_to_default(fsm);
		base = (int32_t *)*fsm;
	} else if (mode != 0x2e) {
		base = (int32_t *)*fsm;
	} else {
		au_read_histogram(fsm);
		base = (int32_t *)*fsm;
		hdr_idx = _GET_HDR_TABLE_INDEX(0xb, ((struct t20_isp_ctx *)base)->general.wdr_mode);
		lut = (uint16_t *)_GET_USHORT_PTR(hdr_idx);
		hist_val = ((struct t20_fsm_sharpening *)fsm)->hist_total;
		width = ((struct t20_fsm_sharpening *)fsm)->hist_width;
		height = ((struct t20_fsm_sharpening *)fsm)->hist_height;
		thresh1 = ((struct t20_fsm_sharpening *)fsm)->hist_thresh1;
		thresh2 = ((struct t20_fsm_sharpening *)fsm)->hist_thresh2;
		thresh3 = ((struct t20_fsm_sharpening *)fsm)->hist_thresh3;
		thresh4 = ((struct t20_fsm_sharpening *)fsm)->hist_thresh4;

		if (width == 0)
			return -1;
		if (height == 0)
			return -1;

		idx1 = 0;
		while (idx1 < 0x100) {
			if ((uint32_t)((struct t20_fsm_sharpening *)fsm)->hist[idx1] >= (uint32_t)thresh1 * (uint32_t)hist_val / (uint32_t)(width * 0x64))
				break;
			idx1++;
		}
		if (idx1 >= 0x100)
			idx1 = 0;

		idx2 = 0;
		while (idx2 < 0x100) {
			if ((uint32_t)((struct t20_fsm_sharpening *)fsm)->hist[idx2] >= (uint32_t)thresh3 * (uint32_t)hist_val / (uint32_t)(width * 0x64))
				break;
			idx2++;
		}
		if (idx2 >= 0x100)
			idx2 = 0;

		idx3 = 0;
		while (idx3 < 0x100) {
			if ((uint32_t)((struct t20_fsm_sharpening *)fsm)->hist[idx3] >= (uint32_t)hist_val - (uint32_t)thresh4 * (uint32_t)hist_val / (uint32_t)(height * 0x64))
				break;
			idx3++;
		}
		if (idx3 >= 0x100)
			idx3 = 0;

		idx4 = 0;
		flag = 0;
		while (idx4 < 0x100) {
			if ((uint32_t)((struct t20_fsm_sharpening *)fsm)->hist[idx4] >= (uint32_t)hist_val - (uint32_t)thresh2 * (uint32_t)hist_val / (uint32_t)(height * 0x64)) {
				flag = (((struct t20_fsm_sharpening *)fsm)->field_4d < idx1) ? 1 : 0;
				break;
			}
			idx4++;
		}
		if (idx4 >= 0x100) {
			idx4 = 0;
			flag = (((struct t20_fsm_sharpening *)fsm)->field_4d < idx1) ? 1 : 0;
		}

		if (flag == 0) {
			idx2 = 0;
		} else {
			uint32_t diff_idx = (uint32_t)idx1 - (uint32_t)(((struct t20_fsm_sharpening *)fsm)->field_4d);
			if (idx2 < diff_idx) {
				/* keep idx2 */
			} else {
				idx2 = diff_idx;
			}
		}

		val = 0xff;
		if ((idx4 < ((struct t20_fsm_sharpening *)fsm)->field_4e) != 0) {
			if (((struct t20_fsm_sharpening *)fsm)->field_4e == 0)
				return -1;
			val = ((idx4 << 8) / ((struct t20_fsm_sharpening *)fsm)->field_4e) & 0xffff;
		}

		if (val < idx3)
			val = idx3;

		gamma_lo = histogramspace_to_gamma_space(idx2);
		gamma_hi = histogramspace_to_gamma_space(val);

		avg_lo = 0;
		if (gamma_lo != 0) {
			avg_lo = ((uint32_t)lut[gamma_lo] + (uint32_t)lut[gamma_lo - 1]) >> 1;
		}

		shift = ((struct t20_fsm_sharpening *)fsm)->gamma_log2 - 0xa;
		/* vendor 0x2f340..0x2f3b4: srav then andi 0xffff (zero extension) */
		scaled_lo = (uint32_t)((int32_t)avg_lo >> (shift & 0x1f)) & 0xffff;

		if (val != 0xff) {
			avg_hi = ((uint32_t)lut[gamma_hi] + (uint32_t)lut[gamma_hi + 1]) >> 1;
		} else {
			avg_hi = (uint32_t)lut[gamma_hi];
		}

		scaled_hi = (uint32_t)((int32_t)avg_hi >> (shift & 0x1f)) & 0xffff;

		if ((int32_t)(scaled_lo << 1) >= (int32_t)scaled_hi)
			max_val = ((scaled_lo << 1) + 1) & 0xffff;
		else
			max_val = scaled_hi;

		diff = max_val - scaled_lo;
		if (max_val == scaled_lo) {
			result = 0;
			inv = 0x100;
		} else {
			if (diff == 0)
				return -1;
			inv = (uint16_t)(0x3ff0000 / (diff << 8));
			result = (uint16_t)((int32_t)(scaled_lo * 0x3ff) / (int32_t)diff);
		}

		neg_result = -(int32_t)result;
		((struct t20_fsm_sharpening *)fsm)->offset = (int16_t)neg_result;
		((struct t20_fsm_sharpening *)fsm)->inv_slope = (uint16_t)inv;
		base = (int32_t *)*fsm;
	}

	hdr_byte = ((struct t20_isp_ctx *)base)->general.wdr_mode;
	mod_val = ((int32_t)(((struct t20_isp_ctx *)base)->cmos.sensor_again_log2 + ((struct t20_isp_ctx *)base)->cmos.sensor_dgain_log2 + ((struct t20_isp_ctx *)base)->cmos.isp_dgain_log2) >> 8);

	if (hdr_byte == 1) {
		mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(0x43);
		mod_idx = 0x48;
	} else if (hdr_byte == 2) {
		mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(0x44);
		mod_idx = 0x49;
	} else {
		mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(0x42);
		mod_idx = 0x47;
	}

	mod_ptr2 = (int16_t *)_GET_MOD_ENTRY16_PTR(mod_idx);

	if (stab.global_manual_directional_sharpening == 0) {
		rows = _GET_ROWS(0x42);
		calc_val = calc_scaled_modulation_u16((int16_t)(mod_val & 0xffff),
			(int16_t)stab.global_maximum_directional_sharpening,
			(int16_t)stab.global_minimum_directional_sharpening,
			(uintptr_t)mod_ptr, (int32_t)rows);
		scale = ((struct t20_fsm_sharpening *)fsm)->strength_scale;
		s1_val = (uint32_t)((uint16_t)((calc_val * scale) >> 7));
		if (s1_val >= 0x100)
			s1_val = 0xff;
		stab.global_directional_sharpening_target = (uint8_t)s1_val;
	} else {
		s1_val = stab.global_directional_sharpening_target;
	}

	if (stab.global_manual_un_directional_sharpening == 0) {
		rows = _GET_ROWS(0x47);
		calc_val = calc_scaled_modulation_u16((int16_t)(mod_val & 0xffff),
			(int16_t)stab.global_maximum_un_directional_sharpening,
			(int16_t)stab.global_minimum_un_directional_sharpening,
			(uintptr_t)mod_ptr2, (int32_t)rows);
		scale = ((struct t20_fsm_sharpening *)fsm)->strength_scale;
		fp_val = (uint32_t)((uint16_t)((calc_val * scale) >> 7));
		if (fp_val >= 0x100)
			fp_val = 0xff;
		stab.global_un_directional_sharpening_target = (uint8_t)fp_val;
	} else {
		fp_val = stab.global_un_directional_sharpening_target;
	}

	mask = 0xffffff00;
	APICAL_WRITE_32(0x43c, (APICAL_READ_32(0x43c) & mask) | s1_val);
	APICAL_WRITE_32(0x440, (APICAL_READ_32(0x440) & mask) | fp_val);

	hdr_idx = _GET_HDR_TABLE_INDEX(0x65, ((struct t20_isp_ctx *)base)->general.wdr_mode);
	mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(hdr_idx);
	rows = _GET_ROWS(0x65);
	calc_val = calc_modulation_u16((uint16_t)(mod_val & 0xffff), (uintptr_t)mod_ptr, (int32_t)rows);
	APICAL_WRITE_32(0x504, (calc_val & 0xff) | (APICAL_READ_32(0x504) & mask));

	hdr_idx = _GET_HDR_TABLE_INDEX(0x6a, ((struct t20_isp_ctx *)base)->general.wdr_mode);
	mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(hdr_idx);
	rows = _GET_ROWS(0x6a);
	calc_val = calc_modulation_u16((uint16_t)(mod_val & 0xffff), (uintptr_t)mod_ptr, (int32_t)rows);
	APICAL_WRITE_32(0x624, (calc_val & 0xff) | (APICAL_READ_32(0x624) & mask));

	hdr_idx = _GET_HDR_TABLE_INDEX(0x6f, ((struct t20_isp_ctx *)base)->general.wdr_mode);
	mod_ptr = (int16_t *)_GET_MOD_ENTRY16_PTR(hdr_idx);
	rows = _GET_ROWS(0x6f);
	calc_val = calc_modulation_u16((uint16_t)(mod_val & 0xffff), (uintptr_t)mod_ptr, (int32_t)rows);
	/* firmware 0x9b0/0xa08/0xa5c: the modulation values are masked to 8 bits */
	return APICAL_WRITE_32(0x724, (calc_val & 0xff) | (APICAL_READ_32(0x724) & mask));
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

/* WHOLE_DRIVER_CANDIDATE fn_00000000000319a0 origin=model_output original=apical_wdr_fs_isp_setup */
int32_t apical_wdr_fs_isp_setup(int32_t black_level)
{
    int32_t v;
    int32_t width_reg;
    int32_t height_reg;
    int32_t lut_first;
    int32_t reg_1e4;
    int32_t reg_1e8;
    int32_t reg_1e0;
    int32_t reg_30;
    int32_t mask;
    int32_t lo;

    APICAL_WRITE_32(0x130, APICAL_READ_32(0x130) & 0xfffffff8);

    t20_wait_isp_state_clear(0x134);

    v = APICAL_READ_32(0xa40);
    APICAL_WRITE_32(0xa40, (v & 0xfffffff0) | 5);

    v = APICAL_READ_32(0xa40);
    APICAL_WRITE_32(0xa40, (v & 0xfffeffff) | 0x10000);

    v = APICAL_READ_32(0xa40);
    APICAL_WRITE_32(0xa40, (v & 0xfffdffff) | 0x20000);

    width_reg = APICAL_READ_32(0x10);
    v = APICAL_READ_32(0xa50);
    APICAL_WRITE_32(0xa50, (v & 0xffff0000) | (width_reg & 0xffff));

    height_reg = APICAL_READ_32(0x14);
    v = APICAL_READ_32(0xa54);
    APICAL_WRITE_32(0xa54, (v & 0xffff0000) | (height_reg & 0xffff));

    lo = black_level & 0xfff;
    v = APICAL_READ_32(0x260);
    APICAL_WRITE_32(0x260, (v & 0xfffff000) | lo);

    v = APICAL_READ_32(0x264);
    APICAL_WRITE_32(0x264, (v & 0xfffff000) | lo);

    /* OEM 0x31194..0x311b8: low half of 0x268 = first u16 of
     * calibration table 275 (the recovery read ISP register 0x113) */
    lut_first = *(uint16_t *)(uintptr_t)_GET_UINT_PTR(275);
    v = APICAL_READ_32(0x268);
    APICAL_WRITE_32(0x268, (v & 0xffff0000) | (lut_first & 0xffff));

    reg_1e4 = APICAL_READ_32(0x1e4);
    APICAL_WRITE_32(0x1e4, reg_1e4 & 0xfffff000);

    reg_1e8 = APICAL_READ_32(0x1e8);
    APICAL_WRITE_32(0x1e8, reg_1e8 & 0xffffff00);

    reg_1e0 = APICAL_READ_32(0x1e0);
    APICAL_WRITE_32(0x1e0, (reg_1e0 & 0xfffff000) | 0x800);

    reg_30 = APICAL_READ_32(0x30);
    return APICAL_WRITE_32(0x30, (reg_30 & 0xfffffffc) | 2);
}
