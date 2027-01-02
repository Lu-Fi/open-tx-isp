/* Apical firmware of the T10 / T20 ISP, read from the stock tx-isp-t20.ko (3.10.14); see int.h. */
/* Apical firmware of the T10 / T20: interrupt dispatch, event queue, firmware thread, general and flash state machines */
#include "int.h"

int32_t system_set_interrupt_handler(int32_t arg1, int32_t arg2, int32_t arg3);
int32_t system_init_interrupt(void);
int32_t* init_semaphore(uintptr_t a0);
int32_t wait_semaphore(uintptr_t a0, uint32_t a1);
int32_t destroy_semaphore(uintptr_t a0);
int32_t apical_fw_process(int32_t *arg1);
int32_t apical_interrupt_frame_end(int32_t *arg1);
uint32_t apical_event_queue_push(int32_t *arg1, char arg2);
int32_t apical_isp_process_events(void *arg1, int32_t arg2);
int32_t flash_fsm_process_event(int32_t *fsm, int32_t event);
int32_t general_fsm_process_event(int32_t *arg1, int32_t arg2);
int32_t flash_initialize(struct t20_fsm_flash *flash);
int32_t flash_processing(struct t20_fsm_flash *flash);

/*
 * The firmware thread may park after its first pass only while the compact
 * AE and AWB own the sensor and the white balance: the OEM AE and AWB graphs
 * run from the firmware events the thread consumes (openimp #609).
 */
bool tx_isp_t20_fw_may_park(void)
{
	return tx_isp_t20_compact_ae_enabled() && tx_isp_t20_simple_awb_enabled();
}
static uintptr_t __key_0;
static int32_t flock;

