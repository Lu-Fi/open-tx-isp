/* openimp #1294 host harness: the lifted-source jz_isp_ccm (cut by the check script into jz_ccm.inc) runs on the
 * cases of t23_ccm_1294_cases.txt with mocked callees and prints the same result lines as the vendor Unicorn run. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
static unsigned char ccm_real[24];
static uint32_t ccm_ev, ccm_ct_value_now, ccm_ct_value_old;
static unsigned char cm_ev_list_now[8], cm_sat_list_now[8], ccm_parameter_itp[36];
static char calls[256];
static void add(const char *s) { if (calls[0]) strcat(calls, ","); strcat(calls, s); }
int32_t jz_isp_ccm_parameter_convert(void) { add("C"); return 0; }
uint32_t tiziano_ct_ccm_interpolation(int32_t a, int32_t b) { char t[48]; snprintf(t, sizeof t, "I(%d,%d)", a, b); add(t); return 0; }
int32_t cm_control(int32_t *p, int32_t sat, int32_t *out) { char t[32]; snprintf(t, sizeof t, "M(%d)", sat); add(t); return 0; }
void *jz_isp_ccm_para2reg(uintptr_t a, uintptr_t b) { add("P"); return 0; }
int32_t tiziano_ccm_lut_parameter(void *c) { add("L"); return 0; }
#include "jz_ccm.inc"
int main(void)
{
	uint32_t *lists = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	unsigned long c[26];
	int i;
	while (scanf("%lu", &c[0]) == 1) {
		uint32_t *st = (uint32_t *)ccm_real;
		for (i = 1; i < 26; i++) scanf("%lu", &c[i]);
		for (i = 0; i < 9; i++) { lists[i] = c[8 + i]; lists[16 + i] = c[17 + i]; }
		*(uint32_t **)(void *)cm_ev_list_now = lists;
		*(uint32_t **)(void *)cm_sat_list_now = lists + 16;
		ccm_ev = c[5]; ccm_ct_value_now = c[6]; ccm_ct_value_old = c[7];
		st[0] = c[0]; st[1] = c[1]; st[2] = c[2]; st[3] = 0; st[4] = c[3]; st[5] = c[4];
		calls[0] = 0;
		jz_isp_ccm();
		printf("%u %u %u %s\n", st[5], st[0], st[4], calls);
	}
	return 0;
}
