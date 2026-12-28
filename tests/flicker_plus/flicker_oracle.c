/* SPDX-License-Identifier: GPL-2.0 */
/*
 * oimp_flicker_plus host oracle (openimp #1161): driver/common/tx_isp_flicker.h tx_isp_flicker_detect against the
 * generated translation of the T41 vendor function tisp_ae_fliker_detect (tx-isp-t41.ko .text+0x29380,
 * driver/t41/tx_isp_t41_vae_gen.inc vae_tisp_ae_fliker_detect), byte for byte over the whole 10864-byte state block
 * and the flag the vendor stores into ae_cache[ch] + 1660, on random states / parameters / samples and on synthetic
 * scenes (rolling 100 / 120 Hz bands at 15 / 20 / 25 / 30 fps, static, noise, motion, lamp step).  The synthetic
 * scenes also print the flag rate per scene and fail on a false positive of a static / noisy / lamp-step scene or a
 * missed moving-band scene.  Built and run by tests/flicker_plus_oracle.sh (same preparation as t41_vae_diff.sh).
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stdbool.h>
#include <ucontext.h>
#include <setjmp.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <sys/mman.h>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
#define noinline __attribute__((noinline))
#define __aligned(x) __attribute__((aligned(x)))
#define unlikely(x) __builtin_expect(!!(x), 0)
#define KERN_WARNING ""
#define BIT(n) (1U << (n))
#define module_param(a, b, c)
#define MODULE_PARM_DESC(a, b)
#define printk(...) (harness_printk++)
#define local_irq_save(f) ((f) = 0x55)
#define local_irq_restore(f) (harness_irq += (f))
#define do_div(n, d) ({ u32 _r = (u32)((n) % (d)); (n) /= (d); _r; })
#define div64_u64(a, b) ((a) / (b))
struct completion;
static unsigned long harness_printk, harness_irq;
static u64 harness_reglog[2];
static u32 harness_nreg, harness_ncomp, harness_nevt;
static void private_complete(struct completion *c) { harness_ncomp++; }
static int system_reg_write(u32 a, u32 v)
{
	harness_reglog[0] = harness_reglog[0] * 1000003u + a;
	harness_reglog[1] = harness_reglog[1] * 1000003u + v;
	harness_nreg++;
	return 0;
}
static int tisp_event_push(u32 a, u32 b) { harness_nevt++; return 0; }
static uint32_t top_bypass_global[2] = { 8, 8 };	/* linear mode: the WDR block is bypassed (openimp #2156) */
static int32_t tisp_wdr_long_ev_update(uint32_t c, uint32_t u, uint32_t lo, uint32_t hi) { return 0; }
static bool t41_dfg_event(u32 ch, u32 id, u32 ev) { return false; }
static u32 harness_ok(u32 a, u32 align);
static u64 harness_dispatch(u32 tg, u32 a0, u32 a1, u32 a2, u32 a3, u32 sp);
static void *harness_bad_call;

#include VAE_TOP

#define VD __attribute__((section(".vdata")))
#define ARENA(n) static u8 n[0x10000] __aligned(16) VD
ARENA(ae_info); ARENA(ae_cache); ARENA(ae_cache_init); ARENA(sensor_ctrl_main_storage);
ARENA(g_ispcore); ARENA(y_arr_storage); ARENA(fliker_info); ARENA(fliker_para);
ARENA(fliker_ae_stable); ARENA(blc_info); ARENA(gib_info); ARENA(ae_algo_comp_storage);
ARENA(ae_api_tmp_storage); ARENA(tisp_ae_hist_last); ARENA(clm_info); ARENA(tisp_par_info_storage);

#include VAE_INC

#include <math.h>
#include "../../driver/common/tx_isp_flicker.h"

static u32 harness_ok(u32 a, u32 align)
{
	return a >= 0x10000 && !(a & align);
}
static u64 harness_dispatch(u32 tg, u32 a0, u32 a1, u32 a2, u32 a3, u32 sp)
{
	return ((vae_fn_t)(uintptr_t)tg)(a0, a1, a2, a3, sp);
}

#define STK (256 * 1024)
static u8 *stk_lo;
static ucontext_t mainctx, runctx;
static u32 argarea[8] __aligned(8);
static struct tx_isp_flicker ours;
static int diffs, bad, cases;
static u32 fig_max;
static double band_a = 0.05;	/* light modulation depth; 0.25 overflows the vendor 32-bit square sum (reported) */

static u64 rs = 0x9e3779b97f4a7c15ULL;
static u32 rnd(void) { rs = rs * 6364136223846793005ULL + 1442695040888963407ULL; return (u32)(rs >> 33); }

