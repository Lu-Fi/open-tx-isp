/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, blocks "t32-subdev" / "t32-subdevuw": tx_isp_subdev_init (0x1a968, with the inlined
 * tx_isp_subdev_device_init) and tx_isp_subdev_deinit (0x1af90) of the vendor tx-isp-t32.ko vs t32_tx_subdev_init
 * (driver/t32/tx_isp_t32_txsubdev.h) and t32_tx_subdev_deinit (tx_isp_t32_txmisc.h) with the vendor calling
 * convention (openimp #539).
 * tx_isp_module_init (0x1a888) runs on both sides (the vendor module has a second, local tx_isp_module_init, so
 * the name cannot be trapped); it stores the address of tx_isp_notify.  The other module functions the vendor
 * calls (tx_isp_module_deinit, tx_isp_request_irq, tx_isp_free_irq, isp_subdev_init_clks,
 * isp_subdev_release_clks) and the kernel wrappers are recorded calls on both sides: our inline twins of the
 * three tx_isp_* callees are redirected to externs of the vendor's names below (they have their own proofs).
 * isp_printf is recorded with level, the first bytes of the format and of the function name, and the line number.
 */
#include <stdint.h>
#include <string.h>
#include <stdarg.h>
#include "tx_isp_t32_txos.h"
#include "tx_isp_t32_txirq.h"
#include "tx_isp_t32_txcore.h"

extern void tx_isp_module_deinit(u32 sd);
extern int tx_isp_request_irq(u32 pdev, u32 info);
extern void tx_isp_free_irq(u32 info);
#define t32_tx_isp_module_deinit	tx_isp_module_deinit
#define t32_tx_isp_request_irq		tx_isp_request_irq
#define t32_tx_isp_free_irq		tx_isp_free_irq
#include "tx_isp_t32_txsubdev.h"
#include "tx_isp_t32_txmisc.h"

extern int isp_printf(u32 level, const char *fmt, u32 a, u32 b);
extern u32 private_platform_get_resource(u32 pdev, u32 type, u32 n);
extern u32 private_request_mem_region(u32 start, u32 n, u32 name);
extern u32 private_ioremap(u32 start, u32 n);
extern void private_iounmap(u32 a);
extern void private_release_mem_region(u32 start, u32 n);
extern int isp_subdev_init_clks(u32 sd, u32 clks);
extern void isp_subdev_release_clks(u32 sd);
extern u32 private_kmalloc(u32 n, u32 flags);
extern void private_kfree(u32 p);
extern void private_misc_deregister(u32 misc);

u32 t32_tx_core_sd;

int strcmp(const char *a, const char *b)
{
	while (*a && *a == *b) {
		a++;
		b++;
	}
	return (int)(u8)*a - (int)(u8)*b;
}

void t32_tx_os_isp_printf(u32 level, const char *fmt, ...)
{
	va_list ap;
	u32 a, b;

	va_start(ap, fmt);
	a = va_arg(ap, u32);		/* function name */
	b = va_arg(ap, u32);		/* line */
	va_end(ap);
	isp_printf(level, fmt, a, b);
}

u32 t32_tx_os_platform_get_resource(u32 pdev, u32 type, u32 n)
{
	return private_platform_get_resource(pdev, type, n);
}

u32 t32_tx_os_request_mem_region_u(u32 start, u32 n, u32 name)
{
	return private_request_mem_region(start, n, name);
}

u32 t32_tx_os_ioremap(u32 start, u32 n)
{
	return private_ioremap(start, n);
}

void t32_tx_os_iounmap(u32 a)
{
	private_iounmap(a);
}

void t32_tx_os_release_mem_region(u32 start, u32 n)
{
	private_release_mem_region(start, n);
}

int t32_tx_os_init_clks(u32 sd, u32 clks)
{
	return isp_subdev_init_clks(sd, clks);
}

void t32_tx_os_release_clks(u32 sd)
{
	isp_subdev_release_clks(sd);
}

u32 t32_tx_os_kmalloc(u32 n, u32 flags)
{
	return private_kmalloc(n, flags);
}

void t32_tx_os_kfree(u32 p)
{
	private_kfree(p);
}

void t32_tx_os_memset(u32 a, u32 c, u32 n)
{
	memset(T32_TX_P(a), (int)c, n);
}

void t32_tx_os_misc_deregister(u32 misc)
{
	private_misc_deregister(misc);
}

int bo_tx_isp_subdev_init(u32 pdev, u32 sd, u32 ops)
{
	return t32_tx_subdev_init(pdev, sd, ops);
}

void bo_tx_isp_subdev_deinit(u32 sd)
{
	t32_tx_subdev_deinit(sd);
}
