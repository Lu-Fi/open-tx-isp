/*
 * Force-included before the units of driver/t20 (fw_all.c) for the host build:
 * the few kernel types, constants and functions the unit uses.  Defining
 * TX_ISP_T20_KERNEL_H keeps the real kernel headers out.
 */
#define TX_ISP_T20_KERNEL_H
#include <stdint.h>
#include <stddef.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef unsigned long long u64;
typedef int16_t s16;
typedef int32_t s32;
typedef long long loff_t;
typedef long ssize_t;
#define bool int
#define true 1
#define false 0
#define __user
#define EINVAL 22
#define MODULE_PARM_DESC(name, value)
struct device { void *driver_data; };
struct platform_device { const char *name; int id; struct device dev; };
struct file { void *private_data; };
struct inode;
struct vm_area_struct;
struct seq_file;
struct resource;
struct file_operations { int opaque; };
extern void *memset(void *s, int c, size_t n);
extern void *memcpy(void *dest, const void *src, size_t n);
extern int memcmp(const void *a, const void *b, size_t n);
extern int printk(const char *fmt, ...);
extern void schedule(void);
#define KERN_EMERG "<0>"
#define KERN_ALERT "<1>"
#define KERN_CRIT "<2>"
#define KERN_ERR "<3>"
#define KERN_WARNING "<4>"
#define KERN_NOTICE "<5>"
#define KERN_INFO "<6>"
#define KERN_DEBUG "<7>"
#define KERN_CONT ""
#define __always_inline inline __attribute__((always_inline))
#define noinline __attribute__((noinline))
#define min_t(type, x, y) ({ type __x = (x); type __y = (y); __x < __y ? __x : __y; })
#define max_t(type, x, y) ({ type __x = (x); type __y = (y); __x > __y ? __x : __y; })
#define clamp_t(type, val, lo, hi) min_t(type, max_t(type, val, lo), hi)
#define min(x, y) ({ typeof(x) _a = (x); typeof(y) _b = (y); _a < _b ? _a : _b; })
#define max(x, y) ({ typeof(x) _a = (x); typeof(y) _b = (y); _a > _b ? _a : _b; })
#define clamp(v, lo, hi) min(max(v, lo), hi)
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define READ_ONCE(x) (*(volatile typeof(x) *)&(x))
#define ACCESS_ONCE(x) (*(volatile typeof(x) *)&(x))
#define HZ 100
static unsigned long jiffies;	/* openimp #2591 */
#define WRITE_ONCE(x, v) (*(volatile typeof(x) *)&(x) = (v))
#define barrier() __asm__ __volatile__("" ::: "memory")
#define likely(x) __builtin_expect(!!(x), 1)
#define unlikely(x) __builtin_expect(!!(x), 0)
#define offsetof(t, m) __builtin_offsetof(t, m)
#define BUILD_BUG_ON(c) ((void)sizeof(char[1 - 2 * !!(c)]))
#define abs(x) ({ int __a = (x); __a < 0 ? -__a : __a; })
#define BUG() t20fw_bug(__FILE__, __LINE__)
#define DIV_ROUND_UP(n, d) (((n) + (d) - 1) / (d))
#define local_irq_save(f) ((f) = 0)
#define local_irq_restore(f) ((void)(f))
void t20fw_bug(const char *file, int line) __attribute__((noreturn));
long long div64_s64(long long, long long);
unsigned long long div64_u64(unsigned long long, unsigned long long);
void usleep_range(unsigned long, unsigned long);
void udelay(unsigned long);
struct semaphore;
void sema_init(struct semaphore *sem, int val);
#include "../../driver/include/tx_isp/tx_isp_math.h"
#include "../../driver/include/tx_isp/tx_isp_modulation.h"
/* the firmware includes this in its kernel-tree block (#267) */
#include "../../driver/t20/tx_isp_t20_ae_max.h"
#include "../../driver/t20/tx_isp_t20_fsm.h"
/* module_param() takes the variable's address in the kernel build, so -Os
 * must not drop the (otherwise write-only) statistics variables here either */
#define module_param(name, type, perm) \
	static void *__t20fw_param_##name __attribute__((used)) = (void *)&(name)
#define module_param_named(pname, value, type, perm) \
	static void *__t20fw_param_##pname __attribute__((used)) = (void *)&(value)
#define module_param_array_named(pname, array, type, nump, perm) \
	static void *__t20fw_param_##pname __attribute__((used)) = (void *)&(array)
/* the names of the stock module, by which vdiff pairs the functions */
int32_t ae_roi_part_1(void *arg1, int32_t arg2, int32_t *arg3) __asm__("ae_roi.part.1");
int32_t apical_program_interrupt_event_part_0(int32_t arg1, int32_t arg2) __asm__("apical_program_interrupt_event.part.0");
int32_t awb_roi_part_2(void *arg1, int32_t arg2, int32_t *arg3) __asm__("awb_roi.part.2");
int32_t AWB_mesh_isra_1(uint32_t arg1, uint32_t arg2, int16_t *arg3, int16_t *arg4, void *arg5) __asm__("AWB_mesh.isra.1");
