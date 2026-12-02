#include <tx-isp-common.h>
#include "tx-isp-interrupt.h"
#include <linux/irq.h>
#include <linux/interrupt.h>
#include <linux/moduleparam.h>

static unsigned int refcnt = 0;
#ifdef TX_ISP_NO_TRACE
#define isp_runtime_trace 0	/* TX_ISP_TRACE=n: traces compiled out */
#else
extern int isp_runtime_trace;
#endif
static unsigned int t20_top_irq_trace_count;
/* openimp #1123: top interrupts with only non-enabled sources latched */
static unsigned int t20_top_irq_none;
module_param(t20_top_irq_none, uint, 0444);
static void tx_isp_enable_irq(struct tx_isp_irq_device *irq_dev, int enable)
{
	volatile unsigned int reg;
	unsigned long flags;
	/* read-modify-write under slock, as in tx_isp_disable_irq() */
	spin_lock_irqsave(&irq_dev->slock, flags);
	reg = tx_isp_readl(irq_dev->base, TX_ISP_TOP_IRQ_ENABLE);
	reg |= enable;
	tx_isp_writel(irq_dev->base, TX_ISP_TOP_IRQ_ENABLE, reg);
	if(irq_dev->state == 0){
		irq_dev->state = 1;
		refcnt++;
		enable_irq(irq_dev->irq);
//		printk("mask=0x%08x enable=0x%08x\n", tx_isp_readl(irq_dev->base, TX_ISP_TOP_IRQ_MASK), reg);
//		printk("++ refcnt = %d ++\n",refcnt);
	}
	spin_unlock_irqrestore(&irq_dev->slock, flags);
}
static void tx_isp_disable_irq(struct tx_isp_irq_device *irq_dev, int enable)
{
	volatile unsigned int reg;
	unsigned long flags;
	spin_lock_irqsave(&irq_dev->slock, flags);
	reg = tx_isp_readl(irq_dev->base, TX_ISP_TOP_IRQ_ENABLE);
	reg &= ~enable;
	tx_isp_writel(irq_dev->base, TX_ISP_TOP_IRQ_ENABLE, reg);
	/*
	 * Vendor-equal (openimp #1123): the stock tx-isp-t10.ko
	 * tx_isp_disable_irq turns the Linux line off only when the whole
	 * TOP_IRQ_ENABLE becomes 0 (0x4944-0x4954: bnez on the new value,
	 * beqz on irq_dev->state, then disable_irq at 0x4978).  The APICAL
	 * critical sections clear only the ISP bits (0xffff) while the VIC
	 * bits stay set, so they never get here; in practice this is the
	 * probe-time disable of all sources, keeping the line off until
	 * vic_interrupts_enable().  disable_irq_nosync() instead of the
	 * vendor's synchronous disable_irq(): the latter may sleep for the
	 * threaded handler while slock is held; free_irq() synchronises at
	 * teardown.
	 */
	if (reg == 0 && irq_dev->state) {
		irq_dev->state = 0;
		refcnt--;
		disable_irq_nosync(irq_dev->irq);
	}
	spin_unlock_irqrestore(&irq_dev->slock, flags);
}
static void tx_isp_mask_irq(struct tx_isp_irq_device *irq_dev, int mask)
{
	volatile unsigned int reg;
	unsigned long flags;
	spin_lock_irqsave(&irq_dev->slock, flags);
	reg = tx_isp_readl(irq_dev->base, TX_ISP_TOP_IRQ_MASK);
	reg |= mask;
	tx_isp_writel(irq_dev->base, TX_ISP_TOP_IRQ_MASK, reg);
	spin_unlock_irqrestore(&irq_dev->slock, flags);
}
static void tx_isp_unmask_irq(struct tx_isp_irq_device *irq_dev, int mask)
{
	volatile unsigned int reg;
	unsigned long flags;
	spin_lock_irqsave(&irq_dev->slock, flags);
	reg = tx_isp_readl(irq_dev->base, TX_ISP_TOP_IRQ_MASK);
	reg &= ~mask;
	tx_isp_writel(irq_dev->base, TX_ISP_TOP_IRQ_MASK, reg);
	spin_unlock_irqrestore(&irq_dev->slock, flags);
}

