/* T31 ae0_tune2 luma phase (FIFO push, sample-only flag, weighted FIFO mean) for tools/ko_emu/oracle_t31_ae0_luma.py
 * (openimp #1928): ae0_tune2_luma of driver/t31/tx_isp_tuning.c (t31_extract.h, tests/t31_binoracle/extract.py)
 * behind a plain entry.  The function reads only these two members of the solver state. */
#include <stdint.h>
struct ae0_tune { uint32_t sample, stable; };
struct exp_parameter { uint32_t data[11]; } _exp_parameter;
uint32_t ae0_ev_fifo[16], IspAeFlag, ftune_wmeans_state;
unsigned int ae_fifo_depth_override;

#include "t31_extract.h"

uint32_t bo_ae0_luma(uint32_t sample, uint32_t stable)
{
	struct ae0_tune t = { sample, stable };

	return ae0_tune2_luma(&t);
}
