/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_top_gates_2126.sh (openimp #2126): the real regtrace_t40_apply_raw_tuning_gates / commit_reg6c bodies on random banks: every
 * TOP 0x40 bit they own equals the bank flag of that bit (stock tisp_main_init 0x1e2f8), 0x6c = the day bank's 24 flags. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#define BIT(n) (1U << (n))
#define READ_ONCE(x) (x)
#define KERN_INFO ""
#define printk(...) ((void)0)
#define uint unsigned int
static uint32_t reg6c, regw;
static int system_reg_write(uint32_t r, uint32_t v) { if (r == 0x6c) { reg6c = v; regw++; } return 0; }
static bool regtrace_t40_gates_oem_offset = true, regtrace_t40_gates_reg6c, regtrace_t40_gates_keep_blc, regtrace_t40_gates_awb = true;
static bool regtrace_t40_dn_keep_awb1, regtrace_t40_dmsc_follow = true, regtrace_t40_dmsc_day_follow = true, regtrace_disable_dmsc_lit;
static bool regtrace_enable_blc_lit, regtrace_enable_lsc_lit, regtrace_enable_gib_lit, regtrace_enable_bcsh, regtrace_enable_soft_gamma;
static bool regtrace_enable_ccm, regtrace_enable_ydns, regtrace_enable_ysp, regtrace_enable_sdns, regtrace_enable_cdns, regtrace_enable_mdns;
static bool regtrace_enable_dmsc_lit, regtrace_t40_quality_raw_init = true, regtrace_t40_ysp_on;
static uint32_t regtrace_tisp_main_init_last_wdr, regtrace_t40_tuning_top_flags_now, regtrace_t40_gates_offset_now, regtrace_t40_gates_reg6c_value;
static uint32_t regtrace_t40_tuning_blc_bypass_now, regtrace_t40_tuning_lsc_bypass_now, regtrace_t40_tuning_gib_bypass_now;
static uint32_t regtrace_t40_tuning_bcsh_bypass_now, regtrace_t40_quality_top40_final = 0x7fffeeffU, regtrace_t40_quality_profile = 1;
static uint32_t regtrace_t40_force_active, regtrace_t40_force_bypass, regtrace_running_mode, tparams_day;
static uint32_t regtrace_tisp_main_init_last_reg6c, regtrace_t40_gates_reg6c_writes;
static bool regtrace_t40_gates_day_blc_on(void) { return false; }
static void regtrace_t40_clm_top_bit(const uint8_t *f) { (void)f; }
static bool t40_lsc_mesh_ok = true;	/* #2631 */
#include BODY_INC

#define T(c) do { if (!(c)) { printf("FAIL line %d: %s (case %d top 0x%08x want 0x%08x)\n", __LINE__, #c, i, regtrace_t40_quality_top40_final, want); return 1; } } while (0)
int main(void)
{
	const uint32_t own = 0x000ee767;	/* 0 1 2 5 6 8 9 10 13 14 15 17 18 19 */
	uint8_t *m = mmap((void *)0x10000000, 0x40000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	uint8_t *day = m, *cur = m + 0x20000;
	int i, k;

	if (m != (uint8_t *)0x10000000)
		return 3;
	tparams_day = (uint32_t)(uintptr_t)day;
	for (i = 0; i < 400; i++) {
		uint32_t want = 0, d6c = 0, c6c = 0, mode = i & 1;
		int wdr = i % 5 == 4, off = wdr ? 0x20 : 0;

		for (k = 0; k < 0x80; k++) {
			day[k] = (uint8_t)(rand() >> 7 & 1);
			cur[k] = (uint8_t)(rand() >> 7 & 1);
		}
		for (k = 0; k < 32; k++)
			want |= (uint32_t)cur[off + k] << k;
		for (k = 0; k < 24; k++) {
			d6c |= (uint32_t)day[off + 0x40 + k] << k;
			c6c |= (uint32_t)cur[off + 0x40 + k] << k;
		}
		regtrace_tisp_main_init_last_wdr = wdr;
		regtrace_running_mode = mode;
		regtrace_t40_apply_raw_tuning_gates((uint32_t)(uintptr_t)cur);
		T(!((regtrace_t40_quality_top40_final ^ want) & own));
		T(regtrace_enable_mdns == !(want >> 13 & 1) && regtrace_enable_dmsc_lit == !(want >> 8 & 1));
		regw = 0;
		regtrace_t40_gates_commit_reg6c(false);
		T(!regw);
		regtrace_t40_gates_commit_reg6c(true);
		T(regw == 1 && reg6c == d6c);
		regtrace_t40_gates_reg6c = true;
		regtrace_t40_gates_commit_reg6c(false);
		T(regw == 2 && reg6c == c6c);
		regtrace_t40_gates_reg6c = false;
	}
	/* DMSC chain off by parameter: the static block stays, the MDNS follows its own flag */
	memset(cur, 0, 0x80);
	regtrace_t40_dmsc_follow = false;
	regtrace_t40_apply_raw_tuning_gates((uint32_t)(uintptr_t)cur);
	{ uint32_t want = 0; T(!(regtrace_t40_quality_top40_final & (BIT(8) | BIT(13))) && !regtrace_enable_dmsc_lit && regtrace_enable_mdns); }
	return 0;
}