static inline void flash_clear_bits(uint32_t addr, uint32_t mask)
{
    APICAL_WRITE_32(addr, APICAL_READ_32(addr) & mask);
}
unsigned char __fw[12240];

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015800 origin=fragment_seed original=apical_process */
int32_t apical_process(void)
{
	return apical_fw_process((int32_t *)&__fw);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015cc0 origin=model_output original=apical_interrupt_frame_start */
int32_t apical_interrupt_frame_start(int32_t *fsm_ptr)
{
	struct t20_fsm_hdr *fsm = (struct t20_fsm_hdr *)fsm_ptr;
	void *saved;

	fsm->state += 1;
	saved = fsm->isp;
	fsm->isp = 0;
	apical_isp_process_interrupt((int32_t *)((uint8_t *)fsm + 0x18), 7);
	fsm->pending_irq += 1;
	fsm->isp = saved;
	fsm->state -= 1;
	return fsm->state;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000015fb4 origin=model_output original=apical_program_interrupt_event.part.0 */
int32_t apical_program_interrupt_event_part_0(int32_t event, int32_t priority)
{
	uint32_t reg_offset;
	uint32_t reg_mask;
	uint32_t field;

	if ((uint32_t)event >= 16)
		return 0;

	/*
	 * Keep the OEM's explicit 16-way event map.  The arithmetic
	 * (0x80 + event / 2 * 4) form is equivalent, but previously collapsed
	 * this 145-instruction dispatcher to 63 instructions and made a missing
	 * event route indistinguishable from an optimization in the audit.
	 */
	switch (event) {
	case 0:
		reg_offset = 0x80; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 1:
		reg_offset = 0x80; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 2:
		reg_offset = 0x84; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 3:
		reg_offset = 0x84; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 4:
		reg_offset = 0x88; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 5:
		reg_offset = 0x88; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 6:
		reg_offset = 0x8c; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 7:
		reg_offset = 0x8c; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 8:
		reg_offset = 0x90; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 9:
		reg_offset = 0x90; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 10:
		reg_offset = 0x94; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 11:
		reg_offset = 0x94; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 12:
		reg_offset = 0x98; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 13:
		reg_offset = 0x98; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	case 14:
		reg_offset = 0x9c; reg_mask = 0xffffffc0; field = priority & 0x3f; break;
	case 15:
		reg_offset = 0x9c; reg_mask = 0xffc0ffff; field = (priority & 0x3f) << 16; break;
	default:
		return 0;
	}

	APICAL_WRITE_32(reg_offset, (APICAL_READ_32(reg_offset) & reg_mask) | field);
	return 0;
}

/* Non-OEM helper: the firmware context is usable once apical_fw_init() ran
 * apical_isp_init(), which points general_fsm.p_fsm_mgr (context + 0x1500)
 * at the FSM manager.  apical_fw_init() memsets the context first, so this
 * also reads 0 during a re-initialisation. */
int t20_fw_context_ready(void)
{
	return *(volatile uint32_t *)&__fw[0] == 0 &&
	       *(volatile uint32_t *)&__fw[0x1500] != 0;
}

uint32_t t20_fw_context_word(unsigned int offset)
{
	if (offset > sizeof(__fw) - 4u)
		return 0xffffffffu;
	return *(volatile uint32_t *)&__fw[offset & ~3u];
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016284 origin=model_output original=apical_fw_interrupts_init */
int32_t apical_fw_interrupts_init(void *fw)
{
    int32_t *fw_words = (int32_t *)fw;

    system_init_interrupt();
    ((void **)fw_words)[1] = 0;
    apical_program_interrupt_event_part_0(7, 0x18);
    system_set_interrupt_handler(7, (int32_t)apical_interrupt_frame_start, (int32_t)fw);
    apical_program_interrupt_event_part_0(0, 0x17);
    system_set_interrupt_handler(0, (int32_t)apical_interrupt_frame_end, (int32_t)fw);
    apical_program_interrupt_event_part_0(3, 0xb);
    system_set_interrupt_handler(3, (int32_t)apical_interrupt_ae_stats, (int32_t)fw);
    apical_program_interrupt_event_part_0(4, 9);
    system_set_interrupt_handler(4, (int32_t)apical_interrupt_awb_stats, (int32_t)fw);
    apical_program_interrupt_event_part_0(5, 0xe);
    system_set_interrupt_handler(5, (int32_t)apical_interrupt_frame_buffer_fr, (int32_t)fw);
    apical_program_interrupt_event_part_0(6, 0xf);
    system_set_interrupt_handler(6, (int32_t)apical_interrupt_frame_buffer_ds, (int32_t)fw);
    apical_program_interrupt_event_part_0(0xc, 1);
    system_set_interrupt_handler(0xc, (int32_t)apical_interrupt_frame_buffer_ds2, (int32_t)fw);
    return system_set_interrupt_handler(0xa, (int32_t)apical_interrupt_fpga_frame_wdr, (int32_t)fw);
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000163c8 origin=model_output original=apical_fw_init */
int32_t apical_fw_init(int32_t *fw_words)
{
	/* Exact OEM immediates: the firmware object is 0x2fd0 bytes, the
	 * semaphore pointer and the ISP context sit at 0x0c and 0x18. */
	/* Not OEM: every core init (stream restart, day/night re-init) used to
	 * leak the previous semaphore, the memset dropped its only pointer.
	 * The fw thread is stopped here (isp_core_ops_init only re-inits in
	 * STATE_STOP), so nothing waits on it.  The semaphore object is kept
	 * and re-initialised like init_semaphore (sema_init(psem, 1)) instead
	 * of freed: a raiser that read event_sem before the memset (Apical IRQ
	 * apical_fw_raise_event, an API path through apical_isp_raise_event)
	 * still finds valid memory (#231 L5, was a use-after-free window).
	 * Local interrupts are off across the memset and the re-init, so no
	 * Apical handler sees the NULL pointer the vendor leaves there. */
	struct t20_fw_outer *fw = (struct t20_fw_outer *)fw_words;
	/* read as an integer, not a pointer: the compiler predicts
	 * "if (pointer)" as taken and then lays the branches out differently */
	uintptr_t *event_sem = (uintptr_t *)t20_member_ptr(fw, event_sem);
	uintptr_t old_sem = *event_sem;
	unsigned long flags;

	local_irq_save(flags);
	memset(fw, 0, sizeof(*fw));
	if (old_sem) {
		*event_sem = old_sem;
		sema_init((struct semaphore *)old_sem, 1);
	}
	local_irq_restore(flags);
	if (!old_sem)
		init_semaphore((uintptr_t)event_sem);
	apical_fw_interrupts_init(fw);
	fw->irq_locked = 1;
	fw->isp_index = 0;
	fw->isp[0].word_00 = 0;
	fw->isp[0].fw = fw;
	t20fw_trace("T20FW fw_init isp begin fw=%p\n", fw);
	apical_isp_init((uintptr_t)&fw->isp[0]);
	t20fw_trace("T20FW fw_init isp done\n");
	fw->isp[0].sensor.field_f1 = 0x1e;
	fw->irq_locked = 0;
	system_hw_interrupts_enable();
	fw->sw_state = 1;
	APICAL_WRITE_32(0x78, APICAL_READ_32(0x78) | 1);
	return APICAL_WRITE_32(0x78, APICAL_READ_32(0x78) & 0xfffffffe);
}

/* Not OEM (openimp #1951 B-07): apical_fw_init keeps the event semaphore
 * object for the module's life; free it at module exit (tx_isp_exit, after
 * the platform driver and its IRQ are gone and no file is open). */
void tx_isp_t20_fw_free_event_sem(void)
{
	uintptr_t *event_sem = (uintptr_t *)t20_member_ptr((struct t20_fw_outer *)__fw, event_sem);

	if (*event_sem)
		destroy_semaphore((uintptr_t)event_sem);
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000164a0 origin=model_output original=apical_fw_process */
int32_t apical_fw_process(int32_t *fw)
{
	static unsigned int ae_wake_trace_count;
	struct t20_fw_outer *outer = (struct t20_fw_outer *)fw;
	int32_t *queue = (int32_t *)(void *)outer->isp[0].event_queue;

	if (t20_trace_events && queue[0] != queue[1] &&
	    ae_wake_trace_count++ < 12)
		printk(KERN_INFO "T20AE fw_process head=%d tail=%d size=%d enabled=%u stab=%u\n",
		       queue[0], queue[1], queue[3],
		       outer->sw_state, stab.global_freeze_firmware);
	if (stab.global_freeze_firmware == 0 && outer->sw_state == 1) {
		outer->isp_index = 0;
		apical_isp_process_events((void *)&outer->isp[0], 5);
	}
	return wait_semaphore((uintptr_t)&outer->event_sem, 0xa);
}

/*
 * Non-OEM (#540): apical_fw_init() memsets the firmware context and only
 * apical_isp_init() builds the event queue (loop buffer at fw+0x2ebc, data
 * pointer at +8).  An Apical IRQ in that window (ISP re-open while the
 * sensor still streams, e.g. a streamer restart) pushed through the NULL
 * buffer and panicked in apical_loop_buffer_write_u8.  Until the queue
 * exists the context is not built either, so such interrupts are dropped.
 */
static inline int apical_fw_queue_ready(const void *fw)
{
	return ((const int32_t *)((const char *)fw + 0x2ebc))[2] != 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016504 origin=model_output original=apical_fw_raise_event */
uint32_t apical_fw_raise_event(void *fw, int32_t event)
{

    uint8_t stab_val = stab.global_freeze_firmware;
    if (stab_val != 0)
        return stab_val;

    if (!apical_fw_queue_ready(fw))	/* #540 */
        return 0;

    struct t20_fw_outer *outer = (struct t20_fw_outer *)fw;
    int32_t irq_state = outer->irq_locked;
    if (irq_state == 0)
        system_hw_interrupts_disable();

    apical_event_queue_push((int32_t *)(void *)outer->isp[0].event_queue, (char)event);

    if (outer->irq_locked == 0)
        system_hw_interrupts_enable();

    return raise_semaphore((uintptr_t)&outer->event_sem);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000016590 origin=model_output original=apical_interrupt_frame_end */
int32_t apical_interrupt_frame_end(int32_t *fw)
{

    struct t20_fw_outer *base = (struct t20_fw_outer *)fw;
    int32_t saved;
    int32_t result;

    if (!apical_fw_queue_ready(fw))	/* #540: context not built yet */
        return 0;

    base->irq_locked += 1;

    if (stab.global_freeze_firmware == 0) {
        saved = base->isp_index;
        base->isp_index = 0;
        apical_isp_process_interrupt((void *)&base->isp[0], 0);
        base->isp_index = saved;
    }

    apical_fw_raise_event((void *)base, 0xb);

    if (base->flip_pending == 1) {
        uint32_t bit = base->hflip;
        uint32_t val;

        base->flip_pending = 0;
        val = APICAL_READ_32(0x40) & 0xfffffffd;
        if (bit < 1)
            val |= 1u << 1;
        APICAL_WRITE_32(0x40, val);
        __key_0 = 0xb4;
    }

    if (__key_0 != 0) {
        uint8_t next = (uint8_t)(__key_0 - 1);
        __key_0 = next;
        if (next == 0) {
            uint32_t val2 = APICAL_READ_32(0x2cc) & 0xfffffff0;
            val2 |= base->saved_2cc & 0xf;
            APICAL_WRITE_32(0x2cc, val2);
        }
    }

    result = base->irq_locked - 1;
    base->irq_locked = result;
    return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000166bc origin=model_output original=apical_isp_raise_event */
uint32_t apical_isp_raise_event(void *isp, int32_t event)
{
	static unsigned int ae_raise_trace_count;
	int trace_ae = t20_trace_events && event == 1 &&
		       ae_raise_trace_count++ < 12;
	struct t20_isp_ctx *ctx = isp;
	struct t20_loop_buffer *queue = (struct t20_loop_buffer *)ctx->event_queue;
	uint8_t freeze = stab.global_freeze_firmware;
	struct t20_fw_outer *fw;
	int32_t irq_state;

	if (freeze != 0)
		return freeze;

	/* #540: isp is the ISP context (fw + 0x18), its queue is fw + 0x2ebc */
	if (!queue->data)
		return 0;

	fw = ctx->fw;
	irq_state = fw->irq_locked;

	if (irq_state == 0)
		system_hw_interrupts_disable();

	if (trace_ae)
		printk(KERN_INFO "T20AE raise before isp=%p fw=%p head=%d tail=%d size=%d irq_depth=%d\n",
		       isp, fw, queue->head, queue->tail, queue->size, irq_state);
	apical_event_queue_push((int32_t *)ctx->event_queue, (char)event);
	if (trace_ae)
		printk(KERN_INFO "T20AE raise after head=%d tail=%d size=%d\n",
		       queue->head, queue->tail, queue->size);

	fw = ctx->fw;
	irq_state = fw->irq_locked;

	if (irq_state == 0)
		system_hw_interrupts_enable();

	if (trace_ae)
		printk(KERN_INFO "T20AE wake sem=%p\n", &fw->event_sem);
	return raise_semaphore((uintptr_t)&fw->event_sem);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000017660 origin=model_output original=apical_event_queue_push */
uint32_t apical_event_queue_push(int32_t *queue_ptr, char event)
{
	static uint32_t qlock;
	struct t20_loop_buffer *queue = (struct t20_loop_buffer *)queue_ptr;
	uint32_t lock_val;
	int32_t ret;

	lock_val = qlock + 1;
	qlock = lock_val;
	ret = apical_loop_buffer_write_u8(queue_ptr, 0, event);
	if (ret != queue->tail)
		queue->head = ret;
	lock_val = qlock - 1;
	qlock = lock_val;
	return lock_val;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000176f8 origin=model_output original=apical_event_queue_pop */
uint32_t apical_event_queue_pop(int32_t *queue_ptr)
{
	struct t20_loop_buffer *queue = (struct t20_loop_buffer *)queue_ptr;
	int32_t head = queue->head;
	int32_t tail = queue->tail;

	if (head == tail)
		return 0xffffffff;

	flock++;

	if (head < 0 || head >= queue->size || tail < 0) {
		flock--;
		return 0;
	}

	{
		uint32_t result = apical_loop_buffer_read_u8(queue_ptr, 0);
		int32_t next = tail + 1;
		if (next >= queue->size)
			next -= queue->size;
		queue->tail = next;
		flock--;
		return result;
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000018d08 origin=model_output original=apical_cmd_process */
int32_t apical_cmd_process(void)
{
	/*
	 * OEM 0x183a8 keeps the command-API state in .bss because the protocol
	 * spans several calls: command type/id/direction, the 32-bit value, the
	 * payload size and a 4 KiB command buffer - the fields of the vendor
	 * apical_api_control_t plus its payload buffer.
	 * As stack locals they only survived by stack-slot reuse at -O0.
	 */
	static uint32_t api_buffer[1024];
	static uint8_t api_type;
	static uint8_t api_id;
	static uint8_t api_dir;
	static uint32_t api_value;
	static uint32_t api_data_size;
	uint32_t cmd;
	uint32_t idx;
	uint32_t limit;
	uint32_t reg_val;
	uint32_t write_val;
	uint32_t write_addr;
	uint32_t api_result;
	int32_t (*api_call)(uint8_t, uint8_t, uint32_t, uint32_t, uint32_t *);

	cmd = APICAL_READ_32(0x2048) & 0xff;

	if (cmd >= 14) {
		if (apical_api_read_buffer(api_buffer))
			t20_api_buffer_set(0);
		return 0x50000;
	}

	/*
	 * Protocol stages selected by the low byte of the command register:
	 * 0 reset state; 1..4 stage type/id/direction/value; 5 execute a
	 * command; 7 set the payload size; 9/10 write/read a payload word;
	 * 11 execute a calibration; 12/13 direct GET/SET command.
	 */
	switch (cmd) {
	case 0:
		api_type = 0;
		api_id = 0;
		api_dir = 0;
		api_value = 0;
		api_data_size = 0;
		memset(api_buffer, 0, 0x1000);
		reg_val = APICAL_READ_32(0x2048);
		write_val = reg_val | 0xff00;
		write_addr = 0x2048;
		APICAL_WRITE_32(write_addr, write_val);
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 1:
		api_type = (APICAL_READ_32(0x2048) >> 8) & 0xff;
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 2:
		api_id = (APICAL_READ_32(0x2048) >> 8) & 0xff;
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 3:
		api_dir = (APICAL_READ_32(0x2048) >> 8) & 0xff;
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 4:
		api_value = read_data();
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 5:
		api_call = apical_command;
		api_result = api_call(api_type, api_id, api_value, api_dir, &api_result);
		write_data(api_result);
		reg_val = APICAL_READ_32(0x204c);
		write_val = (api_result << 8) | (reg_val & 0xffff00ff);
		APICAL_WRITE_32(0x204c, write_val);
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 7:
		api_data_size = read_data();
		if (api_data_size >= 0x1001) {
			api_data_size = 0;
			reg_val = APICAL_READ_32(0x2048);
			APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 8);
		} else {
			reg_val = APICAL_READ_32(0x2048);
			APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		}
		break;
	case 9:
		/* the vendor reads the register twice: bits 8..15 of the first, 16..23 of the second (0x17e50, 0x17eb4) */
		reg_val = APICAL_READ_32(0x204c);
		idx = ((APICAL_READ_32(0x204c) >> 16) & 0xff) | (reg_val & 0xff00);
		limit = (api_data_size + 3) >> 2;
		if (idx >= limit) {
			reg_val = APICAL_READ_32(0x2048);
			APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 8);
		} else {
			((uint32_t *)api_buffer)[idx] = read_data();
			reg_val = APICAL_READ_32(0x2048);
			APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		}
		break;
	case 0xa:
		/* the vendor reads the register twice: bits 8..15 of the first, 16..23 of the second (0x17e50, 0x17eb4) */
		reg_val = APICAL_READ_32(0x204c);
		idx = ((APICAL_READ_32(0x204c) >> 16) & 0xff) | (reg_val & 0xff00);
		limit = (api_data_size + 3) >> 2;
		if (idx >= limit) {
			reg_val = APICAL_READ_32(0x2048);
			APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 8);
		} else {
			write_data(api_buffer[idx]);
			reg_val = APICAL_READ_32(0x2048);
			APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		}
		break;
	case 0xb:
		api_call = apical_api_calibration;
		api_result = api_call(api_type, api_dir, api_buffer, api_data_size, &api_result);
		write_data(api_result);
		reg_val = APICAL_READ_32(0x204c);
		write_val = (api_result << 8) | (reg_val & 0xffff00ff);
		APICAL_WRITE_32(0x204c, write_val);
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	case 0xc:
	case 0xd:
		api_type = (APICAL_READ_32(0x204c) >> 8) & 0xff;
		api_id = (APICAL_READ_32(0x204c) >> 16) & 0xff;
		api_value = read_data();
		api_dir = (cmd == 0xc) ? 1 : 0;
		api_call = apical_command;
		api_result = api_call(api_type, api_id, api_value, api_dir, &api_result);
		write_data(api_result);
		reg_val = APICAL_READ_32(0x204c);
		write_val = (api_result << 8) | (reg_val & 0xffff00ff);
		APICAL_WRITE_32(0x204c, write_val);
		reg_val = APICAL_READ_32(0x2048);
		APICAL_WRITE_32(0x2048, (reg_val & 0xffffff00) | 6);
		break;
	}

	/* a non-empty read-out consumes the pending buffer size (vendor 0x17ff8) */
	if (apical_api_read_buffer(api_buffer))
		t20_api_buffer_set(0);

	return 0x50000;
}

/*
 * openimp #1964 (beyond vendor): stock polls the ISP state bits [2:0] without a
 * limit (0x1a0e0, 0x31090); a core that never stops spins the caller for ever.
 * At most 500 ms, then one warning and on with the setup.
 */
T20_FW_FN void t20_wait_isp_state_clear(uint32_t reg)
{
	uint32_t tries = 50000;

	while (APICAL_READ_32(reg) & 7) {
		if (tries-- == 0) {
			printk(KERN_WARNING "tx-isp: ISP state 0x%x still busy after 500 ms\n", reg);
			return;
		}
		udelay(10);
	}
}

/*
 * Frame-start exposure guard thresholds.  The AE histogram has 256 bins;
 * the guard sums the ten brightest bins (246..255) plus either the 50
 * darkest WDR bins or the 10 darkest linear bins.  If that fraction
 * stays above/below 6.5% of all pixels for 21 consecutive frames, the
 * exposure is nudged by one fixed step.
 */
enum t20_frame_start_guard {
	T20_HIST_BINS = 256,
	T20_HIST_BRIGHT_FIRST = T20_HIST_BINS - 10,
	T20_HIST_BRIGHT_COUNT = 10,
	T20_HIST_DARK_WDR_COUNT = 50,
	T20_HIST_DARK_LINEAR_COUNT = 10,
	T20_EXTREME_PERMILLE = 65,	/* 6.5% of all pixels */
	T20_PERMILLE_SCALE = 1000,
	T20_EXTREME_STREAK_LIMIT = 21,
	T20_EXPOSURE_NUDGE_STEP = 226863,
};

/* WHOLE_DRIVER_CANDIDATE fn_0000000000023a20 origin=model_output original=general_frame_start */
uint32_t general_frame_start(uint32_t *fsm)
{
	struct t20_fsm_general *general = (struct t20_fsm_general *)fsm;
	struct t20_isp_ctx *isp;
	uint32_t pixel_sum = 0;
	uint32_t total_pixels;
	uint32_t extreme_permille;
	uint32_t i;
	uint8_t streak;

	if (general->exposure_guard_ready == 0)
		return 0;

	isp = general->hdr.isp;

	/* Brightest bins: hist[246..255]. */
	for (i = 0; i < T20_HIST_BRIGHT_COUNT; i++)
		pixel_sum += t20_ae_hist(isp)[T20_HIST_BRIGHT_FIRST + i];

	if (general->wdr_mode != 0) {
		const uint32_t *dark_bins = t20_ae_hist(isp);
		const uint32_t *dark_end = dark_bins + T20_HIST_DARK_WDR_COUNT;

		/* WDR: widest dark range, hist[0..49]. */
		do {
			pixel_sum += *dark_bins++;
		} while (dark_end != dark_bins);

		total_pixels = t20_ae_hist_total(isp);
		if (!total_pixels)
			BUG();

		extreme_permille = (pixel_sum * T20_PERMILLE_SCALE) / total_pixels;
		if (extreme_permille >= T20_EXTREME_PERMILLE) {
			general->extreme_streak = 0;
			return 0;
		}

		streak = ++general->extreme_streak;
		if (streak < T20_EXTREME_STREAK_LIMIT)
			return 1;

		general->extreme_streak = 0;
		isp->general.wdr_mode_request = 0;
		return adjust_exposure(isp->fw, -T20_EXPOSURE_NUDGE_STEP);
	}

	/* Linear mode: narrow dark range, hist[0..9]. */
	for (i = 0; i < T20_HIST_DARK_LINEAR_COUNT; i++)
		pixel_sum += t20_ae_hist(isp)[i];

	total_pixels = t20_ae_hist_total(isp);
	if (!total_pixels)
		BUG();

	extreme_permille = (pixel_sum * T20_PERMILLE_SCALE) / total_pixels;
	if (extreme_permille < T20_EXTREME_PERMILLE) {
		general->extreme_streak = 0;
		return 1;
	}

	streak = ++general->extreme_streak;
	if (streak < T20_EXTREME_STREAK_LIMIT)
		return 1;

	general->extreme_streak = 0;
	isp->general.wdr_mode_request = 0;
	return adjust_exposure(isp->fw, T20_EXPOSURE_NUDGE_STEP);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000023b4c origin=model_output original=general_frame_end */
uint32_t general_frame_end(uint32_t *fsm)
{
	struct t20_fsm_general *general = (struct t20_fsm_general *)fsm;
	uint32_t new_mode = general->wdr_mode_request;
	uint32_t cur_mode = general->wdr_mode;
	uint32_t result;
	struct t20_isp_ctx *isp;

	if (cur_mode == new_mode)
		return cur_mode;

	isp = general->hdr.isp;
	general->wdr_mode = new_mode;
	t20_sensor_ctrl(isp)->set_wdr_mode(&t20_sensor_ctrl(isp)->sbus, new_mode,
				      &t20_sensor_ctrl(isp)->param);
	t20_sensor_ctrl(isp)->param.sensor_ctx.wdr_mode = general->wdr_mode_request;
	general_set_wdr_mode((int32_t *)fsm);
	result = color_matrix_change_CCMs((uintptr_t)&isp->color_matrix);
	general->extreme_streak = 0;
	return result;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000023bd0 origin=model_output original=general_fsm_process_interrupt */
int32_t general_fsm_process_interrupt(int32_t *fsm, char irq)
{
	uint32_t code = (uint32_t)irq & 0xff;
	uint32_t (*handler)(int32_t *);

	if (code == 0)
		handler = general_frame_end;
	else {
		if (code != 7)
			return 7;
		handler = general_frame_start;
	}

	return handler(fsm);
}

enum t20_irq_event {
	T20_IRQ_EVENT_MASK = 0x1f,	/* event number is 5 bits */
	T20_IRQ_TRACE_LIMIT = 16,
	T20_IRQ_AE_TRACE_LIMIT = 12,
};

/* WHOLE_DRIVER_CANDIDATE fn_0000000000026e34 origin=model_output original=apical_isp_process_interrupt */
int32_t apical_isp_process_interrupt(void *ctx, char event)
{
	static unsigned int trace_count;
	struct t20_isp_ctx *isp = ctx;
#define IRQ_STATUS(f) (*(int32_t *)t20_member_ptr(isp, f.hdr.pending_irq))
#define IRQ_MASK(f) (((int32_t *)t20_member_ptr(isp, f.hdr.pending_irq))[1])
	uint32_t bit = (uint32_t)event;
	int32_t mask = 1 << (bit & T20_IRQ_EVENT_MASK);
	int32_t v;

	if (t20_trace_events && trace_count++ < T20_IRQ_TRACE_LIMIT)
		printk(KERN_INFO "T20FSMIRQ event=%u status=%08x/%08x/%08x/%08x/%08x/%08x/%08x/%08x\n",
		       bit,
		       (uint32_t)isp->cmos.hdr.pending_irq,
		       (uint32_t)isp->ae.hdr.pending_irq,
		       (uint32_t)isp->awb.hdr.pending_irq,
		       (uint32_t)isp->color_matrix.hdr.pending_irq,
		       (uint32_t)isp->iridix.hdr.pending_irq,
		       (uint32_t)isp->crop.hdr.pending_irq,
		       (uint32_t)isp->general.hdr.pending_irq,
		       (uint32_t)isp->dis.hdr.pending_irq);

	/* Beyond vendor: the Iridix variance word of a safe anti-fog preset is
	 * written at the frame-start interrupt (bit 0), independent of the
	 * Iridix state machine's interrupt mask. */
	if (bit == 0) {
		t20_antifog_hw_apply();
		t20_mesh_scale_hw_apply();
	}

	/* cmos: status 0x108, pending 0x10c, handler arg 0x100 */
	v = IRQ_STATUS(cmos) & mask;
	if (v) {
		IRQ_STATUS(cmos) = (~v | IRQ_MASK(cmos)) & IRQ_STATUS(cmos);
		cmos_fsm_process_interrupt((int32_t *)&isp->cmos, (char)bit);
	}

	/* AE: status 0x310, pending 0x314, handler arg 0x308 */
	v = IRQ_STATUS(ae) & mask;
	if (v) {
		static unsigned int ae_dispatch_trace_count;
		int trace_ae = t20_trace_events &&
			ae_dispatch_trace_count++ < T20_IRQ_AE_TRACE_LIMIT;
		if (trace_ae)
			printk(KERN_INFO "T20AE dispatch before event=%u status=%08x pending=%08x ae=%p isp=%p fw=%p\n",
			       bit, (uint32_t)isp->ae.hdr.pending_irq,
			       (uint32_t)IRQ_MASK(ae), (char *)&isp->ae,
			       isp->ae.hdr.isp, (void *)isp->fw);
		IRQ_STATUS(ae) = (~v | IRQ_MASK(ae)) & IRQ_STATUS(ae);
		AE_fsm_process_interrupt((int32_t *)&isp->ae, (char)bit);
		if (trace_ae)
			printk(KERN_INFO "T20AE dispatch after status=%08x\n",
			       (uint32_t)isp->ae.hdr.pending_irq);
	}

	/* AWB: status 0x750, pending 0x754, handler arg 0x748 */
	v = IRQ_STATUS(awb) & mask;
	if (v) {
		IRQ_STATUS(awb) = (~v | IRQ_MASK(awb)) & IRQ_STATUS(awb);
		AWB_fsm_process_interrupt((int32_t *)&isp->awb, (char)bit);
	}

	/* color_matrix: status 0xef0, pending 0xef4, handler arg 0xee8 */
	v = IRQ_STATUS(color_matrix) & mask;
	if (v) {
		IRQ_STATUS(color_matrix) = (~v | IRQ_MASK(color_matrix)) & IRQ_STATUS(color_matrix);
		color_matrix_fsm_process_interrupt();
	}

	/* iridix: status 0xfdc, pending 0xfe0, handler arg 0xfd4 */
	v = IRQ_STATUS(iridix) & mask;
	if (v) {
		IRQ_STATUS(iridix) = (~v | IRQ_MASK(iridix)) & IRQ_STATUS(iridix);
		iridix_fsm_process_interrupt(&isp->iridix, (char)bit);
	}

	/* crop: status 0x14a8, pending 0x14ac, handler arg 0x14a0 */
	v = IRQ_STATUS(crop) & mask;
	if (v) {
		IRQ_STATUS(crop) = (~v | IRQ_MASK(crop)) & IRQ_STATUS(crop);
		crop_fsm_process_interrupt((int32_t *)&isp->crop, (char)bit);
	}

	/* general: status 0x14f0, pending 0x14f4, handler arg 0x14e8 */
	v = IRQ_STATUS(general) & mask;
	if (v) {
		IRQ_STATUS(general) = (~v | IRQ_MASK(general)) & IRQ_STATUS(general);
		general_fsm_process_interrupt((int32_t *)&isp->general, (char)bit);
	}

	/* dis: status 0x1534, pending 0x1538, handler arg 0x152c */
	v = IRQ_STATUS(dis) & mask;
	if (v) {
		IRQ_STATUS(dis) = (~v | IRQ_MASK(dis)) & IRQ_STATUS(dis);
		return dis_fsm_process_interrupt((int32_t *)&isp->dis, (char)bit);
	}

	return isp->dis.hdr.pending_irq;
#undef IRQ_STATUS
#undef IRQ_MASK
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000027038 origin=model_output original=apical_isp_process_events */
int32_t apical_isp_process_events(void *ctx, int32_t max_events)
{
	static unsigned int trace_count;
	int32_t count = 0;
	int32_t event;
	int32_t result;
	int32_t acc;
	bool trace;
	struct t20_isp_ctx *isp = ctx;

	for (;;) {
		struct t20_fw_outer *fw = isp->fw;

		if (fw->irq_locked == 0)
			system_hw_interrupts_disable();

		event = apical_event_queue_pop((int32_t *)t20_member_ptr(isp, event_queue));

		if (fw->irq_locked == 0)
			result = system_hw_interrupts_enable();
		else
			result = 0;

		if (event < 0)
			return result;

		trace = t20_trace_events && trace_count++ < 64;
		if (trace) printk(KERN_INFO "T20EV event=%d\n", event);
		acc = 0;
		acc |= sensor_fsm_process_event((int32_t *)t20_member_ptr(isp, sensor), event);
		acc |= cmos_fsm_process_event((int32_t *)t20_member_ptr(isp, cmos), event);
		acc |= defect_pixel_fsm_process_event((int32_t *)t20_member_ptr(isp, defect_pixel), event);
		acc |= AE_fsm_process_event((int32_t *)t20_member_ptr(isp, ae), event);
		acc |= AWB_fsm_process_event((int32_t *)t20_member_ptr(isp, awb), event);
		acc |= color_matrix_fsm_process_event((int32_t *)t20_member_ptr(isp, color_matrix), event);
		acc |= iridix_fsm_process_event((int32_t *)t20_member_ptr(isp, iridix), event);
		acc |= noise_reduction_fsm_process_event((int32_t *)t20_member_ptr(isp, noise_reduction), event);
		acc |= sharpening_fsm_process_event((int32_t *)t20_member_ptr(isp, sharpening), event);
		acc |= flash_fsm_process_event((int32_t *)t20_member_ptr(isp, flash), event);
		acc |= crop_fsm_process_event((int32_t *)t20_member_ptr(isp, crop), event);
		acc |= general_fsm_process_event((int32_t *)t20_member_ptr(isp, general), event);
		acc |= dis_fsm_process_event((int32_t *)t20_member_ptr(isp, dis), event);
		acc |= matrix_yuv_fsm_process_event((int32_t *)t20_member_ptr(isp, matrix_yuv), event);
		if (trace) printk(KERN_INFO "T20EV event=%d done acc=%d\n", event, acc);

		/* OEM 0x2679c..0x26964: the handler results are or-ed as a
		 * byte (andi 0xff); a handled event counts towards max_events, and
		 * max_events <= 0 drains the whole queue (blez -> loop).  The
		 * recovery kept all 32 bits and returned after the first
		 * handled event when max_events <= 0. */
		if ((acc & 0xff) == 0)
			continue;

		count++;

		if (max_events <= 0 || count < max_events)
			continue;

		return result;
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028dd0 origin=model_output original=flash_fsm_clear */
int32_t flash_fsm_clear(void *fsm_ptr)
{
	struct t20_fsm_flash *fsm = (struct t20_fsm_flash *)fsm_ptr;

	fsm->sequence_step = 0;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028e5c origin=model_output original=flash_fsm_switch_state */
void flash_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if (new_state == fsm->state)
		return;

	fsm->state = new_state;

	/*
	 * OEM 0x28e5c tail-jumps to the state handler with a0 (= fsm_ptr)
	 * unchanged.  This used to be an inline "jr" that only worked at -O0
	 * (a leaf without frame, a0 still holding fsm_ptr); at -Os the asm
	 * output may be allocated to a0 and the handler would get its own address.
	 */
	if (new_state == 0)
		flash_initialize(fsm_ptr);
	else if (new_state == 2)
		flash_processing((struct t20_fsm_flash *)fsm_ptr);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028e9c origin=model_output original=flash_fsm_process_state */
void flash_fsm_process_state(int32_t *fsm)
{
	volatile int32_t state = t20_hdr(fsm)->state;

	while (1) {
		if (state == 0)
			state = 3;
		else if (state != 2)
			return;
		else
			state = 1;

		flash_fsm_switch_state(fsm, state);
	}
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000028f0c origin=model_output original=flash_fsm_process_event */
int32_t flash_fsm_process_event(int32_t *fsm_ptr, int32_t event)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);
	int32_t state;

	if (event == 9) {
		state = fsm->state;
		if (state == 3) {
			((void **)fsm_ptr)[1] = (void *)1;
			flash_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event == 10) {
		state = fsm->state;
		if (state == 1) {
			((void **)fsm_ptr)[1] = (void *)3;
			flash_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	} else if (event == 8) {
		state = fsm->state;
		if (state == 1) {
			flash_fsm_switch_state(fsm_ptr, 2);
			flash_fsm_process_state(fsm_ptr);
			return 1;
		}
		return 0;
	}
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000291a0 origin=fragment_seed original=general_fsm_clear */
T20_NO_STORE_MERGE int32_t general_fsm_clear(struct t20_fsm_general *fsm)
{
	/* Register API idle: address 0, 8-bit access, no source selected. */
	fsm->register_address = 0;
	fsm->register_size = 8;
	fsm->register_source = 0;
	fsm->field_20 = 0;
	fsm->field_22 = 0;
	fsm->wdr_mode = 0;
	fsm->antifog_preset = 0;
	fsm->antifog_on = 0;
	fsm->wdr_mode_request = 0;
	fsm->exposure_guard_ready = 0;
	fsm->extreme_streak = 0;

	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000291d4 origin=model_output original=general_request_interrupt */
int32_t general_request_interrupt(int32_t *fsm, int32_t mask)
{
	return t20_fsm_request_interrupt(fsm, mask);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029258 origin=model_output original=general_fsm_switch_state */
void general_fsm_switch_state(int32_t *fsm_ptr, int32_t new_state)
{
	struct t20_fsm_hdr *fsm = t20_hdr(fsm_ptr);

	if (new_state == fsm->state)
		return;

	fsm->state = new_state;

	if (new_state != 0)
		return;

	general_initialize(fsm_ptr);
}

/* WHOLE_DRIVER_CANDIDATE fn_0000000000029284 origin=model_output original=general_fsm_process_state */
int32_t general_fsm_process_state(int32_t *fsm)
{
	int32_t result = t20_hdr(fsm)->state;

	if (result != 0)
		return result;

	general_fsm_switch_state(fsm, 1);
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000292a4 origin=fragment_seed original=general_fsm_process_event */
int32_t general_fsm_process_event(int32_t *fsm, int32_t event)
{
	(void)fsm;
	(void)event;
	return 0;
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002fed0 origin=model_output original=write_to_flash_output_port */
int32_t write_to_flash_output_port(int32_t value)
{
	return APICAL_WRITE_32(0x2024, (APICAL_READ_32(0x2024) & 0xffff0000) | value);
}

/* WHOLE_DRIVER_CANDIDATE fn_000000000002ff18 origin=model_output original=flash_initialize */
int32_t flash_initialize(struct t20_fsm_flash *flash)
{
	flash->state = 0x58;

	/*
	 * Clear the upper 16 bits of the eight consecutive global registers
	 * 0x2020..0x203c.  Two read-modify-write steps per register are
	 * intentional (0xffff0000, then bit 16 cleared as well), as in the
	 * OEM routine.
	 */
	flash_clear_bits(0x2020, 0xffff0000);
	flash_clear_bits(0x2020, 0xfffeffff);
	flash_clear_bits(0x2024, 0xffff0000);
	flash_clear_bits(0x2024, 0xfffeffff);
	flash_clear_bits(0x2028, 0xffff0000);
	flash_clear_bits(0x2028, 0xfffeffff);
	flash_clear_bits(0x202c, 0xffff0000);
	flash_clear_bits(0x202c, 0xfffeffff);
	flash_clear_bits(0x2030, 0xffff0000);
	flash_clear_bits(0x2030, 0xfffeffff);
	/* OEM 0x2f6b8: register 0x2034 (the recovery used the address of a
	 * format string here) */
	flash_clear_bits(0x2034, 0xffff0000);
	flash_clear_bits(0x2034, 0xfffeffff);
	flash_clear_bits(0x2038, 0xffff0000);
	flash_clear_bits(0x2038, 0xfffeffff);
	flash_clear_bits(0x203c, 0xffff0000);
	return APICAL_WRITE_32(0x203c, APICAL_READ_32(0x203c) & 0xfffeffff);
}

/* WHOLE_DRIVER_CANDIDATE fn_00000000000300ac origin=model_output original=flash_processing */
int32_t flash_processing(struct t20_fsm_flash *fl)
{
uint8_t state = fl->state;
int32_t result;
struct t20_isp_ctx *isp;
uint8_t sequence_step;
int32_t exposure_log2, reference_log2, ref_delta, ref_delta_abs;
int32_t last_log2, last_delta, last_delta_abs;
int32_t delta_limit;
int32_t blend, blend_step;
uint8_t *flash_rg, *flash_bg;
uint8_t old_red, old_blue, target_red, target_blue;
int32_t delta_red, delta_blue;

if (state == 0x59) {
	return write_to_flash_output_port(1);
}

if (state != 0x5a) {
	return write_to_flash_output_port(0);
}

isp = fl->hdr.isp;
sequence_step = fl->sequence_step;

if (sequence_step == 0) {
	fl->sequence_step = 1;
	fl->ref_val = t20_ae_wanted_log2(isp);
	stab.global_manual_awb = 1;
	t20_awb_set_speed(isp, 1, 1);
	write_to_flash_output_port(1);
	fl->count = 0;
	result = t20_ae_wanted_log2(isp);
} else if (sequence_step == 1) {
	exposure_log2 = t20_ae_wanted_log2(isp);
	reference_log2 = fl->ref_val;
	ref_delta = exposure_log2 - reference_log2;
	ref_delta_abs = (ref_delta >> 31) ^ ref_delta;
	ref_delta_abs -= (ref_delta >> 31);

	last_log2 = fl->last_val;
	last_delta = last_log2 - exposure_log2;
	last_delta_abs = (last_delta >> 31) ^ last_delta;
	last_delta_abs -= (last_delta >> 31);

	delta_limit = ref_delta_abs / 1000;

	if (delta_limit < last_delta_abs || fl->count >= 0x10) {
		result = t20_ae_wanted_log2(isp);
	} else {
		/* Blend towards the flash white-balance targets. */
		blend = (ref_delta_abs << 8) / 0x61a80;
		blend_step = 0x100;
		if (blend < 0x101)
			blend_step = blend;

		flash_rg = (uint8_t *)_GET_UCHAR_PTR(T20_CAL_FLASH_RG);
		flash_bg = (uint8_t *)_GET_UCHAR_PTR(T20_CAL_FLASH_BG);
		old_red = stab.global_awb_red_gain;
		old_blue = stab.global_awb_blue_gain;
		target_red = *flash_rg;
		target_blue = *flash_bg;

		delta_red = (int32_t)target_red - (int32_t)old_red;
		delta_blue = (int32_t)target_blue - (int32_t)old_blue;

		stab.global_awb_red_gain = (uint8_t)((delta_red * blend_step) >> 8) + old_red;
		stab.global_awb_blue_gain = (uint8_t)((delta_blue * blend_step) >> 8) + old_blue;

		fl->sequence_step = 2;
		result = t20_ae_wanted_log2(isp);
	}
} else if (sequence_step < 6) {
	fl->count += 1;
	fl->sequence_step = sequence_step + 1;
	result = t20_ae_wanted_log2(isp);
} else {
	stab.global_manual_awb = 0;
	fl->sequence_step = 0;
	t20_awb_set_speed(isp, 0x23, 0xf);
	apical_isp_raise_event(fl->hdr.isp, 0xa);
	write_to_flash_output_port(0);
	result = t20_ae_wanted_log2(isp);
}

fl->last_val = result;
return result;
}
