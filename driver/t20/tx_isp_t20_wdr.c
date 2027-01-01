/* Apical firmware of the T10 / T20: WDR modes and stitching */
#include "tx_isp_t20_int.h"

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

/* WHOLE_DRIVER_CANDIDATE fn_000000000001fe10 origin=model_output original=cmos_update_wdr_mode */
T20_FW_FN int32_t cmos_update_wdr_mode(void)
{
	int32_t wdr_mode = 0;
	return wdr_mode;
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
