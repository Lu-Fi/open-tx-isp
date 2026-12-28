/* Host run of the T40 init / exit functions that keep memory (openimp #2127), cut out of the driver source: repeated
 * sessions, a failing allocation, the module exit, and the ADR context against a statistics handler that still runs. */
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

typedef uint8_t u8;
#define __iomem
#define GFP_KERNEL 0
#define WRITE_ONCE(x, v) ((x) = (v))
#define isp_printf(...) ((void)0)
#define mutex_lock(l) ((void)0)
#define mutex_unlock(l) ((void)0)
#define T40_AE_INTER_BYTES   17772U
#define T40_AE_OUTER_BYTES   4160U
#define T40_AE_SHOWPAR_BYTES 612U
#define T40_FLIKER_INFO_BYTES 10864U

static uint8_t *low;		/* the driver keeps pointers in 32-bit words */
static size_t used;
static struct { void *p; size_t n; char k; } live[64];
static int fail_at = -1, bad_free;

static void *get(size_t n, char k)
{
	int i;

	if (fail_at >= 0 && fail_at-- == 0)
		return NULL;
	for (i = 0; i < 64 && live[i].p; i++)
		;
	if (i == 64)
		return NULL;
	live[i].p = low + used; live[i].n = n; live[i].k = k;
	used += (n + 15) & ~15UL;
	return live[i].p;
}
static void put(const void *p, char k)
{
	int i;

	if (!p)
		return;
	for (i = 0; i < 64 && (live[i].p != p || live[i].k != k); i++)
		;
	if (i == 64)
		bad_free++;
	else
		live[i].p = NULL;
}
static int count(char k)
{
	int i, c = 0;

	for (i = 0; i < 64; i++)
		c += live[i].p && live[i].k == k;
	return c;
}
static void *private_kmalloc(size_t n, int f) { return get(n, 'k'); }
static void private_kfree(void *p) { put(p, 'k'); }
static uint32_t t40_vmalloc(uint32_t n) { return (uint32_t)(uintptr_t)get(n, 't'); }	/* 't': freed by the area tracker */
#define vfree(p) put(p, 'v')
#define iounmap(p) put(p, 'i')

static uint32_t stMainAeInter, stMainAeOuter, aeShowPar, tparamsN[2];
static uintptr_t fliker_info, fliker_para, main_hldc_para, gib_main_tool_para, gib_main_real_para, gib_seco_tool_para, gib_seco_real_para;
#define T40_GIB_TOOL(s) ((uint8_t *)((s) ? gib_seco_tool_para : gib_main_tool_para))
#define T40_GIB_REAL(s) ((uint8_t *)((s) ? gib_seco_real_para : gib_main_real_para))
static void *regtrace_frame_3a_win, *t40_ae_ft_ring;
static uint8_t stMainAeInterOri[T40_AE_INTER_BYTES];
static struct t40_ae_ori_words { uint32_t frame_size; } pstMainAeOri;
static uint32_t frame_size_words[4];
static uint32_t tisp_ae_main_ctrls_storage[1], tisp_ae_sec_ctrls_storage[1], tisp_ae_main_ctrls, main_slock, main_slock_hist;
static struct { int freeze, it_manual, again_manual, dgain_manual, ispdgain_manual; } t40_ae_ex;
static int t40_ae_ex_manual_it_lines, t40_ae_ex_manual_again_idx;
static bool t40_ae_ev_live;
#define t40_ae_ctrls_auto(c) ((void)(c))
#define tisp_ae_params_transmit(c, b) (pstMainAeOri.frame_size = (uint32_t)(uintptr_t)low + 64)
#define tisp_ae_params_refresh(...) ((void)0)
#define tisp_ae_sensor_inform(...) ((void)0)
#define tisp_deflicker_expt(...) ((void)0)
#define tisp_ae_init_par_calc(...) ((void)0)
#define tisp_ae_par_calc(...) ((void)0)
#define t40_ae_evlist_diag(...) ((void)0)
#define tisp_ae_set_hardware_param(...) ((void)0)
#define private_spin_lock_init(...) ((void)0)
#define tiziano_hldc_params_refresh(...) ((void)0)
#define tisp_hldc_par_refresh(...) ((void)0)
static void tisp_ae_main_interrupt_hist(void) { }
static void tisp_ae_main_interrupt_static(void) { }
static void t40_ae_main_process_open(void) { }

