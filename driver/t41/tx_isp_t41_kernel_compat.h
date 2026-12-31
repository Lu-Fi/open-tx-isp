/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Kernel API differences between the vendor 4.4.94 and mainline 7.x.
 * The driver is written with the 4.4 names; on 7.x they are mapped here.
 * Include it after all kernel headers.
 */
#ifndef __TX_ISP_T41_KERNEL_COMPAT_H__
#define __TX_ISP_T41_KERNEL_COMPAT_H__

#include <linux/version.h>
#include <linux/clk.h>
#include <linux/dma-mapping.h>
#include <linux/err.h>
#include <linux/fs.h>
#include <linux/i2c.h>
#include <linux/io.h>
#include <linux/proc_fs.h>
#include <linux/sched.h>
#include <linux/slab.h>
#include <linux/timer.h>
#include <linux/uaccess.h>

#define TX_ISP_T41_K7 (LINUX_VERSION_CODE >= KERNEL_VERSION(7, 0, 0))

#if TX_ISP_T41_K7
#include <linux/math64.h>
#include <linux/string.h>
#include <linux/timekeeping.h>
#include <linux/wait.h>
#include <asm/addrspace.h>

/* tx_isp_t41_compat.c */
void t41_compat_init(void);
void t41_compat_exit(void);
unsigned int tx_isp_t41_map_irq(unsigned int vendor_irq);
void tx_isp_t41_sync_phys(phys_addr_t paddr, size_t size,
			  enum dma_data_direction dir);
struct device *tx_isp_t41_dma_dev(void);
struct proc_dir_entry *jz_proc_mkdir(const char *name, ...);

/* gone from the kernel, still in the vendor ioctl ABI */
struct timeval {
	long tv_sec;
	long tv_usec;
};

typedef wait_queue_entry_t wait_queue_t;

/* the driver only takes the address of __div64_32 */
static inline uint32_t tx_isp_t41_div64_32(uint64_t *n, uint32_t base)
{
	return do_div(*n, base);
}

static inline size_t strlcpy(char *dst, const char *src, size_t size)
{
	ssize_t ret = strscpy(dst, src, size);

	return ret < 0 ? size : (size_t)ret;
}

#define PDE_DATA(inode) pde_data(inode)

/* XBurst2 with MXU3.1: always there on a T41 */
#define cpu_has_mxuv3 1

/* 4.4 set the I/O port base to KSEG1; 7.x leaves it unset (~0) */
#define mips_io_port_base CKSEG1

typedef unsigned long mm_segment_t;
#define KERNEL_DS 0UL
#define get_fs() 0UL
#define set_fs(segment) do { (void)(segment); } while (0)

static inline void do_gettimeofday(struct timeval *tv)
{
	struct timespec64 now;

	ktime_get_real_ts64(&now);
	tv->tv_sec = (long)now.tv_sec;
	tv->tv_usec = now.tv_nsec / NSEC_PER_USEC;
}

static inline void getrawmonotonic64(struct timespec64 *ts)
{
	ktime_get_raw_ts64(ts);
}

#define T41_TIMER_ARG struct timer_list *

/* 4.4 returns NULL on failure, 7.x an error pointer */
static inline struct i2c_client *
t41_compat_i2c_new_device(struct i2c_adapter *adap,
			  struct i2c_board_info const *info)
{
	struct i2c_client *client = i2c_new_client_device(adap, info);

	return IS_ERR(client) ? NULL : client;
}
#define i2c_new_device(adap, info) t41_compat_i2c_new_device(adap, info)

/*
 * The driver passes gfp flags as 4.4 numbers (0x24000c0 = GFP_KERNEL).
 * Bit 25 is __GFP_KSWAPD_RECLAIM there and no flag here; taken as is, the
 * allocation would run without reclaim.
 */
static inline gfp_t t41_compat_gfp(gfp_t flags)
{
	u32 old = (__force u32)flags;

	if (!(old & 0x02000000U))
		return flags;
	return ((old & 0x00400000U) ? GFP_KERNEL : GFP_ATOMIC) |
	       ((old & 0x00008000U) ? __GFP_ZERO : 0);
}

#undef __kmalloc
#define __kmalloc(size, flags) kmalloc(size, t41_compat_gfp(flags))
#define __ioremap(offset, size, flags) ioremap(offset, size)
#define __iounmap(addr) iounmap(addr)
#define probe_kernel_read(dst, src, size) copy_from_kernel_nofault(dst, src, size)
#define vfs_write(file, buf, count, pos) kernel_write(file, buf, count, pos)
#define setup_timer(timer, fn, data) timer_setup(timer, fn, data)
#define del_timer_sync(timer) timer_delete_sync(timer)
#define t41_compat_sched_fifo() sched_set_fifo(current)

static __always_inline int t41_compat_read(struct file *file, void *buf, size_t count,
				  loff_t *pos)
{
	return kernel_read(file, buf, count, pos);
}

#else /* 4.4.94 */

static inline void t41_compat_init(void) {}
static inline void t41_compat_exit(void) {}
#define tx_isp_t41_map_irq(irq) (irq)

#define T41_TIMER_ARG unsigned long

static __always_inline void t41_compat_sched_fifo(void)
{
	struct sched_param param = { .sched_priority = 99 };

	sched_setscheduler(current, SCHED_FIFO, &param);
}

static __always_inline int t41_compat_read(struct file *file, void *buf, size_t count,
				  loff_t *pos)
{
	int got = kernel_read(file, *pos, buf, count);

	if (got > 0)
		*pos += got;
	return got;
}
#endif

#endif
