/* Host run of the T40 core ISR (openimp #2121): the real ispcore_interrupt_service_routine and its helpers, cut out of
 * the driver source, against a register model with the MSCA done FIFOs (one read takes one entry, bit 0 of the state
 * word = empty; measured on a T40XP).  Low memory because the driver keeps pointers in 32-bit words. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/time.h>

typedef uint32_t u32;
typedef uint8_t u8;
#define __iomem
#define __maybe_unused __attribute__((unused))
#define KERN_INFO ""
#define KERN_ERR ""
#define printk(...) ((void)0)
#define pr_err_ratelimited(...) ((void)0)
#define isp_printf(...) ((void)0)
#define module_param_array(...) extern int unused_param
#define MODULE_PARM_DESC(...) extern int unused_param
#define T40C2
#define ENODATA 61
#define IRQ_NONE 0

static uint8_t *low;			/* window, device, state, table, IRQ handlers */
#define WIN_BYTES 0x50000
static uint32_t entry[2][3][64][2];	/* done FIFO of group, channel: Y, UV */
static int head_[2][3], tail_[2][3], reads[2][3], stuck;
static uint32_t ev_y[64], ev_uv[64], ev_ch[64], ev_pad[64];
static int nev, irqstatus, irqstatus_sec, cbs[84];

static uint32_t rd(uintptr_t a)
{
	uint32_t o = (uint32_t)(a - (uintptr_t)low);
	int g, c;

	for (g = 0; g < 2; g++)
		for (c = 0; c < 3; c++)
			if (o == 0x1617cU + g * 0x1000U + c * 0x100U)
				return stuck ? 0 : head_[g][c] == tail_[g][c];
	return *(uint32_t *)a;
}
#define readl(a) rd((uintptr_t)(a))
#define writel(v, a) (*(uint32_t *)(uintptr_t)(a) = (v))
static uint32_t system_reg_read(uint32_t r) { return rd((uintptr_t)low + r); }

static uint32_t Tzn_Msca_addr_fifo_read(uint32_t g, uint32_t c, uintptr_t y, uintptr_t uv)
{
	reads[g][c]++;
	if (head_[g][c] != tail_[g][c]) {
		*(uint32_t *)y = entry[g][c][head_[g][c]][0];
		*(uint32_t *)uv = entry[g][c][head_[g][c]++][1];
	}
	return 0;
}

static int32_t regtrace_core_isr_frame_done(uintptr_t pad, uint32_t g, uint32_t c, uint32_t y, uint32_t uv, void *desc)
{
	if (y && nev < 64) {
		ev_y[nev] = y; ev_uv[nev] = uv; ev_ch[nev] = 3 * g + c; ev_pad[nev++] = (uint32_t)pad;
	}
	return 0;
}

static int32_t ispcore_irqstatus_func(uintptr_t st) { irqstatus++; return 0; }
static int32_t ispcore_irqstatusSec_func(uintptr_t st) { irqstatus_sec++; return 0; }
static void update_isp_osd(void) { }
static void tisp_push_frame_count(unsigned int s) { }
static void private_do_gettimeofday(struct timeval *t) { }
static int private_schedule_work(int32_t w) { return 0; }
static void tx_ls_isr(u32 *s, int n) { }
static int regtrace_fr_mark(uint32_t a, uint32_t b) { return 0; }
static bool regtrace_is_kernel_ptr(const void *p) { return true; }
static uint32_t regtrace_get_u32(uintptr_t a, uint32_t o) { return *(uint32_t *)(a + o); }
static void regtrace_isr_diag_sample(uintptr_t w, uint32_t i, uint32_t t, uint32_t y, uint32_t uv) { }
#define regtrace_isr_diag_dump(...) ((void)0)

