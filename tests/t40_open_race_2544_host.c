/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_open_race_2544.sh (openimp #2544): one thread; step() is where a second process can open. */
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define KERN_INFO ""
#define printk(...) ((void)0)
struct inode;
struct file { void *private_data; };
static struct { int pid; const char *comm; } cur = { 1, "t" }, *current = &cur;
typedef struct { int counter; } atomic_t;
static atomic_t regtrace_tx_isp_open_count;
static int regtrace_tx_isp_open_lock;
static unsigned char regtrace_tx_isp_context[64];
static uint32_t regtrace_t40_msca_cfg_1602c_value, regtrace_msca_ch_en;
static bool t40_session_end_owed;
static bool regtrace_t40_release_reset = true;
static int locked, blocked, steps, at, wiped, torn, opened;
static struct file second;
static jmp_buf wait;                    /* the second process sleeps on the lock */
static int in_second;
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
	if (locked && in_second) { blocked = 1; longjmp(wait, 1); }
	step();
	if (locked) { printf("FAIL deadlock\n"); _Exit(1); }
	locked = 1;
}
static void mutex_unlock(int *l)
{
	locked = 0;
	if (blocked) { blocked = 0; regtrace_tx_isp_open(NULL, &second); opened = 1; }
	step();
}
static int atomic_inc_return(atomic_t *a) { return ++a->counter; }
static int atomic_dec_return(atomic_t *a) { int v = --a->counter; step(); return v; }
static void atomic_set(atomic_t *a, int v) { a->counter = v; step(); }
static void regtrace_prepare_tx_isp_context(void) { wiped++; }
static void regtrace_sync_tx_isp_slots(void) { }
static void down(void) { torn |= opened; step(); }     /* teardown after the new session began */
/* #2120: the teardown runs under the pipeline lock, taken after the open lock */
static int pipe_held;
#define t40_pipe_lock() ((void)pipe_held++)
#define t40_pipe_unlock() ((void)pipe_held--)
#define regtrace_t40_pipe_session_end down
#define t40_pset_clear down
#define t40_ae_session_clear down
#define t40_algo_session_end down            /* #2648 */
#define regtrace_t40_core_slake_reset down
#define t40_csc_session_start(v) down()     /* #2607 */
#include "body.inc"

int main(void)
{
	struct file first, third;
	int bad = 0;

	for (at = 0; at < 40; at++) {
		regtrace_tx_isp_open_count.counter = 0;
		locked = blocked = wiped = torn = opened = 0;
		steps = 1000;                   /* the first open alone */
		regtrace_tx_isp_open(NULL, &first);
		wiped = 0; steps = 0;
		regtrace_tx_isp_release(NULL, &first);
		if (!opened) {
			if (locked || regtrace_tx_isp_open_count.counter) { printf("FAIL at the end: lock %d count %d\n", locked, regtrace_tx_isp_open_count.counter); return 1; }
			break;
		}
		steps = 1000;
		if (regtrace_tx_isp_open_count.counter != 1) { printf("FAIL open at step %d: count %d, not 1\n", at, regtrace_tx_isp_open_count.counter); bad = 1; }
		if (torn) { printf("FAIL open at step %d: the old session is torn down under the new one\n", at); bad = 1; }
		wiped = 0;
		regtrace_tx_isp_open(NULL, &third);
		if (wiped) { printf("FAIL open at step %d: a third open wipes the shared context\n", at); bad = 1; }
	}
	if (at < 5 || at == 40) { printf("FAIL %d steps\n", at); bad = 1; }
	return bad;
}
