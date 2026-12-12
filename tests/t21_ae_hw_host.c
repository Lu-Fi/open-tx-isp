/* openimp #539 (worker Z): host harness for the rewritten T21 tiziano_ae_set_hardware_param (cut out of
 * driver/t21/tx_isp_t21_adr_oem.inc by t21_ae_hw_check.sh into t21_ae_hw.inc).  Reads the cases of
 * t21_ae_hw_cases.py and prints the crc32 of the result line (Python repr) of tools/ko_emu/oracle_t21_ae_hw.py. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#define __always_inline inline __attribute__((always_inline))
#define noinline __attribute__((noinline))
static unsigned char _ae_parameter[152] __attribute__((aligned(4))), ae_first[8] __attribute__((aligned(4)));
static char log_[4096];
static int nlog;
static void add(const char *s) { strcat(log_, nlog++ ? ", " : ""); strcat(log_, s); }
static int32_t system_reg_write(uint32_t a, uint32_t v) { char t[64]; snprintf(t, sizeof t, "('reg', %u, %u)", a, v); add(t); return 0; }
static uint64_t L_system_reg_write_ae(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return 0; }
static uint32_t t21_lift_call5(uint64_t (*fn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t),
			       uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{
	char t[80];
	snprintf(t, sizeof t, "('ae', %u, %u, %u)", a0, a1, a2); add(t);
	return 0;
}
#include "t21_ae_hw.inc"
int main(void)
{
	uint32_t w[39];
	char out[8192];
	int i;
	while (scanf("%u", &w[0]) == 1) {
		uint64_t r;
		for (i = 1; i < 39; i++) if (scanf("%u", &w[i]) != 1) w[i] = 0;
		memcpy(ae_first, &w[0], 4); memcpy(_ae_parameter, &w[1], 152);
		log_[0] = 0; nlog = 0;
		r = L_tiziano_ae_set_hardware_param(0, 0, 0, 0, 0);
		snprintf(out, sizeof out, "(%u, %u, (%s%s))", (uint32_t)r, *(uint32_t *)(void *)ae_first, log_, nlog == 1 ? "," : "");
		printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
