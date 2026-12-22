/* openimp #539 (translator E): host harness for the rewritten T23 ADR / defog OEM-layer functions of
 * driver/t23/tx_isp_t23_adr_oem.inc (cut out by t23_ld_fn_check.sh into t23_ld_fn.inc, one function per build:
 * -DFN_<name>).  Generates the states of tools/ko_emu/oracle_t23_ld_fn.py (same xorshift32 stream and state rules),
 * runs the function with its outside calls recorded (system_reg_write, isp_printf, vmalloc / vfree, stubbed module
 * callees) and prints the crc32 of the canonical result text per state (oracle txt(); a second argument prints the
 * text).  argv[1] = number of states.
 * The OEM layer keeps pointers in 32-bit words (MIPS32): blobs, heap and the stack the function runs on (ucontext)
 * live below 2 GB. */
#define _GNU_SOURCE
#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#define noinline __attribute__((noinline))
#define __aligned(n) __attribute__((aligned(n)))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define DSZ 28064
#define BSZ 19216
#define TP_OFF 0x26800
#define TP_LEN 0x1600
static uint8_t *oemd_blob_data_2c120, *oemd_blob_bss_10a30, *heap, *heap_ptr;
static uint8_t tparams[166212];
static char tb[1 << 20];
static size_t tl;
#define P(...) (tl += snprintf(tb + tl, sizeof(tb) - tl, __VA_ARGS__))
static void pn(uint32_t w)	/* a word: pointer into a blob -> range + offset */
{
	uint32_t db = (uint32_t)(uintptr_t)oemd_blob_data_2c120, bb = (uint32_t)(uintptr_t)oemd_blob_bss_10a30;

	if (w - db < DSZ) P("pd%x", w - db);
	else if (w - bb < BSZ) P("pb%x", w - bb);
	else P("%x", w);
}
static int32_t system_reg_write(uint32_t a, uint32_t v) { P("r%x=%x;", a, v); return 0; }
static int32_t isp_printf(uint32_t level, const char *fmt, ...)
{
	size_t n = strlen(fmt);

	while (n && isspace((unsigned char)fmt[n - 1])) n--;
	while (n && isspace((unsigned char)*fmt)) { fmt++; n--; }
	P("p%x:%.*s;", level, (int)n, fmt);
	return 0;
}
static void *vm[64];
static unsigned int nvm;
static void *vmalloc(unsigned long n)
{
	void *p = heap_ptr;

	P("m%lx;", n);
	memset(p, 0, n < 4 ? 4 : n);
	heap_ptr += ((n < 4 ? 4 : n) + 15) & ~15ul;
	if (nvm < 64) vm[nvm++] = p;
	return p;
}
static void vfree(const void *p)
{
	unsigned int i;

	for (i = 0; i < nvm && vm[i] != p; i++) ;
	P("f%d;", i < nvm ? (int)i : -1);
}
typedef uint64_t ld_fn(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static ld_fn LD_tisp_s_adr_str_internal, LD_tiziano_adr_gamma_refresh, LD_tiziano_adr_params_init,
	     LD_tisp_defog_soft_process, LD_defog_wei_interpcot, LD_tiziano_adr_5x5_param_distance;
static void stub(const char *name, const uint32_t *g, unsigned int nargs, int mode, uint32_t csp)
{
	const uint32_t *f = (const uint32_t *)(uintptr_t)csp;
	unsigned int i;

	P("c%s(", name);
	for (i = 0; i < nargs; i++) { if (i) P(","); pn(g[i]); }
	P(")");
	if (mode == 1) {
		P("[");
		for (i = 0; i < 20; i++) { if (i) P(","); pn(f[4 + i]); }
		P("]");
	}
	if (mode == 2) {
		P("[%lx,%lx,", crc32(0, (const unsigned char *)(uintptr_t)g[2], 4 * g[0] * g[1]),
		  crc32(0, (const unsigned char *)(uintptr_t)g[3], 4 * g[0] * g[1]));
		pn(f[4]);
		P("]");
	}
	P(";");
}
#define STUB(fn, nargs, mode) \
	static uint64_t LD_##fn(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp) \
	{ const uint32_t g[4] = { a0, a1, a2, a3 }; stub(#fn, g, nargs, mode, csp); return 0; }
#ifdef FN_tiziano_adr_params_refresh
STUB(tisp_s_adr_str_internal, 1, 0)
STUB(tiziano_adr_gamma_refresh, 0, 0)
#endif
#ifdef FN_tisp_s_adr_str_internal
STUB(tiziano_adr_params_init, 0, 0)
#endif
#ifdef FN_tiziano_defog_algorithm
STUB(tisp_defog_soft_process, 4, 1)
#endif
#ifdef FN_defog_3x3_5x5_params_init
STUB(defog_wei_interpcot, 2, 2)
#endif
#include "t23_ld_fn_rodata.inc"	/* oem_rodata[], oemd_str_4680[] of the driver */
#define oemd_rodata oem_rodata
#define T23_ADR_D(va) ((uint32_t *)(void *)(oemd_blob_data_2c120 + ((va) - 0x2c120u)))
#define T23_ADR_B(va) ((uint32_t *)(void *)(oemd_blob_bss_10a30 + ((va) - 0x10a30u)))
#define oemd_adr_block_hist T23_ADR_B(0x12ed0u)
#define oemd_adr_block_y T23_ADR_B(0x13290u)
#define oemd_adr_hist T23_ADR_B(0x13350u)
#define oemd_map_kneepoint_y T23_ADR_D(0x2ea28u)
#define oemd_min_kneepoint_y T23_ADR_D(0x2ee48u)
#define oemd_ctc_kneepoint_y T23_ADR_D(0x2ee74u)
#include "t23_ld_fn.inc"

static uint32_t X;
static uint32_t nx(void) { X ^= X << 13; X ^= X >> 17; X ^= X << 5; return X; }
static uint32_t rnd(void)	/* a random word that is no blob / heap address of the oracle or of this harness */
{
	uint32_t w = nx();

	return (0xd2 >> (w >> 28)) & 1 ? w ^ 0x80000000u : w;
}
static uint32_t word(void)
{
	static const uint32_t sp[5] = { 0, 1, 0xffffffffu, 0x80000000u, 0 };
	uint32_t x = nx(), k;

	if ((x & 15) < 13) return rnd();
	k = (x >> 4) % 5;
	return k == 4 ? (nx() & 0xff) : sp[k];
}
static void dump(char c, const uint8_t *blob, const uint32_t *in, uint32_t n)
{
	uint32_t i, w;

	for (i = 0; i < n / 4; i++) {
		memcpy(&w, blob + 4 * i, 4);
		if (w == in[i]) continue;
		P("%c%x=", c, 4 * i); pn(w); P(";");
	}
}
#define D(va) (((va) - 0x2c120u) / 4)
#define B(va) (((va) - 0x10a30u) / 4)
#define T(off) (((off) - TP_OFF) / 4)
static uint32_t ind[DSZ / 4], inb[BSZ / 4], tp[TP_LEN / 4], arg[2], stk;
static uint64_t v0;
static uint32_t pick3(int n) { uint32_t r = rnd(); return n % 3 == 0 ? 0 : n % 3 == 1 ? 1 : r; }
static void state(int n)	/* = oracle state() */
{
	uint32_t bb = (uint32_t)(uintptr_t)oemd_blob_bss_10a30, i, k, a, b, c;

	(void)bb; (void)i; (void)k; (void)a; (void)b; (void)c;
#if defined(FN_tiziano_adr_5x5_param)
	ind[D(0x2f8a4)] = n % 8 ? nx() % 65 : nx() % 200;
	ind[D(0x2f8a8)] = n % 8 ? nx() % 97 : nx() % 300;
	if (n % 4 == 1) ind[D(0x2c124)] = nx() % 64;
	if (n % 4 == 2) ind[D(0x2c124)] = nx() % 2048;
#elif defined(FN_tiziano_adr_params_refresh)
	tp[T(0x278fc)] = pick3(n);
	if (n % 4 < 2) ind[D(0x2f8a0)] = 0x80;
#elif defined(FN_tisp_s_adr_str_internal)
	static const uint32_t now[4][3] = { { 0x2eea8, 0x13ddc, 0x13be0 }, { 0x2eea4, 0x13db8, 0x13bbc },
					    { 0x2eea0, 0x13d94, 0x13b98 }, { 0x2ee9c, 0x13d70, 0x13b74 } };
	inb[B(0x13e90)] = pick3(n);
	for (i = 0; i < 4; i++) ind[D(now[i][0])] = bb + (now[i][n % 2 ? 2 : 1] - 0x10a30);
	a = nx() % 0x81; b = 0x81 + nx() % 0x180; c = rnd();
	arg[0] = n % 4 == 0 ? a : n % 4 == 1 ? b : n % 4 == 2 ? c : 0x80;
	if (n % 8 < 6) {
		for (k = 0; k < 2; k++)
			for (i = 0; i < 36; i++) tp[T(k ? 0x27b54 : 0x2797c) + i] = nx() % 700;
		for (i = 0; i < 4; i++) ind[D(0x2e598) + i] = nx() % 300;
	}
#elif defined(FN_tiziano_defog_params_refresh)
	tp[T(0x26c7c)] = pick3(n);
#elif defined(FN_tiziano_defog_algorithm)
	static const uint32_t ix[4] = { 2, 6, 7, 8 };
	a = rnd();
	inb[B(0x15534)] = n % 6 == 0 ? 0 : n % 6 == 1 ? 1 : n % 6 == 2 ? 2 : n % 6 == 3 ? 0xffff : n % 6 == 4 ? 0x10000 : a;
	for (k = 0, i = 1; k < 4; k++, i *= 3) ind[D(0x32dc8) + ix[k]] = pick3(n / i);
#elif defined(FN_defog_3x3_5x5_params_init)
	if (n % 64 == 5) {
		arg[0] = 9 + nx() % 18; arg[1] = 92680 + nx() % 20000;
	} else {
		arg[0] = n % 8 == 0 ? nx() % 40 : nx() % 400;
		arg[1] = nx() % 300;
	}
	if (n % 4 != 3) ind[D(0x32dcc)] = nx() % 200;
#elif defined(FN_tiziano_adr_get_data)
	for (i = 0; i < 1024; i++) { a = word(); memcpy(heap + 4 * i, &a, 4); }	/* one statistics page */
	arg[0] = (uint32_t)(uintptr_t)heap;
#endif
}
#define CAT_(a, b) a##b
#define CAT(a, b) CAT_(a, b)
static void run(void) { v0 = CAT(LD_, FN)(arg[0], arg[1], 0, 0, stk); }
int main(int argc, char **argv)
{
	int n, nst = argc > 1 ? atoi(argv[1]) : 2000;
	uint32_t i;
	ucontext_t mainc, fnc;
	uint8_t *lo;

	/* fixed addresses: pn() classifies words by the blob address (an ASLR-random base made a random word fall into
	 * a blob now and then, tools/lab/LESSONS.md) */
	lo = mmap((void *)0x40000000UL, 0x4000000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (lo != (void *)0x40000000UL) { perror("mmap 0x40000000"); return 2; }
	oemd_blob_data_2c120 = lo; oemd_blob_bss_10a30 = lo + DSZ;
	stk = (uint32_t)(uintptr_t)(lo + 0x10000);		/* caller frame of the function */
	heap = lo + 0x1000000;					/* vmalloc arena, 32 MB; stack below it */
	X = 539;
	for (n = 0; n < nst; n++) {
		for (i = 0; i < DSZ / 4; i++) ind[i] = word();
		for (i = 0; i < BSZ / 4; i++) inb[i] = word();
		for (i = 0; i < TP_LEN / 4; i++) tp[i] = word();
		arg[0] = arg[1] = 0;
		state(n);
		memcpy(oemd_blob_data_2c120, ind, DSZ); memcpy(oemd_blob_bss_10a30, inb, BSZ); memcpy(tparams + TP_OFF, tp, TP_LEN);
		tl = 0; nvm = 0; heap_ptr = heap;
		getcontext(&fnc);
		fnc.uc_stack.ss_sp = lo + 0x100000; fnc.uc_stack.ss_size = 0x800000; fnc.uc_link = &mainc;
		makecontext(&fnc, run, 0);
		swapcontext(&mainc, &fnc);
		dump('d', oemd_blob_data_2c120, ind, DSZ); dump('b', oemd_blob_bss_10a30, inb, BSZ);
#ifdef FN_VOID
		v0 = 0;
#endif
		P("v%x", (uint32_t)v0);
		if (argc > 2) printf("%s\n", tb); else printf("%08lx\n", crc32(0, (const unsigned char *)tb, tl));
	}
	return 0;
}
