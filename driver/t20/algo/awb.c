/* Apical firmware of the T10 / T20 ISP, read from the stock tx-isp-t20.ko (3.10.14); see int.h. */
/* Apical firmware of the T10 / T20: white balance: zone statistics, AWB state machine, compact AWB, manual gains */
#include "int.h"

/*
 * AWB study item A' (openimp #1133, BEYOND VENDOR, default 0 = stock; T10 builds this file too):
 * awb_hold_last = 1 answers a "no zone counted" update with the last good weighted point instead of the
 * OEM calibrated point / 256 (driver/common/tx_isp_awb_hold.h: vendor object and addresses).  The CT stays
 * the filtered one of the held point (no_zone keeps t20_awb_ct_update off, as for the vendor point).
 */
#include "../../common/tx_isp_awb_hold.h"
/* oimp_awb_plus gray-world fallback and saturation weight on the Apical AWB (openimp #1133 C2 / C, default 0 = stock;
 * driver/common/tx_isp_awb_apical.h) */
#include "../../common/tx_isp_awb_apical.h"
/* oimp_dn_plus visible-light figure from the AWB zones (openimp #1307, beyond vendor, default 0 = off; T10 builds this file too) */
#include "../../common/tx_isp_dn_vis_apical.h"

int32_t AWB_mesh_isra_1(uint32_t arg1, uint32_t arg2, int16_t *arg3, int16_t *arg4, void *arg5);
int32_t awb_coeffs_write(void);
uint32_t awb_init(void *arg1);
int32_t awb_zones_calculate(void);
int32_t awb_calc_avg_weighted_gr_gb(int32_t *arg1);
void awb_process_temp_and_shift(void);
int32_t awb_detect_light_source(void *arg1);
int32_t awb_process_light_source(int32_t *arg1);
int32_t awb_update(void);
int32_t * awb_normalise(int32_t *arg1);
static inline uint16_t *t20_awb_lut16(int32_t id);
uint32_t fifo_push(uint32_t rg_in, uint32_t bg_in);
uint16_t *get_point(uint16_t *out);

static bool t20_simple_awb = true;
module_param(t20_simple_awb, bool, 0444);
MODULE_PARM_DESC(t20_simple_awb,
	"use bounded metering feedback instead of the recovered OEM AWB state graph");

bool tx_isp_t20_simple_awb_enabled(void)
{
	return t20_simple_awb;
}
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
/* red / blue ratio of the last frames, sum over the depth of the filter */
static uint32_t fifo_rg_avg;
static uint32_t fifo_gb_avg;
static bool t20_simple_awb_initialized;
static unsigned int t20_awb_stable_ae_frames;
module_param(t20_awb_stable_ae_frames, uint, 0444);
/* OEM AWB progress counters, printed with the T20AWB cmos trace line */
static unsigned int t20_awb_ev[20], t20_awb_irq4, t20_awb_switch[12];
/*
 * Colour-matrix updates since the last AE frame.  The OEM firmware runs
 * color_matrix_update() (CT-blended CCM with the gain-modulated or manual
 * saturation, LSC CT banks/blend and LSC strength) from the colour-matrix
 * FSM on every AE-statistics event 11, whether or not AWB found usable
 * zones.  With the firmware thread parked only the simple AWB called it,
 * after an AWB update with valid zones, so in dark/IR scenes the CCM,
 * saturation and LSC state froze.  The AE frame (algo/ae.c) now runs it
 * once per frame unless the AWB already did.
 */
