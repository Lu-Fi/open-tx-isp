/* openimp #539 (worker Z): host harness for the rewritten T21 jz_isp_lsc_ct (L_jz_isp_lsc_ct, cut out of
 * driver/t21/tx_isp_t21_adr_oem.inc by t21_lsc_ct_check.sh into t21_lsc_ct.inc).  Reads the cases of
 * t21_lsc_ct_cases.py, runs the function with the same trapped callees as tools/ko_emu/oracle_t21_lsc_ct.py and
 * prints the crc32 of the result line (Python repr) the vendor Unicorn run produced.  Build -no-pie: the OEM layer
 * passes addresses as 32-bit words. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#define __always_inline inline __attribute__((always_inline))
#define noinline __attribute__((noinline))
static uint32_t lsc_lut_num, lsc_change_flag, lsc_change_flag_last, gain_no_change, mesh_scale, lsc_gain_old;
static uint32_t mesh_lsc_str[9];
static unsigned char tiziano_lsc_ct_points[16] __attribute__((aligned(4))), ct[4] __attribute__((aligned(4)));
static unsigned char ct_last[8] __attribute__((aligned(4)));
static unsigned char d_linear[8188] __attribute__((aligned(4))), t_linear[8188] __attribute__((aligned(4)));
static unsigned char a_linear[8188] __attribute__((aligned(4)));
static const char t21_lsc_mesh_scale_msg[] = "mesh scale is failed\n";
static char log_[1 << 16];
static int nlog;
static void add(const char *s) { strcat(log_, nlog++ ? ", " : ""); strcat(log_, s); }
static uint32_t hret(uint32_t h, const uint32_t *x, int n)
{
	int i;
	for (i = 0; i < n; i++) h = (h ^ x[i]) * 0x01000193u;
	return h;
}
typedef uint64_t (*lfn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint64_t L_tisp_simple_intp(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return 0; }
static uint64_t L_jz_isp_lsc_interpolate(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return 0; }
static uint64_t L_jz_isp_lsc_inter_str(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return 0; }
static uint32_t t21_lift_call5(lfn fn, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{
	char t[160];
	uint32_t x[5] = { a0, a1, a2, a3, a4 };
	if (fn == L_tisp_simple_intp) {
		x[2] = a2 == (uint32_t)(uintptr_t)mesh_lsc_str ? 345 : a2;
		snprintf(t, sizeof t, "('intp', %u, %u, %s)", a0, a1, a2 == (uint32_t)(uintptr_t)mesh_lsc_str ? "'str'" : "'?'");
		add(t);
		return hret(0xc2b2ae35u, x, 3) & 0x1fff;
	}
	if (fn == L_jz_isp_lsc_interpolate) {
		snprintf(t, sizeof t, "('li', %u, %u, %u, %u, %u)", a0, a1, a2, a3, a4); add(t);
		return hret(0x9e3779b1u, x, 5);
	}
	snprintf(t, sizeof t, "('ls', %u, %u, %u)", a0, a1, a2); add(t);
	return hret(0x85ebca6bu, x, 3);
}
static int32_t system_reg_write(uint32_t a, uint32_t v) { char t[64]; snprintf(t, sizeof t, "('reg', %u, %u)", a, v); add(t); return 0; }
static int32_t isp_printf(uint32_t level, const char *fmt, ...) { char t[32]; snprintf(t, sizeof t, "('printf', %u)", level); add(t); return 0; }
#include "t21_lsc_ct.inc"
static void rd(uint32_t *w, int n) { int i; for (i = 0; i < n; i++) if (scanf("%u", &w[i]) != 1) w[i] = 0; }
int main(void)
{
	uint32_t h[12];
	static char out[1 << 17];
	while (scanf("%u", &h[0]) == 1) {
		uint64_t r;
		rd(h + 1, 11);
		lsc_lut_num = h[0]; memcpy(tiziano_lsc_ct_points, &h[1], 16); lsc_gain_old = h[5];
		memcpy(ct, &h[6], 4); memcpy(ct_last, &h[7], 4); lsc_change_flag = h[8]; lsc_change_flag_last = h[9];
		gain_no_change = h[10]; mesh_scale = h[11];
		rd((uint32_t *)(void *)d_linear, 33); rd((uint32_t *)(void *)t_linear, 33); rd((uint32_t *)(void *)a_linear, 33);
		log_[0] = 0; nlog = 0;
		r = L_jz_isp_lsc_ct(0, 0, 0, 0, 0);
		snprintf(out, sizeof out, "(%u, %u, %u, (%s%s))", (uint32_t)r, lsc_change_flag, lsc_change_flag_last, log_, nlog == 1 ? "," : "");
		printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
