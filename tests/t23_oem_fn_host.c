/* openimp #539 (translator N): host harness for rewritten T23 OEM-layer functions that take pointer / stack
 * arguments: AE (driver/t23/tx_isp_t23_ae_oem.inc) and, with -DLAYER_LD, ADR / defog (tx_isp_t23_adr_oem.inc).
 * t23_oem_fn_check.sh cuts one function per build into t23_oem_fn.inc (-DFN=<name> -DFN_<name>).  Generates the
 * states of tools/ko_emu/oracle_t23_oem_fn.py (same xorshift32 stream and state rules), runs the function and prints
 * the crc32 of the canonical result text per state (a second argument prints the text).  The sensor gain setters and
 * the ADR / defog parameter set-up are the oracle's logged stand-ins; the fixed-point helpers and tisp_ae_g_luma are
 * the driver's own (t23_oem_fn_dep.inc).  The objects (t23_oem_fn_objs.inc: the AE objects of the driver's
 * lifta_vamap table, or the two ADR / defog blobs), the heap buffers, the argument block and the stack the function
 * runs on live below 2 GB: the OEM layer keeps pointers in 32-bit words (MIPS32). */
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
#define HEAP(k) (LO + 0x100000 + 0x1000 * (k))
#define NHEAP 4
struct obj { const char *name; uint32_t off, size; };
#include "t23_oem_fn_objs.inc"	/* #define oem_<name> ((uint8_t *)(LO + off)); static const struct obj objs[] */
static char tb[1 << 20];
static size_t tl;
#define P(...) (tl += snprintf(tb + tl, sizeof(tb) - tl, __VA_ARGS__))
static uint32_t heap_len[NHEAP], nheap;
static void pn(uint32_t w)	/* a word: pointer into an object / heap buffer -> name + offset */
{
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(objs); i++)
		if (w - (uint32_t)(LO + objs[i].off) < ((objs[i].size + 3) & ~3u)) { P("p%s+%x", objs[i].name, w - (uint32_t)(LO + objs[i].off)); return; }
	for (i = 0; i < nheap; i++)
		if (w - (uint32_t)HEAP(i) < heap_len[i]) { P("pheap%u+%x", i, w - (uint32_t)HEAP(i)); return; }
	P("%x", w);
}
#if defined(FN_fix_point_mult2) || defined(FN_fix_point_mult2_64) || defined(FN_fix_point_div_64)
#define FN_PURE		/* no object is read or written: none exists */
#endif
static uint64_t div64_u64(uint64_t a, uint64_t b) { return b ? a / b : 0; }	/* the oracle's kernel stand-in */
#ifdef LAYER_LD
#define PFX LD_
#define tparams ((uint8_t *)(LO + 0x300000))
static uint16_t curve[129];	/* tisp_gamma_param_array_get stand-in: the state's Y nodes */
static int32_t tisp_gamma_param_array_get(int32_t id, int32_t *buf, int32_t *size) { P("cgam(%x);", id); memcpy(buf, curve, 258); return 0; }
static uint64_t LD_tiziano_defog_set_reg_params(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp) { P("csetreg;"); return 0; }
static uint64_t LD_tiziano_adr_params_init(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp) { P("cinit;"); return 0; }
static uint64_t LD_tiziano_defog_params_init(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp) { P("cinit;"); return 0; }
#else
#define PFX LA_
static uint64_t LA_tisp_set_sensor_analog_gain(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	P("cag(%x);", a0);
	return 0x400 + (a0 & 0x3fff);
}
static uint64_t LA_tisp_set_sensor_digital_gain_short(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	P("cdg(%x);", a0);
	return 0x400 + (a0 & 0x3ff);
}
#define T23_AE_WORDS(obj) ((uint32_t *)(void *)(obj))
#define T23_AE_VA(obj) ((uint32_t)(uintptr_t)(obj))
#ifndef FN_PURE
static uint32_t lift_xlate(uint32_t va)	/* the lifted helpers name tisp_ae_hist, sensor_info and (unused) helper addresses */
{
	return va == 0x1901f694u ? T23_AE_VA(oem_tisp_ae_hist) : va == 0x19002c8cu ? T23_AE_VA(oem_sensor_info) : va;
}
#define LIFT_XLATE(va) lift_xlate((uint32_t)(va))
#endif
#endif
#include "t23_oem_fn_dep.inc"
#include "t23_oem_fn.inc"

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
static uint32_t *img, arg[4], *stk;	/* img: every object's words, in objs[] order, at the object's offset */
static uint64_t ret;
#define W(o) ((uint32_t *)(void *)(o))
#define H(k) ((uint32_t *)(void *)HEAP(k))
#if defined(FN_tisp_adr_param_array_get) || defined(FN_tisp_adr_param_array_set)
#define IMAGE_BYTES 0xbc8
#define ASK_OFF 0x898
#else
#define IMAGE_BYTES 0x854
#define ASK_OFF 0x46c
#endif
static int cmp16(const void *a, const void *b) { return (int)*(const uint16_t *)a - (int)*(const uint16_t *)b; }
#define DW(va) (W(oemd_blob_data_2c120)[((va) - 0x2c120) / 4])
#define BW(va) (W(oemd_blob_bss_10a30)[((va) - 0x10a30) / 4])
static int cmp32(const void *a, const void *b) { return *(const uint32_t *)a < *(const uint32_t *)b ? -1 : *(const uint32_t *)a > *(const uint32_t *)b; }
static void state(int n)	/* = oracle state(); works on the live objects, the input copy is taken afterwards */
{
	uint32_t i, k, r;

	(void)i; (void)k; (void)r;
#if defined(FN_tisp_ae_target)
	{
		uint32_t sh = n % 8 ? nx() % 13 : 20 + nx() % 12, lim = 1u << (4 + nx() % 16), cnt = 0, w, x;

		while (cnt < 10) {
			w = nx() % lim;
			for (i = 0; i < cnt && H(0)[i] != w; i++) ;
			if (i == cnt) H(0)[cnt++] = w;
		}
		if (n % 4) qsort(H(0), 10, 4, cmp32);
		for (i = 0; i < 10; i++) H(1)[i] = n % 16 ? nx() % 0x1000 : rnd();
		heap_len[0] = heap_len[1] = 40; nheap = 2;
		k = nx() % 12;
		if (k >= 10) x = nx() % (2 * lim);
		else if (nx() & 1) x = H(0)[k];
		else x = H(0)[k] + nx() % 64;
		arg[0] = (uint32_t)((uint64_t)x << sh) | (nx() & ((1u << sh) - 1));
		arg[1] = (uint32_t)HEAP(0); arg[2] = (uint32_t)HEAP(1); arg[3] = sh;
	}
#elif defined(FN_tisp_set_ae0_ag)
	W(oem_IspAeFlag)[0] = flag();
	r = rnd(); k = nx() % 4;
	W(oem_tisp_ae_ctrls)[0] = k == 2 ? 1 : k == 3 ? r : 0;
	W(oem_tisp_ae_ctrls)[17] = flag();
	if (n % 4 != 3) {
		W(oem_tisp_ae_ctrls)[1] = 0x400 + nx() % 0x40000;
		W(oem_tisp_ae_ctrls)[2] = 0x400 + nx() % 0x40000;
		W(oem_tisp_ae_ctrls)[4] = 0x400 + nx() % 0x40000;
		W(oem_ag_new)[0] = 0x400 + nx() % 0x40000;
		W(oem_dg_new)[0] = 0x400 + nx() % 0x40000;
	}
	H(1)[0] = word(); H(1)[1] = 0x400 + nx() % 0x40000; H(1)[2] = 0x400 + nx() % 0x8000; H(1)[3] = word();
	H(0)[0] = word();
	if (n % 3 == 0) { H(0)[1] = H(1)[1]; H(0)[2] = H(1)[2]; }
	else if (n % 3 == 1) { H(0)[1] = word(); H(0)[2] = H(1)[2]; }
	else { H(0)[1] = H(1)[1]; H(0)[2] = word(); }
	H(0)[3] = word();
	H(2)[0] = nx() % 17;
	H(3)[0] = n % 5 ? 0x400 + nx() % 0x8000 : rnd();
	heap_len[0] = heap_len[1] = 16; heap_len[2] = heap_len[3] = 4; nheap = 4;
	for (i = 0; i < 4; i++) arg[i] = rnd();
	stk[5] = (uint32_t)HEAP(0); stk[6] = (uint32_t)HEAP(1); stk[15] = (uint32_t)HEAP(2); stk[26] = (uint32_t)HEAP(3);
#elif defined(FN_tisp_ae_g_scene_luma)
	W(oem__AePointPos)[0] = nx() % 17;
	W(oem__exp_parameter)[10] = nx() % 9;
	if (n % 4 != 3) {
		W(oem_sensor_info)[0] = 16 + nx() % 4000; W(oem_sensor_info)[1] = 16 + nx() % 4000;
		W(oem_tisp_ae_hist)[0] = nx() % 0x200000; W(oem_tisp_ae_hist)[255] = nx() % 0x200000;
		W(oem__ae_parameter)[38] = nx() % 8; W(oem__ae_parameter)[39] = nx() % 8;
		for (i = 0; i < 20; i++) W(oem_ev0_cache)[i] = nx() % 0x4000000;
	}
	else {
		W(oem_sensor_info)[0] = 1 + nx() % 0x10000; W(oem_sensor_info)[1] = 1 + nx() % 0x10000;
	}
	if ((uint32_t)((int32_t)(W(oem_sensor_info)[0] * W(oem_sensor_info)[1]) / 4) << W(oem__AePointPos)[0] == 0) {
		W(oem_sensor_info)[0] = 640; W(oem_sensor_info)[1] = 480;	/* no zero divisor */
	}
	if (n % 16 == 7) memset(oem_ev0_cache, 0, 80);	/* cached EV 0: the scene EV is raised to 1 */
	if (n % 8 == 5) memset(oem_tisp_ae_hist, 0, 1024);
	H(0)[0] = word(); heap_len[0] = 4; nheap = 1;
	arg[0] = (uint32_t)HEAP(0);
#elif defined(FN_tiziano_deflicker_expt)
	r = 1 + nx() % 400; k = nx() % 5;
	arg[0] = k == 0 ? 50 : k == 1 ? 60 : k == 2 ? 100 : k == 3 ? 120 : r;
	arg[1] = (1 + nx() % 240) << 16; arg[1] |= 1 + nx() % 4;
	for (i = 0; i < 124; i++) H(0)[i] = word();
	H(1)[0] = word();
	heap_len[0] = 4 * 124; heap_len[1] = 4; nheap = 2;
	arg[2] = 1 + nx() % 4000; arg[3] = rnd();
	stk[4] = (uint32_t)HEAP(0); stk[5] = (uint32_t)HEAP(1);
#elif defined(FN_fix_point_mult2) || defined(FN_fix_point_mult2_64)
	{
#ifdef FN_fix_point_mult2
		uint32_t q = nx() % 64, v[4];
#else
		uint32_t q = 1 + nx() % 63, v[4];	/* never 0: the vendor code would shift by 64 */
#endif

		for (i = 0; i < 4; i++) v[i] = rnd();
		for (i = 0; i < 4; i++) {
			k = nx() % 4;
			if (k == 0) v[i] = 0;
			else if (k == 1) v[i] &= 0xffff;
		}
		arg[0] = q; arg[1] = rnd(); arg[2] = v[0]; arg[3] = v[1]; stk[4] = v[2]; stk[5] = v[3];
	}
#elif defined(FN_tiziano_ae_para_addr)
	W(oem_IspAeFlag)[8] = flag();
#elif defined(FN_fix_point_div_64)
	{
		uint32_t q = nx() % 41, v[4];

		for (i = 0; i < 4; i++) v[i] = rnd();
		for (i = 0; i < 4; i++) {
			k = nx() % 4;
			if (k == 0) v[i] = 0;
			else if (k == 1) v[i] &= 0xffff;
		}
		if (v[2] == 0 && v[3] == 0) v[2] = 1 + (nx() & 0xff);
		if (n % 8 == 3) {	/* x = y / 2^s: the remainder meets the divisor exactly */
			uint32_t sh = 1 + nx() % 8;
			uint64_t y = (((uint64_t)v[3] << 32) | v[2]) & ~0xffULL, x;

			if (!y) y = 0x100;
			x = y >> sh;
			v[0] = (uint32_t)x; v[1] = (uint32_t)(x >> 32); v[2] = (uint32_t)y; v[3] = (uint32_t)(y >> 32);
		}
		arg[0] = q; arg[1] = rnd(); arg[2] = v[0]; arg[3] = v[1]; stk[4] = v[2]; stk[5] = v[3];
	}
#elif defined(FN_tiziano_adr_gamma_refresh)
	{
		uint16_t ys[129], xs[129];

		for (i = 0; i < 129; i++) ys[i] = nx() % 0x1000;
		for (i = 0; i < 129; i++) xs[i] = nx() % 0x1000;
		if (n % 4) { qsort(ys, 129, 2, cmp16); qsort(xs, 129, 2, cmp16); }
		if (n % 16 == 9) { r = 1 + nx() % 4; for (i = 0; i < 129; i++) ys[i] = r; }
		memcpy(curve, ys, 258);
		memcpy(&DW(0x2f1cc), xs, 258);
		for (i = 0; i < 9; i++) (&DW(0x2e5b8))[i] = n % 8 ? nx() % 0x1100 : word();
	}
#elif defined(FN_tisp_s_defog_str_internal)
	{
		static const uint32_t lin[5] = { 0x1546c, 0x15448, 0x15424, 0x15400, 0x153dc }, wdr[5] = { 0x13fe4, 0x13fc0, 0x13f9c, 0x13f78, 0x13f54 };
		uint32_t a, b;

		for (i = 0; i < 0x1600 / 4; i++) ((uint32_t *)(void *)(tparams + 0x26800))[i] = word();
		r = rnd(); BW(0x15538) = n % 3 == 0 ? 0 : n % 3 == 1 ? 1 : r;
		DW(0x32cbc) = n % 4 ? nx() % 64 : rnd();
		DW(0x2f8b0) = (uint32_t)(uintptr_t)&DW(0x32cbc);
		for (i = 0; i < 5; i++) DW(0x2f8cc - 4 * i) = (uint32_t)(uintptr_t)&BW(n % 2 ? lin[i] : wdr[i]);
		a = nx() & 0xff; b = nx() & 0xff; r = rnd();
		H(0)[0] = n % 4 == 0 ? 0x80 : n % 4 == 1 ? a : n % 4 == 2 ? b : r;
		heap_len[0] = 4; nheap = 1;
		arg[0] = rnd(); arg[1] = (uint32_t)HEAP(0);
	}
#elif defined(FN_defog_wei_interpcot)
	{
		uint32_t rows = nx() % 11, cols = nx() % 19, cnt = rows * cols, top = 1 + nx() % 32;

		for (i = 0; i < cnt; i++) H(0)[i] = nx() % top;
		H(0)[cnt] = word();
		for (i = 0; i < cnt; i++) H(1)[i] = n % 4 ? nx() % 64 : nx() % 0x100000;
		H(1)[cnt] = word();
		for (i = 0; i < 34; i++) H(2)[i] = word();
		heap_len[0] = heap_len[1] = 4 * (cnt + 1); heap_len[2] = 136; nheap = 3;
		arg[0] = rows; arg[1] = cols; arg[2] = (uint32_t)HEAP(0); arg[3] = (uint32_t)HEAP(1); stk[4] = (uint32_t)HEAP(2);
	}
#elif defined(FN_tisp_adr_param_array_get) || defined(FN_tisp_defog_param_array_get)
	for (i = 0; i < IMAGE_BYTES / 4 + 8; i++) H(0)[i] = word();
	H(1)[0] = word();
	heap_len[0] = IMAGE_BYTES + 32; heap_len[1] = 4; nheap = 2;
	arg[0] = rnd(); arg[1] = (uint32_t)HEAP(0); arg[2] = (uint32_t)HEAP(1); arg[3] = rnd();
#elif defined(FN_tisp_adr_param_array_set) || defined(FN_tisp_defog_param_array_set)
	for (i = 0; i < IMAGE_BYTES / 4 + 8; i++) H(0)[i] = word();
	r = rnd();
	H(0)[ASK_OFF / 4] = n % 3 == 0 ? 0 : n % 3 == 1 ? 1 : r;	/* the word that asks for the computed blocks */
	heap_len[0] = IMAGE_BYTES + 32; nheap = 1;
	arg[0] = rnd(); arg[1] = (uint32_t)HEAP(0); arg[2] = rnd(); arg[3] = rnd();
#endif
}
#define CAT_(a, b) a##b
#define CAT(a, b) CAT_(a, b)
static void run(void) { ret = CAT(PFX, FN)(arg[0], arg[1], arg[2], arg[3], (uint32_t)(uintptr_t)stk); }
int main(int argc, char **argv)
{
	static uint32_t in[0x10000], hin[NHEAP][0x400];
	int n, nst = argc > 1 ? atoi(argv[1]) : 2000;
	uint32_t i, k, w;
	ucontext_t mainc, fnc;
	uint8_t *lo;

	lo = mmap((void *)LO, 0x4000000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (lo != (void *)LO) { perror("mmap"); return 2; }
	img = (uint32_t *)(void *)lo;
	stk = (uint32_t *)(void *)(LO + 0x200000);		/* the o32 argument words of the call */
	X = 539;
	for (n = 0; n < nst; n++) {
		for (k = 0; k < ARRAY_SIZE(objs); k++)
			for (i = 0; i < (objs[k].size + 3) / 4; i++) img[objs[k].off / 4 + i] = word();
		memset(arg, 0, sizeof(arg)); memset(stk, 0, 4 * 32); nheap = 0;
		state(n);
		memcpy(in, img, sizeof(in));
		for (k = 0; k < nheap; k++) memcpy(hin[k], H(k), heap_len[k]);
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
		for (k = 0; k < nheap; k++)
			for (i = 0; i < heap_len[k] / 4; i++) {
				if (H(k)[i] == hin[k][i]) continue;
				P("heap%u+%x=", k, 4 * i); pn(H(k)[i]); P(";");
			}
#if FN_RES == 0
		ret = 0;
#elif FN_RES == 1
		ret &= 0xffffffffu;
#endif
		P("v%x:%x", (uint32_t)ret, (uint32_t)(ret >> 32));
		if (argc > 2) printf("%s\n", tb); else printf("%08lx\n", crc32(0, (const unsigned char *)tb, tl));
	}
	return 0;
}
