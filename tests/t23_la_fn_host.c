/* openimp #539 (translator E): host harness for the rewritten T23 AE OEM-layer functions of
 * driver/t23/tx_isp_t23_ae_oem.inc (cut out by t23_la_fn_check.sh into t23_la_fn.inc, one function per build:
 * -DFN=<name> -DFN_<name>).  Generates the states of tools/ko_emu/oracle_t23_la_fn.py (same xorshift32 stream and
 * state rules), runs the function with tisp_math_exp2 / fix_point_mult2 / fix_point_div replaced by the oracle's
 * logged stand-ins and prints the crc32 of the canonical result text per state (a second argument prints the text).
 * The AE objects (t23_la_fn_objs.inc, made from the driver's lifta_vamap table), the heap buffers and the stack the
 * function runs on live below 2 GB: the OEM layer keeps pointers in 32-bit words (MIPS32). */
#define _GNU_SOURCE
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
#define LO 0x40000000UL
#define HEAP (LO + 0x100000)
struct obj { const char *name; uint32_t off, size; };
#include "t23_la_fn_objs.inc"	/* #define oem_<name> ((uint8_t *)(LO + off)); static const struct obj objs[] */
static char tb[1 << 20];
static size_t tl;
#define P(...) (tl += snprintf(tb + tl, sizeof(tb) - tl, __VA_ARGS__))
static uint32_t heap_len[2], nheap;
static void pn(uint32_t w)	/* a word: pointer into an object / heap buffer -> name + offset */
{
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(objs); i++)
		if (w - (uint32_t)(LO + objs[i].off) < ((objs[i].size + 3) & ~3u)) { P("p%s+%x", objs[i].name, w - (uint32_t)(LO + objs[i].off)); return; }
	if (nheap && w - (uint32_t)HEAP < heap_len[0]) { P("pheap0+%x", w - (uint32_t)HEAP); return; }
	P("%x", w);
}
typedef uint64_t la_fn(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t LA_tisp_math_exp2(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	P("cexp2(%x,%x,%x);", a0, a1, a2);
	return (a0 ^ (a0 >> 7)) & 0x7fff;
}
static uint64_t LA_fix_point_mult2(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	const uint32_t *f = (const uint32_t *)(uintptr_t)csp;

	P("cmult2(%x,%x,%x:%x,%x:%x);", a0, a2, a3, 0, f[4], f[5]);
	return (uint64_t)a2 * (f[4] & 0xffff);
}
static uint64_t LA_fix_point_div(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	const uint32_t *f = (const uint32_t *)(uintptr_t)csp;
	uint64_t n = a2 | (uint64_t)a3 << 32, d = f[4] | (uint64_t)f[5] << 32;

	P("cdiv(%x,%x:%x,%x:%x);", a0, a2, a3, f[4], f[5]);
	return (uint32_t)(d ? n / d : 0);
}
static void t23_aelift_reg_write(uint32_t reg, uint32_t value) { P("r%x=%x;", reg, value); }
/* module callees of one function: logged stand-ins, the same as the oracle's XSTUB */
#define M2_BODY { P("cm2(%x,%x,%x);", a0, a1, a2); return (uint32_t)(a1 * 31 + a2 * 7 + a0) | (uint64_t)((a1 ^ a2) & 0xffff) << 32; }
#define D32_BODY { P("cd32(%x,%x,%x);", a0, a1, a2); return (uint32_t)((a1 ^ (a2 >> 3)) + a0) | (uint64_t)(a2 & 0xff) << 32; }
#if defined(FN_tisp_ae0_process)
static uint64_t LA_tisp_ae0_ctrls_update(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp) { P("cctrls;"); return 0; }
static uint64_t LA_tisp_ae0_process_impl(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp) { P("cimpl;"); return 0; }
#elif defined(FN_fix_point_mult3_32)
static uint64_t LA_fix_point_mult2_32(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp) M2_BODY
#elif defined(FN_AePweightCalculate)
static uint64_t LA_fix_point_mult2_32(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp) M2_BODY
static uint64_t LA_fix_point_div_32(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp) D32_BODY
static uint64_t LA_tisp_log2_fixed_to_fixed(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	P("cl2(%x,%x,%x);", a0, a1, a2);
	return (a0 >> 1) ^ a1;
}
#endif
#include "t23_la_fn.inc"

static uint32_t X;
static uint32_t nx(void) { X ^= X << 13; X ^= X >> 17; X ^= X << 5; return X; }
static uint32_t rnd(void)	/* a random word that is no address of the oracle's emulators or of this harness */
{
	uint32_t w = nx();

	return (0xd3 >> (w >> 28)) & 1 ? w ^ 0x80000000u : w;
}
static uint32_t word(void)
{
	static const uint32_t sp[5] = { 0, 1, 0xffffffffu, 0x80000000u, 0 };
	uint32_t x = nx(), k;

	if ((x & 15) < 13) return rnd();
	k = (x >> 4) % 5;
	return k == 4 ? (nx() & 0xff) : sp[k];
}
static uint32_t flag(void)
{
	uint32_t x = nx();

	if (x & 1) return 1;
	return x & 2 ? 0 : rnd();
}
static uint32_t pick3(int n) { uint32_t r = rnd(); return n % 3 == 0 ? 0 : n % 3 == 1 ? 1 : r; }
static uint32_t *img, *heap0, arg[4], stk;	/* img: every object's words, in objs[] order, at the object's offset */
static uint64_t v0;
#define W(o) ((uint32_t *)(void *)(o))
static void state(int n)	/* = oracle state(); works on the live objects, the input copy is taken afterwards */
{
	uint32_t i;

	(void)i;
#if defined(FN_tisp_ae0_ctrls_update) || defined(FN_tiziano_ae_init_exp_th)
	if (n % 4 != 3) {
		for (i = 0; i < 16; i++) W(oem_ae_exp_th)[i] = nx() % 0x8000;
		for (i = 8; i < 12; i++) W(oem_sensor_ctrl)[i] = nx() % 0x8000;
	}
#endif
#if defined(FN_tisp_ae0_ctrls_update)
	for (i = 0; i < 8; i++) W(oem_ae_extra_at_list_wdr)[i] = flag();
	for (i = 0; i < 16; i++) W(oem_IspAeExp)[i] = (uint32_t)(uintptr_t)oem_ae_exp_th + 4 * (n % 2 ? (i + 8) % 16 : i);
	heap_len[0] = 0x3580; nheap = 1;
	for (i = 0; i < 0x3580 / 4; i++) heap0[i] = word();
	W(oem_ae_show_info)[0] = (uint32_t)HEAP;
#elif defined(FN_tisp_ae0_get_hist)
	heap_len[0] = 0x800; nheap = 1;
	for (i = 0; i < 0x200; i++) heap0[i] = word();
	arg[0] = (uint32_t)HEAP; arg[1] = pick3(n); arg[2] = pick3(n / 3);
	if (n % 8 == 5) {
		memset(heap0, 0, 0x800);
		memset(W(oem_IspAeStatic) + 0x546, 0, 0x800);
	}
#elif defined(FN_tisp_ae0_get_statistics)
	heap_len[0] = 0x1000; nheap = 1;
	for (i = 0; i < 0x400; i++) heap0[i] = word();
	arg[0] = (uint32_t)HEAP; arg[1] = 0xf001f001u;
	if (n % 4 == 0) {
		arg[1] = (nx() % 16) << 28; arg[1] |= (nx() % 16) << 12; arg[1] |= rnd() & 0x0fff0fffu;
	}
#elif defined(FN_tisp_ae0_process)
	W(oem_ta_custom_en)[0] = pick3(n);
#elif defined(FN_system_reg_write_ae)
	{
		uint32_t r = rnd();

		arg[0] = n % 6 == 0 ? 1 : n % 6 == 1 ? 2 : n % 6 == 2 ? 3 : n % 6 == 3 ? 0 : n % 6 == 4 ? 4 : r;
	}
	arg[1] = rnd(); arg[2] = rnd();
#elif defined(FN_fix_point_mult2_32) || defined(FN_fix_point_mult3_32) || defined(FN_fix_point_div_32) || defined(FN_AePweightCalculate)
#if defined(FN_fix_point_mult2_32) || defined(FN_fix_point_mult3_32)
	arg[0] = n % 8 ? nx() % 32 : nx() % 64;
#else
	arg[0] = n % 8 ? nx() % 32 : 32 + nx() % 8;
#endif
	for (i = 1; i < 4; i++) {
		if (n % 5) {
			uint32_t a = rnd(), b = nx() & 0xffff, c = nx() & 0xff, d = word();

			arg[i] = (n >> 3) % 4 == 0 ? a : (n >> 3) % 4 == 1 ? b : (n >> 3) % 4 == 2 ? c : d;
		} else {
			arg[i] = rnd();
		}
	}
#if defined(FN_fix_point_div_32)
	if (arg[2] == 0) arg[2] = 1;
	if (n % 16 == 3) arg[1] = arg[2] * (nx() % 5);
	if (n % 16 == 5) arg[1] = arg[2] >> 1 | arg[2] * (nx() % 3);
#elif defined(FN_AePweightCalculate)
	if (n % 16 == 7) arg[1] = 0;
#endif
#elif defined(FN_tisp_ae_g_luma)
	heap_len[0] = 16; nheap = 1;
	for (i = 0; i < 4; i++) heap0[i] = word();
	arg[0] = (uint32_t)HEAP;
	if (n % 8) { W(oem_sensor_info)[0] = 16 + nx() % 4000; W(oem_sensor_info)[1] = 16 + nx() % 3000; }
	if (W(oem_sensor_info)[0] * W(oem_sensor_info)[1] + 3 < 7) { W(oem_sensor_info)[0] = 3 + nx() % 100; W(oem_sensor_info)[1] = 2; }
	if (n % 4 == 1)
		for (i = 0; i < 256; i++) W(oem_tisp_ae_hist)[i] = nx() % 0x2000;
#endif
}
#define CAT_(a, b) a##b
#define CAT(a, b) CAT_(a, b)
static void run(void) { v0 = CAT(LA_, FN)(arg[0], arg[1], arg[2], arg[3], stk); }
int main(int argc, char **argv)
{
	static uint32_t in[0x10000], hin[0x4000];
	int n, nst = argc > 1 ? atoi(argv[1]) : 2000;
	uint32_t i, k, w;
	ucontext_t mainc, fnc;
	uint8_t *lo;

	lo = mmap((void *)LO, 0x4000000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (lo != (void *)LO) { perror("mmap"); return 2; }
	img = (uint32_t *)(void *)lo; heap0 = (uint32_t *)(void *)HEAP;
	stk = (uint32_t)(LO + 0x200000);			/* caller frame of the function */
	X = 539;
	for (n = 0; n < nst; n++) {
		for (k = 0; k < ARRAY_SIZE(objs); k++)
			for (i = 0; i < (objs[k].size + 3) / 4; i++) img[objs[k].off / 4 + i] = word();
		arg[0] = arg[1] = arg[2] = arg[3] = 0; nheap = 0; heap_len[0] = 0;
		state(n);
		memcpy(in, img, sizeof(in)); memcpy(hin, heap0, heap_len[0]);
		tl = 0;
		getcontext(&fnc);
		fnc.uc_stack.ss_sp = lo + 0x400000; fnc.uc_stack.ss_size = 0x800000; fnc.uc_link = &mainc;
		makecontext(&fnc, run, 0);
		swapcontext(&mainc, &fnc);
		for (k = 0; k < ARRAY_SIZE(objs); k++)
			for (i = 0; i < (objs[k].size + 3) / 4; i++) {
				w = img[objs[k].off / 4 + i];
				if (w == in[objs[k].off / 4 + i]) continue;
				P("%s+%x=", objs[k].name, 4 * i); pn(w); P(";");
			}
		for (i = 0; i < heap_len[0] / 4; i++) {
			if (heap0[i] == hin[i]) continue;
			P("heap0+%x=", 4 * i); pn(heap0[i]); P(";");
		}
#ifdef FN_VOID
		v0 = 0;
#endif
		P("v%x", (uint32_t)v0);
#ifdef FN_V1
		P(":%x", (uint32_t)(v0 >> 32));
#endif
		if (argc > 2) printf("%s\n", tb); else printf("%08lx\n", crc32(0, (const unsigned char *)tb, tl));
	}
	return 0;
}
