/* Host model for check_t41_msca_done_2462.sh (openimp #2462): the real T41 ISR done block on a model of the MSCA done FIFOs. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

#define BIT(n) (1U << (n))
#define READ_ONCE(x) (x)
#define module_param_array(a, b, c, d) struct dummy_##a
#define MODULE_PARM_DESC(a, b) struct dummy2_##a
#define TX_ISP_FRAME_EVENT_BUFFER_DONE 0x03000006
#define DEPTH 5

static struct { uint32_t y[DEPTH], uv[DEPTH]; unsigned int ny, nuv; } fifo[3];
static int stuck[3];			/* state bit never says empty, reads return 0 */
static unsigned int done_reads[3];	/* Y reads */
static struct { int ch; uint32_t y, uv, seq; } ev[64];
static unsigned int nev, tuning_events, works, refills, dn_calls;
static uint32_t isp_ch0_frm_done;
static uint32_t direct_mode;
static int system_wq, main_fd_work;
static unsigned int completion_trace_count, trace_count;	/* ISR statics */
static char core_mem[0x400], chans_mem[0x400], tuning_mem[0x200], pad[3][16], sd_mem[0x200];

static int t41_kernel_data_ptr(const void *p) { return p != NULL; }
static void t41_heapwatch_mark(const char *s) { }
static void t41_note(const char *f, ...) { }
static void t41_apply_pending_day_night(char *core) { dn_calls++; }
struct t41_sync_core;
static void t41_isr_bayer_change(struct t41_sync_core *core) { (void)core; }	/* #2670, has its own check */
static void tisp_ae_get_fps(int ch, uintptr_t out) { *(uint32_t *)out = 0x000a00fa; }
static int queue_work(int wq, int *w) { works++; return 1; }
static void tisp_msca_addr_fifo_write(uint32_t ch, uint32_t y, uint32_t uv) { refills++; }
static int64_t tuning_cb(uintptr_t t, uint32_t e, uintptr_t arg) { if (e == 0x04000002U) tuning_events++; return 0; }

static uint32_t pop(uint32_t *v, unsigned int *n)
{
	uint32_t r = *n ? v[0] : 0;

	if (*n) {
		memmove(v, v + 1, (DEPTH - 1) * 4);
		(*n)--;
	}
	return r;
}

static uint32_t system_reg_read(uint32_t reg)
{
	uint32_t ch = ((reg >> 8) & 3) - 1;	/* 0xf0100, 0xf0200, 0xf0300 */

	if ((reg & 0xffc00U) != 0xf0000U || ch > 2)
		return 1;
	switch (reg & 0xff) {
	case 0x74: done_reads[ch]++; return pop(fifo[ch].y, &fifo[ch].ny);
	case 0x8c: return pop(fifo[ch].uv, &fifo[ch].nuv);
	case 0x7c:
		return stuck[ch] ? 0 : (fifo[ch].ny << 8) | (fifo[ch].ny == DEPTH) << 4 | !fifo[ch].ny;
	}
	return 0;	/* address FIFO word: "not empty" */
}

static int tx_isp_send_event_to_remote(void *remote, uint32_t code, void *data)
{
	uint32_t *d = data;

	if (nev < 64 && code == TX_ISP_FRAME_EVENT_BUFFER_DONE) {
		ev[nev].ch = ((char *)remote - pad[0]) / 16;
		ev[nev].y = d[2];
		ev[nev].uv = d[3];
		ev[nev].seq = d[7];
		nev++;
	}
	return 0;
}

#include "t41_msca_done_cut.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static uint32_t next_addr = 0x3a00000;
static void frame_done(int ch, uint32_t *y)
{
	*y = next_addr += 0x40000;
	if (fifo[ch].ny == DEPTH || fifo[ch].nuv == DEPTH)
		return;		/* full: the entry is lost */
	fifo[ch].y[fifo[ch].ny++] = *y | 5;	/* low bits are flags, masked by the driver */
	fifo[ch].uv[fifo[ch].nuv++] = (*y + 0x20000) | 3;
}

static void reset(void)
{
	memset(fifo, 0, sizeof(fifo));
	memset(stuck, 0, sizeof(stuck));
	memset(done_reads, 0, sizeof(done_reads));
	nev = tuning_events = works = refills = dn_calls = 0;
}

