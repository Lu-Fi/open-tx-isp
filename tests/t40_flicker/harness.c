/* openimp #1161: driver/common/tx_isp_flicker.h on a sequence of samples from stdin (4 parameters, then 225 words per
 * run); writes the published flag and the whole state block after every run (tools/ko_emu/diff_t40_flicker.py). */
#include <stdint.h>
#include <stdio.h>
#include FLICKER_H

int main(void)
{
	static struct tx_isp_flicker f;
	uint32_t q[4], smp[225], flag;

	if (fread(q, 4, 4, stdin) != 4)
		return 2;
	while (fread(smp, 4, 225, stdin) == 225) {
		flag = tx_isp_flicker_detect(&f, q, smp);
		fwrite(&flag, 4, 1, stdout);
		fwrite(f.info, 4, TX_ISP_FLK_WORDS, stdout);
	}
	return 0;
}
