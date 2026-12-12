/* host shim for tools/ko_emu/oracle_t41_tmo_select_1268.py (openimp #1268) */
#include "tx_isp_t41_tmo_map.h"
void sel(unsigned char *p, unsigned int shift, const unsigned int *sums, const unsigned int *counts);
void sel(unsigned char *p, unsigned int shift, const unsigned int *sums, const unsigned int *counts)
{
	t41_tmo_select_kernels(p, shift, sums, counts);
}
