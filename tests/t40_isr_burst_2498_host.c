/* Host model for tests/check_t40_isr_burst_2498.sh: the real regtrace_core_ops_cb_bisect_ok() with a jiffies counter
 * that can stand still. */
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define volatile
#define __iomem
#define KERN_INFO "6"
#define KERN_ERR "3"
#define pr_err_ratelimited(...) printk(KERN_ERR __VA_ARGS__)

static unsigned long jiffies;
static unsigned int errors;
static uint8_t window[0x41000];

static void printk(const char *fmt, ...) { errors += fmt[0] == '3'; }
static uint32_t readl(const void *p) { return *(const uint32_t *)p; }
static void *regtrace_core_regs(void) { return window; }

static uint32_t regtrace_core_ops_cb_max_per_jiffy = 200, regtrace_core_ops_cb_slot_mask, regtrace_core_ops_cb_walk_mask;
static int32_t regtrace_core_ops_cb_core_off;
static uint32_t regtrace_core_ops_cb_storm_reset, regtrace_core_ops_cb_storm_tripped, regtrace_core_ops_cb_storm_count;
static uint32_t regtrace_core_ops_cb_jiffy, regtrace_core_ops_cb_jiffy_calls, regtrace_core_ops_cb_jiffy_calls_max;
static uint32_t regtrace_core_ops_cb_slot_skip, regtrace_core_ops_cb_walk_skip, regtrace_core_ops_cb_core_skip;
static uint32_t regtrace_core_ops_cb_walk_index, regtrace_core_ops_cb_first_seen = 1;
static uint32_t regtrace_core_ops_cb_bisect_log_count;
static bool regtrace_core_ops_cb = true, regtrace_core_ops_cb_storm_latch;
static void regtrace_core_ops_cb_note_first(const char *w, int32_t i, uintptr_t b, uintptr_t c) {}

#include "bisect_ok_cut.h"

static int bad;
#define CHECK(c, t) do { if (!(c)) { printf("FAIL: %s\n", t); bad = 1; } } while (0)

static unsigned int calls(unsigned int n)
{
	unsigned int ok = 0;

	while (n--)
		ok += regtrace_core_ops_cb_bisect_ok(n & 1 ? "core" : "walker", 39, 0x1000, 0x2000);
	return ok;
}

int main(void)
{
	unsigned int i;

	jiffies = 100;
	CHECK(calls(200) == 200 && errors == 0 && regtrace_core_ops_cb_storm_count == 0, "200 calls are no burst");
	/* the timer CPU has its interrupts off: jiffies stand still while the ISP interrupt goes on */
	CHECK(calls(1000) == 1000, "every handler call of a burst runs");
	CHECK(errors == 1 && regtrace_core_ops_cb_storm_count == 1, "one report per burst");
	CHECK(regtrace_core_ops_cb && !regtrace_core_ops_cb_storm_tripped, "the handler path stays on");
	CHECK(regtrace_core_ops_cb_jiffy_calls_max == 1200, "longest burst recorded");
	for (i = 0; i < 50 && !bad; i++) {
		jiffies++;
		CHECK(calls(20) == 20, "calls after the burst run");
	}
	CHECK(errors == 1, "no report without a burst");
	jiffies++;
	CHECK(calls(201) == 201 && errors == 2 && regtrace_core_ops_cb_storm_count == 2, "the next burst is reported again");
	jiffies++;
	regtrace_core_ops_cb_max_per_jiffy = 0;
	CHECK(calls(500) == 500 && errors == 2, "0 switches the count off");
	/* bring-up: the latch refuses until the reset */
	regtrace_core_ops_cb_max_per_jiffy = 200;
	regtrace_core_ops_cb_storm_latch = true;
	jiffies++;
	CHECK(calls(300) == 200 && !regtrace_core_ops_cb && regtrace_core_ops_cb_storm_tripped == 1, "latch: calls refused");
	jiffies++;
	CHECK(calls(5) == 0, "latch: stays off in the next jiffy");
	regtrace_core_ops_cb_storm_reset = 1;
	CHECK(calls(5) == 5, "latch: reset lets the calls run again");
	return bad;
}
