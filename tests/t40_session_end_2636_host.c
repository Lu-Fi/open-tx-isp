/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_session_end_2636.sh (openimp #2636): /dev/tx-isp and the frame channels released in every order */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define KERN_INFO ""
#define __maybe_unused __attribute__((unused))
#define printk(...) ((void)0)
struct inode;
struct file { void *private_data; int ch; bool stream; };
static struct { int pid; const char *comm; } cur = { 1, "t" }, *current = &cur;
typedef struct { int counter; } atomic_t;
static atomic_t regtrace_tx_isp_open_count;
static int regtrace_tx_isp_open_lock, pipe_held, bad;
static unsigned char regtrace_tx_isp_context[64];
static uint32_t regtrace_t40_msca_cfg_1602c_value, regtrace_msca_ch_en = ~0U;
static bool regtrace_t40_release_reset = true;
static bool parked;                     /* sensor, VIC and interrupts still run without a channel */
static int resets, stops, clears;
#define OK(c) do { if (!(c)) { printf("line %d: %s (resets %d stops %d clears %d)\n", __LINE__, #c, resets, stops, clears); bad = 1; } } while (0)

static void mutex_lock(int *l) { OK(!*l && !pipe_held); *l = 1; }       /* the open lock comes before the pipeline lock */
static void mutex_unlock(int *l) { OK(*l && !pipe_held); *l = 0; }
static void t40_pipe_lock(void) { pipe_held++; }
static void t40_pipe_unlock(void) { OK(pipe_held > 0); pipe_held--; }
static int atomic_inc_return(atomic_t *a) { OK(regtrace_tx_isp_open_lock); return ++a->counter; }
static int atomic_dec_return(atomic_t *a) { OK(regtrace_tx_isp_open_lock); return --a->counter; }
static int atomic_read(const atomic_t *a) { OK(regtrace_tx_isp_open_lock && pipe_held); return a->counter; }
static void atomic_set(atomic_t *a, int v) { a->counter = v; }
static void regtrace_prepare_tx_isp_context(void) { }
static void regtrace_sync_tx_isp_slots(void) { }
static int regtrace_fr_mark(int a, int b) { return 0; }
static int regtrace_framechan_index(struct file *f) { return f->ch; }
static void regtrace_t40_pipe_session_end(void) { OK(regtrace_tx_isp_open_lock && pipe_held); stops += parked; parked = false; }
static void t40_pset_clear(void) { clears++; }
static void t40_ae_session_clear(void) { }
static void t40_algo_session_end(void) { }     /* #2648 */
#define t40_csc_session_start(v) ((void)0)
static void regtrace_t40_core_slake_reset(void)
{
	OK(regtrace_tx_isp_open_lock && pipe_held && !parked);
	OK(regtrace_msca_ch_en == 0 || regtrace_msca_ch_en == ~0U);     /* never under a running stream */
	resets++;
}
static void stream(struct file *f, bool on)
{
	OK(!pipe_held);
	if (on && regtrace_msca_ch_en == ~0U)
		regtrace_msca_ch_en = 0;
	if (on)
		regtrace_msca_ch_en |= 1U << f->ch;
	else
		regtrace_msca_ch_en &= ~(1U << f->ch);
	parked = !on && !regtrace_msca_ch_en;
	f->stream = on;
}
static void regtrace_framechan_release_owned(int ch, struct file *f) { if (f->stream) stream(f, false); }
#include "body.inc"

#define IS(r, s) do { OK(resets == (r) && stops == (s)); OK(!regtrace_tx_isp_open_lock && !pipe_held); } while (0)
int main(void)
{
	/* the release orders of one streamer: 0 = tx-isp, 1 / 2 = frame channel 0 / 1 */
	static const int order[6][3] = { {0,1,2}, {0,2,1}, {1,0,2}, {2,0,1}, {1,2,0}, {2,1,0} };
	struct file a, b, c0 = { 0, 0 }, c1 = { 0, 1 }, d = { 0, 0 };
	int i, j;

	regtrace_tx_isp_open(NULL, &a); regtrace_tx_isp_release(NULL, &a);     /* no stream since the module load */
	IS(1, 0);
	for (i = 0; i < 12; i++) {
		resets = stops = 0;
		regtrace_tx_isp_open(NULL, &a);
		stream(&c0, true); stream(&c1, true);
		if (i >= 6) { stream(&c0, false); stream(&c1, false); IS(0, 0); }     /* stopped before the nodes are closed */
		for (j = 0; j < 3; j++) {
			int x = order[i % 6][j];

			OK(!resets || i >= 6);
			x ? regtrace_framechan_release(NULL, x == 1 ? &c0 : &c1) : regtrace_tx_isp_release(NULL, &a);
		}
		IS(1, 1); OK(!parked);
		j = clears; regtrace_framechan_release(NULL, &d); IS(1, 1); OK(clears == j);   /* a later look at the node */
	}

	/* two processes: B streams on while A ends the session; a third one opens the channel for a look */
	resets = stops = 0;
	regtrace_tx_isp_open(NULL, &a); stream(&c1, true);
	regtrace_tx_isp_release(NULL, &a); IS(0, 0);
	i = clears;
	regtrace_framechan_release(NULL, &d); IS(0, 0); OK(clears == i);
	regtrace_tx_isp_open(NULL, &b); regtrace_framechan_release(NULL, &c1); IS(0, 0); OK(parked && clears == i);      /* a new session is open */
	regtrace_tx_isp_release(NULL, &b); IS(1, 1);
	regtrace_framechan_release(NULL, &d); IS(1, 1);

	/* two openers of /dev/tx-isp: only the last one counts */
	resets = stops = 0;
	regtrace_tx_isp_open(NULL, &a); regtrace_tx_isp_open(NULL, &b); stream(&c0, true);
	regtrace_tx_isp_release(NULL, &a); regtrace_framechan_release(NULL, &c0); IS(0, 0);
	regtrace_tx_isp_release(NULL, &b); IS(1, 1);

	/* t40_release_reset=0: no reset, but the pipeline stops */
	resets = stops = 0; regtrace_t40_release_reset = false;
	regtrace_tx_isp_open(NULL, &a); stream(&c0, true);
	regtrace_tx_isp_release(NULL, &a); regtrace_framechan_release(NULL, &c0); IS(0, 1);
	return bad;
}