#define VINFO ((u32 *)(fliker_info + 0x100))
#define VPARA ((u32 *)(fliker_para + 0x10))
#define VCACHE (ae_cache + 0x1000)

static void setup(const u32 *q)
{
	*(u32 *)fliker_info = (u32)(uintptr_t)VINFO;
	*(u32 *)fliker_para = (u32)(uintptr_t)VPARA;
	*(u32 *)ae_cache = (u32)(uintptr_t)VCACHE;
	memcpy(VPARA, q, 16);
}

/* one call on both sides; 0 = identical */
static int step(const u32 *q, const u32 *smp, const char *what, int i)
{
	u32 fl, old = VINFO[TX_ISP_FLK_CNT];

	memcpy(y_arr_storage, smp, 900);
	*(u32 *)(VCACHE + 1660) = 0xdeadbeef;
	vae_faults = 0;
	vae_tisp_ae_fliker_detect(0, (u32)(uintptr_t)y_arr_storage, 0, 0, (u32)(uintptr_t)argarea);
	fl = tx_isp_flicker_detect(&ours, q, smp);
	cases++;
	if (vae_faults || memcmp(VINFO, ours.info, sizeof(ours.info)) ||
	    ((s32)old >= 0 && old % 10 == 9 && *(u32 *)(VCACHE + 1660) != fl) ||
	    !((s32)old >= 0 && old % 10 == 9) != (*(u32 *)(VCACHE + 1660) == 0xdeadbeef)) {
		u32 w;

		for (w = 0; w < TX_ISP_FLK_WORDS && VINFO[w] == ours.info[w]; w++)
			;
		if (diffs++ < 5)
			printf("DIFF fa %x pc %u %s call %d: faults %u word %u vendor %08x ours %08x flag %08x/%08x\n", vae_fault_addr, vae_fault_pc, what, i,
			       vae_faults, w, w < TX_ISP_FLK_WORDS ? VINFO[w] : 0, w < TX_ISP_FLK_WORDS ? ours.info[w] : 0,
			       *(u32 *)(VCACHE + 1660), fl);
		return 1;
	}
	return 0;
}

/* random state, parameters and samples */
static void random_cases(void)
{
	int seed, i;
	u32 q[4], smp[225];

	for (seed = 0; seed < 300; seed++) {
		u32 k, mode = seed % 5;

		q[0] = seed % 7 == 0 ? rnd() : rnd() % 200;
		q[1] = seed % 11 == 0 ? rnd() : rnd() % 100;
		q[2] = 1 + rnd() % 15;
		q[3] = 2 + rnd() % 9;
		if (seed < 20) { q[0] = 20; q[1] = 30; q[2] = 14; q[3] = 5; }
		setup(q);
		for (k = 0; k < TX_ISP_FLK_WORDS; k++)
			VINFO[k] = mode == 0 ? 0 : mode == 1 ? rnd() % 4000 : mode == 2 ? rnd() : (rnd() % 64) - 32;
		if (seed % 13 == 0)
			VINFO[TX_ISP_FLK_CNT] = 0x7ffffff0U + rnd() % 64;	/* counter wraps to negative */
		memcpy(ours.info, VINFO, sizeof(ours.info));
		for (i = 0; i < 60; i++) {
			for (k = 0; k < 225; k++)
				smp[k] = mode == 2 ? rnd() : mode == 3 ? (rnd() % 4096) << 4 : (rnd() % 256) << 4;
			if (step(q, smp, "random", i))
				break;
		}
	}
}

/* synthetic scenes: 15 x 15 zone means (R + G + B) / area, 0 .. 765 */
enum { SC_STATIC, SC_NOISE, SC_MOTION, SC_STEP, SC_BAND };
static double gauss(void)
{
	double u = (rnd() + 1.0) / 4294967297.0, v = (rnd() + 1.0) / 4294967297.0;

	return sqrt(-2.0 * log(u)) * cos(2 * M_PI * v);
}
/* rolling shutter: zone row r is read at frame time + (r + 0.5) / 15 of the readout (0.9 frame); the light follows
 * 1 + a cos(2 pi f t) (f = 2 x mains), averaged over the exposure (it seconds) and over the zone row height */
