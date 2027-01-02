/* Origin: the ISP core of the Ingenic SDK (tx-isp-core.c, tx-isp-core-tuning.c), cut into themes, changed for this driver. */
/* ISP core of the SDK of the T10 / T20: interrupt routine, interrupt thread, firmware thread, frame done */
#include "int.h"

void isp_frame_done_wakeup(void);
static irqreturn_t isp_irq_thread_handle_body(int this_irq, void *dev);

#define APICAL_LS_WORK_IRQ_THREAD	16
static bool t20_park_fw_after_first_pass = true;
module_param(t20_park_fw_after_first_pass, bool, 0444);
MODULE_PARM_DESC(t20_park_fw_after_first_pass,
	"park the recovered T20 firmware thread after its proven-good first pass (only with t20_simple_ae=1 and t20_simple_awb=1)");

/*
 * True when the firmware thread parks after its first pass, i.e. the
 * firmware events (AE statistics 1, frame end 11, ...) never reach the
 * OEM FSMs.  Only allowed while the compact AE and AWB own the sensor and
 * the white balance (tx_isp_t20_fw_may_park()); the vendor isp_fw_process
 * never parks.
 */
bool tx_isp_t20_fw_parked(void)
{
	return t20_park_fw_after_first_pass && tx_isp_t20_fw_may_park();
}
/*
   @@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
   interrupt handler
   @@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
 */
static system_interrupt_handler_t isr_func[APICAL_IRQ_COUNT] = {NULL};
static void* isr_param[APICAL_IRQ_COUNT] = {NULL};

static unsigned int t20_irq_trace_count;
static unsigned int t20_irq_context_guard_count;
static struct v4l2_subdev *use_to_intc_sd;

T20_CORE_FN void isp_set_interrupt_ops(struct v4l2_subdev *sd)
{
	use_to_intc_sd = sd;
}

static inline unsigned short isp_intc_state(void)
{
	return apical_isp_interrupts_interrupt_status_read();
}

void system_program_interrupt_event(uint8_t event, uint8_t id)
{
	switch (event) {
		case 0: apical_isp_interrupts_interrupt0_source_write(id); break;
		case 1: apical_isp_interrupts_interrupt1_source_write(id); break;
		case 2: apical_isp_interrupts_interrupt2_source_write(id); break;
		case 3: apical_isp_interrupts_interrupt3_source_write(id); break;
		case 4: apical_isp_interrupts_interrupt4_source_write(id); break;
		case 5: apical_isp_interrupts_interrupt5_source_write(id); break;
		case 6: apical_isp_interrupts_interrupt6_source_write(id); break;
		case 7: apical_isp_interrupts_interrupt7_source_write(id); break;
		case 8: apical_isp_interrupts_interrupt8_source_write(id); break;
		case 9: apical_isp_interrupts_interrupt9_source_write(id); break;
		case 10: apical_isp_interrupts_interrupt10_source_write(id); break;
		case 11: apical_isp_interrupts_interrupt11_source_write(id); break;
		case 12: apical_isp_interrupts_interrupt12_source_write(id); break;
		case 13: apical_isp_interrupts_interrupt13_source_write(id); break;
		case 14: apical_isp_interrupts_interrupt14_source_write(id); break;
		case 15: apical_isp_interrupts_interrupt15_source_write(id); break;
	}
}

void system_set_interrupt_handler(uint8_t source,
		system_interrupt_handler_t handler, void* param)
{
	isr_func[source] = handler;
	isr_param[source] = param;
}

void system_init_interrupt(void)
{
	int i;
	for (i = 0; i < APICAL_IRQ_COUNT; i++) {
		isr_func[i] = NULL;
		isr_param[i] = NULL;
	}

	isp_clear_irq_source();
}

void system_hw_interrupts_enable(void)
{
	struct tx_isp_notify_argument arg;

	/*
	 * The primary handler already owns the line in hard-IRQ context.  In
	 * process context the T20 interrupt device masks/unmasks the ISP top-level
	 * source without changing Linux IRQ depth.
	 */
	if (in_interrupt()) {
		if (isp_runtime_trace && t20_irq_context_guard_count < 32)
			printk(KERN_INFO "T20IRQGUARD enable skipped in interrupt context\n");
		t20_irq_context_guard_count++;
		return;
	}
	if (!use_to_intc_sd || !use_to_intc_sd->v4l2_dev)
		return;

	arg.value = TX_ISP_TOP_IRQ_ISP;
	use_to_intc_sd->v4l2_dev->notify(use_to_intc_sd, TX_ISP_NOTIFY_ENABLE_IRQ, &arg);
}

