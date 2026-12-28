/* SPDX-License-Identifier: GPL-2.0 */
/* Host part of check_t40_ccm_dn_1931.sh: the T40 day/night refresh of the colour matrix block on generated parameter blocks
 * (same generator as tools/ko_emu/oracle_t40_ccm_dn_1931.py) against the frozen register writes of the stock function.
 * Linked static without PIE: the driver keeps object addresses in 32-bit words. */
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
static char out[1024];
struct mutex { int n; };
static struct mutex t40_ccm_state_lock;
#define mutex_lock(m) ((m)->n++ ? abort() : (void)0)
#define mutex_unlock(m) ((m)->n--)
static uintptr_t private_vmalloc(uintptr_t n) { (void)n; return 0; }
static void t40_ccm_reg_write(uint32_t reg, uint32_t val) { sprintf(out + strlen(out), " %x=%x", reg, val); }
#include "pre.h"
#include "tx_isp_t40_ccm_conv.h"
#include "tx_isp_t40_ccm_chain.h"
#include "fn.h"

static uint32_t x;
static uint32_t r(uint32_t n) { x = x * 1103515245U + 12345U; return ((x >> 16) & 0x7fffU) % n; }
static void p32(uint8_t *d, uint32_t o, uint32_t v) { memcpy(d + o, &v, 4); }
static void p16(uint8_t *d, uint32_t o, uint32_t v) { uint16_t h = (uint16_t)v; memcpy(d + o, &h, 2); }

static void bank(uint8_t *d)
{
	static const uint16_t m[6] = { 0x0c, 0x30, 0x54, 0x78, 0x9c, 0xc0 }, ts[2][2] = { { 0xec, 0x110 }, { 0x158, 0x17c } };
	uint32_t i, k, v, a;

	memset(d, 0, 452);
	p16(d, 0, r(2)); p16(d, 2, r(64)); p16(d, 4, r(64));
	d[6] = (uint8_t)r(256); d[7] = (uint8_t)r(256); d[8] = (uint8_t)r(256); d[9] = (uint8_t)r(16);
	for (i = 0; i < 6; i++)
		for (k = 0; k < 9; k++) {
			v = r(0x900);
			p32(d, m[i] + 4 * k, v < 0x600 ? v : 0x4000 - (v - 0x600) - 1);
		}
	a = 2500 + r(800); p16(d, 0xe4, a);
	a += 300 + r(900); p16(d, 0xe6, a);
	a += 300 + r(1500); p16(d, 0xe8, a);
	for (i = 0; i < 2; i++)
		for (k = 0, a = 0; k < 9; k++) {
			a += 10 + r(3000);
			p32(d, ts[i][0] + 4 * k, a);
			p32(d, ts[i][1] + 4 * k, r(257));
		}
}

static void state(uint8_t *d)
{
	uint32_t ev = 100 + r(20000), ct = 2000 + r(6000), z = r(5), k;

	d[0] = 0;
	p32(d, 4, ev); p32(d, 8, ev); p16(d, 0x10, ct); p16(d, 0x12, ct); p16(d, 0x16, z); p16(d, 0x18, z);
	p32(d, 0x1c, r(257));
	for (k = 0; k < 9; k++)
		p32(d, 0x8c + 4 * k, r(0x600));
}

int main(int argc, char **argv)
{
	uint8_t def[228], *nb = mmap((void *)0x10000000, 0x20000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
	static uint8_t outer[452];
	char want[1024], got[1100];
	FILE *f = fopen(argv[1], "r");
	int n = 0, bad = 0;

	(void)argc;
	if (!f || nb == MAP_FAILED)
		return 2;
	memcpy(def, stMainCcmInterOri_lit, sizeof(def));
	while (fgets(want, sizeof(want), f)) {
		want[strcspn(want, "\n")] = 0;
		x = (uint32_t)atoi(want);
		memset(outer, 0, sizeof(outer));
		memcpy(stMainCcmInterOri_lit, def, sizeof(def));
		bank(nb + 0x10528);
		state(stMainCcmInterOri_lit);
		tparamsN = (uint32_t)(uintptr_t)nb;
		stMainCcmOuter_lit = (uintptr_t)outer;
		t40_ccm_params_transmit((uintptr_t)pstMainCcmOri_lit, stMainCcmOuter_lit, (uintptr_t)stMainCcmInterOri_lit);
		out[0] = 0;
#include "call.h"
		sprintf(got, "%d %d%s", atoi(want), stMainCcmInterOri_lit[0], out);
		if (strcmp(got, want) && ++bad < 3)
			printf("stock:  %s\ndriver: %s\n", want, got);
		n++;
	}
	printf("%d cases, %d differ from stock\n", n, bad);
	return bad || n != 40;
}
