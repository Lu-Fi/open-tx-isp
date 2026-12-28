/* SPDX-License-Identifier: GPL-2.0 */
/* check_t23_open_race_2587.sh (openimp #2587): one thread; step() is where a second process can open. */
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define KERN_INFO ""
#define printk(...) ((void)0)
struct inode;
struct file { void *private_data; };
struct tx_isp_subdev;
static struct { int pid; const char *comm; } cur = { 1, "t" }, *current = &cur;
typedef struct { int counter; } atomic_t;
static atomic_t regtrace_tx_isp_open_count;
static int regtrace_tx_isp_open_lock, regtrace_t23_sensor_pins;
static unsigned char regtrace_tx_isp_private[64];
static int t23_frame_path = 1, t23_vfp_fs_sd = 1, regtrace_t23_sensor_session_reinit, regtrace_t23_source_ae_oem;
static bool regtrace_t23_source_awb_hlil_tuning_loaded, regtrace_t23_sensor_session_pending;
static int locked, blocked, steps, at, setups, torn, opened, pins, in_second, bad;
static struct file second;
static jmp_buf wait;			/* the second process sleeps on the lock */
static int regtrace_tx_isp_open(struct inode *inode, struct file *file);

static void step(void)
{
	if (steps++ != at)
		return;
	in_second = 1;
	if (setjmp(wait) == 0) {
		regtrace_tx_isp_open(NULL, &second);
		opened = 1;
	}
	in_second = 0;
}
static void mutex_lock(int *l)
{
	(void)l;
	if (locked && in_second) { blocked = 1; longjmp(wait, 1); }
	step();
	if (locked) { printf("FAIL deadlock\n"); _Exit(1); }
	locked = 1;
}
static void mutex_unlock(int *l)
{
	(void)l;
	locked = 0;
	if (blocked) { blocked = 0; regtrace_tx_isp_open(NULL, &second); opened = 1; }
	step();
}
/* t23_fs_lock is taken in these two and by the holders of open / release: never under the open lock */
static void t23_fs_wait_prime(struct file *f) { (void)f; if (locked && !in_second) { printf("FAIL prime wait under the open lock\n"); bad = 1; } }
static void t23_fs_after_release(struct file *f) { (void)f; if (locked) { printf("FAIL t23_fs_after_release under the open lock\n"); bad = 1; } }
static int t23_fs_kfile(struct file *f) { (void)f; return 0; }
static int atomic_inc_return(atomic_t *a) { return ++a->counter; }
static int atomic_dec_and_test(atomic_t *a) { int v = --a->counter; step(); return !v; }
static void up(void) { setups++; }
static void down(void) { torn |= opened; step(); }	/* teardown after the new session began */
static void fs_activate_module(void *p) { (void)p; up(); }
static void fs_slake_module(void *p) { (void)p; down(); }
#define regtrace_t23_bcsh_user_defaults up
#define t23_sess_restore up
#define t23_aelift_session_open up
#define t23x_rec_session_open up
#define t23_osd_session_open up
#define regtrace_t23_flip_session_open up
#define regtrace_t23_txisp_last_close down
#define t23_algo_release down
static void regtrace_t23_fcrop_unlock(const char *why) { (void)why; down(); }
static void regtrace_t23_pin_sensor_owner(void) { pins++; }
static void tx_isp_sensor_unpin_all(int *p) { (void)p; down(); pins = 0; }
#include "body.inc"

int main(void)
{
	struct file first;

	for (at = 0; at < 40; at++) {
		regtrace_tx_isp_open_count.counter = 0;
		locked = blocked = torn = opened = pins = 0;
		steps = 1000;			/* the first open alone */
		regtrace_tx_isp_open(NULL, &first);
		steps = 0;
		regtrace_tx_isp_release(NULL, &first);
		if (!opened) {
			if (locked || pins || regtrace_tx_isp_open_count.counter) { printf("FAIL at the end: lock %d pins %d count %d\n", locked, pins, regtrace_tx_isp_open_count.counter); return 1; }
			break;
		}
		steps = 1000;
		if (regtrace_tx_isp_open_count.counter != 1) { printf("FAIL open at step %d: count %d, not 1\n", at, regtrace_tx_isp_open_count.counter); bad = 1; }
		if (torn) { printf("FAIL open at step %d: the old session is torn down under the new one\n", at); bad = 1; }
		if (!pins) { printf("FAIL open at step %d: the new session has no sensor pin\n", at); bad = 1; }
	}
	if (at < 5 || at == 40) { printf("FAIL %d steps\n", at); bad = 1; }
	return bad;
}
