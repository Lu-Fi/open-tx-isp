/*
 * Debug-only time counters per work item and interrupt handler (openimp #1322).
 *
 * OFF by default: the macros below are the plain kernel declarations, so a normal build gives
 * the same objects.  Build with TX_ISP_WTIME=1 (make ... TX_ISP_WTIME=1; the Kbuild adds
 * -DTX_ISP_WTIME) to wrap every work function and the ISP / VIC / IVDC interrupt handlers with
 * a ktime_get() pair.  Read: cat /sys/module/tx_isp_t33/parameters/wtime (or tx_isp_t32),
 * reset: echo 0 > the same file.  Columns: calls, summed / max wall time in ns, voluntary and
 * involuntary context switches inside the item (a work that sleeps has nvcsw > 0: its wall time
 * is then more than its CPU time).  The "isp-src" lines count the isp-m0 entries per status
 * register / bit and the combination of non-zero status registers per entry.
 */
#ifndef TX_ISP_T32_WTIME_H
#define TX_ISP_T32_WTIME_H

#ifdef TX_ISP_WTIME
#include <linux/workqueue.h>
#include <linux/interrupt.h>
#include <linux/ktime.h>
#include <linux/sched.h>

struct t32_wt {
	const char *name;
	struct t32_wt *next;
	u32 calls, max_ns, nvcsw, nivcsw;
	u64 ns;
	bool reg;
};

void t32_wt_add(struct t32_wt *s, ktime_t t0, unsigned long nv0, unsigned long niv0);
void t32_wt_isp_src(u32 sta, u32 done, u32 s2, u32 msca, u32 s3, u32 s4, u32 s5);

#define T32_WT_DECLARE_WORK(n, f)							\
	static struct t32_wt f##_wts = { .name = #f };					\
	static void f##_wtw(struct work_struct *w)					\
	{										\
		ktime_t t0 = ktime_get();						\
		unsigned long v = current->nvcsw, iv = current->nivcsw;			\
		f(w);									\
		t32_wt_add(&f##_wts, t0, v, iv);					\
	}										\
	static DECLARE_WORK(n, f##_wtw)

/* T32_WT_IRQ_DEFINE(handler) after the handler, request_irq(.., T32_WT_IRQ(handler), ..) */
#define T32_WT_IRQ_DEFINE(f)								\
	static struct t32_wt f##_wts = { .name = #f };					\
	static irqreturn_t f##_wti(int irq, void *dev)					\
	{										\
		ktime_t t0 = ktime_get();						\
		irqreturn_t r = f(irq, dev);						\
		t32_wt_add(&f##_wts, t0, current->nvcsw, current->nivcsw);		\
		return r;								\
	}
#define T32_WT_IRQ(f) f##_wti
#define T32_WT_ISP_SRC(sta, done, s2, msca, s3, s4, s5) t32_wt_isp_src(sta, done, s2, msca, s3, s4, s5)

#else

#define T32_WT_DECLARE_WORK(n, f) static DECLARE_WORK(n, f)
#define T32_WT_IRQ_DEFINE(f)
#define T32_WT_IRQ(f) f
#define T32_WT_ISP_SRC(sta, done, s2, msca, s3, s4, s5) do { } while (0)

#endif
#endif
