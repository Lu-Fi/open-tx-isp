/* Host model for check_t32_clkgate_2176.sh (openimp #2176): clocks of the first open, CSI host at the last close. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stddef.h>
typedef unsigned int u32;
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define IS_ERR(p) ((long)(p) < 0 && (long)(p) > -4096)
#define DEFINE_MUTEX(n) int n
#define __iomem
#define pr_warn(...) ((void)0)
#define pr_err(...) ((void)0)
#define mutex_lock(l) ((void)(l))
#define mutex_unlock(l) ((void)(l))
struct inode; struct file;
struct clk { int on, bad; };
static struct clk k[4];
static struct t32_clk { const char *name; struct clk *clk; unsigned long rate; int *rate_param; } t32_clks[4] = {
	{ "a", &k[0] }, { "b", &k[1] }, { "none", NULL }, { "c", &k[3] } };
static struct t32_clk_parent { const char *mux, *parent; char **param; } t32_clk_parents[1] = { { "mux_x", "p", &(char *){ NULL } } };
static struct clk *clk_get(void *d, const char *n) { return (void *)-2L; }
static void clk_put(struct clk *c) { }
static int clk_set_parent(struct clk *a, struct clk *b) { return 0; }
static unsigned long clk_get_rate(struct clk *c) { return 0; }
static int clk_set_rate(struct clk *c, unsigned long r) { return 0; }
static int clk_prepare_enable(struct clk *c) { if (c->bad) return -EIO; c->on++; return 0; }
static void clk_disable_unprepare(struct clk *c) { c->on--; }
static struct { int lock; } core;
static unsigned int t32_clk_users; static int resets;
static int t32_tun_state; enum { T32_TUN_IDLE = 1, T32_TUN_CLOSED };
static void t32_srbc_dump(const char *t) { }
static void t32_isp_soft_reset(void) { resets++; }
static u32 csi[8]; static char *csi_base = (char *)csi; static int csi_reset_done, wr;
#define writel(v, a) (wr++, *(u32 *)(a) = (v))
#include "bodies.h"
static int fails;
#define CHECK(c, m) do { if (!(c)) { fails++; printf("FAIL: %s\n", m); } } while (0)
int main(void)
{
	/* the third clock does not start: the open fails, no clock stays on, no register is touched */
	k[3].bad = 1;
	CHECK(t32_isp_open(NULL, NULL) == -EIO && !t32_clk_users, "open with a dead clock");
	CHECK(!k[0].on && !k[1].on && !k[3].on && !resets, "clocks after the failed open");
	k[3].bad = 0;
	CHECK(!t32_isp_open(NULL, NULL) && !t32_isp_open(NULL, NULL) && t32_clk_users == 2 && resets == 1, "two opens");
	CHECK(k[0].on == 1 && k[1].on == 1 && k[3].on == 1, "clocks on once");
	t32_clks_deactivate();
	CHECK(!k[0].on && !k[1].on && !k[3].on, "clocks off again");
	/* the slake: host words 0x08 / 0x0c / 0x10 to 0, only when the host was in use */
	memset(csi, 0xff, sizeof(csi)); t32_hw_csi_slake();
	CHECK(!wr, "slake of an unused host");
	csi_reset_done = 1; t32_hw_csi_slake();
	CHECK(wr == 3 && !csi[2] && !csi[3] && !csi[4] && csi[1] == ~0u && csi[5] == ~0u && !csi_reset_done, "slake of a used host");
	csi_base = NULL; csi_reset_done = 1; t32_hw_csi_slake();
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return !!fails;
}
