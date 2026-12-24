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
#if defined(FN_tiziano_ae_init) || defined(FN_tisp_ae0_process_impl)
/* whole-function rules "init" / "proc" of the oracle: every callee is a logged stand-in, the STIR words change after each */
#include <stdarg.h>
static const char oem_str_4894[] = "%s:%d Kmalloc error!!!\n";
static const char oem_str_48ac[] = "sorry,set integration time 0 failed!\n";
static uint32_t ncall;
#define OW(o, i) ((uint32_t *)(void *)(o) + (i))
struct stirf { uint32_t *w; int kind; uint32_t mod; };	/* kind 0 flip, 1 step3, 2 mod9 */
static void stir(void)
{
#ifdef FN_tiziano_ae_init
	uint32_t *const sw[] = { OW(oem__exp_parameter, 10), OW(oem__ae_result, 0), OW(oem__ae_result, 1), OW(oem__ae_result, 2),
		OW(oem__ae_result, 3), OW(oem__ae_result, 4), OW(oem__ae_result, 5), OW(oem__AePointPos, 0), OW(oem_sensor_info, 12),
		OW(oem_sensor_info, 18), OW(oem__flicker_t, 0), OW(oem_ae_comp_param, 2), OW(oem_IspAe0WmeanParam, 9),
		OW(oem_IspAe1WmeanParam, 9), OW(oem_tisp_ae_ctrls, 11) };
	const struct stirf sf[] = { { OW(oem_ta_custom_en, 0), 0, 5 }, { OW(oem_IspAeFlag, 8), 1, 7 } };
#else
	uint32_t *const sw[] = { OW(oem__ae_reg, 0), OW(oem__ae_reg, 1), OW(oem__ae_reg, 2), OW(oem__AePointPos, 0),
		OW(oem_ae_ev_init_strict, 0), OW(oem_IspAeTuneParam, 0), OW(oem_IspAe0WmeanParam, 0), OW(oem_IspAeExp, 3) };
	const struct stirf sf[] = { { OW(oem_ta_custom_en, 0), 0, 5 }, { OW(oem_IspAeFlag, 8), 1, 7 }, { OW(oem_IspAeFlag, 9), 0, 3 },
		{ OW(oem_frame_cunt, 0), 0, 4 }, { OW(oem_tisp_ae_ctrls, 0), 0, 6 }, { OW(oem_EffectFrame, 0), 2, 3 } };
#endif
	uint32_t c = ++ncall, r0 = *sw[1], h = (r0 ^ r0 >> 9) + c, i, f;

	for (i = 0; i < ARRAY_SIZE(sw); i++) *sw[i] ^= (0x10101 * c) & 0xfffffff;
	for (i = 0; i < ARRAY_SIZE(sf); i++) {
		f = *sf[i].w;
		if (h % sf[i].mod) continue;
		if (sf[i].kind == 0) *sf[i].w = f ^ 1;
		else if (sf[i].kind == 1 && f < 3) *sf[i].w = (f + 1) % 3;
		else if (sf[i].kind == 2 && f < 9) *sf[i].w = (f + c) % 9;
	}
}
static int isp_printf(uint32_t level, const char *fmt, ...)
{
	size_t n = strlen(fmt);

	while (n && (fmt[n - 1] == '\n' || fmt[n - 1] == ' ')) n--;
	P("p%x:%.*s;", level, (int)n, fmt);
	return 0;
}
static void *t23_aelift_kmalloc(uint32_t size) { return (void *)HEAP; }
static uint32_t safe(uint32_t w) { return (0xd3 >> (w >> 28)) & 1 ? w ^ 0x80000000u : w; }	/* as rnd(): no address */
static uint64_t safe64(uint64_t q) { return safe((uint32_t)q) | (uint64_t)safe((uint32_t)(q >> 32)) << 32; }
static void pstk(const uint32_t *f, int n)	/* stack words behind the four home words, as pointers */
{
	int i;

	for (i = 0; i < n; i++) { P(","); pn(f[4 + i]); }
}
#define STANDIN_(name, res, stir_, ...) \
static noinline uint64_t LA_##name(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp) \
{ \
	const uint32_t *f = (const uint32_t *)(uintptr_t)csp; \
	uint64_t r_ = (res); \
	(void)f; __VA_ARGS__; stir_; return r_; \
}
#define STANDIN(name, res, ...) STANDIN_(name, res, stir(), __VA_ARGS__)
/* the real callee only computes: no stir (the oracle explains why) */
#define STANDIN_PURE(name, res, ...) STANDIN_(name, res, (void)0, __VA_ARGS__)
STANDIN(tisp_set_sensor_integration_time, (a0 & 7) == 3, P("cit(%x);", a0))
STANDIN(system_reg_write_ae, 0, P("crw(%x,%x,%x);", a0, a1, a2))
#ifdef FN_tiziano_ae_init
STANDIN(tiziano_ae_params_refresh, 0, P("cpr();"))
STANDIN(tiziano_ae_init_exp_th, 0, P("cth();"))
STANDIN(tiziano_ae_para_addr, 0, P("cpa();"))
STANDIN(tiziano_ae_set_hardware_param, 0, P("chw(%x,%x,%x);", a0, a1, a2))
STANDIN(tisp_set_sensor_analog_gain, 0, P("cag(%x);", a0))
STANDIN_PURE(fix_point_mult3_32, (uint32_t)(a1 ^ (a2 * 3) ^ (a3 << 5)), P("cm3(%x,%x,%x,%x);", a0, a1, a2, a3))
STANDIN(tisp_set_sensor_integration_time_short, (a0 & 7) == 5, P("cits(%x);", a0))
STANDIN(tisp_set_sensor_analog_gain_short, 0, P("cags(%x);", a0))
STANDIN(tiziano_deflicker_expt, 0, P("cdf(%x,%x,%x,%x", a0, a1, a2, a3), pstk(f, 2), P(");"))
#else
STANDIN(Tiziano_ae0_fpga, 0, P("cfp(%x,%x,%x,%x", a0, a1, a2, a3), pstk(f, 53), P(");"))
STANDIN(tisp_set_ae0_ag, 0, P("csa(%x,%x,%x,%x", a0, a1, a2, a3), pstk(f, 35), P(");"))
STANDIN_PURE(fix_point_mult3_64, safe64((a2 | (uint64_t)a3 << 32) * 3 + f[4] + ((uint64_t)f[6] << 7)), P("cm6(%x,%x,%x", a0, a2, a3), pstk(f, 4), P(");"))
STANDIN_PURE(fix_point_mult2_32, safe((a1 * 5) ^ a2), P("cm2(%x,%x,%x);", a0, a1, a2))
STANDIN_PURE(tisp_log2_fixed_to_fixed, safe((a0 >> 3) ^ 0x1234), P("clg(%x,%x,%x);", a0, a1, a2))
STANDIN(tisp_ae_g_scene_luma, 0, P("csl("), pn(a0), P(");"))
static noinline uint64_t LA_JZ_Isp_Ae_Dg2reg(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	uint32_t *out = (uint32_t *)(uintptr_t)a1, *unit = (uint32_t *)(uintptr_t)a3;

	P("cd2(%x,%x)[%x,%x,%x,%x];", a0, a2, out[0], out[1], unit[0], unit[1]);
	out[0] = safe(a2 ^ 0x5a5a0000 ^ a0); out[1] = safe(a2 * 7 + 1);
	stir();
	return 0;
}
static noinline uint32_t t23_aelift_event_push(uint32_t channel, uint32_t event)
{
	const uint32_t *w = (const uint32_t *)(uintptr_t)event;

	P("cep(%x)[%x,%x,%x];", channel, w[2], w[4], w[5]);
	stir();
	return 0;
}
#endif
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
static uint32_t *img, *heap0, arg[3], stk;	/* img: every object's words, in objs[] order, at the object's offset */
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
#elif defined(FN_tiziano_ae_init)
	ncall = 0;
	W(oem_ta_custom_en)[0] = flag();
	i = rnd(); W(oem_IspAeFlag)[8] = (i = (uint32_t[]){ 0, 1, 2, i }[nx() % 4]);
	W(oem_IspAeExp)[4] = n % 2 ? (uint32_t)(uintptr_t)oem_dg0_cache + 8 : (uint32_t)(uintptr_t)oem_ae_exp_th + 16;
	heap_len[0] = 0x3580; nheap = 1;
	for (i = 0; i < 0x3580 / 4; i++) heap0[i] = word();
	arg[0] = rnd(); arg[1] = rnd(); arg[2] = rnd();