/* ADR: the order of "handler out", "wait for a running handler", "context freed" */
struct t40_adr_ctx { int x; };
static struct t40_adr_ctx adr_ctx, *t40_adr = &adr_ctx;
static bool regtrace_t40_adr_active;
static int step, step_out, step_sync, step_free;
static int irq_no = 9, step_cb, step_lock, held;
static int system_irq_func_set(int i, int32_t h) { if (i == irq_no && !h) step_out = ++step; return 0; }
static int tisp_event_set_cb(int c, int e, int32_t h) { if (!h) step_cb = ++step; return 0; }
static void t40_core_irq_sync(void) { step_sync = ++step; }
#define T40_ADR_IRQ_SYNC() t40_core_irq_sync()
static void t40_adr_free(struct t40_adr_ctx *c) { step_free = ++step; }
/* LCE and defog: the same, and "wait for a running event handler" */
struct t40_lce_ctx { int x; };
struct t40_dfg_ctx { int x; };
static struct t40_lce_ctx lce_ctx, *t40_lce;
static struct t40_dfg_ctx dfg_ctx, *t40_dfg;
static bool regtrace_t40_lce_active, regtrace_t40_defog_active;
static uint32_t t40_lce_wdr_on, t40_lce_frames, t40_lce_refresh, t40_lce_tgain, t40_lce_wdr_duan;
#define T40_STAT_IRQ_SYNC() t40_core_irq_sync()
#define T40_STAT_EVENT_LOCK() (held++, step_lock = ++step)
#define T40_STAT_EVENT_UNLOCK() (held--)
static int handler_held, handler_runs;
static int32_t t40_lce_process(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { handler_runs++; handler_held += held == 1; return a + e; }
#define t40_dfg_process t40_lce_process
#undef vfree
#define vfree(p) ((void)(p), step_free = ++step)
#include "stat.inc"
#undef vfree
#define vfree(p) put(p, 'v')
#include "unload.inc"

static int order_ok(void)
{
	return step_out && step_out < step_sync && step_sync < step_cb && step_cb < step_lock && step_lock < step_free && !held;
}

int main(void)
{
	int i, bad = 0;

	low = mmap((void *)0x20000000, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if ((uintptr_t)low != 0x20000000) {
		printf("no low memory\n");
		return 2;
	}
#define CHECK(ok, what) do { if (!(ok)) { printf("FAIL: %s\n", what); bad = 1; } } while (0)
	for (i = 0; i < 6; i++) {
		used = 4096;
		used += i * 40000;
		CHECK(tisp_ae_main_init(3840, 2160) == 0, "AE init");
		tisp_hldc_main_deinit();        /* as the caller regtrace_isp_block_init_once does (checked in the script) */
		tisp_hldc_main_init();
		CHECK(count('k') == 3, "a session leaves its flicker tables or HLDC record behind");
		CHECK(fliker_para && ((uint32_t *)fliker_para)[3] == 5 && ((uint32_t *)fliker_para)[0] == 30, "flicker parameters");
	}
	gib_main_tool_para = (uintptr_t)get(872, 'k');
	gib_main_real_para = (uintptr_t)get(284, 'k');
	regtrace_frame_3a_win = get(4096, 'i');
	t40_ae_ft_ring = get(4096, 'v');
	t40_exit_free_kept();
	CHECK(!count('k') && !count('i') && !count('v') && !bad_free, "memory left at the module exit");
	t40_exit_free_kept();
	CHECK(!bad_free, "second exit frees again");
	for (i = 0; i < 5; i++) {
		memset(live, 0, sizeof(live));
		used = 4096;
		fail_at = i;
		CHECK(tisp_ae_main_init(3840, 2160) == -ENOMEM, "a failed allocation is not reported");
		fail_at = -1;
		t40_exit_free_kept();
		CHECK(!count('k') && !bad_free, "memory left after a failed init");
	}
	regtrace_t40_adr_active = true;
	t40_adr_cleanup();
	CHECK(step_out && step_out < step_sync && step_sync < step_free && !t40_adr, "ADR context freed under a running handler");
	irq_no = 8;
	t40_lce = &lce_ctx;
	regtrace_t40_lce_active = true;
	step = step_out = step_sync = step_cb = step_lock = step_free = 0;
	t40_lce_cleanup();
	CHECK(order_ok() && !t40_lce, "LCE context freed under a running handler");
	irq_no = 10;
	t40_dfg = &dfg_ctx;
	regtrace_t40_defog_active = true;
	step = step_out = step_sync = step_cb = step_lock = step_free = 0;
	t40_defog_cleanup_state();
	CHECK(order_ok() && !t40_dfg, "defog context freed under a running handler");
	CHECK(t40_lce_event(1, 0, 0, 0, 2) == 3 && t40_dfg_event(3, 0, 0, 0, 4) == 7 && handler_runs == 2 && handler_held == 2 && !held,
	      "event handler without the lock the clean-up waits for");
	return bad;
}
