/*
 * Host model of the T32/T33 VIC hold release (openimp #2177).  The driver bodies of t33_vic_hold_tick,
 * t33_hw_flip_stop and the bin switch hold events are pasted in by check_t33_vic_rel_2177.sh
 * (REL_BODIES).  Expected values are the vendor ones: tx-isp-t33.ko isp_vic_interrupt_service_routine
 * 0x2fc8-0x2ff4 (lw a0,148(attr); li v0,2; bne -> a1 = 17472, else a1 = 17424) and the T32 ko (#689).
 */
#include <stdio.h>
#include <string.h>
typedef unsigned int u32;
typedef unsigned char u8;
#define __iomem
#define ACCESS_ONCE(x) (x)
#define DEFINE_SPINLOCK(x) static int x
#define spin_lock_irqsave(l, f) ((void)(l), (f) = 0)
#define spin_unlock_irqrestore(l, f) ((void)(l), (void)(f))
static void *isp_base = (void *)1;
static u32 data_type, nwr, wr_vic[8], wr_off[8], wr_val[8];
static int clk_on = 1;
static u32 t32_core_sensor_data_type(void) { return data_type; }
static int t32_core_clk_active(void) { return clk_on; }
static void t32_vic_wr(u32 vic, u32 off, u32 val)
{
	if (nwr < 8) { wr_vic[nwr] = vic; wr_off[nwr] = off; wr_val[nwr] = val; }
	nwr++;
}
DEFINE_SPINLOCK(t33_flip_lock);
static int t33_vic_hold;
static u32 t32_flip_vic_rel = 0x4440;
static struct { u32 requests, applied, mode, holds, releases, deferred, stop_releases; } t33_flip_st;
static struct { u32 calls, holds, ipc_waits, ipc_timeouts; } t33_binsw_st, t32_binsw_st;
static void t32_bayer_release(void) { }	/* tested by check_t32_flip_bayer_2680.sh */
REL_BODIES
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); fails++; } } while (0)
static void expect_rel(const char *what, u32 dt, u32 want)
{
	CHECK(nwr == 2, "%s dt %u: %u VIC writes", what, dt, nwr);
	CHECK(wr_vic[0] == 0 && wr_vic[1] == 1 && wr_off[0] == 0x1a8 && wr_off[1] == 0x1a8, "%s dt %u: target", what, dt);
	CHECK(wr_val[0] == want && wr_val[1] == want, "%s dt %u: %#x/%#x want %#x", what, dt, wr_val[0], wr_val[1], want);
}
int main(void)
{
	static const u32 dts[] = { 0, 1, 2, 3, 0xffffffffu };
	u32 i, ev[2];
	int n;

	for (i = 0; i < sizeof(dts) / sizeof(dts[0]); i++) {
		u32 want = dts[i] == 2 ? 17424 : 17472;	/* vendor a1 values */

		for (n = 1; n <= 3; n++) {
			/* bin switch hold (vic_core_ops_ioctl 0x1000007 { n }) then n VIC frame starts */
			data_type = dts[i]; ev[0] = n; ev[1] = 0x1000009; nwr = 0; t32_flip_vic_rel = 0x1234;
			BINSW_EVENT(0, 0x1000007, ev);
			data_type = 0x55;	/* a later attribute change must not matter: picked at the hold */
			t33_vic_hold_tick(0);	/* no frame start bit */
			CHECK(nwr == 0, "tick without bit 4 wrote");
			for (int k = 1; k < n; k++)
				t33_vic_hold_tick(0x10);
			CHECK(nwr == 0, "dt %u n %d: released early", dts[i], n);
			t33_vic_hold_tick(0x10);
			expect_rel("tick", dts[i], want);
			nwr = 0;
			t33_vic_hold_tick(0x10);
			CHECK(nwr == 0, "second release");
			/* stop with the hold armed */
			data_type = dts[i]; nwr = 0;
			BINSW_EVENT(0, 0x1000007, ev);
			t33_hw_flip_stop();
			expect_rel("stop", dts[i], want);
			nwr = 0;
			t33_hw_flip_stop();
			CHECK(nwr == 0, "stop without a hold wrote");
		}
	}
	ev[0] = 0;	/* max(ev[0], 1) */
	data_type = 2; nwr = 0;
	BINSW_EVENT(0, 0x1000007, ev);
	t33_vic_hold_tick(0x10);
	expect_rel("ev0", 2, 17424);
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return fails != 0;
}
