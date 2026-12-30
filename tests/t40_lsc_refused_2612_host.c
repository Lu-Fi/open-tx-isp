/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_lsc_refused_2612.sh: init and day/night switches with banks whose lens shading mesh is refused. */
#define _GNU_SOURCE
#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>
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
/* a page behind each buffer that must not be touched */
static void *vzalloc(size_t n)
{
	size_t len = (n + 4095) & ~4095UL;
	uint8_t *p = mmap(NULL, len + 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

	mprotect(p + len, 4096, PROT_NONE);
	return p + len - n;
}
static void overrun(int sig)
{
	(void)sig;
	(void)!write(1, "FAIL: access past a lens shading buffer\n", 40);
	_exit(1);
}
#define vmalloc malloc
#define vfree(p) ((void)(p))
static int system_reg_write(uint32_t r, uint32_t v) { (void)r; (void)v; return 0; }
static int system_reg_read(uint32_t r) { (void)r; return 0; }
static uint32_t regtrace_t40_quality_top40_final = 0x7fffeeffU, regtrace_t40_force_bypass = 0x20000U;
static uint32_t adr_width, adr_height;
static unsigned char tisp_par_info[480] __attribute__((aligned(4)));
#define BIT(n) (1U << (n))
#define T40C2
#define uint unsigned int
#include LSC_INC
#define REGTRACE_T40_DN_STEP(call) do { subret = (int)(call); if (subret && !ret) ret = subret; } while (0)
#include "lsc_flow.inc"

enum { W = 2560, H = 1440, CELL = 0x40, ROWS = H / CELL + 1 + (H % CELL > 0), COLS = W / CELL + 1, STRIDE = (COLS + 1) & ~1 };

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

static int bad;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, m); bad = 1; } } while (0)
#define BYPASSED() (!!(regtrace_t40_quality_top40_final & BIT(1)))
#define P(b) ((uint32_t)(uintptr_t)(b))

/* what the frame-done work does on every frame */
static void frames(void)
{
	unsigned int i;

	for (i = 0; i < 4; i++) {
		regtrace_lsc_lit_gain_update(0, i << 18);
		regtrace_lsc_lit_ct_update(0, 2500 + 1200 * i);
	}
}
static bool mesh;	/* a mesh of this session is loaded */
static void switch_to(uint8_t *bank)
{
	gate(bank);
	/* this word goes out before the mesh of the bank is loaded */
	if (!mesh)
		CHECK(BYPASSED(), "the word written first at a day/night switch starts the block without a mesh");
	(void)dn_switch(P(bank), W, H);
	frames();
}
static void start(uint8_t *bank)
{
	start_gate(bank);
	block_init(P(bank));
	frames();
}
int main(void)
{
	size_t n = LSC_LIT_TOOL_OFFSET + LSC_LIT_TOOL_BYTES;
	uint8_t *good, *night, *small, *words, *off, *low;

	signal(SIGSEGV, overrun);
	/* the driver keeps bank addresses in 32-bit words */
	low = mmap(NULL, 8 * n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	if (low == MAP_FAILED)
		return 2;
	good = low; night = low + n; small = low + 2 * n; words = low + 3 * n; off = low + 4 * n;
	bank_fill(good, 1);
	bank_fill(night, 2);
	bank_fill(small, 3);			/* made for another picture size */
	*(uint16_t *)(small + LSC_LIT_TOOL_OFFSET + LSC_LIT_T_COUNT) = 5;
	bank_fill(words, 4);			/* fits, but the word count is damaged */
	*(uint16_t *)(words + LSC_LIT_TOOL_OFFSET + LSC_LIT_T_WORDS) = 65535;
	bank_fill(off, 5);
	off[1] = 1;				/* bank flag: bypass the block */
	*(uint32_t *)tisp_par_info = W;
	*(uint32_t *)(tisp_par_info + 4) = H;

	start(small);
	CHECK(BYPASSED(), "block init runs the lens shading without a mesh");
	switch_to(small);
	CHECK(BYPASSED(), "a day/night switch starts the lens shading without a mesh");
	switch_to(small);
	CHECK(BYPASSED(), "the switch back starts the lens shading without a mesh");
	switch_to(night);
	mesh = true;
	CHECK(!BYPASSED(), "a usable mesh does not end the bypass");
	switch_to(small);			/* keeps the night mesh, as before */
	CHECK(!BYPASSED(), "a bank that does not fit drops the mesh in use");
	switch_to(off);
	CHECK(BYPASSED(), "the bank flag is ignored");
	switch_to(good);
	CHECK(!BYPASSED(), "the block does not come back after a bank that switches it off");
	switch_to(words);
	CHECK(BYPASSED(), "a damaged mesh is used");
	mesh = false;
	switch_to(good);
	CHECK(!BYPASSED(), "a usable mesh does not end the bypass");
	start(small);				/* streamer restart with another bin */
	CHECK(BYPASSED(), "a restart runs the lens shading with the mesh of the last session");
	switch_to(small);
	CHECK(BYPASSED(), "a day/night switch starts the lens shading without a mesh");
	start(good);
	CHECK(!BYPASSED(), "a restart keeps the bypass of the last session");
	mesh = false;
	start(off);				/* the start bank switches the block off, the other one has a mesh that does not fit */
	switch_to(small);
	CHECK(BYPASSED(), "the first bank with lens shading starts the block without a mesh");
	switch_to(good);
	CHECK(!BYPASSED(), "a usable mesh does not end the bypass");
	regtrace_t40_force_bypass |= BIT(1);
	regtrace_t40_quality_top40_final |= BIT(1);
	block_init(P(good));
	CHECK(BYPASSED(), "t40_force_bypass is ignored");
	return bad;
}
