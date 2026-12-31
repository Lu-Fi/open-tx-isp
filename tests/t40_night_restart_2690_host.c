/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_night_restart_2690.sh (openimp #2690): the real session end (core slake), day bank load, waiting mode of the block
 * init and running mode set.  A session starts in day mode with the day bank (stock isp_core_tuning_clear 0xcf1c); night set
 * before or after the stream start gives the night bank and the night CSC word, in every session. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
typedef unsigned int uint;
#define KERN_INFO ""
#define printk(...) ((void)0)
#define udelay(x) ((void)0)
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define min_t(t, a, b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
#define REGTRACE_T40_TUNING_BANK_BYTES 64
#define REGTRACE_TISP_PARAM_BYTES 64
static int regtrace_t40_running_mode_lock, held, bad_lock;
static void mutex_lock(int *l) { bad_lock |= held; held = 1; (void)l; }
static void mutex_unlock(int *l) { bad_lock |= !held; held = 0; (void)l; }
static uint32_t core[300], tun[40], d030, csc_switch, ispcore_sd, day_night, tparamsN[1], hw;
static uint8_t bank_d[64], bank_n[64], bank_a[64], *tparams_day = bank_d, *tparams_night = bank_n,
	*regtrace_tisp_param_n_buf = bank_a, *regtrace_tisp_param_day_buf = bank_d;
static uint32_t regtrace_running_mode, regtrace_bcsh_saturation = 128, regtrace_awb_control_mode, regtrace_awb_manual_rgain,
	regtrace_awb_manual_bgain, regtrace_day_awb_rgain, regtrace_day_awb_bgain, regtrace_awb_grayworld_last_rgain,
	regtrace_awb_grayworld_last_bgain, t40_runmode_pending, regtrace_msca_ch_en, regtrace_t40_release_reset_last_ack,
	regtrace_t40_release_reset_count;
static bool regtrace_enable_bcsh = true, t40_vawb_live = true, t40_runmode_pending_valid, regtrace_isp_block_init_ran, t40_pset_live;
static struct { bool ready; } t40_bcsh = { true };
static bool regtrace_is_kernel_ptr(const void *p) { return p != NULL; }
static int system_reg_write(uint32_t r, uint32_t v) { if (r == 0xd030) d030 = v; return 0; }
static int regtrace_core_write(uint32_t r, uint32_t v) { return system_reg_write(r, v); }
static int regtrace_core_read(uint32_t r, uint32_t *v) { *v = r == 0x204; return 0; }
static void *memchr_inv(const void *p, int c, size_t n)
{
	const uint8_t *b = p;

	for (; n--; b++) if (*b != (uint8_t)c) return (void *)b;
	return NULL;
}
static int regtrace_isp_m0_apply_saturation(uint8_t s) { (void)s; return 0; }
static int regtrace_t40_refresh_daynight_pipeline(void) { hw = bank_a[0]; return 0; }
static void regtrace_awb_grayworld_apply(uint32_t r, uint32_t b) { (void)r; (void)b; }
static void regtrace_fr_mark(uint32_t a, uint32_t b) { (void)a; (void)b; }
static void regtrace_t40_msca_snap(uint32_t t) { (void)t; }
static void regtrace_lsc_lit_session_end(void) { }
#include "fn.h"
static void load(uintptr_t path_arg)
{
	mutex_lock(&regtrace_t40_running_mode_lock);
#include "load.h"
	mutex_unlock(&regtrace_t40_running_mode_lock);
}
static void start(void)
{
	load(0);
	system_reg_write(0xd030, regtrace_running_mode == 1 ? 0xff008080U : 0xff00ff00U);	/* tisp_main_init (#2565) */
	if (regtrace_isp_block_init_ran)
		return;
	mutex_lock(&regtrace_t40_running_mode_lock);
	regtrace_isp_block_init_ran = true;
#include "wait.h"
	hw = bank_a[0];
	mutex_unlock(&regtrace_t40_running_mode_lock);
}
/* the frame-done interrupt after a day/night request (stock 0x7990c) */
static void frame(void) { if (csc_switch == 1) { system_reg_write(0xd030, tun[8] ? 0xff008080U : 0xff00ff00U); csc_switch = 0; } }
static int night(uint32_t m) { int r = regtrace_t40_tuning_set_running_mode(m); frame(); return r; }
#define T(c) do { if (!(c)) { printf("FAIL line %d: %s (bank %u CSC %08x mode %u)\n", __LINE__, #c, hw, d030, regtrace_running_mode); return 1; } } while (0)
#define IS(m) (hw == 1U + (m) && bank_a[0] == hw && d030 == ((m) ? 0xff008080U : 0xff00ff00U) && regtrace_running_mode == (m) && \
	day_night == (m) && tun[8] == (m) && !held && !bad_lock)
int main(void)
{
	ispcore_sd = (uint32_t)(uintptr_t)core; core[992 / 4] = (uint32_t)(uintptr_t)tun; tparamsN[0] = (uint32_t)(uintptr_t)bank_a;
	memset(bank_d, 1, 64); memset(bank_n, 2, 64);
	start(); frame(); T(IS(0));
	T(!night(1) && IS(1));
	load(1); T(IS(1));				/* SwitchBin in a night stream keeps the mode */
	start(); T(regtrace_running_mode == 1 && !t40_runmode_pending_valid);	/* blocks stay: nothing would apply a waiting mode */
	T(!night(0) && !night(1) && IS(1));
	regtrace_t40_core_slake_reset();
	T(!regtrace_running_mode && !tun[8] && !day_night && !csc_switch && !held);
	start(); frame(); T(IS(0));			/* nothing set: day, with colour */
	T(!night(1) && IS(1));				/* and night works */
	regtrace_t40_core_slake_reset();
	T(!night(1)); start(); frame(); T(IS(1));	/* the streamer sets night before the stream start */
	T(!night(0) && IS(0));
	regtrace_t40_core_slake_reset();
	T(!night(1) && !night(0)); start(); frame(); T(IS(0));	/* the last request counts */
	regtrace_t40_core_slake_reset();
	t40_runmode_pending = 1; t40_runmode_pending_valid = true;	/* kept before the banks existed, no stream followed */
	regtrace_t40_core_slake_reset();
	start(); frame(); T(IS(0));
	return 0;
}
