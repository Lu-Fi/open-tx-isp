#!/usr/bin/env python3
# t30_bounded_waits_2063_host.py   (Lu-Fi/openimp #2063, beyond vendor)
# The T30 busy waits end when the hardware (or the calibration) does not answer: VIC_CONTROL after a MIPI start
# (OEM 0x12c), input port mode 0x130 / 0x134 (OEM 0x20a7c / 0x36e20), a missing calibration table (OEM 0xf3c0); and an
# NCU / LDC stream-on that starts nothing returns an error.  Real function texts on the host with stuck registers.
import sys
from t30_host_model import F30, KSTUB, fn, main

text = "/*A*/\n".join(fn(n) for n in ("tx_isp_t30_vic_wait_idle", "vic_core_s_stream", "tx_isp_t30_wait_input_port_idle",
	"resolution_active_image", "apical_wdr_fs_isp_setup", "_GET_LUT_PTR", "tx_isp_t30_ncu_stream_on"))
SRC = KSTUB + r"""
#include <setjmp.h>
#define ETIMEDOUT 110
static unsigned long jiffies; static unsigned reg[0x400]; static int stuck, reads, result_errs, warned, sleeps;
static jmp_buf hang;
static void tick(void) { if (++reads > 3000000) longjmp(hang, 1); }
#define msecs_to_jiffies(m) ((m) / 10)
#define time_after(a, b) ((long)((b) - (a)) < 0)
static unsigned us; static void udelay(unsigned u) { us += u; if (us >= 10000) { us -= 10000; jiffies++; } }
static void msleep(unsigned m) { sleeps++; jiffies += 2; }
#define TX_ISP_T30_VIC_CONTROL 0
static unsigned vicreg = 2; static int vic_clear_at;
static unsigned readl(void *a) { tick(); if (vic_clear_at && reads >= vic_clear_at) vicreg = 0; return vicreg; }
static unsigned APICAL_READ_32(unsigned r) { tick(); return reg[r / 4] | (stuck == r ? 4 : 0); }
static int APICAL_WRITE_32(unsigned r, unsigned v) { reg[r / 4] = v; return 0; }
#undef WARN_ONCE
#define WARN_ONCE(c, ...) ((c) ? (warned++, 1) : 0)
static unsigned empty_zero_page[1024]; static int lut_entry;
static int _GET_LOOKUP_PTR(unsigned id) { tick(); return id < 277 ? lut_entry : 0; }
#define _GET_UINT_PTR(x) (&reg[0])
#define cpu_relax() tick()
struct t20_isp_ctx { struct { u8 sensor_mode; } sensor; };
static int raised; static void apical_isp_raise_event(void *i, int e) { raised++; } static void apical_init_calibrations(int m) {}
struct tx_isp_t30_vic_device { int state; };
struct completion { int d; }; typedef int spinlock_t; struct mutex { int held; };
struct tx_isp_t30_frame_buffer { struct list_head entry; u32 addr; };
struct tx_isp_t30_irq_device { int irq; void (*enable_irq)(void *), (*disable_irq)(void *); };
struct tx_isp_t30_subdev_pad; struct tx_isp_t30_subdev { void *base, *dev_priv; struct tx_isp_t30_subdev_pad *inpads; struct tx_isp_t30_irq_device irqdev; };
struct tx_isp_t30_subdev_pad { struct tx_isp_t30_subdev *sd; u8 index, type, links_type, state; struct { u32 flag; } link; void *event, *priv; };
struct tx_isp_t30_ncu_device { struct tx_isp_t30_subdev sd; struct { struct { u32 width, height, sizeimage; } pix; } fmt; int state; struct tx_isp_t30_frame_buffer *inbufs;
	u32 buf_addr; int num_inbufs; int ms_flag; u32 ref_frame_addr; spinlock_t slock; struct mutex mlock; u64 start_cnt, done_cnt; u32 reset_cnt; };
enum { TX_ISP_ABI_PADTYPE_OUTPUT = 2, TX_ISP_ABI_PADSTATE_LINKED = 3, TX_ISP_ABI_PADSTATE_STREAM = 4, TX_ISP_FRAME_EVENT_STREAM_ON, TX_ISP_FRAME_EVENT_QUEUE_BUFFER, TX_ISP_T30_FRAME_EVENT_FREE_BUFFER,
	TX_ISP_T30_FRAME_EVENT_SET_BANKS };
@E
#define private_mutex_lock(m) ((m)->held++)
#define private_mutex_unlock(m) ((m)->held--)
#define spin_lock_irqsave(l, f) ((void)(f))
#define private_spin_unlock_irqrestore(l, f) ((void)(f))
#define isp_printf(...) 0
#define tx_isp_reg_set(...) 0
static void tx_isp_t30_ncu_writel(void *n, u32 r, u32 v) {}
static u32 mem = 0x700000; static int on_rc, frees, irq_on;
static u32 isp_malloc_buffer(u32 n) { return mem; } static void isp_free_buffer(u32 a) { frees++; }
static int tx_isp_send_event_to_remote(void *p, int ev, void *d) { return ev == TX_ISP_FRAME_EVENT_STREAM_ON ? on_rc : 0; }
static void ien(void *i) { irq_on = 1; } static void idi(void *i) { irq_on = 0; }
static int vic_start_rc_use_wait(void *v);
#define tx_isp_vic_start(v) vic_start_rc_use_wait(v)
@@
static int vic_start_rc_use_wait(void *v) { return tx_isp_t30_vic_wait_idle(&vicreg); }
int main(void)
{
	static struct tx_isp_t30_vic_device vic = { 3 }; static struct tx_isp_t30_subdev vsd = { .dev_priv = &vic }; static struct t20_isp_ctx isp; int r, res;
	static struct tx_isp_t30_ncu_device ncu; static struct tx_isp_t30_subdev_pad in, out; static struct tx_isp_t30_frame_buffer fb[2];
	static int table = 0x1234;
	if (setjmp(hang)) { puts("endless loop"); return 7; }
	r = vic_core_s_stream(&vsd, 1);
	CK(r == -ETIMEDOUT && vic.state == 3, "stuck VIC: r %d state %d", r, vic.state);
	CK(jiffies >= 50 && jiffies < 60 && sleeps, "stuck VIC gives up after %lu jiffies", jiffies);
	reads = 0; vic_clear_at = 20; sleeps = 0;
	r = vic_core_s_stream(&vsd, 1);
	CK(r == 0 && vic.state == 4 && !sleeps, "VIC that answers: r %d state %d sleeps %d", r, vic.state, sleeps);
	stuck = 0x130; reads = 0; r = resolution_active_image(&isp, 4, 0, &res);
	CK(r == 5 && res == 1 && !raised, "0x130 stuck: r %d res %d raised %d", r, res, raised);
	stuck = 0; r = resolution_active_image(&isp, 4, 0, &res); CK(r == 0 && res == 0 && raised == 1 && isp.sensor.sensor_mode == 1, "0x130 idle: r %d", r);
	stuck = 0x134; reads = 0; reg[0x130 / 4] = 0xff; apical_wdr_fs_isp_setup(0x55);
	CK(reg[0x130 / 4] == 0xf8 && (reg[0x260 / 4] & 0xfff) == 0x55, "0x134 stuck: setup not finished");
	lut_entry = (int)(uintptr_t)&table; CK(_GET_LUT_PTR(3) == 0x1234 && !warned, "calibration table lost");
	lut_entry = 0; r = _GET_LUT_PTR(3); CK(r == (int)(uintptr_t)empty_zero_page && warned == 1, "missing table is not the zero page");
	r = _GET_LUT_PTR(0x115); CK(r == (int)(uintptr_t)empty_zero_page, "bad table id is not the zero page");
#define SETUP() do { in.state = out.state = 3; in.link.flag = 0x10; out.link.flag = 0; out.type = 2; out.priv = &ncu; ncu.sd.inpads = &in; ncu.inbufs = fb; ncu.num_inbufs = 2; ncu.state = 3; ncu.buf_addr = 0; \
	ncu.sd.irqdev.irq = 5; ncu.sd.irqdev.enable_irq = ien; ncu.sd.irqdev.disable_irq = idi; ncu.fmt.pix.sizeimage = 0x1000; frees = 0; mem = 0x700000; on_rc = 0; } while (0)
	SETUP(); r = tx_isp_t30_ncu_stream_on(&out); CK(r == 0 && ncu.state == 4 && out.state == 4 && ncu.buf_addr == 0x700000 && irq_on, "NCU stream-on: r %d", r);
	SETUP(); ncu.num_inbufs = 0; r = tx_isp_t30_ncu_stream_on(&out); CK(r == -EINVAL && ncu.state == 3 && !ncu.mlock.held, "NCU without buffers: r %d", r);
	SETUP(); mem = 0; r = tx_isp_t30_ncu_stream_on(&out); CK(r == -ENOMEM && ncu.state == 3 && !ncu.mlock.held, "NCU without ispmem: r %d", r);
	SETUP(); on_rc = -5; r = tx_isp_t30_ncu_stream_on(&out); CK(r == -5 && ncu.state == 3 && frees == 1 && !ncu.buf_addr && !irq_on, "NCU, source refuses: r %d frees %d buf %x", r, frees, ncu.buf_addr);
	return !!bad;
}
"""
regs = sorted(set(__import__("re").findall(r"\bTX_ISP_T30_NCU_\w+", text)))
SRC = SRC.replace("@E", "enum { %s };" % ", ".join(regs))
# LDC stream-on is lifted text with 32-bit object offsets: source guard only, the rest is bigI_t30_ldc_pad.spec
ldc = fn("ldc_pad_event_handle")


