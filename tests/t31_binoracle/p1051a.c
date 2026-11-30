/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p1051a": isp_tunning_read (driver/t31/tx_isp_tuning.c, extracted) vs the vendor module (openimp #1051).
 * struct file: the vendor reads f_flags at byte 28 (3.10 layout); copy_to_user is the callee __copy_user
 * (count 0 / 1 only: stock copies count bytes from the one-byte variable); tispPollValue is the same-named .bss byte on both sides. */
#include <stdint.h>
typedef uint32_t u32; typedef int32_t ssize_t; typedef uint32_t size_t; typedef int32_t loff_t;
#define EAGAIN 11
#define EFAULT 14
#define O_NONBLOCK 0x80
#define __user
struct file { char pad[28]; unsigned int f_flags; };
extern unsigned long __copy_user(void *to, const void *from, unsigned long n);
#define copy_to_user(t, f, n) __copy_user((t), (f), (n))	/* the stock kernel inlines might_sleep + access_ok */
#define clear_user(t, n) 0	/* stock copies kernel bytes behind the value; ours zeros them: not compared */
uint8_t tispPollValue;
#include "t31_extract.h"
ssize_t bo_isp_tunning_read(struct file *f, char *b, u32 count, loff_t *pos) { return isp_tunning_read(f, b, count, pos); }