void system_hw_interrupts_disable(void)
{
	struct tx_isp_notify_argument arg;

	/* disable_irq() waits for the threaded handler; only mask ISP hardware. */
	if (in_interrupt()) {
		if (isp_runtime_trace && t20_irq_context_guard_count < 32)
			printk(KERN_INFO "T20IRQGUARD disable skipped in interrupt context\n");
		t20_irq_context_guard_count++;
		return;
	}
	if (!use_to_intc_sd || !use_to_intc_sd->v4l2_dev)
		return;
	arg.value = TX_ISP_TOP_IRQ_ISP;
	use_to_intc_sd->v4l2_dev->notify(use_to_intc_sd,
		TX_ISP_NOTIFY_DISABLE_IRQ, &arg);
}
#define ISP_CHAN_DMA_ACTIVE (1<<16)

static inline void isp_core_update_addr(struct tx_isp_frame_channel *chan)
{
	frame_chan_vdev_t *video = &chan->video;
	struct v4l2_format *output = &(video->attr.output);
	unsigned int y_hw_dma = 0;
	unsigned int uv_hw_dma = 0;
	unsigned char current_bank = 0;
	unsigned char uv_bank = 0;
	unsigned char last_bank = 0;
	unsigned char next_bank = 0;
	unsigned char bank_id = 0;
	unsigned int current_active = 0;
	unsigned int value = 0;
	unsigned int isnv = 0;

	if (!chan->usingbanks)
		return;

	switch (output->fmt.pix.pixelformat) {
		case V4L2_PIX_FMT_NV12:
		case V4L2_PIX_FMT_NV21:
			uv_hw_dma = APICAL_READ_32(0xba4 + 0x100 * video->index);
			current_active |= uv_hw_dma;
			isnv = 1;
		default:
			y_hw_dma = APICAL_READ_32(0xb24 + 0x100 * video->index);
			current_active |= y_hw_dma;
			break;
	}

	current_bank = (y_hw_dma >> 8) & 0x7;
	uv_bank = (uv_hw_dma >> 8) & 0x7;

	if (isnv && (uv_bank != current_bank)) {
		value = (0x1<<3) | (chan->usingbanks - 1);
		switch (output->fmt.pix.pixelformat) {
			case V4L2_PIX_FMT_NV12:
			case V4L2_PIX_FMT_NV21:
				APICAL_WRITE_32(0xb9c + 0x100*(video->index), value);
			default:
				APICAL_WRITE_32(0xb1c + 0x100*(video->index), value);
				break;
		}
		chan->reset_dma_flag = 1;
		return;
	}
	if (chan->reset_dma_flag) {
		value = (0x0<<3) | (chan->usingbanks - 1);
		switch (output->fmt.pix.pixelformat) {
			case V4L2_PIX_FMT_NV12:
			case V4L2_PIX_FMT_NV21:
				APICAL_WRITE_32(0xb9c + 0x100*(video->index), value);
			default:
				APICAL_WRITE_32(0xb1c + 0x100*(video->index), value);
				break;
		}
		chan->reset_dma_flag = 0;
	}

	if ((current_active & ISP_CHAN_DMA_STAT) == ISP_CHAN_DMA_ACTIVE) {
		last_bank = (y_hw_dma >> 11) & 0x7;
		bank_id = last_bank;
	} else {
		bank_id = current_bank;
	}
	if (chan->bank_flag[bank_id]) {
		chan->video.interrupt_service_routine(&chan->video, chan->banks_addr[bank_id], NULL);
		chan->bank_flag[bank_id] = 0;
		chan->last_done = bank_id + 1;
	}

	next_bank = (current_bank + 1) % chan->usingbanks;
	if (chan->bank_flag[next_bank] != 1) {
		isp_enable_channel(chan);
	}
	return;
}
/*
 * openimp #1098 B8: the ISR paths walk chan->fifo / bank_flag without
 * chan->slock (the process paths use spin_lock_irqsave): correct only on
 * the single-core T10/T20.  Refuse an SMP build instead of racing.
 */
