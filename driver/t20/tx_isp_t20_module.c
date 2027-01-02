/* Apical firmware of the T10 / T20: start of the ISP and of the firmware */
#include "tx_isp_t20_int.h"

uint32_t apical_custom_initialization(void);

static uintptr_t rg_avg;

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
	t20_antifog_start();
	return apical_custom_initialization();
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
