/* t40_abi_2134_host.c: tuning sets around the block init and the IQ file of SwitchBin, cut out of the
 * T40 driver by check_t40_abi_2134.sh (openimp #2134). */
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
typedef uint8_t u8;
typedef uint32_t u32;
#define KERN_INFO ""
#define KERN_WARNING ""
#define printk(...) ((void)0)
#define __user
#define GFP_KERNEL 0
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
static uint32_t *box;		/* below 4 GiB: the driver keeps addresses in 32-bit words */
static size_t used = 4096;
static void *kmalloc(size_t n, int f) { (void)f; used += n; return (char *)box + used - n; }
#define kfree(p) ((void)(p))
struct mutex { int held; };
#define DEFINE_MUTEX(m) struct mutex m
#define mutex_lock(m) ((m)->held++ ? abort() : (void)0)
#define mutex_unlock(m) ((void)(m)->held--)
static struct task_struct { int id; } app = { 1 }, work = { 2 }, *current = &app;
typedef int mm_segment_t;
#define KERNEL_DS 0
#define get_fs() 0
#define set_fs(x) ((void)(x))
static unsigned long copy_from_user(void *d, const void *s, unsigned long n) { memcpy(d, s, 4); (void)n; return n - 4; }
#define TX_ISP_TUNING_CMD_T41_RUNNING_MODE 1
#define TX_ISP_TUNING_CMD_T41_SENSOR_FPS 2
#define REGTRACE_TISP_VIDIOC_DEFAULT_CMD_ISP_TUNING_T40_COMPAT 0
static bool regtrace_isp_block_init_ran;
struct regtrace_isp_m0_tuning_ctrl { uint32_t vinum, dir, id; int32_t value; };
#define T40_PSET_N	32U
#define T40_PSET_MAX	2048U
struct t40_pset { struct regtrace_isp_m0_tuning_ctrl c; u32 len; u8 *d; };
static DEFINE_MUTEX(t40_pset_lock);
static struct t40_pset t40_pset_log[T40_PSET_N];
static u32 t40_pset_n;
static struct task_struct *t40_pset_replayer;
static bool t40_pset_live;
static unsigned int t40_pset_rec_count, t40_pset_replay_count, t40_pset_replay_fail;
static void t40_pset_drop(u32 i) { (void)i; }
static bool t40_antiflick_pending_valid;	/* openimp #2625: check_t40_antiflick_session_2625.sh */
static void t40_antiflick_pending_apply(void) { }
static uint32_t hw, late;	/* the value in the block; a set that arrives while the replay runs */
static long regtrace_isp_m0_default_tuning_ioctl(unsigned int cmd, unsigned long arg);
static bool t40_pset_wanted(const struct regtrace_isp_m0_tuning_ctrl *c);
#include "pset.inc"

static int set(uint32_t v)	/* what the tuning ioctl does with a set of the application */
{
	struct regtrace_isp_m0_tuning_ctrl c = { 0, 0, 0x8000077, (int32_t)(uintptr_t)box };
	bool pset = t40_pset_wanted(&c);

	*box = v;
	if (pset)
		pset = t40_pset_record(&c);
	hw = v;
	return pset;
}
static long regtrace_isp_m0_default_tuning_ioctl(unsigned int cmd, unsigned long arg)
{
	const struct regtrace_isp_m0_tuning_ctrl *k = (const void *)arg;
	uint32_t v;

	(void)cmd;
	memcpy(&v, (void *)(uintptr_t)(uint32_t)k->value, 4);
	hw = v;
	if (late) {
		v = late; late = 0;
		current = &app; set(v); hw = 1000; current = &work;	/* the replay goes on over it */
	}
	return 0;
}

