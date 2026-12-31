// SPDX-License-Identifier: GPL-2.0
/*
 * What the vendor 4.4 kernel gave the T41 driver and mainline 7.x does not:
 * clock names, IRQ numbers, /proc/jz, the MXU3 bracket, cache syncs of rmem.
 * Built for 7.x only (Kbuild); the 4.4 module does not contain it.
 */

#include <asm/addrspace.h>
#include <asm/hazards.h>
#include <asm/mipsregs.h>
#include <dt-bindings/clock/ingenic,t41-cgu.h>
#include <linux/clk-provider.h>
#include <linux/clk.h>
#include <linux/clkdev.h>
#include <linux/dma-mapping.h>
#include <linux/io.h>
#include <linux/irqdomain.h>
#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_irq.h>
#include <linux/preempt.h>
#include <linux/proc_fs.h>
#include <linux/sched.h>
#include <linux/vmalloc.h>
#include <linux/completion.h>
#include <linux/mutex.h>
#include <linux/spinlock.h>
#include <linux/wait.h>
#include "rmem_cache.h"
#include "tx_isp_t41_kernel_compat.h"

static const struct {
	const char *name;
	unsigned int id;
} tx_isp_t41_clk_map[] = {
	{ "gate_isp", T41_CLK_ISPM },
	{ "gate_csi", T41_CLK_MIPI_CSI },
	{ "div_ispm", T41_CLK_ISPM },
	{ "div_isps", T41_CLK_ISPS },
	{ "div_ispa", T41_CLK_ISPA },
	{ "gate_ivdc", T41_CLK_IVDC },
	{ "div_ldc", T41_CLK_LDC },
	{ "gate_ldc", T41_CLK_LDC },
	{ "gate_ispm", T41_CLK_ISPM },
	{ "gate_isps", T41_CLK_ISPS },
	{ "gate_ispa", T41_CLK_ISPA },
	/* Vendor flow: clk_set_parent(mux_ispm, vpll), mux_isps/mux_ispa to
	 * sclka, then the rates (300/550/550 MHz -> 270/368/368 MHz as on 4.4). */
	{ "mux_ispm", T41_CLK_ISPM },
	{ "mux_isps", T41_CLK_ISPS },
	{ "mux_ispa", T41_CLK_ISPA },
	{ "vpll", T41_CLK_VPLL },
	{ "mpll", T41_CLK_MPLL },
	{ "sclka", T41_CLK_SCLKA },
};

static struct clk *tx_isp_t41_clk_from_id(unsigned int id)
{
	struct device_node *np;
	struct of_phandle_args args = {
		.args_count = 1,
		.args = { id },
	};
	struct clk *clk;

	np = of_find_compatible_node(NULL, NULL, "ingenic,t41-cgu");
	if (!np)
		return ERR_PTR(-ENODEV);
	args.np = np;
	clk = of_clk_get_from_provider(&args);
	of_node_put(np);
	return clk;
}

/* devm_clk_get() by vendor name needs real clkdev lookups. */
static struct clk_lookup *tx_isp_t41_clk_lookup[ARRAY_SIZE(tx_isp_t41_clk_map)];

static void tx_isp_t41_clk_lookups_init(void)
{
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(tx_isp_t41_clk_map); i++) {
		struct clk *clk = tx_isp_t41_clk_from_id(tx_isp_t41_clk_map[i].id);

		if (IS_ERR(clk)) {
			pr_err("tx-isp: no clock %s: %ld\n",
			       tx_isp_t41_clk_map[i].name, PTR_ERR(clk));
			continue;
		}
		tx_isp_t41_clk_lookup[i] =
			clkdev_create(clk, tx_isp_t41_clk_map[i].name, NULL);
		clk_put(clk);
	}
}

static void tx_isp_t41_clk_lookups_exit(void)
{
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(tx_isp_t41_clk_map); i++) {
		if (tx_isp_t41_clk_lookup[i])
			clkdev_drop(tx_isp_t41_clk_lookup[i]);
		tx_isp_t41_clk_lookup[i] = NULL;
	}
}

unsigned int tx_isp_t41_map_irq(unsigned int vendor_irq)
{
	struct device_node *np;
	struct irq_domain *dom;
	unsigned int virq;

	/* The 4.4 vendor tree numbered the SoC IRQs as hwirq + 8. */
	if (vendor_irq < 8)
		return vendor_irq;
	np = of_find_compatible_node(NULL, NULL, "ingenic,t41-intc");
	if (!np)
		return vendor_irq;
	dom = irq_find_host(np);
	of_node_put(np);
	if (!dom)
		return vendor_irq;
	virq = irq_create_mapping(dom, vendor_irq - 8);
	return virq ? virq : vendor_irq;
}

