/*
 * t40_lce_start_2621_host.c: LCE at the start of a session on a kept exposure (openimp #2621).  The real LCE header on a still
 * scene after two different ways into it; the curves must be the same.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef unsigned int uint;
#define T40C2
#define __maybe_unused
#define noinline
#define KERN_ERR ""
#define KERN_INFO ""
#define EINVAL 22
#define ENOMEM 12
#define ENODEV 19
#define EAGAIN 11
enum dma_data_direction { DMA_BIDIRECTIONAL, DMA_TO_DEVICE, DMA_FROM_DEVICE };
#define ENOENT 2
#define GFP_KERNEL 0
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define READ_ONCE(x) (*(volatile __typeof__(x) *)&(x))
#define WRITE_ONCE(x, v) (*(volatile __typeof__(x) *)&(x) = (v))
#define xchg(p, v) __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST)
#define min_t(t, a, b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
#define max_t(t, a, b) ((t)(a) > (t)(b) ? (t)(a) : (t)(b))
#define clamp_t(t, v, a, b) min_t(t, max_t(t, v, a), b)
#define module_param(a, b, c)
#define module_param_named(a, b, c, d)
#define t40_bringup_param_named(a, b, c, d)
#define module_param_array_named(a, b, c, d, e)
#define MODULE_PARM_DESC(a, b)
#define printk(...) ((void)0)
struct mutex { int held; };
#define DEFINE_MUTEX(m) struct mutex m
static unsigned int bad;
#define CHECK(ok, what) do { if (!(ok)) { printf("FAIL: %s\n", what); bad = 1; } } while (0)
static void mutex_lock(struct mutex *m) { CHECK(!m->held, "lock taken twice"); m->held = 1; }
static void mutex_unlock(struct mutex *m) { m->held = 0; }
static uint32_t tparamsN[2];
static uint8_t tispinfo[256];
static uint32_t wdr_lce_para[64], regs[0x70000 / 4], top;
static uint32_t system_reg_read(uint32_t r) { return r == 0x40 ? top : regs[r / 4]; }
static int system_reg_write(uint32_t r, uint32_t v) { regs[r / 4] = v; return 0; }
static void system_irq_func_set(int n, int32_t f) { (void)n; (void)f; }
static void tisp_event_set_cb(int a, int b, int32_t f) { (void)a; (void)b; (void)f; }
static int tisp_event_push(uint32_t a, uint32_t b) { (void)a; (void)b; return 0; }
static uintptr_t tisp_get_tuning(void) { return 0; }
static void *vzalloc(size_t n) { return calloc(1, n); }
static void vfree(void *p) { free(p); }
static void dma_cache_sync(void *d, void *p, size_t n, int k) { (void)d; (void)p; (void)n; (void)k; }
static uint64_t div64_u64(uint64_t a, uint64_t b) { return a / b; }
#include "tx_isp_t40_intp.h"
#include "tx_isp_t40_ae_keep.h"
static struct t40_ae_keep t40_aek;
static struct { uint32_t stable; } t40_ae_tune_st;
#include "tx_isp_t40_lce.h"
#include "prep.inc"	/* the line of t40_ae_session_prepare() that starts the window */

