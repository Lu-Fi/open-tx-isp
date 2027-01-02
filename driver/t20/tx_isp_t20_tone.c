/* Apical firmware of the T10 / T20: gamma, Iridix (local tone mapping), contrast, anti fog */
#include "tx_isp_t20_int.h"

extern uint32_t t20_drc_ratio;
extern uint32_t t20_defog_floor;
extern volatile uint32_t t20_antifog_level;
extern volatile uint32_t t20_antifog_gen;
extern volatile uint32_t t20_antifog_hw_want;
static void t20_antifog_apply(void);
static void t20_antifog_again(void);
int32_t iridix_request_interrupt(int32_t *arg1, int32_t arg2);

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
static unsigned int t20_gamma_ev_knot[TX_ISP_GAMMA_PLUS_KNOTS] = TX_ISP_GAMMA_PLUS_KNOT_INIT;
static unsigned int t20_gamma_ev_str[TX_ISP_GAMMA_PLUS_KNOTS] = TX_ISP_GAMMA_PLUS_STR_INIT;
struct tx_isp_gamma_plus t20_gamma_plus_st;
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

/* WHOLE_DRIVER_CANDIDATE fn_0000000000019984 origin=model_output original=system_manual_iridix */
int32_t system_manual_iridix(int32_t unused, char value, char direction, int32_t *ret_value)
{
	(void)unused;
	return t20_api_stab_u8(value, direction, ret_value,
			       __builtin_offsetof(system_tab, global_manual_iridix));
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
	t20_antifog_again();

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

/* openimp #1337 oimp_gamma_plus: EV event from the AE exposure, rewrites the three LUT blocks only when the strength changed */
T20_FW_FN noinline void t20_gamma_plus_hook(int32_t exposure_log2, uint32_t wdr_mode)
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
static uint8_t t20_antifog_saved_target;	/* the same for stab.global_iridix_strength_target */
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

/*
 * Start of the firmware: init_stab() and the register sequence took the
 * preset away.  The control keeps its value, so it is applied again with
 * the first picture.
 */
void t20_antifog_start(void)
{
	t20_antifog_on = 0;
	t20_antifog_var_valid = 0;
	t20_antifog_hw_want = 0;
	t20_antifog_seen_gen = t20_antifog_gen - (t20_antifog_level ? 1 : 0);
}

/*
 * iridix_initialize() (first picture, day / night, WDR mode) sets strength 0
 * and the upper clamp of the tuning file.  A preset that is on is applied
 * again by the next iridix_update(); not when the application chose auto
 * Iridix in the meantime.
 */
static void t20_antifog_again(void)
{
	if (t20_antifog_on && stab.global_manual_iridix)
		t20_antifog_seen_gen = t20_antifog_gen - 1;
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
		else
			stab.global_iridix_strength_target = t20_antifog_saved_target;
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
		t20_antifog_saved_target = stab.global_iridix_strength_target;
		t20_antifog_saved_max = stab.global_maximum_iridix_strength;
	} else if (stab.global_maximum_iridix_strength != 0xff) {
		/* the clamp of the tuning file was loaded again */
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
T20_FW_FN void t20_antifog_hw_apply(void)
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
uint32_t t20_drc_ratio = 128;
uint32_t t20_defog_floor;	/* 0 = off, else minimum auto Iridix strength */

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