static struct proc_dir_entry *tx_isp_t41_jz_root;

struct proc_dir_entry *tx_isp_get_jz_proc_root(void)
{
	if (!tx_isp_t41_jz_root)
		tx_isp_t41_jz_root = proc_mkdir("jz", NULL);
	return tx_isp_t41_jz_root;
}

struct proc_dir_entry *jz_proc_mkdir(const char *name, ...)
{
	return proc_mkdir(name, tx_isp_get_jz_proc_root());
}

void t41_compat_init(void)
{
	/* the recovered structs keep kernel objects in fields of their 4.4 size */
	BUILD_BUG_ON(sizeof(spinlock_t) != 4);
	BUILD_BUG_ON(sizeof(struct mutex) > 24);
	BUILD_BUG_ON(sizeof(struct completion) > 16);
	BUILD_BUG_ON(sizeof(wait_queue_head_t) > 12);

	tx_isp_t41_clk_lookups_init();
}

/* A reload creates /proc/jz and the clock lookups again. */
void t41_compat_exit(void)
{
	proc_remove(tx_isp_t41_jz_root);
	tx_isp_t41_jz_root = NULL;
	tx_isp_t41_clk_lookups_exit();
}

int jzgpio_set_func(int port, int func, unsigned long pins, ...)
{
	/* The T41 DT pinctrl states own the used pins. */
	(void)port;
	(void)func;
	(void)pins;
	return 0;
}

/*
 * #548: the vendor 4.4 kernel enables the MXU3 unit (Status.CU2) for the
 * bracket.  As an empty stub the first MXU3 instruction in kernel mode took
 * a coprocessor-unusable exception ("COP2: Unhandled kernel unaligned access
 * or invalid instruction" in t41_tmo_mxu3_chunk).  The mainline kernel keeps
 * no MXU3 state for user tasks (CU2 from user space is SIGILL), so there is
 * nothing to save: enable CU2 with preemption off and clear it again.
 */
void kernel_mxuv3_begin_partial(int mode)
{
	(void)mode;
	preempt_disable();
	set_c0_status(ST0_CU2);
	irq_enable_hazard();
}

void kernel_mxuv3_end(void)
{
	clear_c0_status(ST0_CU2);
	irq_disable_hazard();
	preempt_enable();
}

void warn_slowpath_null(const char *file, int line)
{
	(void)file;
	(void)line;
}

/*
 * Frame buffers live in rmem, outside of the kernel's RAM: they have no
 * struct page, which the DMA API dereferences.  The SDK's rmem helper knows
 * both kinds.
 */
void tx_isp_t41_sync_phys(phys_addr_t paddr, size_t size,
			  enum dma_data_direction dir)
{
	if (size && dir != DMA_NONE)
		rmem_cache_sync_for_device(tx_isp_t41_dma_dev(), paddr, size, dir);
}

void dma_cache_sync(void *dev, void *vaddr, size_t size,
		    enum dma_data_direction dir, ...)
{
	unsigned long va = (unsigned long)vaddr;
	size_t off, chunk;

	(void)dev;
	if (is_vmalloc_addr(vaddr)) {
		for (off = 0; off < size; off += chunk) {
			struct page *pg = vmalloc_to_page(vaddr + off);

			chunk = min_t(size_t, size - off,
				      PAGE_SIZE - offset_in_page(va + off));
			if (pg)
				tx_isp_t41_sync_phys(page_to_phys(pg) +
						     offset_in_page(va + off),
						     chunk, dir);
		}
		return;
	}
	if (va >= CKSEG0 && va < CKSEG1)
		tx_isp_t41_sync_phys(CPHYSADDR(va), size, dir);
}

int dma_alloc_from_coherent(void *dev, ssize_t size, void **vaddr,
			    dma_addr_t *dma_handle, ...)
{
	*vaddr = dma_alloc_coherent(dev, size, dma_handle, GFP_KERNEL);
	return *vaddr ? 0 : -ENOMEM;
}

int dma_release_from_coherent(void *dev, int order, ...)
{
	/* The recovered caller only has the handle and order here; the
	 * allocation path already keeps the CPU address for dma_free. */
	(void)dev;
	(void)order;
	return -ENOENT;
}

int __copy_user(void *to, const void *from, unsigned long n, ...)
{
	/* Recovered direct-copy token; the ioctl user-copy wrappers use the
	 * real copy_from_user()/copy_to_user() paths. */
	memcpy(to, from, n);
	return 0;
}
