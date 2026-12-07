/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Host harness for the T41 vendor-AE anti-flicker request (openimp #1259): the block between
 * T41-VAE-ANTIFLICK-BEGIN/END of driver/t41/tx_isp_t41_recovered.c, compiled as is.
 * stdin: AE bank (2320 bytes) + AE cache (1672 bytes) + u32 mode + u32 frequency.
 * stdout: bank + cache after t41_vae_antiflick_apply, then u32 deflicker calls, its a0,
 * and the mode / frequency t41_vae_antiflick_read reports.
 * tools/ko_emu/oracle_t41_antiflick.py runs stock tisp_ae_api_set_antiflick / _get_antiflick
 * on the same bytes and compares.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
#define __aligned(x) __attribute__((aligned(x)))
static u32 df_calls, df_a0;
static u64 vae_tisp_ae_clac_deflicker_cfg(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	(void)a1; (void)a2; (void)a3; (void)csp;
	df_calls++; df_a0 = a0;
	return 0;
}
#include "antiflick_block.inc"
static u8 bank[2320] __aligned(8), cache[1672] __aligned(8);
int main(void)
{
	u32 m[2], info[4], out[4];

	if (fread(bank, 1, sizeof bank, stdin) != sizeof bank || fread(cache, 1, sizeof cache, stdin) != sizeof cache ||
	    fread(m, 4, 2, stdin) != 2)
		return 2;
	memset(info, 0, sizeof info);
	{ uintptr_t b = (uintptr_t)bank; if (b >> 32) return 3; info[0] = (u32)b; }
	t41_vae_antiflick_apply(info, cache, m[0], m[1]);
	t41_vae_antiflick_read(info, &out[2], &out[3]);
	out[0] = df_calls; out[1] = df_a0;
	fwrite(bank, 1, sizeof bank, stdout); fwrite(cache, 1, sizeof cache, stdout); fwrite(out, 4, 4, stdout);
	return 0;
}
