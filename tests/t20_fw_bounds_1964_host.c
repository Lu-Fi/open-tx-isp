/* openimp #1964: real text (FN_FILE) of the T10/T20 firmware sites that spin or trap in the stock ko. */
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

struct t20_sensor_context { int x; };
struct t20_isp_ctx {
	struct { uint8_t wdr_mode; } general;
	struct {
		uint8_t sensor_mode;
		struct t20_sensor_control {
			void (*alloc_integration_time)(uint16_t *, struct t20_sensor_context *);
			struct t20_sensor_param { struct t20_sensor_context sensor_ctx; uint32_t integration_time_long_max; } param;
		} ctrl;
	} sensor;
};
struct t20_fsm_cmos {
	struct { struct t20_isp_ctx *isp; } hdr;
	uint32_t exposure_ratio, ratio_request;
	uint16_t integration_time, integration_time_long;
};
/* the words in front of hist[] stand for the neighbour fields */
struct t20_fsm_ae { struct { struct t20_isp_ctx *isp; } hdr; uint32_t field_2c; uint32_t before[64]; uint32_t hist[256]; uint32_t hist_total; };
struct t20_exposure_tuning { uint32_t hist_ratio_scale, ratio_damping; };
static struct { uint8_t global_manual_exposure_ratio, global_max_exposure_ratio, global_exposure_ratio; } stab;
static struct t20_exposure_tuning tun;
static void *_GET_UINT_PTR(int i) { static uint16_t lut[2] = { 0x1234, 0 }; return i == 275 ? (void *)lut : (void *)&tun; }
static int _GET_HDR_TABLE_INDEX(int i, int m) { return i; }

static uint32_t reg[0x800];
static int stuck, clear_after, polls, warns, events, delays;
static uint32_t poll_reg;
static uint32_t APICAL_READ_32(uint32_t a)
{
	if (a == poll_reg && !stuck && clear_after && ++polls > clear_after)
		reg[a / 4] &= ~7u;
	return reg[a / 4];
}
static uint32_t APICAL_WRITE_32(uint32_t a, uint32_t v)
{
	if (a == poll_reg && (stuck || clear_after))	/* the state bits fall when the core stops, not at the write */
		v = (v & ~7u) | (reg[a / 4] & 7);
	reg[a / 4] = v;
	return v;
}
#define KERN_WARNING ""
#define printk(...) (warns++)
#define udelay(n) (delays += (n))
#define BUG() raise(SIGILL)
static int apical_isp_raise_event(void *isp, int e) { events += e; return 0; }
static void apical_init_calibrations(int m) { events += 100 + m; }
static uint32_t get_quantised_long_integration_time(int32_t *c, uint32_t t, uint32_t m) { return t; }
static uint16_t cb_time;
static void alloc_time(uint16_t *t, struct t20_sensor_context *c) { *t = cb_time; }

#include FN_FILE

static int bad;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); bad = 1; } } while (0)

static void setup_regs(uint32_t r, int st, int after)
{
	memset(reg, 0, sizeof(reg));
	poll_reg = r; stuck = st; clear_after = after; polls = warns = events = delays = 0;
	reg[r / 4] = 0x51;
}

int main(void)
{
	static struct t20_isp_ctx isp;
	static struct t20_fsm_ae ae;
	struct t20_fsm_cmos cmos = { { &isp } };
	int32_t res;
	int i, ret;

	alarm(20);	/* an endless poll dies here */
	setup_regs(0x130, 0, 3);
	ret = resolution_active_image(&isp, 4, 0, &res);
	CHECK(ret == 0 && events == 104 && warns == 0 && delays > 0 && (reg[0x130 / 4] & 7) == 0, "active image, core stops: ret %d ev %d warn %d", ret, events, warns);
	setup_regs(0x130, 1, 0);
	ret = resolution_active_image(&isp, 4, 0, &res);
	CHECK(ret == 0 && events == 104 && warns == 1 && delays == 500000, "active image, core stuck: ret %d warn %d delay %d", ret, warns, delays);
	setup_regs(0x134, 0, 3);
	apical_wdr_fs_isp_setup(0x40);
	CHECK(polls > 3 && warns == 0 && (reg[0x268 / 4] & 0xffff) == 0x1234 && (reg[0x30 / 4] & 3) == 2, "fs setup, core stops");
	setup_regs(0x134, 1, 0);
	apical_wdr_fs_isp_setup(0x40);
	CHECK(warns == 1 && delays == 500000 && (reg[0x30 / 4] & 3) == 2, "fs setup, core stuck");

	isp.sensor.ctrl.alloc_integration_time = alloc_time;
	isp.sensor.ctrl.param.integration_time_long_max = 4000;
	isp.general.wdr_mode = 1;
	cmos.ratio_request = 0x100; cmos.integration_time = 100; cb_time = 90; cmos.exposure_ratio = 7;
	cmos_long_exposure_update(&cmos);
	CHECK(cmos.integration_time_long == 400 && cmos.exposure_ratio == (400u << 6) / 90, "wdr ratio %u", cmos.exposure_ratio);
	cmos.integration_time = 100; cb_time = 0; cmos.exposure_ratio = 77;
	cmos_long_exposure_update(&cmos);
	CHECK(cmos.exposure_ratio == 77, "zero short time: ratio %u, want the last one", cmos.exposure_ratio);

	ae.hdr.isp = &isp; isp.general.wdr_mode = 0;
	stab.global_max_exposure_ratio = 16;
	for (i = 0; i < 256; i++) ae.hist[i] = 10;
	ae.hist_total = 2560;
	tun.hist_ratio_scale = 5;	/* threshold 50: five bins + one */
	ret = ae_calculate_exposure_ratio((void *)&ae);
	CHECK(ret == 0x7f80 / (250 * 2 + 1), "ratio of a flat histogram 0x%x", ret);
	for (i = 1; i < 256; i++) ae.hist[i] = 0;
	ae.hist[0] = 2560;		/* all black: bin 0 is a valid end */
	ret = ae_calculate_exposure_ratio((void *)&ae);
	CHECK(ret == 16 << 6, "ratio of an all-black histogram 0x%x", ret);
	/* neighbour fields all 0: stock walks on below hist[]; poison marks the first word it must not reach */
	ae.hist[0] = 0; ae.hist_total = 0;
	ret = ae_calculate_exposure_ratio((void *)&ae);
	CHECK(ret == 0x40, "ratio of an empty histogram 0x%x", ret);
	return bad;
}