static inline void tx_isp_clear_irq(struct tx_isp_irq_device *irq_dev, unsigned int clear)
{
	tx_isp_writel(irq_dev->base, TX_ISP_TOP_IRQ_CLR_1, clear);
}

static irqreturn_t isp_irq_handle(int this_irq, void *dev)
{
	tx_isp_device_t *ispdev = (tx_isp_device_t *)dev;
	struct tx_isp_media_pipeline *p = &ispdev->pipeline;
	struct tx_isp_irq_device *irqdev = ispdev->irq_dev;
	struct v4l2_subdev *sd = NULL;
	volatile unsigned int state, raw, pending, mask, enable;
	int index = 0;
	int ret = IRQ_HANDLED;
	irqreturn_t retval = IRQ_HANDLED;

	/* The line is requested before irq_dev is published (and a spurious
	 * or shared interrupt can arrive then); one compare per IRQ. */
	if (unlikely(!irqdev || !irqdev->base))
		return IRQ_NONE;

	mask = tx_isp_readl(irqdev->base, TX_ISP_TOP_IRQ_MASK);
	state = tx_isp_readl(irqdev->base, TX_ISP_TOP_IRQ_STA);
	enable = tx_isp_readl(irqdev->base, TX_ISP_TOP_IRQ_ENABLE);
	/*
	 * openimp #1090 (beyond vendor, approved 2026-12-01): only dispatch
	 * sources that are enabled.  The firmware's critical sections
	 * (system_hw_interrupts_disable) clear the ISP bits in
	 * TX_ISP_TOP_IRQ_ENABLE; the VIC frame-done source stays enabled and
	 * used to call the core ISR anyway, which then processed ISP events
	 * inside the section.  A disabled ISP source stays latched in the
	 * Apical status and is handled once the section re-enables it.  The
	 * vendor masks with ~mask only (same weakness).
	 *
	 * openimp #1123: that is only safe if TOP_IRQ_ENABLE gates the CPU
	 * line.  When a latched source outside the enable set is the only
	 * reason the line is up (raw != 0, pending == 0), nothing is acked
	 * (the ISP source stays latched for the section that re-enables it)
	 * and IRQ_NONE lets the kernel's spurious-IRQ accounting see it,
	 * instead of IRQ_HANDLED on a line nobody cleared (IRQ storm on this
	 * uniprocessor kernel).  raw == 0 keeps the vendor IRQ_HANDLED
	 * (tx-isp-t10.ko isp_irq_handle 0x4768: s2 = 1 returned always).
	 */
	raw = state & (~mask);
	pending = raw & enable;
	if (isp_runtime_trace && t20_top_irq_trace_count < 32)
		printk(KERN_INFO "T20TOPIRQ n=%u irq=%d enable=0x%x mask=0x%x state=0x%x pending=0x%x\n",
			t20_top_irq_trace_count, this_irq,
			enable, mask, state, pending);
	t20_top_irq_trace_count++;
	if(pending){
		tx_isp_clear_irq(irqdev, pending);
		while(index < TX_ISP_MAX_GRP_IDX && p->subdevs[index]){
			sd = p->subdevs[index];
			ret = v4l2_subdev_call(sd, core, interrupt_service_routine, pending, NULL);
			if(ret == IRQ_WAKE_THREAD)
				retval = IRQ_WAKE_THREAD;
			index++;
		}
	} else if (raw) {
		t20_top_irq_none++;
		return IRQ_NONE;
	}
	return retval;
}