static double band(int fr, int r, double fps, double f, double a, double it)
{
	double t0 = fr / fps, ro = 0.9 / fps, s = 0;
	int k, e;

	for (k = 0; k < 8; k++)
		for (e = 0; e < 8; e++) {
			double t = t0 + (r + (k + 0.5) / 8) / 15 * ro - it * (e + 0.5) / 8;

			s += 1 + a * cos(2 * M_PI * f * t);
		}
	return s / 64;
}
static double scene_rate(int kind, double fps, double f, int frames)
{
	u32 q[4] = TX_ISP_FLK_PARA_INIT, smp[225];
	int fr, r, c, up = 0, n = 0;

	setup(q);
	fig_max = 0;
	memset(VINFO, 0, 10864);
	memset(ours.info, 0, sizeof(ours.info));
	for (fr = 0; fr < frames; fr++) {
		for (r = 0; r < 15; r++)
			for (c = 0; c < 15; c++) {
				double v = 200 + 120 * sin(r * 0.7 + c * 0.4) + 60 * cos(c * 1.3);

				if (kind == SC_NOISE)
					v += 0.5 * gauss();
				if (kind == SC_MOTION) {
					/* a bright object (3 x 3 zones) crossing the picture, one zone per 4 frames */
					int ox = (fr / 4) % 18 - 3, oy = 4 + (fr / 72) % 6;

					if (c >= ox && c < ox + 3 && r >= oy && r < oy + 3)
						v = 650;
				}
				if (kind == SC_STEP && fr >= frames / 2)
					v *= 1.6;
				if (kind == SC_BAND)
					v *= band(fr, r, fps, f, band_a, 1.0 / 400);
				if (v < 0) v = 0;
				if (v > 765) v = 765;
				smp[r * 15 + c] = (u32)(v + 0.5) << 4;
			}
		step(q, smp, "scene", fr);
		if (fr >= 40) {
			if ((s32)ours.figure > (s32)fig_max)
				fig_max = ours.figure;
			n++;
			up += ours.flag != 0;
		}
	}
	return n ? (double)up / n : 0;
}

static void scenes(void)
{
	static const double fpss[] = { 15, 20, 25, 30 };
	static const double fs[] = { 100, 120 };
	int i, j;
	double r;

	r = scene_rate(SC_STATIC, 25, 0, 300);
	printf("scene static            flag rate %.2f max figure %u\n", r, fig_max); if (r > 0) { printf("FAIL false positive (static)\n"); bad++; }
	r = scene_rate(SC_NOISE, 25, 0, 300);
	printf("scene noise 0.5         flag rate %.2f max figure %u\n", r, fig_max); if (r > 0) { printf("FAIL false positive (noise)\n"); bad++; }
	r = scene_rate(SC_STEP, 25, 0, 300);
	printf("scene lamp step x1.6    flag rate %.2f max figure %u\n", r, fig_max); if (r > 0) { printf("FAIL false positive (lamp step)\n"); bad++; }
	r = scene_rate(SC_MOTION, 25, 0, 600);
	printf("scene motion            flag rate %.2f max figure %u (reported: vendor law, no guard)\n", r, fig_max);
	for (i = 0; i < 2; i++)
		for (j = 0; j < 4; j++) {
			double per = fs[i] / fpss[j];
			int moving = fabs(per - floor(per + 0.5)) > 0.01;

			r = scene_rate(SC_BAND, fpss[j], fs[i], 300);
			printf("scene %3.0f Hz light %2.0f fps flag rate %.2f max figure %u (%s bands)\n", fs[i], fpss[j], r, fig_max,
			       moving ? "moving" : "standing");
			if (moving && r < 0.5) { printf("FAIL moving bands not detected\n"); bad++; }
			if (!moving && r > 0) { printf("FAIL standing bands flagged\n"); bad++; }
		}
	/* vendor limit, kept bit-exact: a row mean difference above ~60 (of 765) wraps the 32-bit square sum */
	band_a = 0.25;
	r = scene_rate(SC_BAND, 30, 100, 300);
	printf("scene 100 Hz light 30 fps depth 0.25 flag rate %.2f max figure %u (reported: vendor 32-bit wrap)\n", r, fig_max);
	band_a = 0.05;
}

static void run(void)
{
	random_cases();
	scenes();
}

int main(void)
{
	stk_lo = mmap(NULL, STK, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	if (stk_lo == MAP_FAILED || (uintptr_t)fliker_info > 0xffff0000ULL) { puts("no low memory"); return 2; }
	getcontext(&runctx);
	runctx.uc_stack.ss_sp = stk_lo;
	runctx.uc_stack.ss_size = STK;
	runctx.uc_link = &mainctx;
	makecontext(&runctx, run, 0);
	swapcontext(&mainctx, &runctx);
	printf("flicker_plus_oracle: %d calls vs vendor, %d differ, %d scene failures -> %s\n", cases, diffs, bad,
	       diffs || bad ? "FAIL" : "PASS");
	return diffs || bad;
}
