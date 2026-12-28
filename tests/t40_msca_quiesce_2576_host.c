/* t40_msca_quiesce_2576_host.c (openimp #2576): the scaler output guards of driver/t40 (extracted text, FN_FILE) against a
 * small model of the MSCA: work_en is taken over at a frame start, an output that is on writes its frame until the next one.
 * The model reports a frame start without an address and an address FIFO that is cleared under a running frame. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define REGTRACE_T40_MSCA_WORK_EN_REG 0x16008U
#define REGTRACE_PHYS_DRAM_TOP 0x10000000U
#define KERN_INFO
#define printk(...) ((void)0)
#define module_param_named(...) struct unused_param
#define READ_ONCE(x) (*(volatile __typeof__(x) *)&(x))
#define spin_lock_irqsave(l, f) do { (void)(l); (f) = 0; locked++; if (locked != 1) die("lock nested"); } while (0)
#define spin_unlock_irqrestore(l, f) do { (void)(l); (void)(f); locked--; } while (0)
#define time_after(a, b) ((long)((b) - (a)) < 0)
#define msecs_to_jiffies(m) (((m) + 9) / 10)
static int locked, bad;
static void die(const char *m) { printf("FAIL %s\n", m); bad++; }
static int *t40_msca_lock(unsigned int s) { static int l[2]; return &l[s]; }

#define FRAME_US 50000L
static long now_us, next_start = FRAME_US;
static unsigned long jiffies;
static int sensor_on = 1, isr_late;             /* isr_late: us the interrupt runs behind the frame start */
static long isr_at = -1;
static uint32_t reg_work_en, active, fifo[3], status_pending;
static void step(long us);
static int regtrace_core_write(uint32_t r, uint32_t v) { if (r != 0x16008U) die("register"); reg_work_en = v; return 0; }
static int regtrace_core_read(uint32_t r, uint32_t *v)
{
    if (r == 0x40028U) { *v = status_pending; return 0; }
    if (r != 0x16008U) die("register");
    *v = reg_work_en;
    return 0;
}
static void usleep_range(long a, long b) { (void)b; if (locked) die("sleep under the lock"); step(a); }
static uint32_t regtrace_t40_msca_work_en_hw_value(uint32_t m) { return m; }
static uint32_t regtrace_t40_msca_work_en_last_active, regtrace_t40_msca_work_en_last_hw, regtrace_t40_msca_work_en_last_readback, regtrace_t40_msca_work_en_write_count;
static long regtrace_t40_msca_work_en_last_ret;
#include FN_FILE

static void step(long us)
{
    int c;
    while (us-- > 0) {
        now_us++; jiffies = (unsigned long)(now_us / 10000);
        if (sensor_on && now_us == next_start) {
            next_start += FRAME_US; active = reg_work_en & 7;
            for (c = 0; c < 3; c++) if (active & (1U << c)) { if (!fifo[c]) die("frame start without an address"); else fifo[c]--; }
            status_pending = 0x2000; isr_at = now_us + isr_late;
        }
        if (now_us == isr_at) { t40_msca_frame_starts++; status_pending = 0; }
    }
}
static void queue(uint32_t c) { unsigned long f; fifo[c]++; spin_lock_irqsave(t40_msca_lock(0), f); t40_msca_address_queued(c); spin_unlock_irqrestore(t40_msca_lock(0), f); }
static void clear(uint32_t c) { t40_msca_addresses_dropped(c); if (active & (1U << c)) die("FIFO cleared under a running frame"); fifo[c] = 0; }
#define T(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad++; } } while (0)

int main(void)
{
    long phase, t; int late;
    /* on without an address: the bit waits for the first one, the other output is not touched */
    queue(0); regtrace_t40_msca_write_work_en(1, "t"); T(reg_work_en == 1);
    regtrace_t40_msca_write_work_en(3, "t"); T(reg_work_en == 1);
    queue(1); T(reg_work_en == 3);
    queue(1); T(reg_work_en == 3);
    /* stop at every phase of the frame, interrupt on time and late: no frame of the output is left when the FIFO goes */
    for (late = 0; late <= 3000; late += 1500) for (phase = 0; phase < FRAME_US; phase += 977) {
        isr_late = late; step(phase);
        fifo[0] = fifo[1] = 50; t40_msca_filled |= 3; regtrace_t40_msca_write_work_en(3, "t");
        step(FRAME_US + 1); fifo[0] = fifo[1] = 50; t = now_us;
        t40_msca_output_quiesce(1); T((reg_work_en & 3) == 1);
        T(now_us - t <= 2 * FRAME_US + 4000);
        clear(1);
        regtrace_t40_msca_write_work_en(3, "t"); T(reg_work_en == 1);      /* cleared: held again */
        t40_msca_output_quiesce(1); queue(1); T(reg_work_en == 1);          /* stopped while held: the address must not start it */
    }
    T(t40_msca_quiesce_timeouts == 0);
    /* an interrupt that is late by much: the write falls between the frame start and its interrupt */
    isr_late = 5000; fifo[0] = fifo[1] = 50; t40_msca_filled |= 3; regtrace_t40_msca_write_work_en(3, "t");
    while (now_us != next_start - 1) step(1);
    step(2); fifo[1] = 50; t40_msca_output_quiesce(1); clear(1);
    /* output off already: no wait.  Sensor stopped: the wait is bounded */
    t = now_us; t40_msca_output_quiesce(1); T(now_us == t); t40_msca_output_quiesce(3); t40_msca_output_quiesce(-1); T(now_us == t);
    sensor_on = 0; t = now_us; t40_msca_output_quiesce(0); T(now_us - t >= 190000 && now_us - t <= 230000 && t40_msca_quiesce_timeouts == 1);
    T(reg_work_en == 0);
    /* targets: rmem 170M@0x4000000 */
    T(t40_msca_target_ok(0x1000, 1)); T(!t40_msca_target_ok(0, 1)); T(!t40_msca_target_ok(0x10000000U, 1));
    t40_msca_rmem_base = 0x4000000; t40_msca_rmem_size = 0xaa00000;
    T(!t40_msca_target_ok(0, 1)); T(!t40_msca_target_ok(0x3ffffff, 1)); T(t40_msca_target_ok(0x4000000, 0xaa00000)); T(!t40_msca_target_ok(0x4000000, 0xaa00001));
    T(t40_msca_target_ok(0x512f000, 3110400)); T(!t40_msca_target_ok(0xea00000, 1)); T(!t40_msca_target_ok(0xe900000, 3110400)); T(!t40_msca_target_ok(0x4000000, 0xffffffffU));
    if (!bad) printf("OK\n");
    return bad != 0;
}
