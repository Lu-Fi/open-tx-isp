/* t40_antiflick_session_2625_host.c: SetAntiFlickerAttr around the block init of a session, cut out of the T40 driver by
 * check_t40_antiflick_session_2625.sh (openimp #2625).  The AE context and the bank are a model: the block init loads the
 * bank from the bin (auto 60 Hz) and builds the context from it, tisp_s_antiflick writes the context. */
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
#define KERN_ERR ""
#define printk(...) ((void)0)
#define __user
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
struct mutex { int held; };
#define DEFINE_MUTEX(m) struct mutex m
#define mutex_lock(m) ((m)->held++ ? abort() : (void)0)
#define mutex_unlock(m) ((void)(m)->held--)
static struct task_struct { int id; } app = { 1 }, *current = &app;
typedef int mm_segment_t;
#define KERNEL_DS 0
#define get_fs() 0
#define set_fs(x) ((void)(x))
#define kfree(p) ((void)(p))
static int cfu(void *d, const void *s, size_t n) { if (!s) return (int)n; memcpy(d, s, n); return 0; }
#define copy_from_user(d, s, n) cfu(d, (const void *)(s), n)
#define copy_to_user(d, s, n) cfu((void *)(d), s, n)
#define TX_ISP_TUNING_CMD_T41_RUNNING_MODE 0x8000071U
#define TX_ISP_TUNING_CMD_T41_SENSOR_FPS 0x8000001U
#define REGTRACE_TISP_VIDIOC_DEFAULT_CMD_ISP_TUNING_T40_COMPAT 0
struct regtrace_isp_m0_tuning_ctrl { uint32_t vinum, dir, id; int32_t value; };
#define T40_PSET_N 32U
struct t40_pset { struct regtrace_isp_m0_tuning_ctrl c; u32 len; u8 *d; };
static DEFINE_MUTEX(t40_pset_lock);
static struct t40_pset t40_pset_log[T40_PSET_N];
static u32 t40_pset_n;
static struct task_struct *t40_pset_replayer;
static bool t40_pset_live, regtrace_isp_block_init_ran, t40_runmode_pending_valid, regtrace_t40_allow_antiflick = true;
static unsigned int t40_pset_replay_count, t40_pset_replay_fail, regtrace_t40_antiflick_hz;
static uint32_t regtrace_isp_m0_hvflip[2], regtrace_running_mode, t40_runmode_pending;
static uint32_t t40_ae_af_req_mode, t40_ae_af_req_freq, t40_ae_af_req_mode_n, t40_ae_af_req_freq_n;
static bool t40_ae_af_req_set, t40_ae_af_req_set_n;
static uint32_t t40_antiflick_pending[2], t40_antiflick_pending_a2;
static bool t40_antiflick_pending_valid;
static struct { uint32_t mode, freq, bank; } ctx;	/* what isp-m0 and the deflicker table show */
static bool no_ctx, tuning_built, late;
static unsigned int direct, tries, live_set, in_init;
static uintptr_t regtrace_resolve_core_dev(void) { return 1; }
#define regtrace_is_kernel_ptr(p) ((uintptr_t)(p) != 0)
static uint32_t regtrace_get_u32(uintptr_t c, uint32_t o) { return tuning_built; }
static bool t40_pset_record(const struct regtrace_isp_m0_tuning_ctrl *c) { return true; }
static int t40_pset_get(const struct regtrace_isp_m0_tuning_ctrl *c, long *r) { return 0; }
static int set(uint32_t vin, uint32_t mode, uint32_t freq);
static int64_t tisp_s_antiflick(uint32_t ch, uintptr_t attr, uint32_t bank)
{
	const uint32_t *a = (const uint32_t *)attr;

	if (no_ctx) {	/* like the driver: keep it for a later init */
		if (++tries > 100)
			exit(1);
		memcpy(t40_antiflick_pending, a, 8); t40_antiflick_pending_a2 = bank; t40_antiflick_pending_valid = true;
		return 0;
	}
	live_set = t40_pset_live;
	ctx.mode = a[0]; ctx.freq = a[0] ? a[1] & 0xff : 0; ctx.bank = bank;
	return 0;
}
static long handler(struct regtrace_isp_m0_tuning_ctrl *c)
{
	uint32_t *u = (uint32_t *)(uintptr_t)(uint32_t)c->value;

	direct++;
	if (c->id != 0x08000026U || c->vinum)
		return 0;
	if (c->dir) { u[0] = ctx.mode; u[1] = ctx.freq; return 0; }
	return tisp_s_antiflick(0, (uintptr_t)u, regtrace_running_mode ? 1 : 0);
}
static long regtrace_isp_m0_default_tuning_ioctl(unsigned int cmd, unsigned long arg);
static void t40_antiflick_pending_apply(void);
#include "ioctl.inc"