#define W 3840
#define H 2160
/* the LCE section of the Eufy sc830ai day bank, linear half: converge 16 / 4 / 16 and 16 / 6 / 20, centre = median, no head / tail */
static void bank(uint8_t *t)
{
	unsigned int i, half;

	memset(t, 0, T40_LCE_TOOL_BYTES);
	for (half = 0; half < 2; half++, t += 152) {
		uint8_t *p = t + 20;	/* local, then global */

		if (!half)
			t[0] = 64;	/* blend */
		p[0] = 1; p[1] = 16; p[3] = 10; p[4] = 12 - 2 * half;
		memset(p + 5, half ? 64 : 72, 11); memset(p + 16, 24, 11); memset(p + 27, 128, 11); memset(p + 38, 48, 11);
		for (i = 0; i < 11; i++)
			p[49 + i] = i < 9 ? 128 - 4 * i : half ? 30 : 40;
		p[60] = 16; p[61] = half ? 6 : 4; p[62] = half ? 20 : 16;
		p[63] = p[64] = 1; p[65] = half ? 45 : 55; p[66] = p[67] = 1;
		for (i = 0; i < 64; i++) {
			unsigned int b = i & 31, e = b < 31 - b ? b : 31 - b;

			p[68 + i] = e == 0 ? 0 : e == 1 ? 48 : e == 2 ? 96 : 128;
		}
	}
	t -= 304;
	memcpy(t + 568, "\1\2\10\2\1\1\310\240\1\1", 10);	/* smoothing, skip unchanged, limits 200 / 160 */
}
static void scene(struct t40_lce_ctx *c, unsigned int mid, unsigned int noise)
{
	unsigned int i, j, n;

	for (i = 0; i < T40_LCE_CELLS; i++) {
		unsigned int m = mid + i % 9, left = c->par.area[3] / 2, sum = 0;

		memset(c->stat_hist[i], 0, sizeof(c->stat_hist[i]));
		for (j = 0; j < T40_LCE_BINS; j++) {
			unsigned int d = j > m ? j - m : m - j;

			n = d < 6 ? left / (4 + 4 * d) : 0;
			n += (j * 7 + i * 3 + noise * 5) % 11;	/* well below the skip limits */
			c->stat_hist[i][j] = n;
			sum += n * (j * 8 + 4);
		}
		c->stat_sumy[i] = sum;
	}
}
static uint8_t a[2][sizeof(((struct t40_lce_ctx *)0)->work.lut)];
static void session(unsigned int s, bool on, unsigned int ramp, unsigned int settled)
{
	unsigned int f;

	CHECK(!t40_lce_init(W, H) && t40_lce, "LCE init");
	if (!t40_lce)
		exit(3);
	prep(on);
	t40_ae_tune_st.stable = 0;
	t40_aek.hold = 4;
	for (f = 0; f < 400; f++) {
		if (f == 4)
			t40_aek.hold = 0;
		if (f == settled)
			t40_ae_tune_st.stable = 1;
		scene(t40_lce, f < ramp ? 2 + f : 10, f);
		t40_lce_process(0, 0, 0, 0, 0);
	}
	memcpy(a[s], t40_lce->work.lut, sizeof(a[s]));
}
static unsigned int dist(void)
{
	unsigned int i, d = 0;

	for (i = 0; i < sizeof(a[0]); i++) {
		unsigned int e = a[0][i] > a[1][i] ? a[0][i] - a[1][i] : a[1][i] - a[0][i];

		d = d < e ? e : d;
	}
	return d;
}
/* how far the LUT of now is from the one this scene ends with */
static unsigned int way(unsigned int mid)
{
	unsigned int n;

	memcpy(a[0], t40_lce->work.lut, sizeof(a[0]));
	for (n = 0; n < 300; n++) {
		scene(t40_lce, mid, n); t40_lce_process(0, 0, 0, 0, 0);
	}
	memcpy(a[1], t40_lce->work.lut, sizeof(a[1]));
	return dist();
}
int main(void)
{
	uint8_t *b = mmap((void *)0x20000000, 0x20000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);

	if ((uintptr_t)b != 0x20000000)
		return 2;
	bank(b + T40_LCE_TOOL_OFFSET);
	tparamsN[0] = (uint32_t)(uintptr_t)b;
	t40_lce_tgain = 0;

	/* the exposure is right from the first frame, or after a few frames */
	session(0, true, 0, 6); session(1, true, 5, 9);
	printf("kept exposure: LUT difference %u\n", dist());
	CHECK(dist() <= 1, "the local contrast of a session depends on its first frames");
	/* the AE never settles: the window ends */
	session(1, true, 0, 1000);
	CHECK(!LEFT, "the window does not end");
	/* ae_session_keep=0 is stock: every unchanged histogram is skipped, the centre moves one bin per used one */
	session(0, false, 0, 6);
	CHECK(t40_lce->work.gcenter == 1, "without a kept exposure the LCE does not start like stock");
	/* a bank switch in the window keeps its own way (3) */
	prep(true); t40_lce_refresh = 3; memset(t40_lce->stat_hist, 0x11, sizeof(t40_lce->stat_hist));
	t40_lce_process(0, 0, 0, 0, 0);
	CHECK(!t40_lce->work.hist[0][0], "the day/night step is lost in the start window");
	/* so does the jump after a WDR change (4) */
	session(0, true, 0, 6); prep(true); t40_lce_refresh = 4; scene(t40_lce, 20, 0);
	memset(t40_lce->work.gcur, 0, sizeof(t40_lce->work.gcur));
	t40_lce_process(0, 0, 0, 0, 0);
	CHECK(!memcmp(t40_lce->work.gcur, t40_lce->work.gtgt, sizeof(t40_lce->work.gcur)), "the jump of a WDR change is lost in the start window");
	/* ae_speed_tone (openimp #1127): a light step in a running session.  Stock rate: the curves are on the way for many passes;
	 * with the switch they are there in the same pass, three passes after the AE is stable the stock rate is back */
	{
		static const unsigned int mid[2] = { 24, 4 };
		unsigned int i, n;

		for (i = 0; i < 2; i++) {
			session(0, true, 0, 6);
			scene(t40_lce, mid[i], 0); t40_lce_process(0, 0, 0, 0, 0);
			CHECK(way(mid[i]) > 8, "stock rate: no lag to remove");
			session(0, true, 0, 6);
			t40_ae_tune_st.stable = 0; t40_lce_tone_jump = true; t40_lce_tone_left = T40_AEK_TONE;
			for (n = 0; n < 5; n++) {
				scene(t40_lce, mid[i] - n, 0); t40_lce_process(0, 0, 0, 0, 0);
				CHECK(!memcmp(t40_lce->work.gcur, t40_lce->work.gtgt, sizeof(t40_lce->work.gcur)) &&
				      !memcmp(t40_lce->work.lcur, t40_lce->work.ltgt, sizeof(t40_lce->work.lcur)), "ae_speed_tone: the curves lag");
			}
			t40_ae_tune_st.stable = 1;
			for (n = 0; n < T40_AEK_TONE_TAIL; n++)
				t40_lce_process(0, 0, 0, 0, 0);
			CHECK(!t40_lce_tone_left, "ae_speed_tone: the passes do not end");
			memcpy(a[0], t40_lce->work.lut, sizeof(a[0]));
			for (n = 0; n < 100; n++) {	/* steady light with noise */
				scene(t40_lce, mid[i] - 4, n); t40_lce_process(0, 0, 0, 0, 0);
				memcpy(a[1], t40_lce->work.lut, sizeof(a[1]));
				CHECK(dist() <= 1, "ae_speed_tone: the curves move on in steady light");
			}
			scene(t40_lce, 14, 0); t40_lce_process(0, 0, 0, 0, 0);
			CHECK(way(14) > 8, "ae_speed_tone: the stock rate does not come back");
		}
		t40_lce_tone_jump = false;
	}
	return bad;
}
