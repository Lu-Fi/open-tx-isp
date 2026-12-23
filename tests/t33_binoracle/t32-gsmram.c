/* SPDX-License-Identifier: GPL-2.0 */
/*
 * binary oracle, block "t32-gsmram": tisp_gsm_read_ram (0x8dafc) / tisp_gsm_interrupt_hist (0x8dc28) of the vendor
 * tx-isp-t32.ko vs t32_gsm_read_ram / t32_gsm_interrupt_hist (driver/t32/tx_isp_t32_gsm.h).  The RAM port writes go
 * out directly through system_reg_write (the wr callback, as tx_isp_t32_afgsm.c drv_wr), so the call order of the
 * writes and the 512 reads is compared; the queued acknowledge is flushed after the call as the driver does
 * (flush(w, t32_afg_irq(..))).  openimp #1847 (red before the fix: arm writes after the reads).
 */
#include <stdint.h>
#include <string.h>
#ifndef T32_HOST_U64
#define T32_HOST_U64
typedef uint64_t u64;
#endif
#include "tx_isp_t32_tp.h"
#include "tx_isp_t32_gsm.h"

extern u32 system_reg_read(u32 reg);
extern void system_reg_write(u32 reg, u32 val);
extern void tisp_reg_write(u32 ch, u32 reg, u32 val);
extern int tisp_event_push(u32 ch, const void *ev);

u8 cfgMode;
u32 gsm_count[4], s_gsm_hist1[256], s_gsm_hist0[256];
static struct t32_gsm_ram bo_ram;
static struct t32_front_write bo_w[16];

static void op_push(u8 ch, const struct t32_gsm_event *ev) { tisp_event_push(ch, ev); }

static void finish(u32 ch, unsigned int n)
{
	unsigned int i;

	for (i = 0; i < n; i++) {
		if (bo_w[i].reg == T32_GSM_REG_ACK)
			tisp_reg_write(ch, bo_w[i].reg, bo_w[i].val);
		else
			system_reg_write(bo_w[i].reg, bo_w[i].val);
	}
	memcpy(s_gsm_hist1, bo_ram.ram_b, sizeof(bo_ram.ram_b));
	memcpy(s_gsm_hist0, bo_ram.ram_a, sizeof(bo_ram.ram_a));
}

static void start(void)
{
	memcpy(bo_ram.ram_b, s_gsm_hist1, sizeof(bo_ram.ram_b));
	memcpy(bo_ram.ram_a, s_gsm_hist0, sizeof(bo_ram.ram_a));
}

void bo_tisp_gsm_read_ram(void)
{
	start();
	t32_gsm_read_ram(&bo_ram, system_reg_read, system_reg_write);
	finish(0, 0);
}

u32 bo_tisp_gsm_interrupt_hist(u32 ch)
{
	unsigned int n = 0;
	u32 r;

	start();
	r = t32_gsm_interrupt_hist(&bo_ram, (u8)ch, system_reg_read, system_reg_write, op_push, bo_w, &n);
	finish(ch, n);
	return r;
}