#ifdef CONFIG_SMP
#error "driver/t20 (T10/T20) ISR relies on a uniprocessor kernel (openimp #1098 B8)"
#endif
/* openimp #1090: core ISR calls without a pending ISP source (VIC only) */
static unsigned int t20_core_isr_skipped;
module_param(t20_core_isr_skipped, uint, 0444);
MODULE_PARM_DESC(t20_core_isr_skipped,
	"top interrupts without a pending ISP source the core ISR skipped (openimp #1090)");

T20_CORE_FN int isp_core_interrupt_service_routine(struct v4l2_subdev *sd, u32 status, bool *handled)
{
	struct tx_isp_core_device *core = sd_to_tx_isp_core_device(sd);
	struct apical_isp_contrl *contrl = &core->contrl;
	struct tx_isp_frame_channel *chan;
	unsigned short isp_irq_status = 0;
	unsigned char color = apical_isp_top_rggb_start_read();
	unsigned int i = 0;
	int ret = IRQ_HANDLED;

	/*
	 * openimp #1090 (beyond vendor): status is the top-level pending set.
	 * The vendor core ISR ignores it and reads the Apical status on every
	 * top interrupt, VIC frame-done included, so it also ran while the
	 * firmware held the ISP source off in a critical section.  Only
	 * handle the Apical events when an ISP source is pending.
	 */
	if (!(status & TX_ISP_TOP_IRQ_ISP)) {
		t20_core_isr_skipped++;
		return ret;
	}
	if ((isp_irq_status = isp_intc_state()) != 0) {
		u32 ls_status = isp_irq_status;

		tx_ls_isr(&ls_status, 1);
		apical_isp_interrupts_interrupt_clear_write(0);
		apical_isp_interrupts_interrupt_clear_write(isp_irq_status);
		for (i = 0; i < APICAL_IRQ_COUNT; i++) {
			if (isp_irq_status & (1 << i)) {
				u64 ls_start = tx_ls_work_begin();

				if (isp_runtime_trace && t20_irq_trace_count < 64)
					printk(KERN_INFO "T20IRQ enter n=%u status=0x%x bit=%u handler=%p param=%p\n",
						t20_irq_trace_count, isp_irq_status, i,
						isr_func[i], isr_param[i]);
				switch (i) {
					case APICAL_IRQ_FRAME_START:
						if (isr_func[i])
							isr_func[i](isr_param[i]);
						isp_configure_base_addr(core);
						core->frame_state = 1;
						ret = IRQ_WAKE_THREAD;
						break;
					case APICAL_IRQ_FRAME_WRITER_FR:
						if (isr_func[i])
							isr_func[APICAL_IRQ_FRAME_WRITER_FR](isr_param[APICAL_IRQ_FRAME_WRITER_FR]);
						chan = &core->chans[ISP_FR_VIDEO_CHANNEL];
						isp_core_update_addr(chan);
						isp_modify_dma_direction(chan);
						break;
					case APICAL_IRQ_FRAME_WRITER_DS:
						if (isr_func[i])
							isr_func[APICAL_IRQ_FRAME_WRITER_DS](isr_param[APICAL_IRQ_FRAME_WRITER_DS]);
						chan = &core->chans[ISP_DS1_VIDEO_CHANNEL];
						isp_core_update_addr(chan);
						isp_modify_dma_direction(chan);
						break;
					case APICAL_IRQ_FRAME_WRITER_DS2:
						if (isr_func[i])
							isr_func[i](isr_param[i]);
						#if TX_ISP_EXIST_DS2_CHANNEL
						chan = &core->chans[ISP_DS2_VIDEO_CHANNEL];
						isp_core_update_addr(chan);
						isp_modify_dma_direction(chan);
						#endif
						break;
					case APICAL_IRQ_FRAME_END:
						if (core->hflip_state == apical_isp_top_bypass_mirror_read()) {
							if (core->hflip_state) {
								color ^= 1;
							} else {
								if (contrl->pattern != color) {
									color ^= 1;
								}
							}
							apical_isp_top_rggb_start_write(color);
							spin_lock(&t20_isp_top_lock);
							apical_isp_top_bypass_mirror_write(core->hflip_state ?0:1);
							spin_unlock(&t20_isp_top_lock);
						}
						/* APICAL_WRITE_32(0x18,2);  */
						core->frame_state = 0;
						isp_configure_base_addr(core);
						#if TX_ISP_EXIST_FR_CHANNEL
						chan = &core->chans[ISP_FR_VIDEO_CHANNEL];
						isp_modify_dma_direction(chan);
						if (chan->dma_state != 1) {
							isp_enable_channel(chan);
						}
						#endif

						isp_frame_done_wakeup();

						if (1 == core->isp_daynight_switch) {
							core->isp_daynight_switch = 0;
							schedule_work(&core->daynight_work);
						}
						/* fall through */
					case APICAL_IRQ_AE_STATS:
					case APICAL_IRQ_AWB_STATS:
					case APICAL_IRQ_AF_STATS:
					case APICAL_IRQ_FPGA_FRAME_START:
					case APICAL_IRQ_FPGA_FRAME_END:
					case APICAL_IRQ_FPGA_WDR_BUF:
						if (isr_func[i])
							isr_func[i](isr_param[i]);
						break;
					case APICAL_IRQ_DS1_OUTPUT_END:
						chan = &core->chans[ISP_DS1_VIDEO_CHANNEL];
						isp_modify_dma_direction(chan);
						if (chan->dma_state != 1) {
							isp_enable_channel(chan);
						}
						break;
					#if TX_ISP_EXIST_DS2_CHANNEL
					case APICAL_IRQ_DS2_OUTPUT_END:
						chan = &core->chans[ISP_DS2_VIDEO_CHANNEL];
						isp_modify_dma_direction(chan);
						if (chan->dma_state != 1) {
							isp_enable_channel(chan);
						}
						break;
					#endif
					default:
						break;
				}
				if (isp_runtime_trace && t20_irq_trace_count < 64)
					printk(KERN_INFO "T20IRQ exit n=%u bit=%u\n",
						t20_irq_trace_count, i);
				t20_irq_trace_count++;
				tx_ls_work_end(i, ls_start);
			}
		}
	}
	return ret;
}

