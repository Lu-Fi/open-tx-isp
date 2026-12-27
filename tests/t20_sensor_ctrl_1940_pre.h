/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #1940: the kernel, SDK and core declarations that
 * driver/t20/tx_isp_t20_sensor_ctrl.c uses, for t20_sensor_ctrl_1940.py.
 * Only the used members, at the offsets of the T20 / T10 module (3.10).
 */
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
typedef int32_t s32;
#define EXPORT_SYMBOL(x) extern int __export_##x
#define module_param(n, t, p) static void *__param_##n __attribute__((used)) = &n
#define KERN_ERR "<3>"
#define ENODEV 19
#define ERANGE 34
#define ENOENT 2
#define ISP_ERROR 254
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define min_t(t, x, y) ({ t _x = (x); t _y = (y); _x < _y ? _x : _y; })
#define max_t(t, x, y) ({ t _x = (x); t _y = (y); _x > _y ? _x : _y; })
#define clamp_t(t, v, l, h) min_t(t, max_t(t, v, l), h)
#define AT(s, m, o) _Static_assert(offsetof(s, m) == (o), #m)
int printk(const char *fmt, ...);
/* one bit operation at a time in the emulator */
static inline void set_bit(int nr, unsigned long *p) { *p |= 1ul << nr; }
static inline bool test_and_clear_bit(int nr, unsigned long *p)
{
	bool was = *p >> nr & 1;

	*p &= ~(1ul << nr);
	return was;
}
uint64_t div_u64(uint64_t n, uint32_t d);

/* SDK tx-isp-common.h */
#define LOG2_GAIN_SHIFT 16
#define TX_ISP_SENSOR_PREVIEW_RES_MAX_FPS 1
#define TX_ISP_SENSOR_FULL_RES_MAX_FPS 2
enum { TX_SENSOR_CONTROL_INTERFACE_I2C = 1, TX_SENSOR_CONTROL_INTERFACE_SPI };
enum { TX_ISP_PRIVATE_IOCTL_SET, TX_ISP_PRIVATE_IOCTL_SENSOR_RESIZE = 8 };
enum { TX_ISP_NOTIFY_PRIVATE_IOCTL = 6 };
struct isp_private_ioctl { int dir, cmd, value; };
struct tx_isp_notify_argument { int value, ret; };
struct tx_isp_sensor_attribute {
	const char *name;
	unsigned int chip_id;
	int cbus_type;
	unsigned int cbus_mask, cbus_device;
	char bus[68];
	unsigned int max_again, max_dgain, again, dgain;
	unsigned short min_integration_time, min_integration_time_native;
	unsigned short max_integration_time_native, integration_time_limit;
	unsigned int integration_time;
	unsigned short total_width, total_height, max_integration_time;
	unsigned short integration_time_apply_delay, again_apply_delay;
	unsigned short dgain_apply_delay, one_line_expr_in_us;
	struct {
		unsigned int (*alloc_again)(unsigned int, unsigned char, unsigned int *);
		unsigned int (*alloc_dgain)(unsigned int, unsigned char, unsigned int *);
	} sensor_ctrl;
};
AT(struct tx_isp_sensor_attribute, max_again, 88);
AT(struct tx_isp_sensor_attribute, integration_time, 112);
AT(struct tx_isp_sensor_attribute, sensor_ctrl, 132);

/* driver/t20/sdk/source/apical-isp/tx-isp-core.h, 3.10 kernel */
enum { TX_ISP_I2C_SET_AGAIN, TX_ISP_I2C_SET_DGAIN, TX_ISP_I2C_SET_INTEGRATION, TX_ISP_I2C_SET_BUTTON };
struct v4l2_subdev;
struct v4l2_device {
	char r0[52];
	void (*notify)(struct v4l2_subdev *sd, unsigned int id, void *arg);
};
struct v4l2_subdev { char r0[96]; struct v4l2_device *v4l2_dev; };
struct tx_isp_core_device {
	void *dev;
	struct v4l2_subdev sd;
	char r0[112];
	struct {
		struct { uint32_t width, height; char r0[40]; } mbus;
		struct tx_isp_sensor_attribute *attr;
		unsigned int vi_max_width, vi_max_height, fps;
	} vin;
	char r1[100];
	struct { unsigned int flag, value; } i2c_msgs[TX_ISP_I2C_SET_BUTTON];
};
AT(struct tx_isp_core_device, sd.v4l2_dev, 100);
AT(struct tx_isp_core_device, vin.mbus.width, 216);
AT(struct tx_isp_core_device, vin.attr, 264);
AT(struct tx_isp_core_device, vin.fps, 276);
AT(struct tx_isp_core_device, i2c_msgs, 380);