extern irqreturn_t isp_irq_thread_handle(int this_irq, void *dev);
int tx_isp_request_irq(struct platform_device *pdev, tx_isp_device_t *ispdev)
{
	struct v4l2_device *v4l2_dev;
	struct resource *res;
	struct tx_isp_irq_device *irqdev;
	int irq;
	int ret = ISP_SUCCESS;

	if(!pdev || !ispdev){
		printk("%s[%d] the parameters are invalid!\n",__func__,__LINE__);
		ret = -EINVAL;
		goto exit;

	}
	v4l2_dev = &ispdev->v4l2_dev;
	irqdev = kzalloc(sizeof(*irqdev), GFP_KERNEL);
	if (!irqdev) {
		v4l2_err(v4l2_dev, "%s[%d] Failed to allocate irq device\n",__func__,__LINE__);
		ret = -ENOMEM;
		goto exit;
	}
	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	irq = platform_get_irq(pdev, 0);
	if (!res || irq <= 0) {
		v4l2_err(v4l2_dev, "%s[%d] Not enough platform resources",__func__,__LINE__);
		ret = irq < 0 ? irq : -ENODEV;
		goto err_resource;
	}

	res = request_mem_region(res->start,
			res->end - res->start + 1, dev_name(&pdev->dev));
	if (!res) {
		v4l2_err(v4l2_dev, "%s[%d] Not enough memory for resources\n", __func__,__LINE__);
		ret = -EBUSY;
		goto err_req_mem;
	}

	irqdev->base = ioremap(res->start, res->end - res->start + 1);
	if (!irqdev->base) {
		v4l2_err(v4l2_dev, "%s[%d] Unable to ioremap registers\n", __func__,__LINE__);
		ret = -ENXIO;
		goto err_ioremap;
	}

	spin_lock_init(&irqdev->slock);
//	tx_isp_mask_irq(irqdev, TX_ISP_TOP_IRQ_ALL);
//	ispdev->irq_dev = irqdev;

	irqdev->irq = irq;
	irqdev->res = res;
	irqdev->enable_irq = tx_isp_enable_irq;
	irqdev->disable_irq = tx_isp_disable_irq;
	irqdev->mask_irq = tx_isp_mask_irq;
	irqdev->unmask_irq = tx_isp_unmask_irq;
	irqdev->state = 1;
	/* Publish irq_dev and quiesce the block before the line is requested:
	 * the handler dereferences ispdev->irq_dev. */
	ispdev->irq_dev = irqdev;
	tx_isp_disable_irq(irqdev, TX_ISP_TOP_IRQ_ALL);
	tx_isp_unmask_irq(irqdev, TX_ISP_TOP_IRQ_ISP);

	/*
	 * openimp #1123: the disable of all sources above left state == 0
	 * (vendor: request first, then disable_irq).  Request the line
	 * without auto-enable so the kernel depth matches; the first
	 * vic_interrupts_enable() enables it, as in the vendor driver.
	 */
	if (!irqdev->state)
		irq_set_status_flags(irq, IRQ_NOAUTOEN);
	ret = request_threaded_irq(irq, isp_irq_handle, isp_irq_thread_handle, IRQF_ONESHOT, "isp", ispdev);
	irq_clear_status_flags(irq, IRQ_NOAUTOEN);
	if(ret){
		v4l2_err(v4l2_dev, "%s[%d] Failed to request irq(%d).\n", __func__,__LINE__, irq);
		ispdev->irq_dev = NULL;
		ret = -EINTR;
		goto err_req_irq;
	}
//	printk("^^ %s[%d] irq = %d ^^\n", __func__,__LINE__,irq);

	return ISP_SUCCESS;
err_req_irq:
	iounmap(irqdev->base);
err_ioremap:
	release_mem_region(res->start, res->end - res->start + 1);
err_req_mem:
err_resource:
	kfree(irqdev);
exit:
	return ret;
}

void tx_isp_free_irq(tx_isp_device_t *ispdev)
{
	struct tx_isp_irq_device *irqdev;
	struct resource *res;
	if(!ispdev || !ispdev->irq_dev){
		return;
	}
	irqdev = ispdev->irq_dev;
	res = irqdev->res;
	free_irq(irqdev->irq, ispdev);
	iounmap(irqdev->base);
	release_mem_region(res->start, res->end - res->start + 1);
	kfree(irqdev);
	ispdev->irq_dev = NULL;
}
