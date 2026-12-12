/* openimp #539 (worker Z): host harness for the rewritten T21 jz_isp_ccm (L_jz_isp_ccm, cut out of
 * driver/t21/tx_isp_t21_adr_oem.inc by t21_ccm_z_check.sh into t21_ccm.inc).  Reads the cases of
 * t21_ccm_z_cases.py, runs the function with mocked OEM callees and prints the crc32 of the same result line the
 * vendor Unicorn run (tools/ko_emu/oracle_t21_jz_isp_ccm.py --freeze) produced. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#define __always_inline inline __attribute__((always_inline))
struct t21_ccm_runtime_view {
	uint32_t force_update, last_ev, ev_threshold, last_ct, ct_threshold, saturation;
};
static struct t21_ccm_runtime_view ccm_real;
static uint32_t _ev, _ct;
static unsigned char cm_ev_list[36] __attribute__((aligned(4))), cm_sat_list[36] __attribute__((aligned(4)));
static unsigned char ccm_parameter[36] __attribute__((aligned(4)));
/* pointers travel as 32-bit words on the camera: hand out small handles on the host */
static void *handle[8];
static uint32_t ptr_handle(void *p)
{
	uint32_t i;
	for (i = 1; i < 8 && handle[i]; i++)
		if (handle[i] == p) return i;
	handle[i] = p;
	return i;
}
#define T21_CCM_PTR(p) ptr_handle((void *)(p))
#define T21_OEM_VA_CCM_PARAMETER 0x1900c96cu
#define LIFT_XLATE(va) ((va) == T21_OEM_VA_CCM_PARAMETER ? ptr_handle(ccm_parameter) : 0)
static char log_[4096];
static unsigned long cs[64];
static int nconv;
static void add(const char *s) { if (log_[0]) strcat(log_, ";"); strcat(log_, s); }
static void words(char *t, uint32_t h)
{
	uint32_t *w = handle[h];
	int i;
	for (i = 0; i < 9; i++) sprintf(t + strlen(t), "%s%u", i ? "," : "", w ? w[i] : 0);
}
typedef uint64_t (*lfn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
static uint32_t mat_h, reg_h;
#define DEF(n) static uint64_t n(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
DEF(L_jz_isp_ccm_parameter_convert) DEF(L_tiziano_ct_ccm_interpolation) DEF(L_cm_control) DEF(L_jz_isp_ccm_para2reg)
DEF(L_tiziano_ccm_lut_parameter)
static uint64_t L_jz_isp_ccm_parameter_convert(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t sp)
{
	int i;
	add("C");
	for (i = 0; i < nconv; i++) ((uint32_t *)&ccm_real)[cs[45 + 2 * i] / 4] = cs[46 + 2 * i];
	if ((long)cs[45 + 2 * nconv] != -1) _ct = cs[45 + 2 * nconv];
	return 0;
}
static uint64_t L_tiziano_ct_ccm_interpolation(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t sp)
{
	char t[64]; snprintf(t, sizeof t, "I(%u,%u)", a0, a1); add(t); return 0;
}
static uint64_t L_cm_control(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t sp)
{
	char t[64]; int i;
	snprintf(t, sizeof t, "M(%s,%u)", handle[a0] == ccm_parameter ? "par" : "?", a1); add(t);
	for (i = 0; i < 9; i++) ((uint32_t *)handle[a2])[i] = cs[26 + i];
	mat_h = a2; return 0;
}
static uint64_t L_jz_isp_ccm_para2reg(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t sp)
{
	char t[160]; int i;
	sprintf(t, "P(%s,", a1 == mat_h ? "mat" : "?"); words(t, a1); strcat(t, ")"); add(t);
	for (i = 0; i < 9; i++) ((uint32_t *)handle[a0])[i] = cs[35 + i];
	reg_h = a0; return 0;
}
static uint64_t L_tiziano_ccm_lut_parameter(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t sp)
{
	char t[160];
	sprintf(t, "L(%s,", a0 == reg_h ? "reg" : "?"); words(t, a0); strcat(t, ")"); add(t); return 0;
}
static void t21_ccm_call(lfn fn, uint32_t a0, uint32_t a1, uint32_t a2)
{
	fn(a0, a1, a2, 0, 0);
}
#include "t21_ccm.inc"
int main(void)
{
	char line[8192], out[8192];
	while (fgets(line, sizeof line, stdin)) {
		char *p = line; int i, n = 0; uint64_t r;
		while (n < 64 && sscanf(p, "%ld%n", (long *)&cs[n], &i) == 1) { p += i; n++; }
		memcpy(&ccm_real, (uint32_t[6]){ cs[0], cs[1], cs[2], cs[3], cs[4], cs[5] }, 24);
		for (i = 0; i < 9; i++) { ((uint32_t *)cm_ev_list)[i] = cs[6 + i]; ((uint32_t *)cm_sat_list)[i] = cs[15 + i]; }
		_ev = cs[24]; _ct = cs[25];
		nconv = cs[44];	/* fields: ccm 0-5, ev_list 6-14, sat_list 15-23, _ev 24, _ct 25, matrix 26-34, regs 35-43 */
		log_[0] = 0; memset(handle, 0, sizeof handle); mat_h = reg_h = 0;
		r = L_jz_isp_ccm(0, 0, 0, 0, 0);
		{
			uint32_t *s = (uint32_t *)&ccm_real;
			snprintf(out, sizeof out, "%u %u,%u,%u,%u,%u,%u %u %s", (uint32_t)r, s[0], s[1], s[2], s[3], s[4], s[5], _ct, log_);
		}
		printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
