/* Host test of t41_fr_window_ok() (openimp #1946) with the real rmem check of tx_isp_guard.h (guard.inc, win.inc). */
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
typedef uint32_t u32; typedef uint64_t u64;
#define READ_ONCE(x) (x)
#define TX_ISP_READ_ONCE(x) (x)
#define smp_rmb() do { } while (0)
static struct { int state; u32 base, size; } tx_isp_rmem_window;
static struct { int state; u32 base, size; } boot;
static void tx_isp_rmem_probe(void) { tx_isp_rmem_window.state = boot.state; tx_isp_rmem_window.base = boot.base; tx_isp_rmem_window.size = boot.size; }
#include "guard.inc"
#include "win.inc"

static int fails;
static void t(int line, u32 base, u32 size, int state, u32 phys, bool want)
{
	boot.state = state; boot.base = base; boot.size = size; tx_isp_rmem_window.state = 0;
	if (t41_fr_window_ok(phys) != want) { printf("t41_fr_region_1946: FAIL line %d\n", line); fails++; }
}
#define T(...) t(__LINE__, __VA_ARGS__)
int main(void)
{
	const u32 b = 0x4000000U, s = 64U << 20;	/* rmem=64M@0x4000000 */

	T(b, s, 1, b + s - 0x10000U, true); T(b, s, 1, b, true);
	T(b, s, 1, b + s - 0xf000U, false); T(b, s, 1, b + s, false);
	T(b, s, 1, b - 0x1000U, false); T(b, s, 1, b + 0x800U, false); T(b, s, 1, 0xfffff000U, false);
	T(b, 0, 1, b, false);
	T(b, s, -1, b, false);		/* no usable rmem=: nothing is known, so nothing is written */
	T(0x10000000U, 0x20000000U, 1, 0x1fff0000U, true); T(0x10000000U, 0x20000000U, 1, 0x1fff1000U, false);
	return fails ? 1 : 0;
}
