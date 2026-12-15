/* openimp #1322: print the T33 defog section (14) of an IQ bin as hex, for tools/ko_emu/prof_t33_defog.py */
#include <stdio.h>
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define TX_ISP_T33 1
#include "tx_isp_t32_iq.h"
int main(int argc, char **argv)
{
	static u8 b[1 << 20];
	FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
	u32 n, l = 0, o, i;

	if (!f)
		return 2;
	n = fread(b, 1, sizeof(b), f);
	fclose(f);
	o = t32_iq_section(b, n, 14, &l);
	if (!o || l < 260)
		return 1;
	for (i = 0; i < l; i++)
		printf("%02x", b[o + i]);
	printf("\n");
	return 0;
}
