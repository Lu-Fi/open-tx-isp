/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p1876": tisp_ae_wdr_en (driver/t31/tx_isp_tuning.c, extracted) vs the vendor
 * tx-isp-t31.ko 0x54114 (openimp #1876).  The vendor's flag array IspAeFlag[0..10] is compared with our single
 * flag words (moved in and out by the wrapper; [2] and [3] are not touched by either side); the
 * vendor's private copy ae_wdr_en has no counterpart in this driver and is not compared.  The anti-flicker
 * table, the limit / pointer loaders and the two statistics-window reloads are recorded calls. */
#include <stdint.h>
#include <stddef.h>
typedef uint32_t u32;
#define pr_info(...) do { } while (0)
/* sensor attribute words, as driver/t31/include/tx_isp_core.h (TISP_SI_WORD_FPS 0xb, TISP_SI_WORD_TOTAL_SIZE 0xf) */
struct tisp_sensor_info_blob { u32 words[24]; } sensor_info;
#define tisp_si_fps(i) ((i)->words[0xb])
#define tisp_si_total_width(i) ((i)->words[0xf] & 0xffff)
#define tisp_si_total_height(i) ((i)->words[0xf] >> 16)
extern int tiziano_ae_init_exp_th(void);
extern int tiziano_ae_set_hardware_param(int ae_index, uint32_t *param, int shortcut);
extern int tiziano_deflicker_expt(uint32_t flicker_t, uint32_t param2, uint32_t param3, uint32_t param4,
				  uint32_t *lut_array, uint32_t *nodes_count);
struct ae_parameter { uint32_t data[42]; } _ae_parameter;
struct flicker_t { uint32_t data[6]; } _flicker_t;
struct deflick_lut { uint32_t data[120]; } _deflick_lut;
struct nodes_num { uint32_t data[8]; } _nodes_num;
uint32_t IspAeFlag, data_a0de4, data_a0df0, data_a0df4, data_a0df8, data_a0dfc, ae_wdr_mode, data_a0e04, data_a0e08;
uint32_t bo_flags[11];		/* vendor IspAeFlag[0..10] */
#include "t31_extract.h"
int bo_tisp_ae_wdr_en(int enable)
{
	int ret;

	IspAeFlag = bo_flags[0];
	data_a0de4 = bo_flags[1];
	data_a0df0 = bo_flags[4];
	data_a0df4 = bo_flags[5];
	data_a0df8 = bo_flags[6];
	data_a0dfc = bo_flags[7];
	ae_wdr_mode = bo_flags[8];
	data_a0e04 = bo_flags[9];
	data_a0e08 = bo_flags[10];
	ret = tisp_ae_wdr_en(enable);
	bo_flags[0] = IspAeFlag;
	bo_flags[1] = data_a0de4;
	bo_flags[4] = data_a0df0;
	bo_flags[5] = data_a0df4;
	bo_flags[6] = data_a0df8;
	bo_flags[7] = data_a0dfc;
	bo_flags[8] = ae_wdr_mode;
	bo_flags[9] = data_a0e04;
	bo_flags[10] = data_a0e08;
	return ret;
}