/* n[ch] frames per channel finished in one interrupt; every buffer comes back once, in order, numbered up to the counter */
static void irq_case(const int n[3])
{
	uint32_t y[3][DEPTH], c0 = isp_ch0_frm_done, end = c0 + n[0], status = 0;
	unsigned int e = 0;
	int ch, i;

	reset();
	for (ch = 0; ch < 3; ch++)
		for (i = 0; i < n[ch]; i++) {
			frame_done(ch, &y[ch][i]);
			status |= BIT(ch);
		}
	isr_done(sd_mem, status);
	CHECK(isp_ch0_frm_done == end, "%d/%d/%d: frame counter +%u", n[0], n[1], n[2], isp_ch0_frm_done - c0);
	CHECK(nev == (unsigned int)(n[0] + n[1] + n[2]), "%d/%d/%d: %u events", n[0], n[1], n[2], nev);
	for (ch = 0; ch < 3; ch++) {
		CHECK(!fifo[ch].ny && !fifo[ch].nuv, "%d/%d/%d: channel %d keeps %u/%u entries", n[0], n[1], n[2], ch, fifo[ch].ny, fifo[ch].nuv);
		for (i = 0; i < n[ch] && e < nev; i++, e++)
			CHECK(ev[e].ch == ch && ev[e].y == y[ch][i] && ev[e].uv == y[ch][i] + 0x20000 &&
			      ev[e].seq == end - (n[ch] - 1 - i), "%d/%d/%d: event %u ch %d y %#x uv %#x seq %u",
			      n[0], n[1], n[2], e, ev[e].ch, ev[e].y, ev[e].uv, ev[e].seq);
	}
	CHECK(tuning_events == !!n[0] && works == !!n[0], "%d/%d/%d: tuning events %u works %u", n[0], n[1], n[2], tuning_events, works);
}

int main(void)
{
	int a, b, c, ch, i;
	uint32_t y, c0;

	*(char **)(sd_mem + 0x10c) = core_mem;
	*(char **)(core_mem + 0x1ac) = chans_mem;
	*(char **)(core_mem + 0x230) = tuning_mem;
	*(void **)(tuning_mem + 0x9c) = tuning_cb;
	for (ch = 0; ch < 3; ch++)
		*(void **)(chans_mem + ch * 0xe8 + 0x84) = pad[ch];

	for (a = 0; a <= DEPTH; a++)
		for (b = 0; b <= DEPTH; b++)
			for (c = 0; c <= DEPTH; c++)
				irq_case((const int[3]){ a, b, c });

	/* three frames held off, then one frame per interrupt: each interrupt returns its own frame */
	for (ch = 0; ch < 3; ch++) {
		reset();
		for (i = 0; i < 3; i++)
			frame_done(ch, &y);
		isr_done(sd_mem, BIT(ch));
		for (i = 0; i < 4; i++) {
			frame_done(ch, &y);
			isr_done(sd_mem, BIT(ch));
			CHECK(nev && ev[nev - 1].y == y, "after a stall: channel %d is %u frame(s) late", ch, fifo[ch].ny);
		}
	}
	/* status bit without an entry (the previous interrupt took it already): no event, no read, frame work still runs */
	for (ch = 0; ch < 3; ch++) {
		reset();
		c0 = isp_ch0_frm_done;
		isr_done(sd_mem, BIT(ch));
		CHECK(!nev && !done_reads[ch] && isp_ch0_frm_done == c0, "empty FIFO: channel %d sends %u events, %u reads", ch, nev, done_reads[ch]);
		CHECK(works == (ch == 0) && tuning_events == (ch == 0), "empty FIFO: channel %d works %u", ch, works);
	}
	/* empty bit never set: the loop ends after eight entries */
	for (ch = 0; ch < 3; ch++) {
		reset();
		stuck[ch] = 1;
		isr_done(sd_mem, BIT(ch));
		CHECK(done_reads[ch] == 8, "no empty bit: channel %d reads %u entries", ch, done_reads[ch]);
	}
	/* IVDC direct mode: channel 0 refills its address, the done FIFO is not read */
	reset();
	direct_mode = 1;
	c0 = isp_ch0_frm_done;
	frame_done(0, &y);
	isr_done(sd_mem, BIT(0));
	CHECK(!done_reads[0] && !nev && refills == 1 && works == 1 && isp_ch0_frm_done == c0 + 1, "direct mode: reads %u events %u refills %u", done_reads[0], nev, refills);
#ifdef T41_MSCA_DONE_STATE
	/* 6^3 grid: 60 * 6 entries beyond the first per channel (0+0+1+2+3+4 per 36 cases), +2 stall, +7 without empty bit */
	for (ch = 0; ch < 3; ch++)
		CHECK(t41_msca_done_merged[ch] == 10 * 36 + 2 + 7, "merged counter channel %d = %u", ch, t41_msca_done_merged[ch]);
#endif
	if (fails)
		printf("%d checks failed\n", fails);
	else
		printf("t41_msca_done_2462_host: all cases pass\n");
	return !!fails;
}