static uint32_t regtrace_isr_diag_isr, regtrace_isr_diag_n, regtrace_isr_tail_poll_count, regtrace_isr_spin_bail_count;
static uint32_t regtrace_core_leg_a_iter_count, regtrace_core_leg_b_iter_count, tmp_addr = 0x111, tmp_addr_uv = 0x222;
static bool regtrace_isr_tail_poll, regtrace_isr_oem_state_load, regtrace_enable_isp_3a_diag, regtrace_fr_big;
static bool regtrace_t40_isr_ch1_direct = true;
static uint32_t regtrace_isr_oem_state744, regtrace_isr_oem_state764, regtrace_isr_oem_state_load_count, regtrace_isr_oem_state_load_bad;
static uint32_t regtrace_3a_isr_count, regtrace_t40_isr_ch1_irq, regtrace_t40_isr_ch1_pop;
static uint8_t frame_use_num[6], frame_use_num_tmp[6];
static uint32_t frame_vb_measure, isp_err, isp_overflow, isp_breakfrm, isp_ch0_frm_done_storage[2], pre_frame_dequeue;
static int32_t isp_ch0_pre_dequeue_time;
static uint32_t adr_static_tmp_storage[2], defog_static_tmp_storage[2], lce_static_tmp_storage[2], ae_static_tmp_storage[2];
static uint32_t ae_hist_tmp_storage[2], awb_static_tmp_storage[2];
static struct timeval t40_tv_frame_start[2][1], t40_tv_frame_start_next[2][1], t40_tv_frame_end[2][1];
static uint32_t irq_func_cb[84];
static uint32_t regtrace_irq_func_cb_slot_count[84], regtrace_irq_func_cb_last_slot, regtrace_irq_func_cb_last_slot_valid;
static uint32_t regtrace_irq_func_cb_frame_slots[3], regtrace_irq_func_cb_last_actual_index, regtrace_irq_func_cb_bank2_dispatch_count;
static uint32_t regtrace_irq_func_cb_dispatch_count, regtrace_irq_func_cb_frame_calls, regtrace_irq_func_cb_last_bank;
static uint32_t regtrace_irq_func_cb_frame_count, regtrace_irq_func_cb_frame_primary_mask, regtrace_irq_func_cb_frame_secondary_mask;
static uint32_t regtrace_irq_func_cb_tested_count, regtrace_irq_func_cb_null_count, regtrace_irq_func_cb_bank2_tested_count;
static uint32_t regtrace_irq_func_cb_bank2_null_count, regtrace_irq_func_cb_last_frame_calls, regtrace_irq_func_cb_last_frame_primary_mask;
static uint32_t regtrace_irq_func_cb_last_frame_secondary_mask, regtrace_irq_func_cb_last_frame_slots0, regtrace_irq_func_cb_last_frame_slots1;
static uint32_t regtrace_irq_func_cb_last_frame_slots2, regtrace_irq_func_cb_log_count = 8, regtrace_irq_func_cb_oob_count;
static uint32_t regtrace_irq_func_cb_stride_mismatch_count;

/* #2120: the enable bits of the outputs are changed under the MSCA state lock */
static int lock_depth, lock_bad;
static int t40_msca_lock(unsigned int sensor) { return (int)sensor; }
#define spin_lock(l) ((void)(l), lock_bad |= lock_depth++)
#define spin_unlock(l) ((void)(l), lock_bad |= --lock_depth)

/* the driver calls irq_func_cb[slot] as a pointer; here a slot number stands for it */
#define T40_HOST_CALL(slot) (cbs[slot]++, 1)
#include "isr.inc"
#ifndef T40_MSCA_DONE_MAX	/* a driver before #2464 */
static unsigned int t40_msca_done_merged[3];
#endif

static struct t40_isr_chan *tbl_;
static uintptr_t dev_;
static int bad;

static void reset(void)
{
	int i;

	memset(low, 0, 0x60000);
	memset(head_, 0, sizeof(head_)); memset(tail_, 0, sizeof(tail_)); memset(reads, 0, sizeof(reads));
	memset(cbs, 0, sizeof(cbs));
	nev = irqstatus = irqstatus_sec = stuck = 0;
	dev_ = (uintptr_t)low + WIN_BYTES;
	*(uint32_t *)(dev_ + 232) = (uint32_t)(uintptr_t)low;
	*(uint32_t *)(dev_ + 268) = (uint32_t)dev_ + 0x1000;
	*(uint32_t *)(dev_ + 0x1000 + 628) = (uint32_t)dev_ + 0x2000;
	tbl_ = (struct t40_isr_chan *)(dev_ + 0x2000);
	for (i = 0; i < 6; i++) {
		tbl_[i].fifo = tbl_[i].partner = i;
		tbl_[i].own_frame = 1;
		tbl_[i].pad = 0x100 + i;
	}
	for (i = 0; i < 84; i++)
		irq_func_cb[i] = 1;
}

static void push(int g, int c, int n)
{
	static uint32_t next = 0x1000;

	while (n--) {
		entry[g][c][tail_[g][c]][0] = next;
		entry[g][c][tail_[g][c]++][1] = next + 8;
		next += 0x1000;
	}
}

static int64_t answer;
static void irq(uint32_t s0, uint32_t s1)
{
	*(uint32_t *)(low + 0x40028) = s0;
	*(uint32_t *)(low + 0x40038) = s1;
	answer = ispcore_interrupt_service_routine(dev_);
}

static void check(int ok, const char *what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		bad = 1;
	}
}

#include "t40_core_isr_cases.h"

int main(void)
{
	low = mmap((void *)0x20000000, 0x60000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (low == MAP_FAILED || (uintptr_t)low != 0x20000000) {
		printf("no low memory\n");
		return 2;
	}
	cases();
	check(!lock_depth && !lock_bad, "MSCA state lock not balanced in the interrupt");
	return bad;
}
