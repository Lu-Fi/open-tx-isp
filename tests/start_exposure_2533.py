#!/usr/bin/env python3
"""start_exposure_2533.py [--mutate] [repo]   (openimp #2533, #2606, beyond vendor)

A stream / session start goes on from the last exposure on T32, T33 and T20 / T10.  Host runs of the driver's code:
tx_isp_t32_aekeep.h as it is, the T20 session start with ae_calculate_exposure taken out of the T20 firmware (onefile.sh); the
places that call them are checked for their order.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

T32H, T32A, T32T = 'driver/t32/tx_isp_t32_aekeep.h', 'driver/t32/tx_isp_t32_ae.c', 'driver/t32/tx_isp_t32_tisp.c'
T33A, T20F = 'driver/t33/tx_isp_t33_aec.c', 'tests/t20_fw/onefile.sh'
FILES = (T32H, T32A, T32T, T33A, T20F)

C32 = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
#include "tx_isp_t32_aekeep.h"
#define OK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
int main(void)
{
	static struct t32_ae_keep k;
	static u8 R[2184], N[2184], T[4096], a[1000], sec[4096];
	int bad = 0, i;

	for (i = 0; i < 2184; i++) R[i] = i * 7 + 1;
	t32_wr64(sec, 368, 10);
	OK(!t32_ae_keep_take(&k, 640, 360, 25, sec, true));		/* nothing kept */
	t32_wr64(R, 0, 1023); t32_ae_keep_save(&k, R);
	OK(!t32_ae_keep_take(&k, 640, 360, 25, sec, true));		/* no exposure: the AE never ran */
	t32_wr64(R, 0, 0x123456789abcull); t32_wr32(R, 576, 1500); t32_wr32(R, 580, 4096); t32_wr32(R, 588, 2048);
	t32_ae_keep_save(&k, R);
	OK(t32_ae_keep_take(&k, 640, 360, 25, sec, true));
	OK(!t32_ae_keep_take(&k, 640, 360, 25, sec, true));		/* once: a start without a run keeps nothing */
	for (i = 0; i < 5; i++) {	/* another width, height, rate, start EV (low, high word): the stock start, then the new one counts */
		u32 w = 640 + (i == 0), h = 360 + (i == 1), f = 25 + (i == 2);

		t32_ae_keep_take(&k, 640, 360, 25, sec, true);
		t32_ae_keep_save(&k, R);
		if (i == 3) t32_wr32(sec, 368, 11);
		if (i == 4) t32_wr32(sec, 372, 1);
		OK(!t32_ae_keep_take(&k, w, h, f, sec, true));
		t32_ae_keep_save(&k, R);
		OK(t32_ae_keep_take(&k, w, h, f, sec, true));
		t32_wr64(sec, 368, 10);
	}
	t32_ae_keep_take(&k, 640, 360, 25, sec, true);
	t32_ae_keep_save(&k, R);
	OK(!t32_ae_keep_take(&k, 640, 360, 25, sec, false));		/* ae_session_keep=0 */
	memset(N, 0x5a, sizeof(N)); memset(T, 0x5a, sizeof(T)); memset(a, 0x5a, sizeof(a));
	t32_ae_keep_load(&k, N, T);
	OK(!memcmp(N, R, 608));
	for (i = 608; i < 2184; i++) OK(N[i] == 0x5a);			/* limits and API sets are not carried */
	OK(t32_ld64(T, 368) == 0x123456789abcull >> 10 && T[367] == 0x5a && T[376] == 0x5a);
	t33_ae_keep_load(&k, a);
	OK(t32_ld64(a, 920) == 0x123456789abcull && t32_ld32(a, 932) == 4096 && t32_ld32(a, 936) == 2048 && t32_ld32(a, 940) == 1500);
	OK(t32_ld32(a, 928) == 0x5a5a5a5a && t32_ld32(a, 944) == 0x5a5a5a5a);
	/* openimp #2582: a session at 10 fps ended with 4400 lines, the new one has 1492 */
	t32_wr64(R, 0, 4400ull << 22); t32_wr32(R, 576, 4400); t32_ae_keep_save(&k, R);
	t32_ae_keep_fit(&k, 0); OK(t32_ld32(k.R, 576) == 4400);			/* limit unknown */
	t32_ae_keep_fit(&k, 4400); OK(t32_ld32(k.R, 576) == 4400 && t32_ld64(k.R, 0) == 4400ull << 22);
	t32_ae_keep_fit(&k, 1492); OK(t32_ld32(k.R, 576) == 1492 && t32_ld64(k.R, 0) == 1492ull << 22);
	OK(t32_ld32(k.R, 580) == 4096 && t32_ld32(k.R, 588) == 2048);
	OK(t32_ae_keep_expo(0x1b1130, 1492) == (0x1b0000 | 1492));
	OK(t32_ae_keep_expo(0x1b1130, 0x1130) == 0x1b1130 && t32_ae_keep_expo(0x1b1130, 0) == 0x1b1130);
	return bad;
}
'''

C20 = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
/* 32-bit build without a C library: the FSM words are used by index as well */
void *memset(void *d, int c, size_t n) { volatile uint8_t *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, size_t n) { volatile uint8_t *p = d; const uint8_t *q = s; while (n--) *p++ = *q++; return d; }
int memcmp(const void *a, const void *b, size_t n) { const volatile uint8_t *p = a, *q = b; for (; n--; p++, q++) if (*p != *q) return 1; return 0; }
static void put(const char *s) { int n = 0, r; while (s[n]) n++; __asm__ volatile("int $0x80" : "=a"(r) : "0"(4), "b"(1), "c"(s), "d"(n) : "memory"); }
#define module_param_named(a, b, c, d)
#define MODULE_PARM_DESC(a, b)
#define TX_ISP_AE_APICAL_TOP_BINS 8
#define __packed __attribute__((packed))
#include "tx_isp_t20_fsm.h"
#define OK(c) do { if (!(c)) { put(#c "\n"); bad = 1; } } while (0)
static struct { uint32_t global_manual_exposure, global_manual_exposure_time; } stab;
static int32_t pi[2] = { 100, 40 }, bank;
#define _GET_HDR_TABLE_INDEX(a, b) (0)
#define _GET_UINT_PTR(i) ((uintptr_t)&pi[bank])
static uint32_t reg[0x200];	/* the look registers; the others read as the frame length */
static int look(uint32_t r) { return r == 0x3c4 || (r >= 0x300 && r <= 0x30c) || (r >= 0x480 && r <= 0x4a0); }
#define APICAL_READ_32(r) (look(r) ? reg[(r) / 4] : 1500u << 16)
#define APICAL_WRITE_32(r, v) (reg[(r) / 4] = (v))
static uint8_t avg_frames_ = 8;
#define _GET_UCHAR_PTR(i) ((uintptr_t)&avg_frames_)
static uint32_t t20_simple_awb_red_q8, t20_simple_awb_blue_q8, t20_simple_awb_red_target_sum, t20_simple_awb_blue_target_sum;
static uint16_t t20_simple_awb_gain_00, t20_simple_awb_gain_01, t20_simple_awb_gain_10, t20_simple_awb_gain_11;
static bool t20_simple_awb_initialized, t20_simple_awb_manual_applied;
static int32_t log2_fixed_to_fixed(uint32_t v, int a, int b) { int n = 0; (void)a; (void)b; while (v >>= 1) n++; return n << 16; }
static uint32_t math_exp2(uint32_t v, int a, int b) { uint32_t f = (1u << a) + (v & ((1u << a) - 1)); int n = (int)(v >> a) + b - a; return n < 0 ? f >> -n : f << n; }
static int64_t div64_s64(int64_t a, int64_t b) { return (int64_t)((long double)a / b); }
#define HZ 100
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define min(a, b) ((a) < (b) ? (a) : (b))
static unsigned long jiffies = (unsigned long)-150;	/* wraps in the first pause */
static int32_t t20_ae_speed_custom[2];
static struct { int x; } t20_ae_apical;
#define tx_isp_ae_apical_step(sp, c0, c1, target, hist, total, pi, st) (target)
static void t20_gamma_plus_hook(int32_t e, int m) { (void)e; (void)m; }
static uint32_t ae_calculate_exposure_ratio(int32_t *a) { (void)a; return 0x40; }
static int32_t sent;
static int32_t cmos_set_exposure_target(void *c, int32_t e, int32_t r) { (void)c; (void)r; sent = e; return 0; }
static struct t20_fw_outer fw_;
#define __fw (&fw_)
@CODE@
static struct t20_fsm_ae ae;
#define ctx (fw_.isp[0])
/* the sensor callbacks: at most 1499 lines, gain code = gain / 2048 + 3 */
static int32_t reg_it, reg_ag, reg_dg;
static void s_it(struct t20_sbus *b, uint16_t v, struct t20_sensor_param *p) { (void)b; (void)p; reg_it = v; }
static void s_ag(struct t20_sbus *b, uint32_t v, struct t20_sensor_context *c) { (void)b; (void)c; reg_ag = v; }
static void s_dg(struct t20_sbus *b, uint32_t v, struct t20_sensor_context *c) { (void)b; (void)c; reg_dg = v; }
static void a_it(uint16_t *v, struct t20_sensor_context *c) { (void)c; if (*v > 1499) *v = 1499; }
static int32_t a_ag(int32_t g, struct t20_sensor_context *c) { c->again = g / 2048 + 3; return g; }
static unsigned long pause_ = 200; static bool sent_;
static int32_t frame(int32_t err) { ae.target_log2 = err; ae_calculate_exposure((int32_t *)&ae); return sent; }
/* the split of the AE exposure as the cmos FSM leaves it */
static void split(int32_t it, int32_t ag, int32_t dg)
{
	struct t20_exposure_set *s = &ctx.cmos.next;

	memset(s, 0, sizeof(*s)); s->exposure_log2 = t20_ae_last.exposure_log2 + 1000; s->integration_time = it; s->again_reg = ag; s->dgain_reg = dg; s->isp_dgain = 4242;
}
static void session(void)	/* apical_init: t20_compact_ae_reset, AE_fsm_clear */
{
	if (!ctx.cmos.next.integration_time)
		split(700, 5, 6);
	t20_ae_session_stream(0);
	jiffies += pause_; @RESET@ memset(ae.clear_10, 0, sizeof(ae.clear_10));
	memset(&ctx.cmos, 0, sizeof(ctx.cmos)); ctx.cmos.isp_dgain_hw_max_log2 = 4 << 16; reg_it = reg_ag = reg_dg = -1;
	/* openimp #2606: iridix_fsm_clear, the AWB reset and the register defaults of the core init */
	ctx.iridix.strength_q8 = 0x80; ctx.iridix.strength_acc = 0x400; memset(ctx.awb.wb_log2, 0, sizeof(ctx.awb.wb_log2)); memset(reg, 0, sizeof(reg));
	reg[0x3c4 / 4] = 0x46; t20_simple_awb_red_q8 = t20_simple_awb_blue_q8 = t20_simple_awb_gain_00 = t20_simple_awb_gain_01 = 0x100;
	t20_simple_awb_gain_10 = t20_simple_awb_gain_11 = 0x100; t20_simple_awb_red_target_sum = t20_simple_awb_blue_target_sum = 0; t20_simple_awb_initialized = t20_simple_awb_manual_applied = false;
	sent_ = t20_ae_session_stream(1);
}
/* the end of a session: tone mapping 6, white balance, colour matrix */
static void look_end(bool wb)
{
	uint32_t i;

	ctx.iridix.strength_q8 = 0x680; for (i = 0; i < 4; i++) ctx.awb.wb_log2[i] = 0x81000 + i;
	for (i = 0; i < 0x200; i++) reg[i] = 0x1000 + i;
	t20_simple_awb_red_q8 = 0x1a5; t20_simple_awb_blue_q8 = 0x204; t20_simple_awb_red_target_sum = 0x1a50; t20_simple_awb_blue_target_sum = 0x2040; t20_simple_awb_initialized = wb;
}
static int look_kept(void)	/* 1: every register as at the end, 0: none, -1: some */
{
	uint32_t i, n = 0, all = 0;

	for (i = 0; i < 0x200; i++) if (look(i * 4)) { all++; n += reg[i] == 0x1000 + i; }
	return n == all ? 1 : n ? -1 : 0;
}
int main(void)
{
	struct t20_sensor_param *p = &ctx.sensor.ctrl.param;
	int bad = 0, i;
	int32_t e, last;

	ctx.sensor.ctrl.set_integration_time = s_it; ctx.sensor.ctrl.set_analog_gain = s_ag; ctx.sensor.ctrl.set_digital_gain = s_dg;
	ctx.sensor.ctrl.alloc_integration_time = a_it; ctx.sensor.ctrl.alloc_analog_gain = a_ag;

	ae.hdr.isp = (void *)&ctx;
	p->active.width = 1920; p->active.height = 1080; p->lines_per_second = 28125; p->again_log2_max = 5 << 16;
	ctx.cmos.isp_dgain_hw_max_log2 = 4 << 16;
	session(); OK(!sent_); e = frame(200000); OK(e == 2 * 200000 / 100);	/* first start: the stock integrator from 0 (sum and step) */
	for (i = 0; i < 300; i++) last = frame(200000);
	OK(last > 500000);
	session(); bank = 1;		/* another tuning bank: the exposure counts, not the integrator */
	e = frame(-900000); OK(e >= last - 1 && e <= last);		/* the picture of the mode table does not move it */
	for (i = 1; i < 4; i++) { e = frame(-900000); OK(e >= last - 1 && e <= last); }
	e = frame(-30000); OK(e >= last - 1501 && e <= last - 1499);	/* then the AE runs */
	last = e;
	session(); ae.integrator_a = 40 * 777; e = frame(0); OK(e == 777);	/* a preset of the integrator (API) wins */
	for (i = 0; i < 50; i++) last = frame(100000);
	for (i = 0; i < 4; i++) {	/* another size, rate, sensor gain: the stock start */
		if (i == 0) p->active.width = 1280;
		if (i == 1) p->active.height = 720;
		if (i == 2) p->lines_per_second = 15000;
		if (i == 3) p->again_log2_max = 1;
		session(); e = frame(4000); OK(e == 200);
		frame(4000); frame(4000);
	}
	stab.global_manual_exposure = 1; stab.global_manual_exposure_time = 1; frame(0); stab.global_manual_exposure = 0;
	last = t20_ae_last.exposure_log2; OK(last == 400);		/* a manual exposure is not kept */
	/* openimp #2591: a night exposure in a lit scene; error = log2(target / mean), clipped 2.5 stops above the target, seen 3 frames late */
	{
		static const int32_t over[4] = { 7 << 16, 9 << 16, 1 << 16, 3 << 16 };
		int32_t d[4], err, white, good;
		int k;

		p->again_log2_max = 8 << 16;

		t20_ae_session_key(&ctx, t20_ae_last.key);
		for (k = 0; k < 4; k++) {
			t20_ae_last.exposure_log2 = 20 << 16;
			t20_ae_session_key(&ctx, t20_ae_last.key);
			split(1499, 9, 0); session(); ae.integrator_a = ae.integrator_b = 0;
			d[0] = d[1] = d[2] = d[3] = 20 << 16;
			for (i = 0, white = 0, good = 0; i < 60; i++) {
				err = (20 << 16) - over[k] - d[0];
				ae.hist_total = 1000; ae.hist[255] = err < -(5 << 15) ? 900 : 0;
				if (err < -(5 << 15)) { err = -(5 << 15); white++; }
				OK(err < 3 << 15);			/* never darker than 1.5 stops below */
				if (err > 1 << 14 || err < -(1 << 14)) good = i + 1;
				d[0] = d[1]; d[1] = d[2]; d[2] = frame(err);
			}
			ae.hist[255] = 0;
			OK(white <= (k == 1 ? 12 : k == 2 ? 0 : 8)); OK(good <= (k == 1 ? 16 : 12)); OK(k != 2 || t20_ae_start.cuts == 1);
			OK(!t20_ae_start.armed);
		}
	}
	/* the kept exposure reaches the sensor and the exposure ring before the stream-on; after a pause of more than 5 s not a night one */
	p->again_log2_max = 8 << 16;
	for (i = 0; i < 7; i++) {
		static const struct { int32_t ev; unsigned long pause; int probe; int32_t first; } c[] = { { 18 << 16, 500, 0, 0 }, { 18 << 16, 501, 1, 3 << 16 },
			{ 18 << 16, 3000, 1, 6 << 16 }, { 18 << 16, 3000, 1, -(2 << 16) }, { 13 << 16, 3000, 0, 0 }, { 10 << 16, 3000, 0, 0 }, { 18 << 16, 3000, 1, 1 << 16 } };
		struct t20_exposure_set *h = ctx.cmos.history;
		int k;

		t20_ae_last.exposure_log2 = c[i].ev; t20_ae_session_key(&ctx, t20_ae_last.key); pause_ = c[i].pause;
		split(777, 55, 66); session(); OK(sent_);
		OK(ctx.cmos.integration_time == ctx.cmos.next.integration_time && ctx.cmos.exposure_log2 == t20_ae_first && ctx.cmos.exposure_log2 == (c[i].probe ? log2_fixed_to_fixed(1499, 0, 16) : c[i].ev));	/* #2606 */
		if (!c[i].probe) {
			OK(reg_it == 777 && reg_ag == 55 && reg_dg == 66 && ctx.cmos.next.isp_dgain == 4242 && !t20_ae_start.probe);
			for (k = 0; k < 8; k++) OK(h[k].integration_time == 777 && h[k].isp_dgain == 4242);
			e = frame(0); OK(e == c[i].ev);
			continue;
		}
		OK(reg_it == 1499 && reg_ag == 3 && reg_dg == 0 && ctx.cmos.next.isp_dgain == 0 && ctx.cmos.next.exposure_ratio == 0x40 && t20_ae_start.probe == 1499);
		for (k = 0; k < 8; k++) OK(h[k].integration_time == 1499 && h[k].again_reg == 3);
		last = log2_fixed_to_fixed(1499, 0, 16); OK(ctx.cmos.next.exposure_log2 == last);
		if (c[i].first < 0) { ae.hist_total = 1000; ae.hist[255] = 900; }
		for (k = 0; k < 2; k++) { e = frame(c[i].first); OK(e == last); }
		e = frame(c[i].first); ae.hist[255] = 0;	/* the third statistics decide; log2 of the test ends in whole stops */
		OK(c[i].first == 6 << 16 ? e == 18 << 16 : c[i].first < 0 ? e == last - (3 << 16) : e == last + c[i].first);
	}
	/* a night start that ends before its first statistics, then restarts within 5 s: the room is still dark */
	for (i = 0; i < 6; i++) {	/* i % 3 AE runs in the ended session, i / 3 + 1 of them */
		int k, n;

		t20_ae_last.exposure_log2 = 18 << 16; t20_ae_session_key(&ctx, t20_ae_last.key); pause_ = 3000; memset(ae.hist, 0, sizeof(ae.hist)); ae.hist_total = 1000;
		split(777, 55, 66); session(); pause_ = 200;
		for (n = 0; n <= i / 3; n++) {
			for (k = 0; k < i % 3; k++) frame(6 << 16);
			session(); OK(sent_ && reg_it == 1499 && t20_ae_start.probe == 1499);
		}
		for (k = 0; k < 3; k++) e = frame(6 << 16);
		OK(e == 18 << 16);
		split(1499, 9, 0); session(); OK(sent_ && !t20_ae_start.probe && t20_ae_first == 18 << 16);
	}
	/* openimp #2627: a new target (half a stop up) or a manual exposure set before one of the first runs, in constant light */
	for (i = 1; i <= 24; i++) {
		int32_t d[4], night = i > 8 && i <= 16, manual = i > 16;
		int k, at = (i - 1) % 8 + 1;

		last = night ? 18 << 16 : 13 << 16; t20_ae_last.exposure_log2 = last; t20_ae_session_key(&ctx, t20_ae_last.key); pause_ = night ? 3000 : 200;
		split(777, 55, 66); session(); memset(ae.hist, 0, sizeof(ae.hist)); ae.hist_total = 1000;
		d[0] = d[1] = d[2] = d[3] = night ? t20_ae_first : last;
		for (k = 1; k <= 200; k++) {
			if (manual && k == at) { stab.global_manual_exposure = 1; stab.global_manual_exposure_time = 64 << 9; }
			e = frame(last + (!manual && k >= at ? 1 << 15 : 0) - d[0]);
			if (manual && k == at) { OK(e == 15 << 16); break; }
			d[0] = d[1]; d[1] = d[2]; d[2] = e;
		}
		stab.global_manual_exposure = 0;
		OK(manual || (e > last + (1 << 15) - 3000 && e < last + (1 << 15) + 3000));
	}
	/* openimp #2606: the first picture has the tone mapping, white balance and colour matrix of the last one */
	for (i = 0; i < 6; i++) {	/* 0 short pause, 1 longer one, 2 compact AWB never ran, 3 night probe, 4 another rate, 5 manual exposure */
		t20_ae_last.exposure_log2 = i == 3 ? 18 << 16 : 13 << 16; t20_ae_session_key(&ctx, t20_ae_last.key);
		pause_ = i == 1 || i == 3 ? 3000 : 200; split(777, 55, 66); look_end(i != 2);
		if (i == 4) p->lines_per_second++;
		if (i == 5) ctx.cmos.next.exposure_log2 += 1 << 16;
		session();
		if (i == 4) p->lines_per_second--;
		OK(look_kept() == (i < 3)); OK(ctx.iridix.strength_q8 == (i < 3 ? 0x680 : 0x80)); OK(ctx.iridix.strength_acc == (i < 3 ? 0x680 * 8 : 0x400));
		OK(ctx.awb.wb_log2[0] == (i < 3 ? 0x81000 : 0) && ctx.awb.wb_log2[3] == (i < 3 ? 0x81003 : 0));
		OK(t20_simple_awb_initialized == (i < 2)); OK(t20_simple_awb_gain_00 == (i < 2 ? 0xc0 : 0x100) && t20_simple_awb_gain_01 == (i < 2 ? 0xc1 : 0x100));
		OK(t20_simple_awb_gain_10 == (i < 2 ? 0xc2 : 0x100) && t20_simple_awb_gain_11 == (i < 2 ? 0xc3 : 0x100));
		OK(t20_simple_awb_red_q8 == (i < 2 ? 0x1a5 : 0x100) && t20_simple_awb_blue_q8 == (i < 2 ? 0x204 : 0x100));	/* the statistics are behind the gains */
		OK(t20_simple_awb_red_target_sum == (i ? 0 : 0x1a50) && t20_simple_awb_blue_target_sum == (i ? 0 : 0x2040));	/* longer pause: the filter starts again */
	}
	/* openimp #2634: after manual white balance the registers hold the manual gains, red / blue the AWB result */
	for (i = 0; i < 4; i++) {	/* bit 0: manual gains at the end, bit 1: longer pause */
		t20_ae_last.exposure_log2 = 13 << 16; t20_ae_session_key(&ctx, t20_ae_last.key);
		pause_ = i & 2 ? 3000 : 200; split(777, 55, 66); look_end(true); t20_simple_awb_manual_applied = i & 1;
		session();
		OK(look_kept() == 1); OK(t20_simple_awb_manual_applied == (i & 1));
		OK(t20_simple_awb_red_q8 == 0x1a5 && t20_simple_awb_blue_q8 == 0x204);
	}
	/* a manual gain or time: the AE splits the exposure, nothing is sent; another rate: the stock start */
	pause_ = 200; t20_ae_last.exposure_log2 = 13 << 16; split(777, 55, 66); ctx.cmos.next.exposure_log2 += 1 << 16; session();
	OK(!sent_ && reg_it == -1); e = frame(0); OK(e == 13 << 16);
	split(777, 55, 66); p->lines_per_second++; session(); OK(!sent_ && reg_it == -1); e = frame(4000); OK(e == 200); p->lines_per_second--;
	/* a restart of the stream inside a session is left alone */
	frame(4000); split(777, 55, 66); t20_ae_session_stream(0); reg_it = -1; OK(!t20_ae_session_stream(1) && reg_it == -1);
	frame(4000); t20_ae_session_keep = 0; session(); OK(!sent_); OK(frame(4000) == 200); OK(frame(4000) == 300);
	return bad;
}
void _start(void) { int r; __asm__ volatile("andl $-16, %esp"); r = main(); for (;;) __asm__ volatile("int $0x80" : : "a"(1), "b"(r)); }
'''
M32 = ['-m32', '-ffreestanding', '-fno-builtin', '-fno-pic', '-fno-stack-protector', '-fno-strict-aliasing', '-nostdlib', '-static']


def func(s, name):
    m = re.search(r'^(static )?(inline )?(const )?(struct )?[a-z_0-9]+ (\*)?%s\([^;{]*\)\s*\{.*?^\}\n' % name, s, re.M | re.S)
    if not m:
        raise SystemExit('start_exposure_2533: %s not found' % name)
    return m.group(0)


def order(what, body, *names):
    at = -1
    for n in names:
        at = body.find(n, at + 1)
        if at < 0:
            return '%s: "%s" missing after the previous one' % (what, n)
    return None


def build_run(tmp, name, code, inc, opt=()):
    p = os.path.join(tmp, name)
    with open(p + '.c', 'w') as f:
        f.write(code)
    r = subprocess.run([os.environ.get('CC', 'gcc'), '-std=gnu99', '-O1', '-w', '-no-pie', '-o', p, p + '.c'] + ['-I' + i for i in inc] + list(opt), capture_output=True, text=True)
    if r.returncode:
        return 'compile: ' + r.stderr[:1200]
    r = subprocess.run([p], capture_output=True, text=True, timeout=60)
    return None if r.returncode == 0 else '%s: %s' % (name, r.stdout or 'rc %d' % r.returncode)


def run(src, repo, tmp):
    e = (order('T32 include', src[T32A], '#include "tx_isp_t32_aekeep.h"')
         or order('T32 free', func(src[T32T], 'ae_free'), 't32_aec_detach();', 'if (ae.ready)', 't32_ae_keep_save(&ae_last, ae.b.R);', 'kfree(ae.b.ctx)')
         or order('T32 attach', func(src[T32T], 't32_pf_attach_ae'), 'ae_free();', 'kmemdup(sec', 't32_ae_state_tmpl(ae.b.R);', 't32_ae_keep_take(&ae_last,',
                  'if (keep)', 't32_ae_keep_fit(&ae_last, t32_ld32(ae.S, 72));', 't32_ae_keep_load(&ae_last, ae.b.R, ae.b.T);', 't32_ae_ctx_init(', 't32_aec_attach(&ae.b, ae.S, t32_hw_ae_zones(), keep)')
         or order('T32 sensor', func(src[T32A], 't32_aec_attach'), 'aec_sent = ~0U;', 't32_aes.armed = 0;', 'kthread_run(aec_fs_thread', 'if (!ret && keep && aec_last_expo)',
                  'aec_last_expo = t32_ae_keep_expo(aec_last_expo, t32_ld32(S, 72));', 'aec_it = aec_last_expo & 0xffff;', 'aec_sent = aec_last_expo;', 'aec_fs_queue(aec_last_expo);', 'kthread_run(aec_thread')
         or order('T32 sent', func(src[T32A], 'aec_fs_thread'), 'if (!t32_core_sensor_expo(v)) {', 'aec_last_expo = v;')
         or order('T33 free', func(src[T33A], 'aec_free'), 'if (aec.b.R && aec_sent != ~0U)', 't32_ae_keep_save(&aec_last, aec.b.R);', 'aec_last_expo = aec_sent;', 'kfree(')
         or order('T33 attach', func(src[T33A], 't33_aec_attach'), 't33_aec_detach();', 'T33_AE_FST_IT', 't32_ae_keep_take(&aec_last,', 'if (keep)',
                  't32_ae_keep_fit(&aec_last, t32_ld32(sblk, 72));', 't33_ae_keep_load(&aec_last, aew_start);', 't33_normal_ae_init(', 't32_aes.armed = 0;', 'if (keep) {', 'aec_last_expo = t32_ae_keep_expo(aec_last_expo, t32_ld32(sblk, 72));',
                  'aec_it = aec_last_expo & 0xffff;', 'aec_sent = aec_last_expo;', 'aec_expo_queue(aec_sent, 0);', 't33_dg_list_set(', 'out:')
         or order('T20 init', func(src[T20F], 'apical_init'), 't20_compact_ae_reset();', 'apical_fw_init('))
    if e:
        return e
    d = os.path.join(tmp, 'inc')
    shutil.rmtree(d, ignore_errors=True)
    os.mkdir(d)
    with open(os.path.join(d, 'tx_isp_t32_aekeep.h'), 'w') as f:
        f.write(src[T32H])
    e = build_run(tmp, 't32', C32, [d, os.path.join(repo, 'driver/t32'), os.path.join(repo, 'driver/include')])
    if e:
        return e
    t = src[T20F]
    m = re.search(r'^#define T20_AE_HOLD.*?^static int t20_ae_speed;\n', t, re.M | re.S)
    reset = ''.join(re.findall(r'^\t(t20_ae_new_session = [^\n]*|t20_ae_start.armed = [^\n]*)\n', func(t, 't20_compact_ae_reset'), re.M))
    if not m:
        return 'T20: session block not found'
    kept = re.search(r'^struct t20_awb_kept \{.*?^\};\n', t, re.M | re.S)
    if not kept:
        return 'T20: struct t20_awb_kept not found'
    get = ''.join(func(t, n) for n in ('t20_sensor_ctrl', 't20_sensor_param', 't20_wdr_mode', 't20_iridix_strength_q8', 't20_iridix_resume'))
    awb = get + kept.group(0) + func(t, 't20_awb_keep') + func(t, 't20_awb_resume')
    code = awb + '#include "../common/tx_isp_ae_start.h"\nstatic bool t20_ae_new_session;\nstatic struct tx_isp_ae_start t20_ae_start;\n' + m.group(0) + func(t, 'ae_calculate_exposure')
    return build_run(tmp, 't20', C20.replace('@CODE@', code).replace('@RESET@', reset), [os.path.join(repo, 'driver/t20')], M32)


MUT = [
    (T32H, '	if (!(t32_ld64(R, 0) >> 10))\n		return;\n', ''), (T32H, 'on && k->valid && !memcmp', 'k->valid && !memcmp'),
    (T32H, 'on && k->valid && !memcmp', 'on && !memcmp'), (T32H, '	k->valid = false;\n', ''), (T32H, '	memcpy(k->key, key, sizeof(key));\n', ''),
    (T32H, 'memcmp(key, k->key, sizeof(key))', 'memcmp(key, k->key, 8)'), (T32H, 'memcmp(key, k->key, sizeof(key))', 'memcmp(key, k->key, 16)'),
    (T32H, 't32_ld64(k->R, 0) >> 10);\n}\n\n/* T33', 't32_ld64(k->R, 0));\n}\n\n/* T33'), (T32H, '#define T32_AEK_BYTES		608', '#define T32_AEK_BYTES		640'),
    (T32H, 't32_wr32(a, 940, t32_ld32(k->R, 576));', 't32_wr32(a, 940, t32_ld32(k->R, 580));'), (T32H, '	t32_wr32(a, 936, t32_ld32(k->R, 588));\n', ''),
    (T32T, '		t32_ae_keep_load(&ae_last, ae.b.R, ae.b.T);\n', ''), (T32T, '	if (ae.ready)\n		t32_ae_keep_save(&ae_last, ae.b.R);\n', ''),
    (T32A, '#include "tx_isp_t32_aekeep.h"\n', ''), (T32A, '		aec_fs_queue(aec_last_expo);\n', ''), (T32A, '			aec_last_expo = v;\n', ''),
    (T33A, '		aec_expo_queue(aec_sent, 0);\n', ''), (T33A, '		t33_ae_keep_load(&aec_last, aew_start);\n', ''),
    (T32H, '	t32_wr64(k->R, 0, div_u64(t32_ld64(k->R, 0), it) * max_it);\n', ''), (T32H, '	t32_wr32(k->R, 576, max_it);\n', ''), (T32H, '!max_it || it <= max_it', 'it <= max_it'),
    (T32H, 'max_it && (expo & 0xffff) > max_it', '(expo & 0xffff) > max_it'), (T32H, '(expo & 0xffff0000U) | max_it', 'max_it'),
    (T32T, '		t32_ae_keep_fit(&ae_last, t32_ld32(ae.S, 72));\n', ''), (T33A, '		t32_ae_keep_fit(&aec_last, t32_ld32(sblk, 72));\n', ''),
    (T32A, '		aec_last_expo = t32_ae_keep_expo(aec_last_expo, t32_ld32(S, 72));\n', ''),
    (T33A, '		aec_last_expo = t32_ae_keep_expo(aec_last_expo, t32_ld32(sblk, 72));\n', ''),
    (T33A, '		aec_last_expo = aec_sent;\n', ''),
    (T20F, '		t20_ae_look(isp, true);\n', ''), (T20F, '		t20_ae_look(isp, false);\n', ''), (T20F, '	isp->iridix.strength_q8 = strength_q8;\n', ''),
    (T20F, 'strength_q8 * *(uint8_t *)_GET_UCHAR_PTR(0x107)', 'strength_q8'), (T20F, '	0x3c4,						/* iridix', '	0x300,						/* iridix'),
    (T20F, '	0x480, 0x484, 0x488,', '	0x300, 0x484, 0x488,'), (T20F, '		t20_simple_awb_initialized = true;\n	}\n	memcpy', '	}\n	memcpy'), (T20F, '	if (kept->compact) {', '	if (1) {'),
    (T20F, '		t20_simple_awb_manual_applied = kept->manual;\n', ''), (T20F, '	kept->manual = t20_simple_awb_manual_applied;\n', ''),
    (T20F, '		t20_simple_awb_red_q8 = kept->red_q8;\n', ''), (T20F, '		t20_simple_awb_blue_q8 = kept->blue_q8;\n', ''), (T20F, '		if (filter) {', '		if (1) {'),
    (T20F, 't20_simple_awb_gain_11 = gain[3] & 0xfff', 't20_simple_awb_gain_11 = gain[2] & 0xfff'), (T20F, '	memcpy(isp->awb.wb_log2, kept->wb_log2, sizeof(kept->wb_log2));\n', ''),
    (T20F, '&t20_ae_last.look[1], t20_ae_start.quick', '&t20_ae_last.look[0], t20_ae_start.quick'),
    (T20F, '	t20_ae_new_session = true;\n', ''), (T20F, '	tx_isp_ae_start_arm(&t20_ae_start, T20_AE_HOLD);\n', ''), (T20F, '#define T20_AE_HOLD	4U', '#define T20_AE_HOLD	2U'),
    (T20F, '	case TX_ISP_AES_HOLD:\n		return 0;', '	case TX_ISP_AES_HOLD:\n		return step;'), (T20F, '#define T20_AES_WAIT	3U', '#define T20_AES_WAIT	1U'),
    (T20F, '- (clip ? 1 << 16 : 0);', '- (clip ? 4 << 16 : 0);'), (T20F, 'step > lim ? lim : step;', '0;'), (T20F, '	if (!t20_ae_start.armed)\n		return step;\n', '	return step;\n'),
    (T20F, 't20_ae_last.exposure_log2 >= max_it_log2, T20', '0, T20'),
    (T20F, '!t20_ae_session_keep || ', ''),
    (T20F, '(ae->integrator_a | ae->integrator_b) || memcmp', 'memcmp'), (T20F, '		t20_ae_new_session = false;\n', ''),
    (T20F, '<< 16 | p->active.height;', '<< 16;'), (T20F, 'key[0] = (uint32_t)p->active.width << 16 |', 'key[0] ='), (T20F, '	key[1] = p->lines_per_second;', '	key[1] = 0;'),
    (T20F, '	key[2] = (uint32_t)p->again_log2_max;', '	key[2] = 0;'), (T20F, '		t20_ae_last.exposure_log2 = exposure_log2;\n', ''),
    (T20F, '	ae->integrator_b = (int32_t)(acc >> 32);\n', '	ae->integrator_b = 1;\n'),
    (T20F, '		tx_isp_ae_start_off(&t20_ae_start, jiffies);\n', ''), (T20F, '	tx_isp_ae_start_on(&t20_ae_start, jiffies, HZ);\n', ''), (T20F, '		t20_ae_last.set = isp->cmos.next;\n', ''),
    (T20F, 'if (!t20_ae_new_session || !t20_ae', 'if (!t20_ae'), (T20F, '	if (!t20_ae_new_session || !t20_ae_session_keep || t20_ae_last.exposure_log2 <= 0 || !set.integration_time ||\n	    memcmp(key, t20_ae_last.key, sizeof(key)))\n', '	if (!t20_ae_new_session || !t20_ae_session_keep || t20_ae_last.exposure_log2 <= 0)\n'),
    (T20F, 'diff < -(1 << 15) || diff > 1 << 15', '0'), (T20F, '		isp->cmos.history[i] = set;\n', '		;\n'), (T20F, '	isp->cmos.next = set;\n', ''), (T20F, '	isp->cmos.exposure_log2 = t20_ae_first;\n', ''), (T20F, '	isp->cmos.integration_time = set.integration_time;\n', ''),
    (T20F, '	c->set_integration_time(&c->sbus, set.integration_time, &c->param);\n', ''), (T20F, '	c->set_analog_gain(&c->sbus, set.again_reg, &c->param.sensor_ctx);\n', ''), (T20F, '	c->set_digital_gain(&c->sbus, set.dgain_reg, &c->param.sensor_ctx);\n', ''),
    (T20F, 'set.exposure_log2 = t20_ae_first = t20_ae_log2(lines);', 'set.exposure_log2 = t20_ae_log2(lines);'), (T20F, '		set.integration_time = lines;\n', ''), (T20F, '		memset(&set, 0, sizeof(set));\n', ''),
    (T20F, '	if (manual_exposure == 0) {\n		int32_t hdr_byte', '	if (manual_exposure == 0 || t20_ae_start.armed) {\n		int32_t hdr_byte'), (T20F, '	switch (tx_isp_ae_start_step(&t20_ae_start,', '	t20_ae_start.wait += step > 0;\n	switch (tx_isp_ae_start_step(&t20_ae_start,'),
    (T20F, '#define T20_AES_FIRST	2U', '#define T20_AES_FIRST	3U'), (T20F, 'step > 5 << 16 ? 7 << 16 : step', 'step > 7 << 16 ? 7 << 16 : step'), (T20F, '(7 << 16) - e + (clip ? 1 << 16 : 0), 16, 0), 128, ~0U, T20_AES_WAIT)', '(7 << 16) - e, 16, 0), 128, ~0U, T20_AES_WAIT)'),
]


def main():
    a = [x for x in sys.argv[1:] if x != '--mutate']
    repo = a[0] if a else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
    src = {f: open(subprocess.check_output([os.path.join(repo, f)], text=True).strip() if f == T20F else os.path.join(repo, f)).read() for f in FILES}
    with tempfile.TemporaryDirectory() as tmp:
        e = run(src, repo, tmp)
        if e:
            print('start_exposure_2533: FAIL ' + e.strip())
            return 1
        if '--mutate' in sys.argv:
            for f, x, y in MUT:
                if src[f].count(x) != 1:
                    print('start_exposure_2533: mutant applies %d times: %s' % (src[f].count(x), x[:80]))
                    return 1
                e = run(dict(src, **{f: src[f].replace(x, y)}), repo, tmp)
                if not e or e.startswith('compile'):
                    print('start_exposure_2533: mutant %s: %s' % (e or 'survived', x[:100]))
                    return 1
            print('start_exposure_2533: %d mutants killed' % len(MUT))
    print('start_exposure_2533: ok')
    return 0


sys.exit(main())
