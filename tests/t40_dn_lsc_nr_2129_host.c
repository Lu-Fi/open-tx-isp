/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_dn_lsc_nr_2129.sh (openimp #2129): the real LSC chain (tx_isp_t40_lsc_lit.inc) keeps the sensor orientation when a bank is
 * loaded again; model = the bank tables turned by an independent index map. */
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
static int system_reg_write(uint32_t r, uint32_t v) { (void)r; (void)v; return 0; }
static int system_reg_read(uint32_t r) { (void)r; return 0; }
#include LSC_INC

enum { W = 2560, H = 1440, CELL = 0x40, ROWS = H / CELL + 1 + (H % CELL > 0), COLS = W / CELL + 1, STRIDE = (COLS + 1) & ~1 };
static uint8_t day[LSC_LIT_TOOL_OFFSET + LSC_LIT_TOOL_BYTES], night[sizeof(day)];

static void bank_fill(uint8_t *b, unsigned int seed)
{
	uint8_t *t = b + LSC_LIT_TOOL_OFFSET;
	size_t i;

	srand(seed);
	for (i = LSC_LIT_T_LUT0; i < LSC_LIT_TOOL_BYTES; i += 4)
		*(uint32_t *)(t + i) = (uint32_t)rand() & 0xffffff;
	*(uint16_t *)(t + LSC_LIT_T_COUNT) = STRIDE / 2;
	*(uint16_t *)(t + LSC_LIT_T_CELL_W) = CELL;
	*(uint16_t *)(t + LSC_LIT_T_CELL_H) = CELL;
	*(uint16_t *)(t + LSC_LIT_T_WORDS) = ROWS * STRIDE / 2 * 3;
}

static uint32_t cell(const uint8_t *tool, int lut, int c, int r, int col)
{
	const uint32_t *l = (const uint32_t *)(tool + (lut == 0 ? LSC_LIT_T_LUT0 : lut == 1 ? LSC_LIT_T_LUT1 : LSC_LIT_T_LUT2));
	uint32_t w = l[(c + r * STRIDE) / 2 * 3 + col];

	return c & 1 ? w >> 12 & 0xfff : w & 0xfff;
}

static int same(const uint8_t *bank, int flip, int mirror)
{
	int l, r, c, k;

	for (l = 0; l < 3; l++)
		for (r = 0; r < ROWS; r++)
			for (c = 0; c < COLS; c++)
				for (k = 0; k < 3; k++)
					if (cell(lsc_lit_banks[0].tool, l, c, r, k) !=
					    cell(bank + LSC_LIT_TOOL_OFFSET, l, mirror ? COLS - 1 - c : c, flip ? ROWS - 1 - r : r, k))
						return 0;
	return 1;
}

#define T(c) do { if (!(c)) { printf("FAIL line %d: %s (flip %d mirror %d)\n", __LINE__, #c, f, m); return 1; } } while (0)
int main(void)
{
	int f = 0, m = 0;

	bank_fill(day, 1);
	bank_fill(night, 2);
	/* a request before the first load is kept for it */
	T(!regtrace_lsc_lit_mirror_flip(0, W, H, 1, 0));
	T(!regtrace_lsc_main_init_lit(0, day, W, H) && same(day, 1, 0));
	for (f = 0; f < 2; f++)
		for (m = 0; m < 2; m++) {
			T(!regtrace_lsc_lit_mirror_flip(0, W, H, f, m) && same(day, f, m));
			T(!regtrace_lsc_main_init_lit(0, night, W, H) && same(night, f, m));	/* day -> night */
			T(!regtrace_lsc_main_init_lit(0, day, W, H) && same(day, f, m));	/* and back */
		}
	f = m = 1;
	regtrace_lsc_lit_session_end();	/* next session: sensor unturned, the same request works again */
	T(!regtrace_lsc_main_init_lit(0, day, W, H) && same(day, 0, 0));
	T(!regtrace_lsc_lit_mirror_flip(0, W, H, 1, 1) && same(day, 1, 1));
	return 0;
}
