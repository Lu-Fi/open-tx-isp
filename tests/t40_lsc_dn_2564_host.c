/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_lsc_dn_2564.sh (openimp #2564): the real LSC chain (tx_isp_t40_lsc_lit.inc) loads the bank of a day/night switch at
 * the stored CT and gain; same generated blocks as tools/ko_emu/oracle_t40_lsc_dn_2564.py, output compared with stock. */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
typedef int spinlock_t;
#define __maybe_unused __attribute__((unused))
#define noinline __attribute__((noinline))
#define KERN_WARNING ""
#define KERN_INFO ""
#define printk(...) ((void)0)
#define isp_printf(...) ((void)0)
#define module_param_named(...) struct lsc_dummy
#define MODULE_PARM_DESC(...) struct lsc_dummy
#define t40_bringup_param_named(...) struct lsc_dummy
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
static bool t40_vawb_live;
#define spin_lock_init(l) (*(l) = 0)
#define spin_lock_irqsave(l, f) do { (void)(l); (f) = 0; } while (0)
#define spin_unlock_irqrestore(l, f) do { (void)(l); (void)(f); } while (0)
#define vzalloc(n) calloc(1, n)
#define vmalloc malloc
#define vfree free
static uint32_t lg[4096][2], nlg;
static int system_reg_write(uint32_t r, uint32_t v) { if (nlg < 4096) { lg[nlg][0] = r; lg[nlg++][1] = v; } return 0; }
static int system_reg_read(uint32_t r) { (void)r; return 0; }
#include LSC_INC

/* the CT consumer of the AWB thread: runs in both running modes (stock tisp_ct_update 0x1c398 has no mode test) */
typedef uint32_t u32;
static uint32_t regtrace_running_mode, t40_vawb_ct, ct_seen;
static uint64_t t40_ct_fnum;
static void t40_ct_update(uint32_t ct, uint32_t a, uint64_t f) { (void)a; (void)f; ct_seen = ct; }
static int t40_clm_hw_refresh(int b) { return b; }
#include "ct.h"

enum { W = 640, H = 360, CELL = 0x40, ROWS = H / CELL + 2, STRIDE = (W / CELL + 2) & ~1, WORDS = ROWS * STRIDE / 2 * 3 };
static uint32_t rx;
static uint32_t rnd(uint32_t n) { rx = rx * 1103515245u + 12345u; return ((rx >> 16) & 0x7fff) % n; }
static void bank(uint8_t *b)
{
	static const int lut[3] = { 292, 14116, 27940 };
	uint8_t *t = b + LSC_LIT_TOOL_OFFSET;
	uint32_t c = 2000, i, k, hi;

	memset(t, 0, LSC_LIT_TOOL_BYTES);
#define P(o, v) (*(uint16_t *)(t + (o)) = (uint16_t)(v))
	P(0, rnd(4)); P(2, STRIDE / 2); P(4, CELL); P(6, CELL);
	for (i = 8; i <= 16; i += 8) { P(i, rnd(2)); P(i + 4, 2 + rnd(30)); }
	for (i = 24; i <= 46; i += 22)
		for (k = 0; k < 11; k++) P(i + 2 * k, rnd(256));
	P(68, rnd(2)); P(120, WORDS);
	for (k = 0; k < 4; k++) { c += 200 + rnd(1500); P(122 + 2 * k, c); }
	for (i = 0; i < 3; i++)
		for (k = 0; k < WORDS; k++) { hi = rnd(4096) << 12; *(uint32_t *)(t + lut[i] + 4 * k) = hi | rnd(4096); }
}
static uint32_t crc(uint32_t c, const void *p, size_t n)
{
	const uint8_t *b = p; int k;

	for (c = ~c; n--; b++)
		for (c ^= *b, k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xedb88320u : 0);
	return ~c;
}
int main(int argc, char **argv)
{
	static uint8_t day[LSC_LIT_TOOL_OFFSET + LSC_LIT_TOOL_BYTES], night[sizeof(day)];
	static char line[1024], out[1024];
	FILE *f = fopen(argv[1], "r");
	uint32_t n = 0, bad = 0, ct, gain, i, c, m;
	int o, r;

	while (f && fgets(line, sizeof(line), f)) {
		rx = ++n;
		bank(day); bank(night); ct = 1900 + rnd(7000); gain = rnd(12) << 16; gain |= rnd(0x7fff);
		if (regtrace_lsc_main_init_lit(0, day, W, H)) return 2;
		regtrace_lsc_lit_ct_update(0, ct); regtrace_lsc_lit_gain_update(0, gain);
		nlg = 0;
		if (regtrace_lsc_main_init_lit(0, night, W, H)) return 2;
		o = sprintf(out, "%u %u %x", n, ct, gain);
		for (i = c = m = 0; i < nlg; i++)
			if (lg[i][0] < 0x50000) o += sprintf(out + o, " %x=%x", lg[i][0], lg[i][1]);
			else { c = crc(c, lg[i], 8); m++; }
		sprintf(out + o, " %u %08x\n", m, c);
		r = strcmp(out, line) || regtrace_lsc_lit_ct_now != ct;
		if (r && !bad) printf("stock %sours  %slsc_lit_ct_now %u\n", line, out, regtrace_lsc_lit_ct_now);
		bad += r;
	}
	for (regtrace_running_mode = 0; regtrace_running_mode < 2; regtrace_running_mode++) {
		ct_seen = 0; t40_vawb_ct_follow_ct(5000);
		if (ct_seen != 5000 && ++bad) printf("running mode %u: CT not followed\n", regtrace_running_mode);
	}
	printf("t40_lsc_dn_2564: %u of %u day/night switches like stock\n", n - bad, n);
	return n < 32 || bad;
}
