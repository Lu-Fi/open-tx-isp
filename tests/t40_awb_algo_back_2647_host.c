/* openimp #2647 / #2648 (T40): white balance after a custom AWB library, and the libraries of a killed application.
 * Built by check_t40_awb_algo_back_2647.sh; fn.inc = functions of tx_isp_t40_recovered.c. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8; typedef uint32_t u32;
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define T40_ALGO_IDX_COUNT 2
#define EINVAL 22
#define KERN_INFO ""
#define printk(...) ((void)0)
struct mutex { int held; };
static int bad;
static void fail(const char *s) { printf("FAIL %s\n", s); bad = 1; }
static void mutex_lock(struct mutex *m) { if (m->held++) fail("lock taken twice"); }
static void mutex_unlock(struct mutex *m) { if (m->held-- != 1) fail("lock not held"); }
static struct mutex regtrace_t40_running_mode_lock, t40_algo_mutex, regtrace_tx_isp_open_lock;
static bool t40_vawb_live;
static int t40_awb_algo_manual, awb_algo_enable[2], ta_custom_en[2];
static u32 t40_awb_algo_saved[3], info[2][2];
static u32 regtrace_awb_control_mode, regtrace_awb_manual_rgain, regtrace_awb_manual_bgain;
static u32 regtrace_awb_grayworld_last_rgain, regtrace_awb_grayworld_last_bgain, regtrace_running_mode;
static u32 cmode, cgain[2], raw;
static void regtrace_awb_grayworld_apply(u32 r, u32 b) { raw = r << 16 | b; }
static bool t40_awb_live_words(u32 *m, u32 g[2], u32 cur[2]) { *m = cmode; g[0] = cgain[0]; g[1] = cgain[1]; cur[0] = cur[1] = 256; return true; }
static int32_t tisp_awb_set_mode(int32_t s, int32_t *a) { (void)s; cmode = a[0]; if (a[0]) { cgain[0] = a[1]; cgain[1] = a[2]; } return 0; }
static int32_t tisp_s_awb_attr(u32 s, uintptr_t a) { return tisp_awb_set_mode((int32_t)s, (int32_t *)a); }
/* algo close, last close */
struct inode; struct file { void *private_data; };
static struct { int pid; const char *comm; } cur0, *current = &cur0;
static int regtrace_tx_isp_open_count = 1, session_ends, libs_at_end;
static int atomic_dec_return(int *c) { return --*c; }
static void atomic_set(int *c, int v) { *c = v; }
static u32 *t40_algo_slot(int awb) { return info[awb]; }
static void t40_algo_release_locked(int awb, u32 i) { if (!t40_algo_mutex.held) fail("release without the lock"); info[awb][i] = 0; }
static int tisp_ae_algo_deinit(int s) { ta_custom_en[s] = 0; return 1; }
static void tisp_ae_algo_init(int s, int on, void *a) { (void)a; ta_custom_en[s] = on; }
static void tisp_awb_algo_init(int s, int on, int a) { (void)a; awb_algo_enable[s] = on; }
static int32_t tisp_awb_algo_deinit_internal(int32_t sec);
static int tisp_awb_algo_deinit(int s) { return tisp_awb_algo_deinit_internal(s); }
static void t40_session_end(void) { session_ends++; libs_at_end = info[0][0] || info[0][1] || info[1][0] || info[1][1]; }
static void t40_algo_session_end(void);
/* SetAwbAttr of the application */
#define BUILD_BUG_ON(x) ((void)0)
#define EFAULT 14
#define ERANGE 34
#define EOPNOTSUPP 95
#define __user
#define copy_from_user(d, s, n) (memcpy(d, s, n), 0)
static u32 regtrace_awb_control_frozen, t40_awb_set_ct, t40_awb_set_start_en, t40_awb_set_start[2];
static int tisp_awb_set_ct(int s, uintptr_t a) { (void)s; (void)a; return 0; }
static int tisp_awb_set_start(int s, uintptr_t a) { (void)s; (void)a; return 0; }
#include "wire.inc"
static struct regtrace_t40_awb_custom_wire t40_awb_set_custom;
#include "fn.inc"

static void result(u32 r, u32 b)
{
	u32 res[6] = { 0, 0, 1, r, b, 5000 };

	tisp_awb_algo_handle(0, (uintptr_t)res);
}
static void want(const char *what, u32 m, u32 r, u32 b)
{
	if (cmode == m && (!m || (cgain[0] == r && cgain[1] == b)))
		return;
	printf("FAIL %s: mode %u gains %u / %u, want %u %u / %u\n", what, cmode, cgain[0], cgain[1], m, r, b);
	bad = 1;
}
int main(void)
{
	static const u32 app[][3] = { { 0, 0, 0 }, { 1, 400, 300 }, { 5, 210, 340 }, { 9, 10, 20 } };
	struct file f = { 0 };
	u32 k;

	t40_vawb_live = true;
	for (k = 0; k < 4; k++) {
		cmode = app[k][0]; cgain[0] = app[k][1]; cgain[1] = app[k][2];
		awb_algo_enable[0] = 1;
		result(900, 128); want("first result", 1, 900, 128);
		result(500, 600); want("second result", 1, 500, 600);
		tisp_awb_algo_deinit_internal(0);
		want("after the library", app[k][0], app[k][1], app[k][2]);
		if (awb_algo_enable[0] || t40_awb_algo_manual)
			fail("still registered");
	}
	/* a setting made while the library runs is the one that comes back */
	cmode = 0;
	result(900, 128);
	{
		struct regtrace_t40_awb_attr_wire a = { .mode = 1, .gain = { 333, 444 } };

		if (regtrace_t40_tuning_set_awb_attr((uintptr_t)&a)) fail("SetAwbAttr refused");
	}
	result(500, 600); want("result after the setting", 1, 500, 600);
	tisp_awb_algo_deinit_internal(0);
	want("setting made under the library", 1, 333, 444);
	/* the open control plane keeps its own way back */
	t40_vawb_live = false; regtrace_awb_control_mode = 1; regtrace_awb_manual_rgain = 700; regtrace_awb_manual_bgain = 800;
	result(900, 128);
	if (raw != (900U << 16 | 128)) fail("control plane: result not applied");
	tisp_awb_algo_deinit_internal(0);
	if (raw != (700U << 16 | 800)) fail("control plane: gains not given back");
#ifdef T2648
	/* killed application: no close ioctl, only the last close of /dev/tx-isp */
	t40_vawb_live = true; cmode = 0;
	info[0][0] = info[1][0] = info[1][1] = 1; ta_custom_en[0] = awb_algo_enable[0] = awb_algo_enable[1] = 1;
	result(900, 128);
	regtrace_tx_isp_open_count = 2;
	regtrace_tx_isp_release(0, &f);
	if (!ta_custom_en[0] || session_ends) fail("a close that is not the last one ended the library");
	regtrace_tx_isp_release(0, &f);
	if (ta_custom_en[0] || awb_algo_enable[0] || awb_algo_enable[1]) fail("the libraries outlive the last close");
	if (session_ends != 1 || libs_at_end) fail("the session ended before its libraries");
	want("killed application", 0, 0, 0);
#endif
	return bad;
}
