/*
 * t40_ev_session_2621_host.c: two sessions on the same exposure (openimp #2621).  The ADR, DPC and LCE headers of the driver run
 * as they are, with the fan-out functions check_t40_ev_session_2621.sh cuts out of it (ev.inc).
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
static struct mutex t40_adr_lock, t40_ccm_state_lock, t40_ae_pass_mutex, regtrace_t40_running_mode_lock;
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
#include "tx_isp_t40_adr.h"
#include "tx_isp_t40_dpc.h"
#include "tx_isp_t40_lce.h"

/* what the fan-out reads and calls beside these three */
static uint32_t regtrace_ae_soft_cur_it = 1500, regtrace_ae_soft_cur_again, regtrace_ae_isp_dgain_cur = 1024, regtrace_ae_sensor_apply_max_again_index = 64;
static uint32_t t40_vendor_expo_count, t40_vendor_it_sensor, t40_vendor_again_log2;
static uint32_t regtrace_blc_lit_gain, regtrace_gib_lit_gain, regtrace_dmsc_lit_gain, regtrace_lsc_lit_gain, regtrace_dns_gain_ev, regtrace_ysp_gain_ev;
static uint32_t regtrace_blc_lit_gain_now, regtrace_gib_lit_gain_now, regtrace_t40_ev_now, t40_awb_tgain_total, t40_vawb_ev, t40_vawb_ev_sent;
static bool regtrace_isp_block_init_ran, t40_gib_oem_active, regtrace_enable_blc_lit, regtrace_enable_gib_lit;
static bool regtrace_t40_ev_follow = true, regtrace_enable_ccm, regtrace_ccm_ct_track;
static uint32_t regtrace_ccm_ev, regtrace_ccm_ev_now, ev_wdr_l[2], t40_ct_fnum;
static uintptr_t wdr_ev_changed, stMainCcmOuter_lit, pstMainCcmOri_lit[12];
static int regtrace_t40_adr_ev_shift;
static uint32_t regtrace_t40_again_log2_gain(uint32_t i) { return i << 14; }
static uint32_t regtrace_t40_ae_isp_dgain_log2(void) { return 0; }
static uint32_t tx_isp_exp2_u32(uint32_t v, int in, int out) { return ((1u << in) + (v & 0xffff)) >> (in - out) << (v >> 16); }
static int tisp_gib_a_gian_update(uint32_t s, uint32_t g) { (void)s; (void)g; return 0; }
static int regtrace_blc_main_gain_update_lit(uint32_t g, bool i) { (void)g; (void)i; return 0; }
static int regtrace_gib_main_gain_update_lit(uint32_t g, bool i) { (void)g; (void)i; return 0; }
static int32_t t40_ccm_main_ev_update(uintptr_t c, uint32_t l, uint32_t h) { (void)c; (void)l; (void)h; return 0; }
static void t40_defog_ev_update(uint64_t ev) { (void)ev; }
static void t40_bcsh_main_ev_update(uint32_t ev) { (void)ev; }
static void t40_am_main_ev_update(uint32_t ev) { (void)ev; }
static unsigned int passes;
static bool rebuilt_in_pass;
static void t40_gamma_ev_update(uint32_t lo, uint32_t hi, uint64_t f);
#define VAWB_TOP() ((void)0)
static int regtrace_isp_block_init_once(const char *where);
static uint32_t gain_calls;
#include "ev.inc"

static void t40_gamma_ev_update(uint32_t lo, uint32_t hi, uint64_t f)
{
	(void)lo; (void)hi; (void)f;
	passes++;
	if (rebuilt_in_pass)
		t40_session_gates_open();
	rebuilt_in_pass = false;
}

static bool no_bank;
static int regtrace_isp_block_init_once(const char *where)
{
	(void)where;
	if (regtrace_isp_block_init_ran || no_bank)
		return -ENOENT;
	regtrace_isp_block_init_ran = true;
	return t40_adr_init(2560, 1440) | t40_dpc_init() | t40_lce_init(2560, 1440);
}

struct state { int16_t adr[4][11], light[8][11]; uint32_t dpc, dpc_regs[64]; uint8_t lce[10]; };
static void snap(struct state *s)
{
	unsigned int i;

	memset(s, 0, sizeof(*s));
	t40_adr_ev_func(t40_adr);	/* first step of t40_adr_process */
	for (i = 0; i < 4; i++)
		memcpy(s->adr[i], ADR_F16(t40_adr, i), sizeof(s->adr[i]));
	memcpy(s->light, t40_adr->light, sizeof(s->light));
	s->dpc = t40_dpc.gain_old;
	memcpy(s->dpc_regs, regs + 0x7000 / 4, sizeof(s->dpc_regs));
	memcpy(s->lce, t40_lce->par.local + 5, 5);
	memcpy(s->lce + 5, t40_lce->par.global + 5, 5);
}