irqreturn_t isp_irq_thread_handle(int this_irq, void *dev)
{
	u64 ls_start = tx_ls_work_begin();
	irqreturn_t ret = isp_irq_thread_handle_body(this_irq, dev);

	tx_ls_work_end(APICAL_LS_WORK_IRQ_THREAD, ls_start);
	return ret;
}

static irqreturn_t isp_irq_thread_handle_body(int this_irq, void *dev)
{
	tx_isp_device_t *ispdev = (tx_isp_device_t *)dev;
	struct tx_isp_media_pipeline *p = &ispdev->pipeline;
	struct v4l2_subdev *sd = p->subdevs[TX_ISP_CORE_GRP_IDX];

	isp_core_send_sensor_regs(v4l2_get_subdevdata(sd));
	return IRQ_HANDLED;
}

/* the queued time and gains go to the sensor */
T20_CORE_FN void isp_core_send_sensor_regs(struct tx_isp_core_device *core)
{
	static unsigned int t20_i2c_thread_trace_count;
	struct isp_private_ioctl ioctl;
	struct tx_isp_notify_argument arg;
	int i = 0;

	if (core) {
		if (isp_runtime_trace && t20_i2c_thread_trace_count < 24 &&
		    (core->i2c_msgs[0].flag || core->i2c_msgs[1].flag ||
		     core->i2c_msgs[2].flag))
			printk(KERN_INFO
			       "T20I2C thread n=%u core=%p flags=%u/%u/%u values=%u/%u/%u\n",
			       t20_i2c_thread_trace_count, core,
			       core->i2c_msgs[0].flag, core->i2c_msgs[1].flag,
			       core->i2c_msgs[2].flag, core->i2c_msgs[0].value,
			       core->i2c_msgs[1].value, core->i2c_msgs[2].value);
		ioctl.dir = TX_ISP_PRIVATE_IOCTL_SET;
		for (i = 0; i < TX_ISP_I2C_SET_BUTTON; i++) {
			if (core->i2c_msgs[i].flag == 0)
				continue;
			core->i2c_msgs[i].flag = 0;
			switch (i) {
				case TX_ISP_I2C_SET_AGAIN:
					ioctl.cmd = TX_ISP_PRIVATE_IOCTL_SENSOR_AGAIN;
					break;
				case TX_ISP_I2C_SET_DGAIN:
					ioctl.cmd = TX_ISP_PRIVATE_IOCTL_SENSOR_DGAIN;
					break;
				case TX_ISP_I2C_SET_INTEGRATION:
					ioctl.cmd = TX_ISP_PRIVATE_IOCTL_SENSOR_INT_TIME;
					break;
				default:
					break;
			}
			ioctl.value = core->i2c_msgs[i].value;
			arg.value = (int)&ioctl;
			tx_isp_sd_notify(&core->sd, TX_ISP_NOTIFY_PRIVATE_IOCTL, &arg);
			if (isp_runtime_trace && t20_i2c_thread_trace_count < 24)
				printk(KERN_INFO
				       "T20I2C apply n=%u slot=%d cmd=%u value=%d ret=%d\n",
				       t20_i2c_thread_trace_count, i, ioctl.cmd,
				       ioctl.value, arg.ret);
			t20_i2c_thread_trace_count++;
		}
	}
}