/* SDK sensor_drv.h */
typedef struct apical_sbus {
	uint32_t mask;
	uint8_t device;
	uint32_t control;
	void *priv[3];
} apical_sbus_t, *apical_sbus_ptr_t;
typedef struct { uint16_t again, dgain; char r0[10]; } sensor_context_t;
typedef struct {
	uint8_t mode;
	struct { uint16_t width, height; } total, active;
	sensor_context_t sensor_ctx;
	int32_t again_log2_max, dgain_log2_max;
	uint32_t integration_time_min, integration_time_max;
	uint32_t integration_time_long_max, integration_time_limit;
	uint16_t day_light;
	uint8_t integration_time_apply_delay, analog_gain_apply_delay, digital_gain_apply_delay;
	uint32_t r0[4];
} sensor_param_t;
typedef struct {
	apical_sbus_t sbus;
	sensor_param_t param;
	void (*hw_reset_disable)(void);
	void (*hw_reset_enable)(void);
	int32_t (*alloc_analog_gain)(int32_t, sensor_context_t *);
	int32_t (*alloc_digital_gain)(int32_t, sensor_context_t *);
	void (*alloc_integration_time)(uint16_t *, sensor_context_t *);
	void (*set_integration_time)(apical_sbus_ptr_t, uint16_t, sensor_param_t *);
	void (*start_changes)(apical_sbus_ptr_t, sensor_context_t *);
	void (*end_changes)(apical_sbus_ptr_t, sensor_context_t *);
	void (*set_analog_gain)(apical_sbus_ptr_t, uint32_t, sensor_context_t *);
	void (*set_digital_gain)(apical_sbus_ptr_t, uint32_t, sensor_context_t *);
	uint16_t (*get_normal_fps)(sensor_param_t *);
	uint16_t (*read_black_pedestal)(apical_sbus_ptr_t, int, uint32_t);
	void (*set_mode)(apical_sbus_ptr_t, uint8_t, sensor_param_t *);
	void (*set_wdr_mode)(apical_sbus_ptr_t, uint8_t, sensor_param_t *);
	uint8_t (*fps_control)(apical_sbus_ptr_t, uint8_t, sensor_param_t *);
	uint16_t (*get_id)(apical_sbus_ptr_t);
	void (*disable_isp)(apical_sbus_ptr_t);
	uint32_t (*get_lines_per_second)(apical_sbus_ptr_t, sensor_param_t *);
} sensor_control_t, *sensor_control_ptr_t;
AT(sensor_control_t, param.again_log2_max, 48);
AT(sensor_control_t, param.integration_time_apply_delay, 74);
AT(sensor_control_t, hw_reset_disable, 96);
AT(sensor_control_t, get_lines_per_second, 164);
void apical_sbus_i2c_init(apical_sbus_t *bus);
void apical_sbus_spi_init(apical_sbus_t *bus);

/* SDK calibration and math interface */
enum {
	_CALIBRATION_BLACK_LEVEL_R_LINEAR = 116, _CALIBRATION_BLACK_LEVEL_B_LINEAR = 121,
	_CALIBRATION_BLACK_LEVEL_GB_LINEAR = 126, _CALIBRATION_BLACK_LEVEL_GR_LINEAR = 131,
};
typedef struct { uint16_t x, y; } modulation_entry_t;
uint16_t *_GET_USHORT_PTR(uint32_t id);
uint32_t _GET_ROWS(uint32_t id);
uint16_t calc_modulation_u16(uint16_t x, const modulation_entry_t *table, int rows);
uint32_t log2_fixed_to_fixed(uint32_t v, int in, uint8_t out);
uint32_t math_exp2(uint32_t v, uint8_t in, uint8_t out);
extern struct {
	uint8_t global_antiflicker_enable, global_anti_flicker_frequency;
	uint8_t global_manual_integration_time, global_manual_isp_digital_gain;
	uint8_t global_manual_sensor_analog_gain, global_isp_digital_gain;
	uint8_t global_max_isp_digital_gain, global_max_sensor_analog_gain;
	uint8_t global_sensor_analog_gain;
	uint16_t global_integration_time, global_max_integration_time;
} stab;
