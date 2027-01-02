/* Apical firmware of the T10 / T20 ISP, read from the stock tx-isp-t20.ko (3.10.14); see int.h. */
/* Apical firmware of the T10 / T20: sensor state machine and sensor bus access */
#include "int.h"

void init_sensor_interface(void);
int32_t reset_sensor_interface(void);
int32_t load_sensor_interface(void);
int32_t sensor_init(int32_t *arg1);
int32_t sensor_hw_init(int32_t *arg1);
int32_t sensor_sw_init(int32_t *arg1);
int32_t sensor_load_vars(void);
void sensor_start_calibrate(void);
int32_t sensor_stop_calibrate(void);

/* set_sensor_fps(): FPS5..FPS60 (6..11) -> sensor fps, the jump table at
 * OEM .rodata+0x1a10 (0x1a230.. li a1, 5/15/25/30/50/60), the inverse of
 * the GET mapping below it. */
static const uint32_t fps_table[6] = { 5, 15, 25, 30, 50, 60 };

typedef int (*sensor_op_t)(void *a0, int a1, void *a2);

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
