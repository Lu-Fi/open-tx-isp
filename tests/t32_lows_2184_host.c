/* Host model for check_t32_lows_2184.sh (openimp #2184): sizes, selectors and openers of the T32 / T33 driver. */
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <errno.h>
typedef unsigned int u32; typedef unsigned char u8;
struct inode; struct file;
#define DEFINE_MUTEX(n) int n
#define mutex_lock(l) (locks++)
#define mutex_unlock(l) (locks--)
#define spin_lock_irqsave(l, f) ((void)(f = 0))
#define spin_unlock_irqrestore(l, f) ((void)f)
#define kfree(p) ((void)(p), lut_freed++)
static int locks, lut_freed, irq_en, reinits;
static void enable_irq(int i) { irq_en++; }
static void disable_irq(int i) { irq_en--; }
#define reinit_completion(c) (reinits++)
#define init_completion(c) (reinits++)
#define complete(c) ((void)0)
static int ldc_lock, ldc_irq, ldc_done, ldc_irq_on, ldc_irq_ok = 1; static u32 ldc_consec_timeouts;
static unsigned int ldc_users;
#define LDC_SLOTS 12
static void *ldc_lut[LDC_SLOTS];
/* MSCA flip words: the state and the byte range the accessors touch */
#define T32_MSCA_SET_SZ 1024
#define T32_TC_CH 3
static u8 t32_tc_msca_sb[3 * T32_MSCA_SET_SZ], t32_tc_mirrflip; static int t32_tc_mf_lock, oob;
static struct { u32 flip[3]; } t32_tc[T32_TC_CH];
static void t32_msca_get_mirr_flip(const u8 *sb, u8 *b) { if ((b[0] & 3) > 2) oob++; }
static void t32_msca_set_mirr_flip(u8 *sb, const u8 *b, u8 *r) { if ((b[0] & 3) > 2) oob++; }
static int t33_msca_hv_flip_get(u32 ch, void *f) { return -1; }
static int t33_msca_hv_flip_set(u32 ch, void *f) { return -1; }
/* T33 list 23 */
#define T33_MOD_MSCA 23
#define T32_MSCA_CH_EN 0
#define T33_SW(l, i, v) ((l)[(i) + 1] = (v))
static u32 t33_msca_direct, t33_msca_listed; static int t33_msca_refresh, allocs; static u32 list[256];
static u32 *t33_mod_buf(u32 id) { allocs++; return list; }
static int t33_msca_chx_stream_set(u32 c, int on) { return 1; }
static bool t32_msca_regs_live(void) { return false; }
static u32 isp_rd(u32 r) { return 0; }
/* error status 0x30068 */
struct seq_file { char b[400]; int n; };
static char log_[400]; static int logn, logs, slept;
#include <stdarg.h>
static void isp_printf(int l, const char *f, ...) { va_list a; va_start(a, f); logn = vsnprintf(log_, sizeof(log_), f, a); va_end(a); logs++; }
static void seq_printf(struct seq_file *m, const char *f, ...) { va_list a; va_start(a, f); m->n += vsnprintf(m->b + m->n, sizeof(m->b) - m->n, f, a); va_end(a); }
/* CSC mode of the frames */
static u32 t32_front_le32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static u8 t33_csc_full[40], t32_csc_full[40], *csc_para[4], *t32_csc_live;
static void isp_wr(u32 r, u32 v) { }
#ifndef TX_ISP_T33
/* RAW snapshot (T32): the wait ends early, the frame the VIC was given ends after done_ms */
#define ACCESS_ONCE(x) (x)
static struct { struct { u32 vinum, count, type, mode, frame_size, paddr; } req; int armed, busy; u32 x, n, stride, snaps, done, timeouts; } snap;
#define T32_VIC_BASE(c) 0
static int snap_done, done_ms, ctrls;
static int t32_core_sensor_size(u32 *w, u32 *h) { *w = 64; *h = 32; return 0; }
static void t32_hw_wr(u32 r, u32 v) { if (r == 0x300) ctrls++; }
static u32 t32_hw_rd(u32 r) { return 0; }
void t32_snap_vic_irq(u32 ch, u32 sta, u32 sta2);
static void msleep(int ms) { slept += ms; if (snap.busy && done_ms >= 0 && slept >= done_ms) t32_snap_vic_irq(0, 0x10, 1); }
static int wait_rc, starts;
static long wait_for_completion_interruptible_timeout(int *c, long t) { int i; for (i = 0; i < starts; i++) t32_snap_vic_irq(0, 0x10, i > 0); return wait_rc; }
#endif
#include "bodies.h"
static int fails;
#define CHECK(c, m) do { if (!(c)) { fails++; printf("FAIL: %s\n", m); } } while (0)
int main(void)
{
	u8 f; int i;

	/* IPC / LDC memory: nothing needed -> any block; else an address, the size and no wrap */
	CHECK(t32_ipc_mem_ok(0, 0, 0) && t32_ipc_mem_ok(0, 0x1000, 0), "nothing needed");
	CHECK(t32_ipc_mem_ok(4096, 0x2000000, 4096) && !t32_ipc_mem_ok(4096, 0x2000000, 4095), "size bound");
	CHECK(!t32_ipc_mem_ok(4096, 0, 8192) && !t32_ipc_mem_ok(0x2000, 0xfffff000, 0x2000), "address 0 / wrap");
	/* the MSCA mirror / flip selector */
	for (i = 0; i < 8; i++) {
		int sel = i & 3, ch = i >> 2;

		f = 0xfc | sel;
		CHECK((t32_tx_os_tisp_s_hv_flip(ch, &f) == 0) == (sel < 3), "set selector");
		CHECK((t32_tx_os_tisp_g_hv_flip(ch, &f) == 0) == (sel < 3), "get selector");
	}
	CHECK(!oob && !t32_tc[1].flip[0] == !t32_tc[1].flip[1], "selector past the state");
	/* /dev/offline_ldc: the second opener and its close leave the running job of the first alone */
	t32_ldc_open(NULL, NULL); CHECK(irq_en == 1 && reinits == 1, "first open");
	t32_ldc_open(NULL, NULL); CHECK(irq_en == 1 && reinits == 1, "second open");
	t32_ldc_release(NULL, NULL); CHECK(irq_en == 1 && !lut_freed, "first close");
	t32_ldc_release(NULL, NULL); CHECK(irq_en == 0 && !ldc_irq_on && lut_freed == LUTS, "last close");
	t32_ldc_open(NULL, NULL); CHECK(irq_en == 1 && reinits == 2, "open again"); t32_ldc_release(NULL, NULL);
	CHECK(!locks && !irq_en, "lock / interrupt balance");
#ifdef TX_ISP_T33
	/* a stop before list 23 exists allocates nothing (called under a spinlock) */
	CHECK(!t33_msca_list_stop_begin(1) && !allocs, "stop without a list");
	t33_msca_listed = 2; CHECK(t33_msca_list_stop_begin(1) && allocs == 1 && !t33_msca_listed && t33_msca_refresh, "stop of a listed channel");
#endif
	{	/* A-04: every error counts, each status bit is reported once; no error, no rows */
		struct seq_file m = { "", 0 };

		t32_isp_err_show(&m); CHECK(!m.n && !logs, "no error");
		t32_isp_err_count(0x10); t32_isp_err_count(0x10);
		CHECK(logs == 1 && !strcmp(log_, "ispcore: irq-status unusual 0x00000010\n"), "first broken frame");
		t32_isp_err_count(0x30); CHECK(logs == 2, "first overflow");
		t32_isp_err_show(&m);
		CHECK(!strcmp(m.b, "isp0 debug : 3\nisp0 debug overflow : 1\nisp0 debug breakfrm : 3\n"), "rows");
		t32_isp_err_count(0x8000); CHECK(logs == 2 + (LUTS != 0) && t32_isp_errs[0] == 4, "0x8000 alone");
	}
	/* L-09: the frame's CSC mode word */
	t33_csc_full[36] = t32_csc_full[36] = 4; CHECK(t32_hw_csc_mode() == 0, "no CSC section");
	csc_para[0] = t32_csc_live = t33_csc_full; CHECK(t32_hw_csc_mode() == 4, "CSC mode");
#ifndef TX_ISP_T33
	{	/* L-05: the call does not return while the VIC still writes into the caller's buffer */
		u32 rq[6] = { 0, 4, 0, 1, 4096, 0x4000000 };

		starts = 1; wait_rc = -512; done_ms = 30;
		CHECK(t32_snap_raw(rq) == -1 && ctrls == 1 && !snap.busy && slept == 30, "signal in a frame");
		slept = 0; done_ms = -1; CHECK(t32_snap_raw(rq) == -1 && slept == 200, "stopped sensor");
		snap.busy = 0; slept = 0; starts = 0; CHECK(t32_snap_raw(rq) == -1 && !slept, "signal before a frame");
		rq[3] = 0; rq[1] = 1; starts = 2; wait_rc = 5; CHECK(t32_snap_raw(rq) == 0 && !slept && snap.done == 1, "good snapshot");
	}
#endif
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return !!fails;
}