static uint32_t *box;	/* below 4 GiB: the driver keeps user addresses in 32-bit words */
static long call(uint32_t vin, uint32_t dir, uint32_t id, void *p)
{
	struct regtrace_isp_m0_tuning_ctrl c = { vin, dir, id, (int32_t)(uintptr_t)p };

	return regtrace_isp_m0_default_tuning_ioctl(0, (unsigned long)&c);
}
static int set(uint32_t vin, uint32_t mode, uint32_t freq) { box[0] = mode; box[1] = freq; return call(vin, 0, 0x08000026U, box); }
static int is(uint32_t mode, uint32_t freq) { box[0] = box[1] = 77; return !call(0, 1, 0x08000026U, box) && box[0] == mode && box[1] == freq; }
static void block_init(void)
{
	tuning_built = true;
	ctx.mode = 2; ctx.freq = 60; ctx.bank = 9;
#include "init.inc"
	in_init = ctx.mode;
	if (late) { late = false; set(0, 1, 50); ctx.mode = 2; ctx.freq = 60; }	/* the set comes in while the AE context is built */
	regtrace_isp_block_init_ran = true;
}
static void stream_on(void) { block_init(); t40_pset_replay("test"); }
static void session_end(void)	/* last close of /dev/tx-isp */
{
	regtrace_isp_block_init_ran = t40_pset_live = t40_antiflick_pending_valid = t40_ae_af_req_set = t40_ae_af_req_set_n = false;
	regtrace_running_mode = 0;
}

int main(void)
{
	int bad = 0, i;
#define CHECK(ok, what) do { if (!(ok)) { printf("FAIL: %s\n", what); bad = 1; } } while (0)

	box = mmap((void *)0x20000000, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if ((uintptr_t)box != 0x20000000)
		return 2;
	for (i = 1; i <= 5; i++) {	/* timps: the set comes between EnableTuning and the first stream on */
		char what[80];

		CHECK(!set(0, 1, 50), "the set before the block init fails");
		CHECK(is(1, 50), "a get before the block init does not return the set");
		stream_on();
		snprintf(what, sizeof(what), "session %d: %u / %u Hz instead of normal 50 Hz", i, ctx.mode, ctx.freq);
		CHECK(in_init == 1, "the set reaches the AE context only after the block init");
		CHECK(ctx.mode == 1 && ctx.freq == 50 && ctx.bank == 0 && is(1, 50) && !t40_antiflick_pending_valid, what);
		session_end();
	}
	direct = 0; is(0, 0);
	CHECK(direct == 1, "a get without a set does not read the context");
	stream_on();
	CHECK(ctx.mode == 2 && ctx.freq == 60, "the set outlives the session");
	direct = 0;
	CHECK(!set(0, 0, 50) && ctx.mode == 0 && direct == 1, "a set in the running stream does not act at once");
	session_end();

	set(0, 0, 50);
	CHECK(is(0, 0), "off reads back with a frequency");
	stream_on();
	CHECK(ctx.mode == 0, "off before the block init is lost");
	session_end();

	regtrace_running_mode = 1; set(0, 1, 50); stream_on();
	CHECK(ctx.mode == 1 && ctx.bank == 1, "a night set does not go to the night bank");
	session_end();

	late = true; stream_on();
	CHECK(ctx.mode == 1 && ctx.freq == 50, "a set that comes during the block init is lost");
	CHECK(!live_set, "sets act at once while an older one is still to be applied");
	session_end();

	/* no AE context: the replay ends, the set waits */
	no_ctx = true; set(0, 1, 50); stream_on();
	CHECK(t40_pset_live && t40_antiflick_pending_valid, "without an AE context the replay does not end or drops the set");
	tries = 0; t40_pset_replay("frame");
	CHECK(!tries, "the waiting set is tried again with every frame");
	no_ctx = false; session_end();

	/* stream running, no tuning block: kept, like before */
	t40_pset_live = true; tuning_built = false;
	CHECK(!set(0, 1, 50) && t40_antiflick_pending_valid, "a set without a tuning block is refused");
	session_end(); tuning_built = true;

	direct = 0; ctx.mode = 5;
	set(1, 1, 50);
	CHECK(direct == 1 && !t40_antiflick_pending_valid, "input 1 takes the way of input 0");
	call(0, 0, 0x08000024U, box);
	CHECK(direct == 2 && !t40_antiflick_pending_valid, "another control is taken for antiflicker");
	CHECK(call(0, 0, 0x08000026U, NULL) == -EFAULT, "a bad pointer is accepted");
	return bad;
}
