/* Host test of driver/common/tx_isp_v4l2_gain.h (openimp #2654), see check_v4l2_gain_2654.sh */
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t u32;
typedef uint64_t u64;
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define min_t(t, a, b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
#include "tx_isp_v4l2_gain.h"

static int bad;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); puts(""); if (++bad > 9) return; } } while (0)

/* mainline sc2336.c: coarse 1..32x, fine 0x80..0xfc in steps of 4, rounds down; max 32x */
static u32 try_sc2336(void *ctx, u32 v)
{
	u32 c = 32, fine;

	(void)ctx;
	v = v < 1024 ? 1024 : v > 32768 ? 32768 : v;
	while (c > 1 && c * 1024 > v)
		c /= 2;
	fine = v / (c * 8);
	fine = (fine > 0xfc ? 0xfc : fine) & ~3u;
	if (c == 32)
		fine = 0x80;
	return c * fine * 8;
}

/* a driver without try_ctrl */
static u32 try_none(void *ctx, u32 v) { (void)ctx; return v; }

/* a table driver: gc8613 like steps, highest 57.3x */
static u32 try_table(void *ctx, u32 v)
{
	unsigned int i;
	u32 best = 1024;

	(void)ctx;
	for (i = 0; i < ARRAY_SIZE(tx_v4l2_gain_gc8613) - 1; i++) {
		u32 g = lround(1024 * exp2(tx_v4l2_gain_gc8613[i] / 65536.0));

		if (g <= v)
			best = g;
	}
	return best;
}

/* sc5336 / sc2336 registers 0x3e09 / 0x3e07 of control value i: coarse 1..32x, fine / 0x80 */
static double hw_sc5336(u32 i) { return ldexp((0x80 + 4 * (i % 32)) / 128.0, i / 32); }
static double hw_q10(u32 v) { return v / 1024.0; }

static struct tx_v4l2_gain_steps g;

/* what the AE is told must be what the sensor does, for every request */
static void run(const char *name, u32 min, u32 max, tx_v4l2_gain_try_fn t, double (*hw)(u32), double top, u32 steps, double tol)
{
	u32 q, code, told, last = 0;
	int ret = tx_v4l2_gain_steps_init(&g, name, min, max, t, NULL);

	CHECK(!ret, "%s: init %d", name, ret);
	CHECK(g.num == steps, "%s: %u steps, want %u", name, g.num, steps);
	CHECK(fabs(exp2(g.max_log2 / 65536.0) / top - 1) < 0.002, "%s: max %f, want %f", name, exp2(g.max_log2 / 65536.0), top);
	for (q = 0; q < 8u << 16; q += 7) {
		told = tx_v4l2_gain_steps_alloc(&g, q, &code);
		CHECK(code < g.num && code <= 0xffff, "%s: code %u", name, code);
		CHECK(told <= q, "%s: %u above the request %u", name, told, q);
		CHECK(told >= last, "%s: gain goes down at %u", name, q);
		CHECK(code == g.num - 1 || g.log2_q16[code + 1] > q, "%s: request %u: step %u is not the highest", name, q, code);
		CHECK(fabs(hw(g.val[code]) / exp2(told / 65536.0) - 1) < tol, "%s: request %u: sensor %.3fx, AE told %.3fx",
		      name, q, hw(g.val[code]), exp2(told / 65536.0));
		last = told;
	}
	printf("%s %u..%u: %u steps, max %.2fx\n", name, min, max, g.num, exp2(g.max_log2 / 65536.0));
}

static void unknown(void)
{
	u32 code = 9;
	int ret = tx_v4l2_gain_steps_init(&g, "sc9999", 0, 160, try_none, NULL);

	CHECK(ret == -ENOENT, "unknown sensor: %d", ret);
	CHECK(g.num == 1 && !g.max_log2 && !tx_v4l2_gain_steps_alloc(&g, 300000, &code) && !code && !g.val[0], "unknown sensor: not at 1x");
	ret = tx_v4l2_gain_steps_init(&g, "sc5336p", 0, 160, try_none, NULL);
	CHECK(ret == -ENOENT, "sc5336p takes the sc5336 table");
}

/* register 0x00 of the jxf23: octave in bits 4.., sixteenths below */
static double hw_jxf23(u32 i) { return ldexp(1 + (i & 15) / 16.0, i >> 4); }

static double hw_gc8613(u32 i) { return exp2(tx_v4l2_gain_gc8613[i] / 65536.0); }

static void gc8613(void)
{
	int ret = tx_v4l2_gain_steps_init(&g, "gc8613", 0, 25, try_none, NULL);

	/* as before #2654: 25 usable steps, the AE limit is the vendor's 6.0 */
	CHECK(!ret && g.num == 25 && g.max_log2 == 393216 && fabs(hw_gc8613(24) - 57.3) < 0.1, "gc8613: %u steps, max %u", g.num, g.max_log2);
}

int main(void)
{
	u32 v, n = 1;

	run("sc5336", 0, 160, try_none, hw_sc5336, 32.0, 161, 0.006);
	run("sc2336", 0, 160, try_none, hw_sc5336, 32.0, 161, 0.006);
	run("jxf23", 0, 79, try_none, hw_jxf23, 31.0, 80, 0.001);
	run("sc2336", 1024, 32768, try_sc2336, hw_q10, 32.0, 161, 0.0005);
	run("table", 1024, 58700, try_table, hw_q10, 57.3, 25, 0.0005);
	for (v = 1024; v < 99615; v += v >> 6)	/* 1/64 per step, the last one is the maximum */
		n++;
	run("steps-free", 1024, 99615, try_none, hw_q10, 97.28, n, 0.0005);
	gc8613();
	unknown();
	return bad != 0;
}
