/* openimp #539 (worker Z): host harness for the rewritten T21 tiziano_ct_ccm_interpolation and cm_control
 * (cut out of driver/t21/tx_isp_t21_adr_oem.inc by t21_ccm_leaf_check.sh into t21_ccm_leaf.inc together with the
 * lifted L_fix_point_mult2_32 they call).  Reads the cases of t21_ccm_leaf_cases.py and prints the crc32 of the
 * result line the vendor Unicorn run (tools/ko_emu/oracle_t21_ccm_leaf.py --freeze) produced.  Build -no-pie:
 * the OEM layer passes addresses as 32-bit words. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#define __always_inline inline __attribute__((always_inline))
#define noinline __attribute__((noinline))
struct t21_ccm_runtime_view {
	uint32_t force_update, last_ev, ev_threshold, last_ct, ct_threshold, saturation;
};
static struct t21_ccm_runtime_view ccm_real;
static uint8_t oem_ct_list_18619[16] __attribute__((aligned(4)));
static uint8_t oem_ct_flag_18620[4] __attribute__((aligned(4)));
static uint8_t oem_ct_flag_last_18621[4] __attribute__((aligned(4)));
static unsigned char ccm_parameter[36] __attribute__((aligned(4)));
static unsigned char _ccm_d_parameter[36] __attribute__((aligned(4))), _ccm_t_parameter[36] __attribute__((aligned(4)));
static unsigned char _ccm_a_parameter[36] __attribute__((aligned(4)));
static unsigned char cm_in[72] __attribute__((aligned(4))), s_in[72] __attribute__((aligned(4)));
static uint32_t src[9], dst[9];
#define T21_OEM_VA_CCM_PARAMETER 0x1900c96cu
#define LIFT_XLATE(va) ((va) == T21_OEM_VA_CCM_PARAMETER ? (uint32_t)(uintptr_t)ccm_parameter : 0)
static __always_inline uint32_t t21_ccm_absdiff(uint32_t a, uint32_t b) { return a < b ? b - a : a - b; }
#include "t21_ccm_leaf.inc"
static char out[8192];
static void list(const uint32_t *w, int n, int last)
{
	int i;
	strcat(out, "[");
	for (i = 0; i < n; i++) sprintf(out + strlen(out), "%s%u", i ? ", " : "", w[i]);
	strcat(out, last ? "])" : "], ");
}
static void rd(uint32_t *w, int n) { int i; for (i = 0; i < n; i++) if (scanf("%u", &w[i]) != 1) w[i] = 0; }
int main(void)
{
	char kind[4];
	while (scanf("%3s", kind) == 1) {
		strcpy(out, "(");
		if (!strcmp(kind, "ct")) {
			uint32_t h[5];
			rd(h, 5);
			ccm_real.force_update = h[2];
			*(uint32_t *)(void *)oem_ct_flag_last_18621 = h[3];
			*(uint32_t *)(void *)oem_ct_flag_18620 = h[4];
			rd((uint32_t *)(void *)oem_ct_list_18619, 4);
			rd((uint32_t *)(void *)_ccm_d_parameter, 9); rd((uint32_t *)(void *)_ccm_t_parameter, 9);
			rd((uint32_t *)(void *)_ccm_a_parameter, 9); rd((uint32_t *)(void *)ccm_parameter, 9);
			L_tiziano_ct_ccm_interpolation(h[0], h[1], 0, 0, 0);
			list((uint32_t *)(void *)oem_ct_list_18619, 4, 0);
			list((uint32_t *)(void *)oem_ct_flag_18620, 1, 0);
			list((uint32_t *)(void *)oem_ct_flag_last_18621, 1, 0);
			list((uint32_t *)(void *)ccm_parameter, 9, 1);
		} else {
			uint32_t sat;
			rd(&sat, 1); rd(src, 9); rd(dst, 9);
			rd((uint32_t *)(void *)cm_in, 18); rd((uint32_t *)(void *)s_in, 18);
			L_cm_control((uint32_t)(uintptr_t)src, sat, (uint32_t)(uintptr_t)dst, 0, 0);
			list(dst, 9, 0);
			list((uint32_t *)(void *)cm_in, 18, 0);
			list((uint32_t *)(void *)s_in, 18, 1);
		}
		printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
