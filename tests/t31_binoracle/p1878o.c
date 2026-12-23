/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p1878o": tisp_ae_algo_open_fill (driver/t31/tx_isp_tuning.c, extracted) vs the AE
 * library open of the vendor tx-isp-t31.ko, tx_isp_unlocked_ioctl 0xe5ac with command 0x800456dd (from 0xf7f8;
 * openimp #1878).  The vendor reaches the sensor attribute through file -> private data (+112) -> +44 -> core
 * device (+212) -> attribute pointer (+288), frame-rate word (+300), WDR flag (+380); bo_ae_open walks the same
 * chain and repeats the vendor's calls around the fill (test glue), so the 128 bytes handed to the user copy are
 * what is compared.  The attribute struct below has the vendor's offsets; the driver pins the same four offsets
 * with BUILD_BUG_ON in tx_isp_set_ae_algo_open.  The exponent runs for real on both sides (vendor
 * private_math_exp2, ours tisp_math_exp2 = t31_vendor_exp2_u32). */
#include <stdint.h>
#include <stddef.h>
#include "tx_isp_t31_fixvendor.h"
typedef uint32_t u32;
#define tisp_math_exp2(v, s, b) t31_vendor_exp2_u32(v, s, b)
struct tx_isp_sensor_attribute {
	uint8_t pad0[156];
	unsigned int again;			/* 156 */
	uint8_t pad1[12];
	unsigned int integration_time;		/* 172 */
	uint8_t pad2[44];
	unsigned int integration_time_short;	/* 220 */
	unsigned int max_again_short;
	unsigned int again_short;		/* 228 */
};
extern uint32_t system_reg_read(u32 reg);
extern void *kmem_cache_alloc(void);
extern int private_copy_from_user(void *to, const void *from, unsigned long n);
extern int private_copy_to_user(void *to, const void *from, unsigned long n);
extern int tisp_ae_algo_init(int enable, void *attr);
extern void __init_waitqueue_head(void);
extern void private_kfree(void *p);
#include "t31_extract.h"
int bo_ae_open(uint32_t *file, uint32_t cmd, void *arg)
{
	uint32_t *priv = (uint32_t *)file[112 / 4];
	uint32_t *dev = (uint32_t *)((uint32_t *)priv[44 / 4])[212 / 4];
	uint32_t *buf = kmem_cache_alloc();

	(void)cmd;
	private_copy_from_user(buf, arg, 128);
	tisp_ae_algo_init(1, buf);
	tisp_ae_algo_open_fill(buf, (const struct tx_isp_sensor_attribute *)dev[288 / 4], dev[300 / 4],
			       dev[380 / 4] != 0);
	kmem_cache_alloc();
	kmem_cache_alloc();
	__init_waitqueue_head();
	private_copy_to_user(arg, buf, 128);
	private_kfree(buf);
	return 0;
}
