/* Host model for check_t32_binload_2442.sh (openimp #2442): which sets of a session a bin load ends. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8;
#define DEFINE_MUTEX(n) int n
#define mutex_lock(l) (locks++)
#define mutex_unlock(l) (locks--)
#define kfree free
#define GFP_KERNEL 0
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define T32_TC_CH 3
static int locks; struct task_struct; static struct task_struct *current = (void *)1;
static void *kmemdup(const void *p, u32 n, int f) { void *d = malloc(n); memcpy(d, p, n); return d; }
static u32 t32_ld32(const u8 *p, u32 o) { u32 v; memcpy(&v, p + o, 4); return v; }
static bool t32_tc_af_pend;
#include "bodies.h"
static int fails;
#define CHECK(c, m) do { if (!(c)) { fails++; printf("FAIL: %s\n", m); } } while (0)
static bool has(u32 op, u32 ch)
{
	u32 i;

	for (i = 0; i < tb_log_n; i++)
		if (tb_log[i].op == op && tb_log[i].ch == ch) return true;
	return false;
}
int main(void)
{
	/* target of each set in the oracle-checked ports of tx_isp_t32_stats.h: 1 = the tune block (the bin), 0 = context words */
	static const struct { u32 op; int bin; const char *n; } want[] = {
		{ TBR_AWB_WEIGHT, 1, "AWB weight" }, { TBR_AWB_CTTREND, 1, "CT trend" }, { TBR_AWB_START, 1, "AWB start" },
		{ TBR_AWB_STATLOC, 1, "AWB window" }, { TBR_AWB_MODE, 0, "AWB mode" }, { TBR_AWB_FRZ, 0, "AWB freeze" },
		{ TBR_AWB_FACE, 0, "face AWB" }, { TBR_AE_WEIGHT, 1, "AE weight" }, { TBR_AE_SCENE, 1, "AE scene" },
		{ TBR_AE_EXPLIST, 1, "exposure list" }, { TBR_AE_EVLIST, 1, "EV list" }, { TBR_AE_ATLIST, 1, "AT list" },
		{ TBR_AE_EXPR, 0, "exposure values" }, { TBR_AE_FACETUNE, 0, "face AE" }, { TBR_AE_HISTBIN, 0, "histogram bounds" } };
	u8 d[512] = { 1, 0, 0, 0, 1 }; u32 i;

	for (i = 0; i < 15; i++) { tb_rec(want[i].op, 0, 0, d, sizeof(d)); tb_rec(want[i].op, 1, 0, d, sizeof(d)); }
	CHECK(tb_log_n == 30, "sets recorded");
	t32_tc_af_pend = true;
	t32_tunctl_bin_loaded(1);
	CHECK(t32_tc_af_pend, "a bin of input 1 ended the anti-flicker of input 0");
	for (i = 0; i < 15; i++) CHECK(has(want[i].op, 0), "a bin of input 1 ended a set of input 0");
	t32_tunctl_bin_loaded(0);
	CHECK(t32_tc_af_pend, "a bin load ended the anti-flicker request (openimp #2596)");
	for (i = 0; i < 15; i++) CHECK(has(want[i].op, 0) == !want[i].bin && has(want[i].op, 1) == !want[i].bin, want[i].n);
	/* a set after the bin load counts again */
	tb_rec(TBR_AE_WEIGHT, 0, 0, d, sizeof(d)); CHECK(has(TBR_AE_WEIGHT, 0), "set after the bin load");
	t32_tunctl_bin_loaded(T32_TC_CH); CHECK(has(TBR_AE_WEIGHT, 0) && !locks, "input out of range");
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return !!fails;
}
