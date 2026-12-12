/* openimp #539 (worker Z): host harness for the T21 tiziano_af_set_regs (the C body of tx_isp_t21_recovered.c, which
 * the OEM-layer L_tiziano_af_set_regs now runs), cut out by t21_af_regs_check.sh into t21_af_regs.inc.  Reads the
 * cases of t21_af_regs_cases.py and prints the crc32 of the result line of tools/ko_emu/oracle_t21_af_regs.py. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#define W(n, l) static uint32_t n##_w[l]; static unsigned char *const n = (unsigned char *)n##_w;
static uint32_t IspAfStaticParam[14];
W(stAFParam_Zone, 36) W(stAFParam_ThresEnable, 13) W(stAFParam_FIR0_V, 5) W(stAFParam_FIR1_V, 5) W(stAFParam_IIR0_H, 10)
W(stAFParam_IIR1_H, 10) W(stAFParam_FIR0_Ldg, 8) W(stAFParam_FIR1_Ldg, 8) W(stAFParam_IIR0_Ldg, 8) W(stAFParam_IIR1_Ldg, 8)
W(stAFParam_FIR0_Coring, 4) W(stAFParam_FIR1_Coring, 4) W(stAFParam_IIR0_Coring, 4) W(stAFParam_IIR1_Coring, 4)
static char log_[8192];
static int nlog;
static int32_t system_reg_write(uint32_t a, uint32_t v)
{
	sprintf(log_ + strlen(log_), "%s%u:%u", nlog++ ? ";" : "", a, v);
	return 0;
}
/* the body indexes its blocks through (uintptr_t *) casts written for the 32-bit target */
#define uintptr_t uint32_t
#include "t21_af_regs.inc"
#undef uintptr_t
int main(void)
{
	uint32_t *blk[15] = { IspAfStaticParam, stAFParam_Zone_w, stAFParam_ThresEnable_w, stAFParam_FIR0_V_w, stAFParam_FIR1_V_w,
		stAFParam_IIR0_H_w, stAFParam_IIR1_H_w, stAFParam_FIR0_Ldg_w, stAFParam_FIR1_Ldg_w, stAFParam_IIR0_Ldg_w,
		stAFParam_IIR1_Ldg_w, stAFParam_FIR0_Coring_w, stAFParam_FIR1_Coring_w, stAFParam_IIR0_Coring_w, stAFParam_IIR1_Coring_w };
	static const int len[15] = { 14, 36, 13, 5, 5, 10, 10, 8, 8, 8, 8, 4, 4, 4, 4 };
	char out[16384];
	int k, i;
	for (;;) {
		int32_t r;
		for (k = 0; k < 15; k++)
			for (i = 0; i < len[k]; i++)
				if (scanf("%u", &blk[k][i]) != 1) return 0;
		log_[0] = 0; nlog = 0;
		r = tiziano_af_set_regs();
		sprintf(out, "%u|", (uint32_t)r);
		for (i = 0; i < 36; i++) sprintf(out + strlen(out), "%s%u", i ? "," : "", stAFParam_Zone_w[i]);
		sprintf(out + strlen(out), "|%s", log_);
		printf("%08lx\n", crc32(0, (const unsigned char *)out, strlen(out)));
	}
}
