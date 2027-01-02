/* Apical firmware of the T10 / T20: what more than one tx_isp_t20_<theme>.c uses.  Made by tools/driver_split. */
#ifndef TX_ISP_T20_INT_H
#define TX_ISP_T20_INT_H

/* A function that was static in the one firmware file: static again when the themes are one compile unit, see docs/DRIVER_LAYOUT.md */
#ifdef TX_ISP_ONE_UNIT
#define T20_FW_FN static
#else
#define T20_FW_FN extern
#endif

/*
 * Apical firmware of the T10 / T20 ISP: exposure, white balance, IQ tables,
 * state machines.  Read from the stock tx-isp-t20.ko (3.10.14); the SDK parts
 * of the driver are in sdk/.
 */
#include "tx_isp_t20_kernel.h"
#include "../include/tx_isp/tx_isp_math.h"
#include "tx_isp_t20_fsm.h"
#include "tx_isp_t20_units.h"
/* openimp #2744: isp_clk is a parameter of sdk/source/apical-isp/tx-isp-core.c: a second one of that name stops the module load */

/* Temporary bring-up aid: identify the last completed FSM before a
 * recovered handler stalls the non-preemptible T20 kernel. */
#ifdef TX_ISP_NO_TRACE
#define t20_trace_events 0	/* TX_ISP_TRACE=n: traces compiled out */
#else
extern int t20_trace_events;
#endif
/* T20FW bring-up progress lines (stream start, mesh/WDR reload): the vendor
 * prints none; compiled out with TX_ISP_NO_TRACE, else behind t20_trace_events. */
#define t20fw_trace(...) do { if (t20_trace_events) printk(KERN_INFO __VA_ARGS__); } while (0)
/* oimp_gamma_plus on the Apical gamma LUT (openimp #1337, beyond vendor, default = vendor LUT; T10 builds this file too) */
#include "../common/tx_isp_gamma_plus_apical.h"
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
struct apical_sbus_dev {
    volatile uint32_t flags;
    uint32_t pad[4];
    uint32_t write_fn;
};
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
struct t20_awb_point;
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

/* SDK sources (sdk/), other units */
extern system_tab stab;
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
int32_t _GET_HDR_TABLE_INDEX(int32_t arg1, int32_t arg2);
int32_t raise_semaphore(uintptr_t a0);
int32_t log2_fixed_to_fixed(uint32_t arg1, int32_t arg2, char arg3);

static inline uint32_t apical_byte_swap16(uint32_t x)
{
	/* vendor inline form: andi 0xffff, swap, andi 0xffff */
	x &= 0xffff;
	return ((x << 8) | (x >> 8)) & 0xffff;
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

/* What each topic offers to the others; everything else of a topic is private (tests/check_t20_topics.sh) */
#include "tx_isp_t20_ae.h"
#include "tx_isp_t20_af.h"
#include "tx_isp_t20_awb.h"
#include "tx_isp_t20_chan.h"
#include "tx_isp_t20_color.h"
#include "tx_isp_t20_debug.h"
#include "tx_isp_t20_input.h"
#include "tx_isp_t20_iqbin.h"
#include "tx_isp_t20_irq.h"
#include "tx_isp_t20_lsc.h"
#include "tx_isp_t20_module.h"
#include "tx_isp_t20_noise.h"
#include "tx_isp_t20_osdep_bus.h"
#include "tx_isp_t20_raw.h"
#include "tx_isp_t20_sharp.h"
#include "tx_isp_t20_tone.h"
#include "tx_isp_t20_tunctl.h"
#include "tx_isp_t20_util.h"
#include "tx_isp_t20_wdr.h"

#endif
