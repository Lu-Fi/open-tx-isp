/*
 * Host model of the T32/T33 tuning frame-done wait (openimp #2179).  check_t32_fdwait_2179.sh pastes
 * t32_tunctl_ctrl and t32_tx_os_isp_frame_done_wait from tx_isp_t32_tunctl.c (FD_BODIES).  Vendor: the
 * 0x8000091 get runs isp_frame_done_wait without a mutex and passes the user word to schedule_timeout as jiffies
 * (tx-isp-t32.ko 0xb1dc, tx-isp-t33.ko 0x9aa8).  Checked: t32_tc_lock is not held while the 0x91 get runs (and is
 * held for every other control), the timeout is the raw word, lock balance, the copy back.
 * openimp #2483: a second caller that enters after the frame end does not hide it from the first; words above
 * LONG_MAX are clamped.
 */
#include <stdio.h>
#include <string.h>
typedef unsigned int u32;
#define __user
#define T32_TC_CH 3
#define T32_TC_ID_FIRST 0x08000000U
#define T32_SC_FLIP_PEND 0
#define ENOIOCTLCMD 515
#define EINVAL 22
#define EFAULT 14
#define T32_TX_A(p) ((u32)(unsigned long)(p))
static int lock_depth, lock_max_in_gctrl, lock_in_sctrl, copies, t_last, waits;
static long t_seen;
static u32 t32_tc_core[512], t32_tc_isp[64], t32_tc_fd_cnt[T32_TC_CH][2] = { { 5, 6 }, { 7, 8 }, { 9, 10 } };
static int t32_tc_fd_wq;
#define mutex_lock(m) (lock_depth++)
#define mutex_unlock(m) (lock_depth--)
#define ACCESS_ONCE(x) (*(volatile __typeof__(x) *)&(x))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define wake_up_interruptible(q) ((void)(q))
static int two, seen;		/* two: frame end, then a second caller, before the first one runs again */
static void second(void);
#define wait_event_interruptible_timeout(q, c, t) do { int first = two; waits++; t_seen = (t); if (first) second(); \
	if (first) seen |= !!(c); else seen |= !!(c) << 1; } while (0)
static void t32_tc_refresh(u32 ch) { (void)ch; }
static int t32_tc_served(u32 id) { return id - T32_TC_ID_FIRST < 0x100; }
static void t33_core_flip_request(u32 ch, u32 m) { (void)ch; (void)m; }
static int copy_to_user(void *a, const void *b, int n) { (void)a; (void)b; (void)n; copies++; return 0; }
static u32 cur_id;
static int t32_tx_core_ops_s_ctrl(u32 ch, u32 isp, u32 ctrl) { (void)ch; (void)isp; (void)ctrl; lock_in_sctrl = lock_depth; return 0; }
int t32_tx_os_isp_frame_done_wait(u32 ch, u32 wait, void *count);
static int t32_tx_core_ops_g_ctrl(u32 ch, u32 isp, u32 ctrl)
{
	u32 c[2];

	(void)isp; (void)ctrl;
	if (lock_depth > lock_max_in_gctrl)
		lock_max_in_gctrl = lock_depth;
	if (cur_id == T32_TC_ID_FIRST + 0x91)
		t32_tx_os_isp_frame_done_wait(ch, 1234567, c);
	return 0;
}
FD_BODIES
static void second(void)
{
	u32 c[2];

	two = 0;
	t32_tunctl_frame_done(1);
	t32_tx_os_isp_frame_done_wait(1, 5, c);
}
int main(void)
{
	static const u32 ws[] = { 0, 1, 10, 100, 2000, 0x7fffffff, 0x80000000u, 0xffffffffu };
	u32 w[4], i, ch, c[2];
	int fails = 0, r;

	for (ch = 0; ch < T32_TC_CH; ch++)
		for (i = 0; i < sizeof(ws) / sizeof(ws[0]); i++) {
			waits = 0; seen = 0;
			r = t32_tx_os_isp_frame_done_wait(ch, ws[i], c);
			if (r || seen || c[0] != t32_tc_fd_cnt[ch][0] || c[1] != t32_tc_fd_cnt[ch][1] ||
			    waits != (ws[i] != 0) || (ws[i] && t_seen != (long)(ws[i] > 0x7fffffff ? 0x7fffffff : ws[i]))) {
				printf("FAIL: wait ch %u %#x: r %d waits %d timeout %ld\n", ch, ws[i], r, waits, t_seen);
				fails++;
			}
		}
	two = 1; seen = 0;
	t32_tx_os_isp_frame_done_wait(1, 5, c);
	if (seen != 1) { printf("FAIL: two callers on one channel: %d\n", seen); fails++; }
	t32_tc_fd_cnt[2][0] = ~0u; t32_tunctl_frame_done(2);
	if (t32_tc_fd_cnt[2][0] || t32_tc_fd_cnt[2][1] != 11) { printf("FAIL: counter carry\n"); fails++; }
	for (i = 0; i < 0x100; i++)
		for (ch = 0; ch < 2; ch++) {
			w[0] = 0; w[1] = ch; w[2] = T32_TC_ID_FIRST + i; w[3] = 0;
			cur_id = w[2]; lock_depth = 0; lock_max_in_gctrl = -1; lock_in_sctrl = -1; copies = 0;
			r = (int)t32_tunctl_ctrl(w, 0);
			if (r || lock_depth) { printf("FAIL: id %#x dir %u r %d depth %d\n", i, ch, r, lock_depth); fails++; continue; }
			if (ch && copies != 1) { printf("FAIL: id %#x no copy back\n", i); fails++; }
			if (ch && lock_max_in_gctrl != (i == 0x91 ? 0 : 1)) {
				printf("FAIL: id %#x get under lock depth %d\n", i, lock_max_in_gctrl); fails++;
			}
			if (!ch && lock_in_sctrl != 1) { printf("FAIL: id %#x set lock %d\n", i, lock_in_sctrl); fails++; }
		}
	w[0] = T32_TC_CH; w[1] = 1; w[2] = T32_TC_ID_FIRST + 0x91; lock_depth = 0;
	if (t32_tunctl_ctrl(w, 0) != -EINVAL || lock_depth) { printf("FAIL: bad channel\n"); fails++; }
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return fails != 0;
}
