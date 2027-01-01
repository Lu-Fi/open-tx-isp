/* offs.c: offsets of the kernel structures the flow tests touch, compiled with the target kernel's own config
 * (build_ko.sh reads the "@@name value" lines from the assembler output) */
#include <linux/module.h>
#include <linux/version.h>
#include <linux/platform_device.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/seq_file.h>
#include <linux/dcache.h>
#include <linux/interrupt.h>
#include <linux/workqueue.h>
#include <linux/i2c.h>
#include <linux/sched.h>
#include <linux/cdev.h>
#include <linux/semaphore.h>
#ifdef FLOW_COMMON
#include <mach/platform.h>
#include <mach/txx-funcs.h>
#endif
#define O(n, v) asm volatile("\n@@" n " %0" : : "i" ((int)(v)))
#define F(t, m) O(#t "." #m, __builtin_offsetof(struct t, m))
void flow_offsets(void)
{
	F(platform_device, name); F(platform_device, id); F(platform_device, dev); F(platform_device, num_resources);
	F(platform_device, resource); F(device, driver); F(i2c_driver, probe); F(i2c_driver, remove); F(i2c_driver, driver); F(i2c_driver, id_table); F(platform_driver, probe); F(platform_driver, remove); F(platform_driver, driver);
	F(device_driver, name); F(device, kobj.name); F(device, platform_data);
	F(resource, start); F(resource, end); F(resource, name); F(resource, flags); O("resource", sizeof(struct resource));
	F(miscdevice, name); F(miscdevice, fops); F(miscdevice, this_device); F(file, private_data); F(file, f_pos); F(file, f_flags); F(file, f_inode); F(file, f_path.dentry); F(dentry, d_name.name); F(dentry, d_inode); F(seq_file, private);
	F(file_operations, open); F(file_operations, release); F(file_operations, unlocked_ioctl); F(file_operations, mmap);
	F(work_struct, func); F(delayed_work, work); F(delayed_work, timer); F(inode, i_size); F(inode, i_rdev);
	F(i2c_client, addr); F(i2c_client, adapter); F(i2c_client, dev); F(module, name); O("module", sizeof(struct module));
	F(timer_list, function);
	F(cdev, ops); F(inode, i_cdev); F(device, devt); F(device, release); F(device, class); F(class, dev_release); F(semaphore, count); F(thread_info, preempt_count); F(file, f_op);
#if LINUX_VERSION_CODE < KERNEL_VERSION(3, 16, 0)
	F(i2c_client, driver);
#endif
#ifdef FLOW_COMMON
#include "common.h"
#endif
}
