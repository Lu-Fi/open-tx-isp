/* session_gates_2621_host.c: T41 / T33, a second session on the values of the first one; code cut out by check_session_gates_2621.sh */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8; typedef uint32_t u32;
#define BIT(n) (1UL << (n))
#define __ffs(b) ((unsigned int)__builtin_ctzl(b))
#define WRITE_ONCE(x, v) ((x) = (v))
#define ACCESS_ONCE(x) (*(volatile __typeof__(x) *)&(x))
static void set_bit(unsigned int n, unsigned long *p) { *p |= BIT(n); }
static int test_and_clear_bit(unsigned int n, unsigned long *p) { int r = !!(*p & BIT(n)); *p &= ~BIT(n); return r; }
#define module_param(a, b, c)
#define module_param_named(a, b, c, d)
#define MODULE_PARM_DESC(a, b)
static unsigned int bad;
#define CHECK(ok, what) do { if (!(ok)) { printf("FAIL: %s\n", what); bad = 1; } } while (0)

#ifdef T41
#define printk(...) ((void)0)
#define KERN_WARNING ""
static uint32_t t41_safe_gain_last_q16 = ~0U, t41_safe_gain_fanout_mask = 0x3f, top_bypass_global[2], t41_runtime_trace, vae_frames, t41_ae_diag;
static uint64_t ccm_mem[64], bcsh_mem[64];
static uintptr_t ccm_info, bcsh_info;
static bool t41_kernel_data_ptr(const void *p) { return p; }
static u32 block_gain, ccm_runs, bcsh_runs, gain_runs;
static int t41_ccm_update(uint32_t ct, uint32_t ev, int f) { (void)ct; (void)f; ccm_runs++; *(u32 *)((u8 *)ccm_mem + 136) = ev; return 0; }
static int t41_bcsh_update(uint32_t ct, uint32_t ev, int f) { (void)ct; (void)f; bcsh_runs++; *(u32 *)((u8 *)bcsh_mem + 320) = ev; return 0; }
static int t41_apply_safe_gain_fanout(uint32_t ch, uint32_t g, uint32_t m) { (void)ch; (void)m; gain_runs++; block_gain = g; t41_safe_gain_last_q16 = g; return 0; }
static void t41_custom_ae_gates_open(uint32_t ch) { (void)ch; }	/* check_gate_1462.sh */
#include "sg.inc"
static void init(uint32_t channel)
{
	if (channel == 0) {	/* the block inits */
		block_gain = 0x10000;
		*(u32 *)((u8 *)ccm_mem + 136) = *(u32 *)((u8 *)bcsh_mem + 320) = 1;
	}
#include "sg_init.inc"
}
static void frame(uint32_t channel, uint32_t gain_q16, u32 ev)
{
	unsigned char st[8192] = { 0 };

	ev <<= 10;
	memcpy(st + 7472, &ev, 4);
#include "sg_gain.inc"
	t41_vae_colour_ev_update(channel, st);
}
int main(void)
{
	u32 c, g;

	ccm_info = (uintptr_t)ccm_mem; bcsh_info = (uintptr_t)bcsh_mem;
	*(u32 *)((u8 *)ccm_mem + 152) = *(u32 *)((u8 *)bcsh_mem + 324) = 4;
	init(0); frame(0, 0, 4600);
	CHECK(block_gain == 0 && ccm_runs == 1 && bcsh_runs == 1, "T41 first session");
	init(0); frame(0, 0, 4600);
	CHECK(block_gain == 0, "T41: the blocks stay at the init gain in the second session");
	CHECK(ccm_runs == 2 && bcsh_runs == 2, "T41: CCM / BCSH stay at the init EV in the second session");
	c = ccm_runs; g = gain_runs; frame(0, 0, 4600); init(1); frame(0, 0, 4600);
	CHECK(ccm_runs == c && gain_runs == g, "T41: unchanged values go out again inside a session");
	t41_tgain_keep = 1; init(0); frame(0, 0, 4600);
	CHECK(block_gain == 0x10000 && ccm_runs == c, "T41: tgain_keep=1 does not keep the gates");
	return bad;
}
#else
struct t33_evlast { int resets; } evl;
static void t33_evlast_reset(struct t33_evlast *e) { e->resets++; }
static unsigned int t33_tgain_keep, block_ct, awbc_ct_work, runs;
static u32 ct_last, ct_new;
static void t33_evq_queue(void *w) { (void)w; block_ct = ct_new; runs++; }
static void attach(void)
{
	block_ct = 5000;	/* t33_gref_reset: T33_CCM_INIT_CT */
#include "sg_init.inc"
}
static void frame(u32 ct)
{
	struct { u32 ct; } out = { ct }, *o = &out;
#include "sg_ct.inc"
}
int main(void)
{
	attach(); frame(3100);
	CHECK(block_ct == 3100, "T33 first session");
	attach(); frame(3100);
	CHECK(block_ct == 3100, "T33: CCM / BCSH / CLM stay at the init CT in the second session");
	frame(3100);
	CHECK(runs == 2 && evl.resets == 2, "T33: an unchanged CT goes out again inside a session");
	t33_tgain_keep = 1; attach(); frame(3100);
	CHECK(block_ct == 5000, "T33: tgain_keep=1 does not keep the gate");
	return bad;
}
#endif
