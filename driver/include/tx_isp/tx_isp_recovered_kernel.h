#ifndef TX_ISP_RECOVERED_KERNEL_H
#define TX_ISP_RECOVERED_KERNEL_H

/*
 * Kernel-tree compatibility glue shared by the monolithic recovered drivers.
 *
 * Include this after the Linux and architecture headers in a
 * REGTRACE_KERNEL_TREE_BUILD translation unit. Kernel-version-specific
 * includes and private_* wrapper ABIs deliberately remain in the SoC driver.
 */

#ifndef __regtrace_stringify
#define __regtrace_stringify_1(x) #x
#define __regtrace_stringify(x) __regtrace_stringify_1(x)
#endif
#ifndef str
#define str(x) __regtrace_stringify(x)
#endif

#ifndef REGTRACE_IOREMAP_UNCACHED
#ifdef _CACHE_UNCACHED
#define REGTRACE_IOREMAP_UNCACHED _CACHE_UNCACHED
#else
#define REGTRACE_IOREMAP_UNCACHED 0
#endif
#endif
#ifndef REGTRACE_IOREMAP_CACHED
#ifdef _CACHE_CACHABLE_NONCOHERENT
#define REGTRACE_IOREMAP_CACHED _CACHE_CACHABLE_NONCOHERENT
#else
#define REGTRACE_IOREMAP_CACHED 0
#endif
#endif
#ifndef IOREMAP_NORMAL
#define IOREMAP_NORMAL REGTRACE_IOREMAP_UNCACHED
#endif
#ifndef IOREMAP_NOCACHE
#define IOREMAP_NOCACHE REGTRACE_IOREMAP_UNCACHED
#endif
#ifndef IOREMAP_CACHE
#define IOREMAP_CACHE REGTRACE_IOREMAP_CACHED
#endif
#ifndef IOREMAP_WC
#define IOREMAP_WC REGTRACE_IOREMAP_UNCACHED
#endif
#ifndef IOREMAP_WT
#define IOREMAP_WT REGTRACE_IOREMAP_UNCACHED
#endif

extern int jzgpio_set_func(int port, int func, unsigned long pins, ...);

#if defined(__mips__) || defined(CONFIG_MIPS)
#ifndef c0_hwrena
#define c0_hwrena 7
#endif
#ifndef c0_status
#define c0_status 12
#endif
#ifndef mtc0
#define mtc0(val, reg) \
	__asm__ volatile ("mtc0 %0, $" str(reg) :: "r"(val) : "memory")
#endif
#ifndef mfc0
#define mfc0(reg) ({ \
	int __regtrace_mfc0_value; \
	__asm__ volatile ("mfc0 %0, $" str(reg) \
		: "=r"(__regtrace_mfc0_value)); \
	__regtrace_mfc0_value; \
})
#endif
#endif /* __mips__ || CONFIG_MIPS */

#ifndef REGTRACE_SYNC_IOB
#if defined(__mips__) || defined(CONFIG_MIPS)
#define REGTRACE_SYNC_IOB() \
	__asm__ volatile ("lui $3,0xa000\n\tsync\n\tlw $0,0($3)" \
			  ::: "memory", "$3")
#else
#define REGTRACE_SYNC_IOB() barrier()
#endif
#endif

static inline void _sync(void)
{
	REGTRACE_SYNC_IOB();
}

static inline void trap(int code)
{
	(void)code;
}

#endif /* TX_ISP_RECOVERED_KERNEL_H */
