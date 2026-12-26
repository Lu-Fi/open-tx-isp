#!/usr/bin/env python3
# t30_core_small_2069_host.py   (Lu-Fi/openimp #2069)
# Real function texts on the host: tx_isp_csi_remove pulses CSI2_RESETN (OEM 0x140..0x15c, two writes), private_i2c_del_driver
# drops the sensor attribute only for the module that owns it, ispcore_pad_event_handle answers 0 for a missing or an
# undefined pad on every event (OEM first test), mscaler_sync_sensor_attr does not unlock a mutex it never took.
import sys
from t30_host_model import KSTUB, fn, main

SRC = KSTUB + r"""
struct resource { long start; }; struct platform_device { int x; }; struct i2c_driver { int x; };
struct tx_isp_t30_subdev { void *base; }; struct tx_isp_t30_csi_device { struct tx_isp_t30_subdev sd; void *phy_base; struct resource *phy_res; };
static struct tx_isp_t30_csi_device csd; static unsigned regs[8], wr[8]; static int nw, dels; static void *dump_csd;
#define private_platform_get_drvdata(p) (&csd.sd)
#define private_platform_set_drvdata(p, d) ((void)0)
#define private_iounmap(p) ((void)0)
#define release_mem_region(a, b) ((void)0)
#define resource_size(r) 0
#define tx_isp_subdev_deinit(s) ((void)0)
#define kfree(p) ((void)0)
static unsigned readl(void *a) { return *(unsigned *)a; } static void writel(unsigned v, void *a) { *(unsigned *)a = v; wr[nw++ & 7] = v; }
#define preempt_disable() ((void)0)
#define preempt_enable() ((void)0)
static char mod_a[64], mod_b[64];
static void *__module_address(unsigned long a) { return a >= (unsigned long)mod_a && a < (unsigned long)mod_a + 64 ? mod_a : a >= (unsigned long)mod_b && a < (unsigned long)mod_b + 64 ? mod_b : NULL; }
struct tx_isp_t30_core_sensor_view { unsigned long sensor_attr; }; static struct tx_isp_t30_core_sensor_view cv; static void *ispcore;
static void i2c_del_driver(struct i2c_driver *d) { dels++; }
enum { TX_ISP_FRAME_EVENT_GET_FORMAT = 1, TX_ISP_FRAME_EVENT_QUEUE_BUFFER, TX_ISP_T30_FRAME_EVENT_FREE_BUFFER, TX_ISP_T30_FRAME_EVENT_SET_BANKS, TX_ISP_FRAME_EVENT_SET_FORMAT, TX_ISP_FRAME_EVENT_STREAM_ON, TX_ISP_FRAME_EVENT_STREAM_OFF };
#define TX_ISP_T30_PADLINK_LFB 32
#define TX_ISP_T30_DMA_WRITE_MAX_BANKS 5
#define min_t(t, a, b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
struct tx_isp_t30_frame_buffer { int x; }; struct tx_isp_t30_core_output_channel { u32 usingbanks; }; struct tx_isp_t30_subdev_pad { u8 type; struct { u32 flag; } link; void *priv; };
static int calls; static int hit(void *p) { calls++; return 7; }
#define tx_isp_t30_ispcore_get_format(p, d) hit(p)
#define tx_isp_t30_ispcore_fifo_event(p, v, d) hit(p)
#define tx_isp_t30_ispcore_set_format(p, d) hit(p)
#define tx_isp_t30_ispcore_stream_on(p) hit(p)
#define ispcore_frame_channel_streamoff_isra_0(p) hit((void *)(p))
@@
int main(void)
{
	static struct tx_isp_t30_subdev_pad pad; static struct tx_isp_t30_core_output_channel ch; int e, r; static u32 banks = 9; struct platform_device pd;
	regs[4] = 0x71; csd.sd.base = regs; tx_isp_csi_remove(&pd);
	CK(nw == 2 && wr[0] == 0x70 && wr[1] == 0x71, "CSI reset pulse: %d writes, %x %x", nw, wr[0], wr[1]);
	private_i2c_del_driver((void *)mod_a); CK(dels == 1, "no core");
	ispcore = &cv; cv.sensor_attr = (unsigned long)&mod_a[8];
	private_i2c_del_driver((void *)&mod_b[4]); CK(cv.sensor_attr && dels == 2, "another sensor driver drops the attribute of the active sensor");
	private_i2c_del_driver((void *)&mod_a[4]); CK(!cv.sensor_attr && dels == 3, "own driver leaves the attribute behind");
	private_i2c_del_driver((void *)&mod_a[4]); CK(dels == 4, "no attribute");
	for (e = 0; e <= 8; e++) { r = ispcore_pad_event_handle(0, e, (uintptr_t)&banks); CK(r == 0 && !calls, "NULL pad, event %d: %d", e, r); }
	pad.priv = &ch; for (e = 0; e <= 8; e++) { r = ispcore_pad_event_handle((uintptr_t)&pad, e, (uintptr_t)&banks); CK(r == 0 && !calls && !ch.usingbanks, "undefined pad, event %d: %d", e, r); }
	pad.type = 2; for (e = 1; e <= 7; e++) { calls = 0; r = ispcore_pad_event_handle((uintptr_t)&pad, e, (uintptr_t)&banks); CK(r == (e == 4 ? 0 : 7) && calls == (e != 4), "output pad, event %d: %d", e, r); }
	CK(ch.usingbanks == 5, "banks %u", ch.usingbanks);
	return !!bad;
}
"""
if "mutex" in fn("mscaler_sync_sensor_attr"):
	sys.exit("t30_core_small_2069_host: FAIL (mscaler_sync_sensor_attr unlocks a mutex it never took)")
main("t30_core_small_2069_host", lambda t: SRC.replace("@@", t), "\n".join(fn(x) for x in ("tx_isp_csi_remove", "private_i2c_del_driver", "ispcore_pad_event_handle")), [
	("one write, no pulse (old code)", "writel(value & ~BIT(0), sd->base + 0x10);", ""),
	("reset stays low", "writel(value | BIT(0), sd->base + 0x10);", ""),
	("attribute always dropped (old code)", "if (own)", "if (core)"),
	("attribute never dropped", "if (own)", "if (0)"),
	("undefined pad (old code)", "if (!pad || !pad->type)", "if (!pad)"),
	("stream-off lost", "if (value == TX_ISP_FRAME_EVENT_STREAM_OFF)", "if (0)"),
])
