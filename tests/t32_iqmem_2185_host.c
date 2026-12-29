/* Host model for check_t32_iqmem_2185.sh (openimp #2185): buffers of the TMO, the LSC tables and the AWB zones. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
typedef unsigned int u32; typedef unsigned char u8;
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define GFP_KERNEL 0
static int live, count, fail_at = -1;
static void *vmalloc(u32 n) { if (count++ == fail_at) return NULL; live++; return calloc(1, n + 1); }
static void *kmalloc(u32 n, int f) { return vmalloc(n); }
static void vfree(void *p) { if (p) { live--; free(p); } }
static void kfree(void *p) { vfree(p); }
/* AWB zones: a bank word holds weighted and plain sums */
#define T33_AWB_GRID_MAX 32
struct t33_awb_zone { u32 r, g, b, n, wr, wg, wb, wn; };
struct t32_awb_state { u32 g0_n_r[1024], g0_den[1024], g0_n_b[1024], g0_w[1024]; };
struct t32_awb_par { u32 zones_h, zones_w, lg_dim_a, lg_dim_b, sat_thr; };
struct t32_awb { struct t32_awb_state *st; struct t32_awb_par *par; };
static u32 t33_st_le16(const u8 *p) { return p[0]; }
static u32 t33_awb_tag_off(u32 r, u32 c) { return 1; }
static void t33_awb_zone_get(const u8 *b, u32 cols, u32 r, u32 c, struct t33_awb_zone *z)
{ u32 i = r * cols + c; struct t33_awb_zone v = { i + 1, i + 2, i + 3, i + 4, i + 101, i + 102, i + 103, i + 104 }; *z = v; }
static u32 seen, seen_n;
static void tx_isp_dn_vis_mod_frame(const u32 *r, const u32 *g, const u32 *b, const u32 *n, u32 th, u32 cnt) { seen = r[0]; seen_n = n[0]; }
#include "bodies.h"
static int fails;
#define CHECK(c, m) do { if (!(c)) { fails++; printf("FAIL: %s\n", m); } } while (0)
static const struct { u32 size; bool vm; } want[] = {
#include "sizes.h"
};
int main(void)
{
	static struct t32_awb_state st; static struct t32_awb_par par = { 2, 3, 4, 4, 1 }; struct t32_awb a = { &st, &par };
	static const u8 bank[8] = { 7, 7 }; static u8 bin[64]; const u8 *tab, *t2; void *got[32]; u8 *old; u32 i, n = ARRAY_SIZE(want);

	/* TMO: with any one allocation failing nothing stays behind and the init does not run */
	CHECK(n == 13 && ARRAY_SIZE(tmo_pre) == n, "number of buffers");
	for (i = 0; i < n; i++) { count = 0; fail_at = i; CHECK(!tmo_pre_alloc() && !live, "failed allocation"); }
	fail_at = -1; CHECK(tmo_pre_alloc() && live == (int)n, "all buffers");
	for (i = 0; i < n; i++) { got[i] = tmo_pre_take(want[i].size, want[i].vm); CHECK(got[i], "a request of the init"); }
	tmo_pre_free(); CHECK(live == (int)n, "taken buffers belong to the TMO");
	for (i = 0; i < n; i++) vfree(got[i]);
	CHECK(!live, "balance");
	/* LSC: a flip changes the copy, not the bin; the old copy outlives the switch */
	for (i = 0; i < sizeof(bin); i++) bin[i] = i;
	tab = t33_lsc_tab_own(bin, 64, &old); CHECK(tab != bin && !old && !memcmp(tab, bin, 64), "copy");
	((u8 *)tab)[3] = 99; CHECK(bin[3] == 3, "bin untouched");
	t2 = t33_lsc_tab_own(bin, 64, &old); CHECK(old == tab && t2[3] == 3 && tab[3] == 99, "new tables unflipped, old ones alive"); vfree(old);
	count = 0; fail_at = 0; tab = t33_lsc_tab_own(bin, 64, &old); CHECK(tab == bin && old == t2, "no memory: the bin copy"); vfree(old);
	t33_lsc_tab_free(); fail_at = -1; t33_lsc_tab_own(bin, 64, &old); t33_lsc_tab_free(); CHECK(!live && !t33_lsc_own, "exit");
	/* AWB: the observer sees the plain sums, the state keeps the weighted ones */
	t33_awb_dn_vis(&a, bank, 2); CHECK(seen == 1 && seen_n == 4, "observer input");
	CHECK(st.g0_n_r[0] == 101 && st.g0_den[33] == 106 && st.g0_n_b[34] == 108 && st.g0_w[2] == 106 && !st.g0_w[3], "weighted sums stay");
	t33_awb_dn_vis(&a, bank, 1); CHECK(seen == 101 && seen_n == 104 && st.g0_n_r[0] == 101, "selector 1");
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return !!fails;
}