static unsigned int t20_ccm_awb_updates;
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
static unsigned int awb_hold_last;
module_param(awb_hold_last, uint, 0644);
MODULE_PARM_DESC(awb_hold_last, "oimp_awb_plus: AWB update without weighted zone: 0 = vendor calibrated fallback point (default), 1 = hold the last good point (beyond vendor)");
static struct tx_isp_awb_hold t20_awb_hold;
module_param_named(awb_hold_held, t20_awb_hold.held, uint, 0444);
static unsigned int awb_gw_fallback;
module_param(awb_gw_fallback, uint, 0644);
MODULE_PARM_DESC(awb_gw_fallback, "oimp_awb_plus: AWB update without weighted zone: 0 = vendor calibrated point (default), 1 = gray world, 2 = hold the last good point, 3 = gray world, else hold (beyond vendor)");
static unsigned int awb_sat_weight;
module_param(awb_sat_weight, uint, 0644);
MODULE_PARM_DESC(awb_sat_weight, "oimp_awb_plus: saturated zones weigh less: 0 = vendor (default), 1 = min/max, 2 = min/mean (beyond vendor)");
static struct tx_isp_awb_apical_gw t20_awb_gw;
module_param_named(awb_gwfb_used, t20_awb_gw.used, uint, 0444);
module_param_named(awb_gwfb_gw_fail, t20_awb_gw.failed, uint, 0444);
TX_ISP_DN_VIS_MODULE("T10/T20")
static struct tx_isp_dn_vis_apical t20_dn_vis_zones;
/* CCM light source in use (ccm ctx +92: 1 = A, 2 = D40, 3 = D50, 0 = identity at high gain), openimp #246 */
static unsigned int t20_ccm_last_light_source = 3;
module_param(t20_ccm_last_light_source, uint, 0444);
/* firmware .rodata+204 (get_awb_idx 0x2828): AWB_CLOUDY (0x35) .. AWB_WARM_
 * FLOURESCENT (0x3a) -> preset rows 1..6; DAY_LIGHT (0x34) and anything
 * else -> row 0. The recovered table started at 0, giving each preset the
 * row of the one before (INCANDESCENT got CLOUDY, SHADE got TWILIGHT). */
static const uint8_t awb_idx_table[6] = { 1, 2, 3, 4, 5, 6 };
#define AWB_mesh AWB_mesh_isra_1

