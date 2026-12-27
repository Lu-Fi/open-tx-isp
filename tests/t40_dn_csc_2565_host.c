/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_dn_csc_2565.sh (openimp #2565): real t40_dn_csc_request, regtrace_t40_tuning_set_running_mode and
 * ispcore_irqstatus_func on a model of the CSC registers; the expected words are the ones of stock ispcore_irqstatus_func
 * (tx-isp-t40.ko 0x7990c day, 0x79950 night). */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
typedef unsigned int uint;
#define KERN_INFO ""
#define printk(...) ((void)0)
#define mutex_lock(l) ((void)0)
#define mutex_unlock(l) ((void)0)
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define min_t(t, a, b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
#define REGTRACE_T40_TUNING_BANK_BYTES 64
static uint32_t core[300], tun[40], d030, live, nwr, sat, sat_pipe, csc_switch, ispcore_sd, day_night, tparamsN[1];
static uint8_t bank_d[64], bank_n[64], bank_a[64], *tparams_day = bank_d, *tparams_night = bank_n;
static uint32_t regtrace_running_mode, regtrace_bcsh_saturation = 128, regtrace_awb_control_mode, regtrace_awb_manual_rgain,
	regtrace_awb_manual_bgain, regtrace_day_awb_rgain, regtrace_day_awb_bgain, regtrace_awb_grayworld_last_rgain,
	regtrace_awb_grayworld_last_bgain;
static bool regtrace_enable_bcsh = true, t40_vawb_live = true;
static struct { bool ready; } t40_bcsh = { true };
static void *system_wq, *main_fd_work;
struct work_struct { int x; };
static int at_switch;	/* CSC word in force when the bank changes */
static bool regtrace_is_kernel_ptr(const void *p) { return p != NULL; }
static int system_reg_write(uint32_t r, uint32_t v)
{
	if (r == 0xd030) d030 = v;
	if (r == 0xd000 && v == 0xffffffffU) { live = d030; nwr++; }
	return 0;
}
static void *memchr_inv(const void *p, int c, size_t n)
{
	const uint8_t *b = p;

	for (; n--; b++) if (*b != (uint8_t)c) return (void *)b;
	return NULL;
}
static int regtrace_isp_m0_apply_saturation(uint8_t s) { sat = s; return 0; }
static int regtrace_t40_refresh_daynight_pipeline(void) { at_switch = live; sat = sat_pipe; return 0; }
static void regtrace_awb_grayworld_apply(uint32_t r, uint32_t b) { (void)r; (void)b; }
static void regtrace_fr_mark(int a, int b) { (void)a; (void)b; }
static void regtrace_t40_tuning_event_call(uint32_t t, uint32_t e) { (void)t; (void)e; }
static void tisp_hv_flip_enable(int a, uint32_t f) { (void)a; (void)f; }
static void t40_top_fd_irq(void) { }	/* check_t40_dn_top_fd_1931.sh */
static void queue_work_on(int c, void *q, void *w) { (void)c; (void)q; (void)w; }
#include "fn.h"
#define T(c) do { if (!(c)) { printf("FAIL line %d: %s (0xd030 %08x live %08x)\n", __LINE__, #c, d030, live); return 1; } } while (0)
#define DAY 0xff00ff00U
#define NIGHT 0xff008080U
int main(void)
{
	int bin, i;

	ispcore_sd = (uint32_t)(uintptr_t)core; core[992 / 4] = (uint32_t)(uintptr_t)tun; tparamsN[0] = (uint32_t)(uintptr_t)bank_a;
	sat_pipe = 128;
	for (bin = 0; bin < 2; bin++) {
		memset(bank_d, bin, 64); memset(bank_n, bin * 2, 64);
		system_reg_write(0xd030, DAY); system_reg_write(0xd000, 0xffffffffU);
		for (i = 0; i < 3; i++) {
			at_switch = 0;
			T(!regtrace_t40_tuning_set_running_mode(1));
			T(live == NIGHT && tun[8] == 1 && sat == 128);
			T(!bin || at_switch == (int)NIGHT);	/* clip first, then the night bank */
			ispcore_irqstatus_func((uintptr_t)core); T(live == NIGHT);
			ispcore_irqstatus_func((uintptr_t)core); T(live == NIGHT);
			T(!regtrace_t40_tuning_set_running_mode(0));
			T(tun[8] == 0 && live == NIGHT && sat == 128);	/* stock: day clip one frame after the bank */
			ispcore_irqstatus_func((uintptr_t)core); T(live == DAY);
			nwr = 0; ispcore_irqstatus_func((uintptr_t)core); T(live == DAY && nwr == 0);
		}
	}
	core[992 / 4] = 0;	/* no tuning object yet: both values go out at once */
	T(!regtrace_t40_tuning_set_running_mode(1) && live == NIGHT); T(!regtrace_t40_tuning_set_running_mode(0) && live == DAY);
	printf("t40_dn_csc_2565: ok\n");
	return 0;
}