#if !ISP_HAS_CONNECTION_DEBUG
#endif

T20_CORE_FN int isp_fw_process(void *data)
{
	while (!kthread_should_stop()) {
		apical_process();
		/* openimp #1749: stock tx-isp-t20.ko 0xe6d4/0xe6dc (t10 0xe2a4/0xe2ac)
		 * polls the API mailbox (0x2048) after apical_process in every loop */
		apical_cmd_process();	/* algo/irq.c, declared by the SDK */
		/* openimp #1092: compact AWB calculation, as the vendor AWB in
		 * the firmware thread (statistics were read in the IRQ) */
		tx_isp_t20_simple_awb_thread();
		/*
		 * Until every late T20 FSM path is recovered, preserve the stable
		 * bring-up state of the simple AE/AWB modes.  Park
		 * explicitly instead of burning the CPU; kthread_stop() wakes us.
		 * Not with the OEM AE (t20_simple_ae=0) or the OEM AWB
		 * (t20_simple_awb=0): they are driven by firmware events (AE
		 * statistics 1 -> exposure event 8, frame end 11, AWB statistics 4)
		 * queued from the IRQ and consumed here, so the thread keeps running
		 * as in the vendor SDK (openimp #609).
		 */
		if (tx_isp_t20_fw_parked()) {
			do {
				set_current_state(TASK_INTERRUPTIBLE);
				if (kthread_should_stop())
					break;
				schedule();
			} while (!kthread_should_stop());
			__set_current_state(TASK_RUNNING);
			break;
		}
#if ISP_HAS_STREAM_CONNECTION
		apical_connection_process();
#endif
	}
#if ISP_HAS_STREAM_CONNECTION
	apical_connection_destroy();
#endif
	return 0;
}

struct isp_frame_done_info {
	unsigned int timeout;
	uint64_t cnt;
	int reserved;
};
static uint64_t frame_done_cnt;

T20_CORE_FN void isp_frame_done_reset(void)
{
	frame_done_cnt = 0;
}
DECLARE_WAIT_QUEUE_HEAD(frame_done_wq);
static atomic_t frame_done_cond = ATOMIC_INIT(0);

int isp_frame_done_wait(int timeout, uint64_t *cnt)
{
	int ret = -1;
	atomic_set(&frame_done_cond, 0);
	ret = wait_event_interruptible_timeout(frame_done_wq, (1 == atomic_read(&frame_done_cond)), timeout);
	*cnt = frame_done_cnt;
	if (-ERESTARTSYS == ret)
		return ret;
	if (!ret)
		return -ETIMEDOUT;
	return 0;
}

void isp_frame_done_wakeup(void)
{
	frame_done_cnt++;
	atomic_set(&frame_done_cond, 1);
	wake_up(&frame_done_wq);
}

T20_CORE_FN int apical_isp_wait_frame_done(struct tx_isp_core_device *core, struct v4l2_control *control)
{
	int ret = ISP_SUCCESS;
	int timeout = 0;
	uint64_t cnt = 0;
	struct isp_frame_done_info info;

	if (copy_from_user(&info, (const void __user*)control->value, sizeof(info)))
		return -EFAULT;
	timeout = info.timeout;
	if (timeout < 0)
		return -EINVAL;

	/* IMPISPWaitFrameAttr.timeout is in ms (T20 3.12.0 / T21 headers);
	 * the wait takes jiffies (HZ=100: 1000 would have been 10 s) */
	ret = isp_frame_done_wait((int)min_t(unsigned long,
					     msecs_to_jiffies(timeout),
					     INT_MAX), &cnt);
	info.cnt = cnt;

	if (copy_to_user((void __user*)control->value, &info, sizeof(info)))
		return -EFAULT;
	return ret;

}
