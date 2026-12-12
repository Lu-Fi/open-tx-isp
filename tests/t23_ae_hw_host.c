/* openimp #539 (worker Z5): host harness for the rewritten T23 tiziano_ae_set_hardware_param
 * (LA_tiziano_ae_set_hardware_param, cut out of driver/t23/tx_isp_t23_ae_oem.inc by t23_ae_hw_check.sh into
 * t23_ae_hw.inc).  Reads the cases of t23_ae_hw_cases.py, runs the function with the register writes recorded like
 * tools/ko_emu/oracle_t23_ae_hw.py and prints the crc32 of the canonical result text (oracle txt(); any argument
 * prints the text).  The parameter words are passed as a 32-bit address: built -no-pie. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#define noinline __attribute__((noinline))
static char out[4096];
static void t23_aelift_reg_write(uint32_t reg, uint32_t value)
{
	sprintf(out + strlen(out), "%sw:%x:%x", out[strlen(out) - 1] == '|' ? "" : ",", reg, value);
}
static uint64_t LA_system_reg_write_ae(uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t csp)
{
	(void)a3; (void)csp;
	sprintf(out + strlen(out), "%sae:%x:%x:%x", out[strlen(out) - 1] == '|' ? "" : ",", a0, a1, a2);
	return 0;
}
#include "t23_ae_hw.inc"
static uint32_t p[38];
int main(int argc, char **argv)
{
	uint32_t unit, skip, v0;
	char hdr[16];
	int i;

	(void)argv;
	while (scanf("%u %u", &unit, &skip) == 2) {
		for (i = 0; i < 38; i++)
			if (scanf("%u", &p[i]) != 1) return 1;
		strcpy(out, "?|");
		v0 = (uint32_t)LA_tiziano_ae_set_hardware_param(unit, (uint32_t)(uintptr_t)p, skip, 0, 0);
		sprintf(hdr, "%x", v0);
		memmove(out + strlen(hdr), out + 1, strlen(out));	/* "?|log" -> "<v0>|log" */
		memcpy(out, hdr, strlen(hdr));
		if (argc > 1) puts(out);
		else printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
	return 0;
}