/* The frame start writes the four gains: those of the compact AWB replace the ones of the OEM graph. */
T20_FW_FN void t20_awb_compact_gains(int16_t *wb_gain)
{
	if (!t20_simple_awb || !t20_simple_awb_initialized)
		return;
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

T20_FW_FN void t20_awb_trace_gains(const struct t20_isp_ctx *isp)
{
	static unsigned int wb_calls, wb_prints;
	const struct t20_fsm_awb *awb = &isp->awb;

	if (wb_calls++ % 64 != 0 || wb_prints++ >= 40)
		return;
	printk(KERN_INFO "T20AWB cmos wb=%03x/%03x/%03x/%03x mode=%u awb state=%d req=%08x pend=%08x irq4=%u ev4=%u ev11=%u ev15=%u ev16=%u sw4=%u sw7=%u sw8=%u sw11=%u sensor state=%d\n",
	       APICAL_READ_32(0x300) & 0xfff,
	       APICAL_READ_32(0x304) & 0xfff,
	       APICAL_READ_32(0x308) & 0xfff,
	       APICAL_READ_32(0x30c) & 0xfff,
	       t20_wdr_mode(isp),
	       awb->hdr.state, awb->hdr.pending_irq,
	       awb->word_0c, t20_awb_irq4,
	       t20_awb_ev[4], t20_awb_ev[11], t20_awb_ev[15],
	       t20_awb_ev[16], t20_awb_switch[4],
	       t20_awb_switch[7], t20_awb_switch[8],
	       t20_awb_switch[11],
	       isp->sensor.hdr.state);
}

/* One frame of the compact AE: after four stable ones the AWB feedback may start. */
T20_FW_FN void t20_awb_ae_frame(bool stable)
{
	if (t20_awb_feedback_ready)
		return;
	if (!stable) {
		t20_awb_stable_ae_frames = 0;
		return;
	}
	if (t20_awb_stable_ae_frames < 4)
		t20_awb_stable_ae_frames++;
	if (t20_awb_stable_ae_frames >= 4)
		t20_awb_feedback_ready = true;
}

/* The AWB has updated the colour matrix since the last AE frame (t20_ccm_awb_updates above). */
T20_FW_FN bool t20_awb_ccm_ran(void)
{
	return t20_ccm_awb_updates != 0;
}

T20_FW_FN void t20_awb_ccm_frame_done(void)
{
	t20_ccm_awb_updates = 0;
}

/* openimp #2606: the white balance of a session, kept at the stream-off for the first picture of the next one (t20_ae_look) */
T20_FW_FN void t20_awb_keep(const struct t20_isp_ctx *isp, struct t20_awb_kept *kept)
{
	kept->compact = t20_simple_awb_initialized;
	kept->manual = t20_simple_awb_manual_applied;
	kept->red_q8 = t20_simple_awb_red_q8;
	kept->blue_q8 = t20_simple_awb_blue_q8;
	kept->red_sum = t20_simple_awb_red_target_sum;
	kept->blue_sum = t20_simple_awb_blue_target_sum;
	memcpy(kept->wb_log2, isp->awb.wb_log2, sizeof(kept->wb_log2));
}

/* gain: the four gain registers of then; filter: the filter goes on from its kept sums, too */
T20_FW_FN void t20_awb_resume(struct t20_isp_ctx *isp, const struct t20_awb_kept *kept, const uint32_t *gain, bool filter)
{
	if (kept->compact) {	/* the statistics are taken behind these gains */
		/* after manual gains the first AWB run applies red / blue and skips its statistics, as inside a session */
		t20_simple_awb_manual_applied = kept->manual;
		t20_simple_awb_red_q8 = kept->red_q8;
		t20_simple_awb_blue_q8 = kept->blue_q8;
		if (filter) {
			t20_simple_awb_red_target_sum = kept->red_sum;
			t20_simple_awb_blue_target_sum = kept->blue_sum;
		}
		t20_simple_awb_gain_00 = gain[0] & 0xfff;
		t20_simple_awb_gain_01 = gain[1] & 0xfff;
		t20_simple_awb_gain_10 = gain[2] & 0xfff;
		t20_simple_awb_gain_11 = gain[3] & 0xfff;
		t20_simple_awb_initialized = true;
	}
	memcpy(isp->awb.wb_log2, kept->wb_log2, sizeof(kept->wb_log2));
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019ab0 origin=model_output original=system_manual_awb */
int32_t system_manual_awb(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_awb));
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
	if (!t20_awb_feedback_ready && tx_isp_t20_compact_ae_enabled())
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
	gain = (uint32_t)t20_ae_exposure_log2(isp_ctx);
	idx = (uint8_t)_GET_HDR_TABLE_INDEX(151, t20_wdr_mode(isp_ctx));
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
	 * drops them, 7 takes every zone in the box (T10 stock 0x2cd40 to
	 * 0x2ce00: the branch on avg_a < avg_b leads to mode 5, openimp #2740) */
	if ((zones >> 3) < near0) {
		if (avg_a < avg_b)
			mode = ct < 101 ? 7 : ct < 901 ? 5 : 6;
		else
			mode = ct < 901 ? 7 : 6;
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
	struct t20_isp_ctx *isp = *(struct t20_isp_ctx **)awb_fsm;	/* awb->hdr.isp */
	int32_t gain_log2 = t20_ae_gain_log2(isp);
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
			uint8_t applied_source = t20_color_light_source(isp);
			uint8_t applied_ccm;
			uint8_t counter;

			/* a "break" keeps the applied source: nothing to count */
			do {
				if (applied_source != candidate) {
					counter = AWB(uint8_t, light_source_hold_counter);
				} else {
					applied_ccm = t20_color_ccm(isp);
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
					if (is_bright == 0)
						new_ccm = AWB(uint8_t, light_source_cand);
					t20_color_blend_steps(isp, (uint8_t)(AWB(int32_t, ccm_transition_steps)));
					t20_color_change_ccm(isp, AWB(uint8_t, light_source_cand), new_ccm,
							     (uint8_t)(AWB(int32_t, ccm_transition_steps)));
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
			if (is_bright == 0)
				new_ccm = AWB(uint8_t, light_source_cand);
			t20_color_change_ccm(isp, AWB(uint8_t, light_source_cand), new_ccm,
					     (uint8_t)(AWB(int32_t, ccm_transition_steps)));
			result = AWB(uint8_t, light_source_cand);
		}
	}

	AWB(uint8_t, reported_light_source) = (uint8_t)result;
	return result;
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