static void session(struct state *s)
{
	regtrace_isp_block_init_ran = false;	/* regtrace_t40_core_slake_reset */
	(void)regtrace_isp_block_init_sync("tisp_main_init");
	t40_vawb_ev_follow();
	t40_vawb_ev_follow();
	snap(s);
}

int main(void)
{
	static const int32_t knots[11] = { 20, 60, 150, 400, 1000, 2500, 6000, 15000, 40000, 120000, 350000 };
	uint8_t *m = mmap((void *)0x20000000, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	const uint16_t *wo = t40_adr_wal_lin;
	struct state a, b, c;
	unsigned int i, n;

	if ((uintptr_t)m != 0x20000000)
		return 2;
	for (i = 0, n = 7; i < 1 << 20; i++, n = n * 1103515245u + 12345u)
		m[i] = (n >> 16) & 0x3f;
	memcpy(m + T40_ADR_PAR_OFFSET + wo[5], knots, sizeof(knots));
	m[T40_ADR_PAR_OFFSET + wo[53]] = 2; m[T40_ADR_PAR_OFFSET + wo[53] + 1] = 0;	/* light tables, as in the sc830ai bank */
	memset(m + T40_ADR_PAR_OFFSET + wo[64], 0, 2);		/* automatic: the EV tables decide */
	memset(m + T40_ADR_PAR_OFFSET + wo[66] + 10, 0, 2);
	memset(m + T40_ADR_PAR_OFFSET + wo[38] + 28, 0, 2);
	tparamsN[0] = 0x20000000;

	/* session 1: the AE goes to its exposure and hands the gain out with the change */
	regtrace_isp_block_init_ran = false;
	(void)regtrace_isp_block_init_sync("tisp_main_init");
	t40_vawb_ev_follow();
	regtrace_ae_soft_cur_it = 2100; regtrace_ae_soft_cur_again = 9;
	mutex_lock(&t40_ae_pass_mutex);
	regtrace_gc4653_tuning_again_update(regtrace_ae_soft_cur_again);
	mutex_unlock(&t40_ae_pass_mutex);
	t40_vawb_ev_follow();
	snap(&a);
	n = passes; t40_vawb_ev_follow();
	CHECK(passes == n, "an unchanged EV goes out again inside a session");

	/* session 2: same exposure, the AE does not step (openimp #2533) */
	n = passes; session(&b);
	CHECK(!memcmp(a.adr, b.adr, sizeof(a.adr)) && !memcmp(a.light, b.light, sizeof(a.light)), "ADR stays on the bank defaults in the second session");
	CHECK(a.dpc == b.dpc && !memcmp(a.dpc_regs, b.dpc_regs, sizeof(a.dpc_regs)), "DPC stays at the init gain in the second session");
	CHECK(!memcmp(a.lce, b.lce, sizeof(a.lce)), "LCE stays at gain 0 in the second session");
	CHECK(passes == n + 1, "not exactly one EV pass in the second session");
	CHECK(!t40_ae_pass_mutex.held && !regtrace_t40_running_mode_lock.held, "a lock stays taken");

	/* a second call in the session, and one that finds no bank, build nothing */
	n = passes; (void)regtrace_isp_block_init_sync("frame-done-work"); t40_vawb_ev_follow();
	regtrace_isp_block_init_ran = false; no_bank = true;
	(void)regtrace_isp_block_init_sync("frame-done-work"); t40_vawb_ev_follow();
	CHECK(passes == n, "EV pass without a block init");
	no_bank = false;

	/* blocks rebuilt while an EV pass runs: the next one goes out too */
	regtrace_ae_soft_cur_it = 2200; rebuilt_in_pass = true; regtrace_isp_block_init_ran = true;
	n = passes; t40_vawb_ev_follow(); t40_vawb_ev_follow(); t40_vawb_ev_follow();
	CHECK(passes == n + 2, "a block init during an EV pass is lost");

	/* no exposure yet: the request waits */
	regtrace_ae_soft_cur_it = 0; regtrace_isp_block_init_ran = false;
	(void)regtrace_isp_block_init_sync("tisp_main_init");
	n = passes; t40_vawb_ev_follow();
	CHECK(passes == n, "EV 0 handed out");
	regtrace_ae_soft_cur_it = 2200; t40_vawb_ev_follow();
	CHECK(passes == n + 1, "the EV request is gone before there is an exposure");

	/* tgain_keep=1: the stock gates, with the fault this test is about */
	t40_tgain_keep = true; regtrace_ae_soft_cur_it = 2100;
	t40_vawb_ev_follow(); snap(&c);
	session(&c);
	CHECK(memcmp(a.adr, c.adr, sizeof(a.adr)) && a.dpc != c.dpc, "tgain_keep=1 does not keep the stock gates (or the test sees nothing)");
	return bad;
}
