/* SPDX-License-Identifier: GPL-2.0 */
/* check_t41_night_restart_2691.sh (openimp #2691): the real off path of ispcore_core_ops_init, mode request and frame step.
 * tisp_init loads the day bank for every session; night set before or after a later stream start must give the night bank. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "../driver/t41/tx_isp_t41_devioctl.h"
typedef uint32_t u32;
typedef uint8_t u8;
#include "../driver/common/tx_isp_daynight.c"
#define KERN_WARNING ""
#define printk(...) ((void)0)
#define IS_ERR(p) 0
static uint8_t core_[1024], subdev[512], tun[256], attr_[256];
static uint32_t csc_switch, day_night, t41_safe_tisp_teardown, bank, csc, deinit, live_at_deinit;
static bool t41_kernel_data_ptr(const void *p) { return p != NULL; }
static int ispcore_video_s_stream(void *s, int32_t *i) { (void)s; (void)i; *(uint32_t *)(core_ + 296) = 3; return 0; }
static int t41_stop_isp_fw_thread(unsigned char *c, const char *n) { (void)c; (void)n; return 0; }
static void tisp_process_deinit(uint32_t v) { (void)v; }
static void tisp_disable_tuning(void) { }
static void tisp_deinit(int v) { (void)v; deinit++; live_at_deinit = *(uint32_t *)(tun + 24); }
static void ispcore_frame_channel_qbuf(void) { }
/* openimp #2714: the teardown runs under the tuning lock, each lock taken and given back once */
static int t41_tuning_mutex, t41_tuning_open_mutex;
static void mutex_lock(int *m) { if ((*m)++) exit(3); }
static void mutex_unlock(int *m) { if (--*m) exit(3); }
static void t41_tmo_stream_stop(void) { if (t41_tuning_mutex) exit(3); }
#include "fn.h"
static int off(uint32_t vinum)
{
	unsigned char *core = core_, *attr = attr_; uint32_t init[2] = { 0, vinum }, enable = 0;
	uint32_t *state = (uint32_t *)(void *)(core + 296 + vinum * 4);
#include "off.h"
	return -1;
}
static void wr(void *o, u32 r, u32 v) { (void)o; if (r == 0xd030) csc = v; }
static const struct tx_isp_daynight_registers regs = { .fill = 0xd030, .day_fill = 0xff00ff00, .night_fill = 0xff008080 };
static void frame(void)
{
	u32 idle, *m = (u32 *)(void *)(tun + 24);
	struct tx_isp_daynight_runtime r = { .running_mode = m, .pending = t41_dn_pending_word((u32 *)(void *)(core_ + 468), &idle),
		.commit_pending = &csc_switch, .registers = &regs, .write = wr };

	if (tx_isp_daynight_apply(&r) == TX_ISP_DAYNIGHT_SWITCH) bank = *m;
}
static void start(void) { *(uint32_t *)(void *)(core_ + 296) = 3; bank = 0; csc = 0xff00ff00; }	/* tisp_init: day bank */
static int mode(u32 m)
{
	int r = tx_isp_daynight_stage((u32 *)(void *)(tun + 24), (u32 *)(void *)(core_ + 468), m, NULL);

	if (r > 0) day_night = m;
	return r;
}
#define WORD(o) (*(uint32_t *)(void *)(core_ + (o)))
#define T(c) do { if (!(c)) { printf("FAIL line %d: %s (bank %u CSC %08x mode %u)\n", __LINE__, #c, bank, csc, tun[24]); return 1; } } while (0)
#define IS(m) (bank == (m) && csc == ((m) ? 0xff008080U : 0xff00ff00U) && tun[24] == (m) && day_night == (m) && !WORD(468))
int main(void)
{
	*(void **)(void *)(subdev + 268) = core_; *(void **)(void *)(core_ + 560) = tun; *(uint32_t *)(void *)(tun + 148) = 3;
	WORD(296) = 2;
	start(); frame(); T(IS(0)); mode(1); frame(); frame(); T(IS(1));
	off(0); T(deinit == 1 && live_at_deinit == 1 && !tun[24] && !day_night && WORD(296) == 2);
	start(); frame(); T(IS(0));				/* nothing set: day, word and bank agree */
	T(mode(1) == 1); frame(); frame(); T(IS(1));		/* night again in the stream */
	WORD(296) = 4; off(0);
	T(mode(1) == 1); start(); frame(); frame(); T(IS(1));	/* night before the stream start */
	off(0); T(mode(1) == 1);
	off(0); T(tun[24] == 1 && WORD(468) == TX_ISP_DAYNIGHT_SWITCH);	/* an off without a session keeps the request */
	start(); frame(); frame(); T(IS(1));
	T(mode(0) == 1); frame(); T(csc_switch == 1); off(0); T(!csc_switch);
	start(); mode(1); off(0); T(!WORD(468));		/* requested, no frame came */
	start(); WORD(468) = T41_NIGHT_START_MAGIC; off(0); T(WORD(468) == T41_NIGHT_START_MAGIC);	/* StartNightMode */
	WORD(468) = 0; tun[24] = 1; WORD(300) = 3; off(1); T(tun[24] == 1);	/* input 1 has no mode word, +148 is the state */
	T(*(uint32_t *)(void *)(tun + 148) == 3);
	*(void **)(void *)(core_ + 560) = NULL; start(); off(0);
	return 0;
}
