/* openimp #1377 (worker Z): host harness for the rewritten T23 Tiziano_awb_fpga (t23_awb_fpga, cut out of
 * driver/t23/tx_isp_t23_core.c by t23_awb_fpga_check.sh into t23_awb_fpga.inc).  Reads the cases of
 * t23_awb_fpga_cases.py, traps the callees like tools/ko_emu/oracle_t23_awb_fpga.py and prints the crc32 of the same
 * canonical result text the vendor Unicorn run produced.  The parameter blocks hold 32-bit addresses: built -no-pie,
 * the function runs on a stack mapped below 4 GiB. */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <zlib.h>
#define __always_inline inline __attribute__((always_inline))
#define noinline __attribute__((noinline))
#define A4 __attribute__((aligned(4)))
static unsigned char zone_rgbg[1800] A4, zone_pix_cnt[900] A4, zone_rgbg_last[1800] A4, tisp_wb_zone_attr[675] A4;
static unsigned char tisp_wb_attr[32] A4, awb_pix_cnt[8] A4, awb_gain_original[8] A4, _awb_ct[4] A4;
static unsigned char _awb_cof[8] A4, _awb_mf_para[24] A4, _wb_static[8] A4, _AwbPointPos[8] A4;
static int32_t awb_rg_global, awb_bg_global;
static uintptr_t awb_moa;
static volatile uintptr_t first_frame;
static uint32_t ct_res[3];
static char log_[1 << 16];
static int nlog;
static void add(const char *s) { strcat(log_, nlog++ ? "," : ""); strcat(log_, s); }
static uint32_t hret(uint32_t h, const uint32_t *x, int n) { int i; for (i = 0; i < n; i++) h = (h ^ x[i]) * 0x01000193u; return h; }
static int32_t fix_point_mult2_32(uint32_t q, uint32_t a, uint32_t b) { uint32_t x[3] = { q, a, b }; return (int32_t)hret(0x9e3779b1u, x, 3); }
static const char *sym(uint32_t x)
{
	static char t[4][64]; static int k;
	struct { const char *n; void *p; uint32_t sz; } o[] = { { "zone_rgbg", zone_rgbg, 1800 }, { "zone_pix_cnt", zone_pix_cnt, 900 },
		{ "_awb_mf_para", _awb_mf_para, 24 }, { "_wb_static", _wb_static, 8 } };
	unsigned i;
	k = (k + 1) & 3;
	for (i = 0; i < 4; i++)
		if (x >= (uint32_t)(uintptr_t)o[i].p && x < (uint32_t)(uintptr_t)o[i].p + o[i].sz) {
			snprintf(t[k], 64, "%s+%u", o[i].n, x - (uint32_t)(uintptr_t)o[i].p); return t[k];
		}
	snprintf(t[k], 64, "%u", x); return t[k];
}
static int32_t *Tiziano_Awb_Ct_Detect(uintptr_t a0, uintptr_t a1, uintptr_t a2, uint32_t a3, uintptr_t e1, uintptr_t e2,
	uintptr_t e3, uint32_t e4, uint32_t e5, uintptr_t e6, uintptr_t e7, uintptr_t e8, uintptr_t e9, uintptr_t e10,
	uintptr_t e11, uintptr_t e12, uintptr_t e13, uintptr_t e14, uintptr_t e15, uintptr_t e16)
{
	char t[512];
	snprintf(t, sizeof t, "ctd:%s:%s:%u:%u:%u:%u:%u:%u:%u:%u:%u:%u:%u:%u:%u:%u:%u:%u", sym(a0), sym(a1), (uint32_t)a2, a3,
		 (uint32_t)e1, (uint32_t)e2, (uint32_t)e3, e4, e5, (uint32_t)e6, (uint32_t)e7, (uint32_t)e8, (uint32_t)e9,
		 (uint32_t)e10, (uint32_t)e11, (uint32_t)e12, (uint32_t)e13, (uint32_t)e14);
	add(t);
	((uint32_t *)(uintptr_t)e15)[0] = ct_res[0]; ((uint32_t *)(uintptr_t)e15)[1] = ct_res[1];
	*(uint32_t *)(uintptr_t)e16 = ct_res[2];
	return 0;
}
static int Tiziano_awb_set_gain(void *mf_para, uint32_t q, const uint32_t *gain_base)
{
	uint32_t *m = mf_para, x[7];
	char t[256];
	memcpy(x, m, 24); x[6] = q;
	snprintf(t, sizeof t, "gain:%s:(%u, %u, %u, %u, %u, %u):%u:%s", sym((uint32_t)(uintptr_t)mf_para), m[0], m[1], m[2], m[3], m[4], m[5], q,
		 sym((uint32_t)(uintptr_t)gain_base));
	add(t);
	return (int)hret(0xc2b2ae35u, x, 7);
}
static uint64_t t23_awb_fp_div64(uint32_t q, uint32_t a, uint32_t b)
{
	char t[96];
	snprintf(t, sizeof t, "div:%u:%u:%u", q, a, b); add(t);
	return b ? ((uint64_t)a << (q & 31)) / b : 0;
}
#include "t23_awb_fpga.inc"
static ucontext_t uc_main, uc_fn;
static uint32_t *F, *C;
static int32_t ret;
static void tramp(void) { ret = t23_awb_fpga(F, C); }
static uint32_t rd1(void) { unsigned v; if (scanf("%u", &v) != 1) exit(0); return v; }
static void rdn(uint32_t *w, int n) { int i; for (i = 0; i < n; i++) w[i] = rd1(); }
static void ints(char *o, const uint32_t *w, int n) { int i; o += strlen(o); for (i = 0; i < n; i++) o += sprintf(o, "%s%u", i ? "," : "", w[i]); }
int main(void)
{
	uint32_t *mem = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	char *stack = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	static char out[1 << 17];
	uint32_t *r = mem, *g = mem + 256, *b = mem + 512, *p = mem + 768, *geom = mem + 1024, *qw = mem + 1032, *cl = mem + 1040;
	uint32_t h[9], tmp[16], attr[675];
	int i;
	F = mem + 1060; C = mem + 1080;
	for (;;) {
		h[0] = rd1(); rdn(h + 1, 8);
		rdn((uint32_t *)_awb_cof, 2); rdn(cl, 10); rdn((uint32_t *)_wb_static, 2); rdn((uint32_t *)_AwbPointPos, 2);
		rdn(ct_res, 2); ct_res[2] = h[7]; rdn((uint32_t *)awb_gain_original, 2); rdn((uint32_t *)_awb_mf_para, 6);
		rdn(t23_awb_rg_hist, 15); rdn(t23_awb_bg_hist, 15); rdn(t23_awb_ct_hist, 15); rdn(C, 16);
		rdn(r, 225); rdn(g, 225); rdn(b, 225); rdn(p, 225);
		rdn((uint32_t *)zone_rgbg_last, 450); rdn((uint32_t *)zone_rgbg, 450); rdn((uint32_t *)zone_pix_cnt, 225);
		rdn(attr, 675); for (i = 0; i < 675; i++) tisp_wb_zone_attr[i] = attr[i];
		geom[0] = 0; geom[1] = h[0]; geom[2] = 0; geom[3] = h[1]; qw[0] = h[2];
		first_frame = h[4]; memset(tisp_wb_attr, 0, sizeof(tisp_wb_attr)); ((uint32_t *)tisp_wb_attr)[0] = h[5]; awb_moa = h[6];
		*(uint32_t *)_awb_ct = h[8]; memset(awb_pix_cnt, 0, 8); awb_rg_global = awb_bg_global = 0;
		F[0] = (uint32_t)(uintptr_t)r; F[1] = (uint32_t)(uintptr_t)g; F[2] = (uint32_t)(uintptr_t)b; F[3] = (uint32_t)(uintptr_t)p;
		F[4] = (uint32_t)(uintptr_t)_awb_cof; F[5] = (uint32_t)(uintptr_t)_awb_mf_para; F[6] = (uint32_t)(uintptr_t)geom; F[7] = h[3];
		F[8] = (uint32_t)(uintptr_t)_wb_static; F[9] = (uint32_t)(uintptr_t)qw; F[10] = (uint32_t)(uintptr_t)cl;
		log_[0] = 0; nlog = 0;
		getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
		makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
		sprintf(out, "%u|", (uint32_t)ret); ints(out, (uint32_t *)zone_rgbg, 450); strcat(out, "|");
		ints(out, (uint32_t *)zone_pix_cnt, 225); strcat(out, "|"); ints(out, (uint32_t *)zone_rgbg_last, 450); strcat(out, "|");
		for (i = 0; i < 675; i++) sprintf(out + strlen(out), "%02x", tisp_wb_zone_attr[i]);
		strcat(out, "|"); ints(out, (uint32_t *)tisp_wb_attr, 7); strcat(out, "|"); ints(out, (uint32_t *)awb_pix_cnt, 2);
		tmp[0] = awb_rg_global; tmp[1] = awb_bg_global; tmp[2] = first_frame;
		sprintf(out + strlen(out), "|%u|%u|", tmp[0], tmp[1]); ints(out, (uint32_t *)awb_gain_original, 2);
		sprintf(out + strlen(out), "|%u|", tmp[2]); ints(out, t23_awb_rg_hist, 15); strcat(out, "|"); ints(out, t23_awb_bg_hist, 15);
		strcat(out, "|"); ints(out, t23_awb_ct_hist, 15); sprintf(out + strlen(out), "|%u|", *(uint32_t *)_awb_ct);
		ints(out, (uint32_t *)_awb_mf_para, 6); sprintf(out + strlen(out), "|%s", log_);
		printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
}