#elif defined(FN_tisp_ae0_process_impl)
	{
		uint32_t N = nx() % 9, r;

		ncall = 0;
		W(oem__exp_parameter)[10] = N;
#ifdef DEPTH_1704	/* openimp #1704: 1 = depth outside 0..8, 2 = the bound it must act like */
		{
			static const uint32_t bad[6][2] = { { 9, 8 }, { 10, 8 }, { 100, 8 }, { 0x7fffffffu, 8 },
							    { 0x80000000u, 0 }, { 0xffffffffu, 0 } };
			N = bad[n % 6][1];
			W(oem__exp_parameter)[10] = bad[n % 6][DEPTH_1704 - 1];
		}
#endif
		W(oem_ta_custom_en)[0] = nx() % 8 == 0 ? flag() : 0;
		r = rnd(); W(oem_IspAeFlag)[8] = (uint32_t[]){ 0, 1, 2, r }[nx() % 4];
		W(oem_IspAeFlag)[9] = flag();
		r = word(); W(oem_frame_cunt)[0] = (uint32_t[]){ 0, 0, 1, r }[nx() % 4];
		W(oem_tisp_ae_ctrls)[0] = nx() % 4 == 0 ? flag() : 0;
		if (n % 3 == 0) W(oem_total_gain_old)[0] = W(oem_ad0_cache)[N] << 6;
		if (n % 3 == 1 && N) W(oem_again_old)[0] = W(oem_ag0_cache)[N - 1] << 6;
		heap_len[0] = 0x3580; nheap = 1;
		for (i = 0; i < 0x3580 / 4; i++) heap0[i] = word();
		W(oem_ae_show_info)[0] = (uint32_t)HEAP;
	}
#endif
}
#define CAT_(a, b) a##b
#define CAT(a, b) CAT_(a, b)
static void run(void) { v0 = CAT(LA_, FN)(arg[0], arg[1], arg[2], 0, stk); }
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
		arg[0] = arg[1] = arg[2] = 0; nheap = 0; heap_len[0] = 0;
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
		if (argc > 2) printf("%s\n", tb); else printf("%08lx\n", crc32(0, (const unsigned char *)tb, tl));
	}
	return 0;
}
