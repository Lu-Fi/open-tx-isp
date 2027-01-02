/* SPDX-License-Identifier: GPL-2.0 */
/* Reading the tuning file in the driver: include last, it renames functions of the kernel (7.x) */
#ifdef TX_ISP_T20_K7
/*
 * 7.x has no set_fs(): kernel_read() reads into a kernel buffer, the inode
 * hangs off f_path.
 */
typedef int mm_segment_t;
#define KERNEL_DS		0
#define get_fs()		0
#define set_fs(fs)		((void)(fs))
#define vfs_read(f, buf, n, pos)	kernel_read(f, buf, n, pos)
#define f_dentry		f_path.dentry
#endif
