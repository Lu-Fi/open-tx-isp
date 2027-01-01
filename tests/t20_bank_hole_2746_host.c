/* openimp #2746 (T10/T20): host model of the DMA bank ring with a buffer the application keeps.
 * The real text of isp_configure_base_addr, isp_enable_channel and isp_core_update_addr (FN_FILE, cut by
 * check_t20_bank_hole_2746.sh) runs against a writer as seen on the camera: it stands on the bank it has completed
 * until the next write starts.  All buffers but the held one come back at once: capture must not stop. */
#include <stdio.h>
#include <string.h>

#define TX_ISP_STATE_RUN 2
#define ISP_MAX_OUTPUT_VIDEOS 3
#define ISP_DMA_WRITE_MAXBASE_NUM 5
enum { V4L2_PIX_FMT_NV12 = 1, V4L2_PIX_FMT_NV21 };
struct v4l2_format { struct { struct { unsigned pixelformat; } pix; } fmt; };
struct frame_channel_attribute { struct v4l2_format output; };
struct frame_channel_buffer { unsigned int addr; };
struct list_head { struct frame_channel_buffer *q[8]; int n; };
typedef struct frame_chan_vdev { int index; struct frame_channel_attribute attr;
	int (*interrupt_service_routine)(struct frame_chan_vdev *, unsigned int, void *); } frame_chan_vdev_t;
struct tx_isp_frame_channel { frame_chan_vdev_t video; struct list_head fifo; unsigned char state, usingbanks, dma_state,
	reset_dma_flag, last_done, bank_flag[5], vflip_flag[5]; unsigned int banks_addr[5], dma_cancels; };
struct tx_isp_core_device { struct tx_isp_frame_channel chans[ISP_MAX_OUTPUT_VIDEOS]; int vflip_state; };

static unsigned int regs[0x1000], bank_reg[5];
#define APICAL_READ_32(a) (regs[(a) / 4])
#define APICAL_WRITE_32(a, v) (regs[(a) / 4] = (v))
static struct frame_channel_buffer buf[5];
static int cancel, done_buf;

static struct frame_channel_buffer *pop_buffer_fifo(struct list_head *l)
{
	struct frame_channel_buffer *b = l->n ? l->q[0] : NULL;

	if (b)
		memmove(l->q, l->q + 1, (size_t)--l->n * sizeof(l->q[0]));
	return b;
}
static int isp_set_buffer_address_vflip_enable(struct tx_isp_frame_channel *c, struct frame_channel_buffer *b, unsigned char i)
{ (void)c; bank_reg[i] = b->addr; return 0; }
#define isp_set_buffer_address_vflip_disable isp_set_buffer_address_vflip_enable
static int isp_enable_dma_transfer(struct tx_isp_frame_channel *c, int on) { (void)c; cancel = !on; return 0; }
static int isr(frame_chan_vdev_t *v, unsigned int addr, void *h) { (void)v; (void)h; done_buf = (int)(addr - 100); return 0; }
#include FN_FILE

static int run(int banks)
{
	static struct tx_isp_core_device core;
	struct tx_isp_frame_channel *c = &core.chans[1];
	int i, f, cur = 0, first = 1, held = -1, pictures = 0;

	memset(&core, 0, sizeof(core));
	memset(regs, 0, sizeof(regs));
	c->video.index = 1;
	c->video.attr.output.fmt.pix.pixelformat = V4L2_PIX_FMT_NV12;
	c->video.interrupt_service_routine = isr;
	c->state = TX_ISP_STATE_RUN;
	c->usingbanks = (unsigned char)banks;
	cancel = 1;
	for (i = 0; i < banks; i++) {
		buf[i].addr = 100u + (unsigned int)i;
		c->fifo.q[c->fifo.n++] = &buf[i];
	}
	for (f = 0; f < 120; f++) {
		done_buf = -1;
		isp_configure_base_addr(&core);			/* frame start */
		if (!cancel) {
			cur = first ? 0 : (cur + 1) % banks;
			first = 0;
			regs[0xc24 / 4] = regs[0xca4 / 4] = (unsigned int)cur << 8;
			isp_core_update_addr(c);		/* frame writer done */
			if (done_buf < 0 || (unsigned int)done_buf + 100u != bank_reg[cur] || done_buf == held) {
				printf("FAIL: %d banks, frame %d: written to a buffer the driver does not own\n", banks, f);
				return 1;
			}
			pictures++;
		}
		isp_configure_base_addr(&core);			/* frame end */
		if (c->dma_state != 1)
			isp_enable_channel(c);
		if (f % 50 == 49 && held >= 0) {		/* the application lets go */
			c->fifo.q[c->fifo.n++] = &buf[held];
			held = -1;
		}
		if (done_buf >= 0) {
			if (f % 50 == 10)
				held = done_buf;
			else
				c->fifo.q[c->fifo.n++] = &buf[done_buf];
		}
	}
	printf("%d banks: %d pictures of 120 frames, %u writes cancelled\n", banks, pictures, c->dma_cancels);
	if (pictures < 118) {
		printf("FAIL: %d banks: capture stops over a held buffer\n", banks);
		return 1;
	}
	return 0;
}

int main(void)
{
	return run(3) | run(4) | run(5);
}