/* IQ file */
#define REGTRACE_TISP_PARAM_BYTES 64U
#define REGTRACE_TISP_BIN_HEADER_BYTES 24U
#define REGTRACE_TISP_BIN_MAX_BYTES 4096U
#define REGTRACE_TISP_STATUS_BYTES 8U
#define REGTRACE_TISP_TSBIN_BYTES 80U
#define vzalloc(n) calloc(1, n)
#define t40_vfree free
static uint8_t day[64], night[64], act[64], status[8], ts[80];
static uint8_t *regtrace_tisp_param_day_buf = day, *regtrace_tisp_param_night_buf = night, *regtrace_tisp_param_n_buf = act;
static uint8_t *regtrace_tisp_param_status_buf = status;
static char *regtrace_tisp_param_tsbin_buf = (char *)ts;
static bool regtrace_enable_tiziano_param_load;
static unsigned int regtrace_tiziano_param_load_count, regtrace_tiziano_param_load_magic0, regtrace_tiziano_param_load_magic1, regtrace_tiziano_param_load_header0,
	regtrace_tiziano_param_load_header1, regtrace_tiziano_param_load_payload_len, regtrace_tiziano_param_load_checksum;
static long regtrace_tiziano_param_load_ret, regtrace_tiziano_param_load_read_len;
static struct mutex regtrace_t40_running_mode_lock;
static char opened[96];
static int banks_locked;
static const char *regtrace_t40_resolve_bin_path(void) { return "/etc/sensor/std.bin"; }
static ssize_t regtrace_tiziano_read_file(const char *p, void *b, size_t n)
{
	(void)n;
	snprintf(opened, sizeof(opened), "%s", p);
	memset((uint8_t *)b + 24, strstr(p, "std") ? 0x11 : 0x21, 64);
	memset((uint8_t *)b + 24 + 64, strstr(p, "std") ? 0x12 : 0x22, 64);
	return 24 + 128;
}
static uint32_t regtrace_get_u32_unaligned(const uint8_t *p) { (void)p; return 0; }
static bool t40_tuning_bin_valid(const uint8_t *b, ssize_t n) { (void)b; (void)n; return true; }
static void regtrace_tiziano_param_update_samples(void) { }
static size_t strl(char *d, const char *s, size_t n) { snprintf(d, n, "%s", s); return 0; }
#define strlcpy strl
static void *bank_copy(void *d, const void *s, size_t n)
{
	if (d == day || d == night || d == act)
		banks_locked += regtrace_t40_running_mode_lock.held == 1 ? 1 : -100;
	return memcpy(d, s, n);
}
#define memcpy bank_copy
static void t40_runmode_bank_loaded(void) { }	/* check_t40_night_restart_2690.sh */
#include "load.inc"
#undef memcpy

int main(void)
{
	int bad = 0;
#define CHECK(ok, what) do { if (!(ok)) { printf("FAIL: %s\n", what); bad = 1; } } while (0)

	box = mmap((void *)0x20000000, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if ((uintptr_t)box != 0x20000000)
		return 2;
	/* a set before the init, one while it runs, one while the replay runs; then live */
	set(5);
	regtrace_isp_block_init_ran = true;
	set(6);
	hw = 0;			/* the block init wrote its defaults over both */
	late = 7;
	current = &work;
	t40_pset_replay("test");
	current = &app;
	CHECK(hw == 7, "a tuning set made during the block init or the replay is lost");
	CHECK(!set(8) && hw == 8 && !t40_pset_n, "a set after the replay is still kept");

	/* { given, name[64] } */
	{
		struct { uint32_t given; char name[64]; } rq = { 1, "/tmp/other.bin" };

		memset(act, 0x99, sizeof(act));
		CHECK(!regtrace_tiziano_load_parameters_safe(0, 0, 0) && strstr(opened, "std.bin") && act[0] == 0x11 && night[0] == 0x12, "the first load");
		act[0] = 0x55;
		CHECK(!regtrace_tiziano_load_parameters_safe(0, 0, (uintptr_t)&rq) && strstr(opened, "other.bin") && day[0] == 0x21 && night[0] == 0x22,
		      "SwitchBin does not load the named file");
		CHECK(act[0] == 0x55, "SwitchBin overwrites the bank in use");
		CHECK(!strcmp((char *)ts + 8, "/tmp/other.bin"), "the name of the loaded file");
		rq.name[0] = 0;
		CHECK(!regtrace_tiziano_load_parameters_safe(0, 0, (uintptr_t)&rq) && strstr(opened, "std.bin"), "SwitchBin without a name");
		CHECK(banks_locked == 7 && !regtrace_t40_running_mode_lock.held, "bank written without the running-mode lock");
	}

	return bad;
}