def ldc_ok(t):
	t = t[t.index("case TX_ISP_FRAME_EVENT_STREAM_ON:"):t.index("case TX_ISP_FRAME_EVENT_STREAM_OFF:")]
	return "return 0;\n            }\n            buf = " not in t and "return -ENOMEM;" in t and "+ 0x1bc) = 0;" in t and \
		"+ 0x178) = TX_ISP_T30_MODULE_INIT;" in t and t.count("= TX_ISP_ABI_PADSTATE_LINKED;") == 2


if not ldc_ok(ldc) or "vic + TX_ISP_T30_VIC_CONTROL) != 0)\n" in open(F30).read() or "val = tx_isp_t30_vic_wait_idle(vic);\n\t\tif (val) {" not in fn("tx_isp_vic_start"):
	sys.exit("t30_bounded_waits_2063_host: FAIL (LDC / VIC start text)")
for old, new in (("return -ENOMEM;", "return 0;"), ("+ 0x1bc) = 0;", "+ 0x1bc) = buf;"), ("+ 0x178) = TX_ISP_T30_MODULE_INIT;", "+ 0x178) = 4;")):
	if old not in ldc or ldc_ok(ldc.replace(old, new)):
		sys.exit("t30_bounded_waits_2063_host: LDC mutant survived: " + old)
main("t30_bounded_waits_2063_host", lambda t: SRC.replace("@@", t), text, [
	("VIC without a time limit", "if (time_after(jiffies, end))", "if (0)"),
	("VIC state 4 after a failed start (OEM)", "if (!ret)\n\t\t\tvic_dev->state = 4;", "vic_dev->state = 4;"),
	("input port without a limit", "if (!left--) {", "if (0) {"),
	("0x130 timeout ignored", "if (tx_isp_t30_wait_input_port_idle(0x130)) {", "if (tx_isp_t30_wait_input_port_idle(0x130) && 0) {"),
	("0x134 not waited for", "tx_isp_t30_wait_input_port_idle(0x134);", "while (APICAL_READ_32(0x134) & 7) ;"),
	("missing table loops (OEM)", "if (WARN_ONCE(!entry,", "while (!entry) cpu_relax();\n\tif (WARN_ONCE(!entry,"),
	("NCU no buffers = 0 (OEM)", "ret = -EINVAL;\t", ""),
	("NCU no ispmem = 0 (OEM)", "ret = -ENOMEM;", ""),
	("NCU keeps the freed block", "ncu->buf_addr = 0;", ""),
])
