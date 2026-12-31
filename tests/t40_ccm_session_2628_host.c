/* SPDX-License-Identifier: GPL-2.0 */
/* Host part of check_t40_ccm_session_2628.sh: the CCM step of the T40 block init runs once per ISP session on a register
 * file that the core reset clears at the session end.  Linked without PIE: the driver keeps addresses in 32-bit words. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#define KERN_INFO ""
#define printk(...) do { } while (0)
#define ENOENT 2
#define ENOMEM 12
static uint32_t tparamsN, pstMainCcmOri_lit[26];
static uintptr_t stMainCcmOuter_lit;
struct mutex { int n; };
static struct mutex t40_ccm_state_lock;
#define mutex_lock(m) ((m)->n++ ? abort() : (void)0)
#define mutex_unlock(m) ((m)->n--)
static uint8_t outer_mem[452];
static uintptr_t private_vmalloc(uintptr_t n) { return n == sizeof(outer_mem) ? (uintptr_t)outer_mem : 0; }
static uint32_t regs[32];	/* 0xb000 .. 0xb07c */
static void t40_ccm_reg_write(uint32_t reg, uint32_t val)
{
	if (reg < 0xb000 || reg > 0xb07c)
		abort();
	regs[(reg - 0xb000) / 4] = val;
}
#include "pre.h"
#include "tx_isp_t40_ccm_conv.h"
#include "tx_isp_t40_ccm_chain.h"
#include "fn.h"

static int regtrace_enable_ccm = 1;
static uint32_t regtrace_ccm_ct = 4000;
static int ct_updates;
static void regtrace_ccm_main_ct_update_lit(uint32_t ct, int force) { (void)ct; (void)force; ct_updates++; }

static void session(void)
{
	memset(regs, 0, sizeof(regs));
	regs[0x18 / 4 + 2] = 0x10000100;	/* reset value of 0xb020 */
#include "call.h"
}

int main(void)
{
	uint8_t *nb = mmap((void *)0x10000000, 0x20000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	uint8_t *bank = nb + 0x10528;
	uint32_t first[32], i;
	int s, bad = 0;

	if (nb == MAP_FAILED)
		return 2;
	/* flag 1, limits 2 and 4, gains ff 00 ff 0f: the values of the lab camera in its first session */
	bank[0] = 1; bank[2] = 2; bank[4] = 4; bank[6] = 0xff; bank[7] = 0; bank[8] = 0xff; bank[9] = 0x0f;
	for (i = 0; i < 6 * 9; i++)
		bank[0x0c + 4 * i + 1] = i % 9 % 4 ? 0 : 4;
	for (i = 0; i < 3; i++)
		bank[0xe5 + 2 * i] = (uint8_t)(10 + 6 * i);
	for (i = 0; i < 9; i++) {
		bank[0xec + 4 * i + 1] = bank[0x158 + 4 * i + 1] = (uint8_t)(4 * i + 1);
		bank[0x110 + 4 * i] = bank[0x17c + 4 * i] = 0x80;
	}
	tparamsN = (uint32_t)(uintptr_t)nb;
	for (s = 1; s <= 3; s++) {
		session();
		if (s == 1)
			memcpy(first, regs, sizeof(first));
		if (regs[6] != 0x21004 || regs[7] != 0x10 || regs[8] != 0x0fff00ff || memcmp(regs, first, sizeof(first)) ||
		    ct_updates != s || stMainCcmInterOri_lit[0]) {
			printf("session %d: b018=%x b01c=%x b020=%x, %s first session, flag %d\n", s, regs[6], regs[7], regs[8],
			       memcmp(regs, first, sizeof(first)) ? "differs from" : "same as", stMainCcmInterOri_lit[0]);
			bad++;
		}
	}
	return bad != 0;
}
