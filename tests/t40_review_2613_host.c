/* check_t40_review_2613.sh: the AWB pass while frozen, the module load without device nodes, the resend of a refused exposure. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define printk(...) 0
#define KERN_INFO ""
#define KERN_WARNING ""
#define EINVAL 22
#define ENODEV 19
#define EBUSY 16
typedef unsigned int uint;

/* tisp_awb_main_process */
static int t40_vawb_live = 1, passes, woken;
static uint regtrace_awb_control_mode;
static bool regtrace_awb_control_frozen;
static int awb_algo_enable[2], awb_algo_comp;
static void private_complete(uintptr_t c) { (void)c; woken++; }
static int64_t t40_vawb_process(void) { passes++; return 1; }

/* tx_isp_t40_core_init */
static struct { int dev; } tx_isp_platform_device;
static int real_ret, boot_ret, v4l2, undone;
static void regtrace_patch_relocated_data(void) { }
static void regtrace_irq_frame_done_work_init(void) { }
static void regtrace_apply_t40_bringup_profile(void) { }
static int regtrace_register_real_platforms(void) { return real_ret; }
static int regtrace_register_bootstrap_devices(void) { return boot_ret; }
static void regtrace_panic_dump_register(void) { }
static void regtrace_panic_dump_unregister(void) { }
static int tx_isp_t40_v4l2_init(void *dev) { (void)dev; v4l2++; return 0; }
void tx_isp_t40_core_exit(void) { undone++; }

/* regtrace_ae_sensor_apply_maybe */
#define REGTRACE_AE_SENSOR_SLOT_STRIDE 72U
#define REGTRACE_AE_SENSOR_AGAIN_DIRTY_OFFSET 768U
#define REGTRACE_AE_SENSOR_INT_DIRTY_OFFSET 792U
#define REGTRACE_AE_SENSOR_PACKED_DIRTY_OFFSET 816U
#define REGTRACE_AE_SENSOR_PACKED_OFFSET 820U
#define REGTRACE_TX_ISP_EVENT_SENSOR_EXPO 1
static bool regtrace_enable_ae_sensor_apply = true, regtrace_ae_sensor_apply_clear_dirty, regtrace_ae_sensor_apply_log_skips,
	regtrace_t40_ae_sensor_alloc_again;
static uint regtrace_ae_sensor_apply_force_packed;
static uint32_t regtrace_ae_sensor_apply_count[4], regtrace_ae_sensor_apply_skip_clean_count[4],
	regtrace_ae_sensor_apply_skip_no_core_count[4], regtrace_ae_sensor_apply_skip_zero_count[4],
	regtrace_ae_sensor_apply_force_count[4], regtrace_ae_sensor_apply_clamp_count[4], regtrace_ae_sensor_apply_last_dirty[4],
	regtrace_ae_sensor_apply_last_again_dirty[4], regtrace_ae_sensor_apply_last_int_dirty[4],
	regtrace_ae_sensor_apply_last_packed[4], regtrace_ae_sensor_apply_last_again[4], regtrace_ae_sensor_apply_last_int[4];
static long regtrace_ae_sensor_apply_last_ret[4];
static uint32_t t40_aek_resend;
static uintptr_t g_ispcore = 1;
static void *regtrace_sensor_subdev;
static uint32_t regtrace_get_u32(uintptr_t p, uint32_t off) { return p == (uintptr_t)g_ispcore && !off ? 1 : 0; }
static void regtrace_put_u32(uintptr_t p, uint32_t off, uint32_t v) { (void)p; (void)off; (void)v; }
static bool regtrace_is_kernel_ptr(const void *p) { return p; }
static uint32_t regtrace_t40_ae_max_again_index(void) { return 0; }
static uint32_t regtrace_t40_again_log2_gain(uint32_t i) { return i; }
static uint32_t regtrace_gc4653_index_of_log2(uint32_t g) { return g; }
static bool t40_expo_fs_route(uint32_t p) { (void)p; return false; }
static void t40_ae_ft_add(int a, uint32_t b, int c, uint32_t d, uint32_t e, int f) { }
static long sensor_ret;
static unsigned int writes;
static long regtrace_sensor_call_sensor_ioctl(int cmd, void *p) { (void)cmd; (void)p; writes++; return sensor_ret; }

#include "fn.inc"

static int bad;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); bad = 1; } } while (0)
static unsigned int calls(unsigned int n)
{
	unsigned int w = writes;

	while (n--)
		(void)regtrace_ae_sensor_apply_maybe(0, "test");
	return writes - w;
}
int main(void)
{
	unsigned int w;

	regtrace_awb_control_frozen = true;
	tisp_awb_main_process();
	CHECK(passes == 1, "frozen white balance: gamma, CCM, ADR, defog and BCSH do not get the exposure");
	regtrace_awb_control_frozen = false;
	regtrace_awb_control_mode = 1;
	awb_algo_enable[0] = 1;
	tisp_awb_main_process();
	CHECK(passes == 1 && woken == 1, "gains written without an AWB context are not kept");

	boot_ret = -EBUSY;
	CHECK(tx_isp_t40_core_init() == -EBUSY, "the module stays loaded without its device nodes");
	CHECK(undone == 1 && !v4l2, "a failed load is not undone");
	boot_ret = 0;
	CHECK(!tx_isp_t40_core_init() && undone == 1 && v4l2 == 1, "a good load is undone");

	regtrace_ae_sensor_apply_force_packed = 0x50100;
	CHECK(calls(200) == 1, "an accepted exposure is sent again");
	sensor_ret = -5;
	regtrace_ae_sensor_apply_force_packed = 0x50200;
	CHECK(calls(4) == 4, "a refused exposure is not sent again at once");
	w = calls(32000);
	CHECK(w <= 1001, "a sensor that always refuses gets the whole exposure on every call");
	CHECK(w >= 999, "a refused exposure is given up");
	sensor_ret = 0;
	CHECK(calls(64) == 1, "after the sensor took the exposure it is sent again");
	sensor_ret = -5;
	regtrace_ae_sensor_apply_force_packed = 0x50300;
	(void)calls(100);
	regtrace_ae_sensor_apply_force_packed = 0x50400;
	CHECK(calls(4) == 4, "a new exposure waits because the last one was refused");
	sensor_ret = 0;
	t40_aek_resend = 1;
	CHECK(calls(3) == 1, "the restart resend");
	return bad;
}
