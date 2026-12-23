/* SPDX-License-Identifier: GPL-2.0 */
/* T31 binary oracle, block "p1843ae1": the short-exposure AE controller (driver/t31/tx_isp_tuning.c, extracted) vs
 * the vendor tx-isp-t31.ko (openimp #1843): tisp_ae1_ctrls_update 0x524c0, tisp_ae1_expt 0x51bf4, tisp_set_ae1_ag
 * 0x51a64, tisp_set_sensor_integration_time_short 0x4e74c.
 * The vendor hands tisp_ae1_expt / tisp_set_ae1_ag its pointer tables by value (IspAeTuneParam 23 words, IspAeExp
 * 16 words; o32: four words in $a0..$a3, 35 on the stack) and reaches the limit table through IspAeExp; ours uses
 * the objects directly.  The wrappers have the vendor's signature and move the pointed-to blocks into our objects
 * and back (table words: 5 _ae_result, 6 _ae_reg, 15 _AePointPos, 18 ae_comp_param, 19 ae_comp_ev_list,
 * 22 ae1_comp_ev_list; IspAeExp word k -> ae_exp_th.data[k]).
 * fix_point_*: the three one-line mappings of driver/t31/include/tx_isp_fixpt.h onto tx_isp_t31_fixvendor.h (that
 * directory is not on the block's include path); the vendor side runs its own fix_point functions. */
#include <stdint.h>
#include <stddef.h>
#include "tx_isp_t31_fixvendor.h"
typedef uint32_t u32;
static inline u32 fix_point_mult2_32(u32 q, u32 a, u32 b) { return t31_vendor_fixmul_u32(q, a, b); }
static inline u32 fix_point_mult3_32(u32 q, u32 a, u32 b, u32 c) { return t31_vendor_fixmul3_u32(q, a, b, c); }
static inline u32 fix_point_div_32(u32 q, u32 n, u32 d) { return t31_vendor_fixdiv_u32(q, n, d); }
extern uint32_t tisp_math_exp2(uint32_t val, uint32_t shift, uint32_t base);
extern uint32_t tisp_set_sensor_analog_gain_short(uint32_t requested_gain);
/* the sensor's short integration-time callbacks (vendor: sensor_ctrl + 116 / + 124; the allocator's result block
 * carries the register value as u16 at byte 18) */
extern int bo_alloc_its(uint32_t time, void *out);
extern int bo_set_its(uint32_t value, int flag);
static int data_b2ef0(uint32_t time, void **sensor_token_out)
{
	uint8_t out[24];
	int taken = bo_alloc_its(time, out);

	*sensor_token_out = (void *)(uintptr_t)(out[18] | (uint32_t)out[19] << 8);
	return taken;
}
static int data_b2ef8(uint32_t param, int flag) { return bo_set_its(param, flag); }

struct { uint8_t pad[0x50]; uint32_t min_integration_time_short, max_integration_time_short, max_again_short; }
	tisp_sensor_ctrl;
uint32_t bo_sensor_fn[3];	/* vendor sensor_ctrl + 116: the two callbacks */
uint32_t *bo_IspAeExp[16];	/* vendor IspAeExp */
uint32_t tisp_ae_ctrls[38];
struct ae_point_pos { uint32_t data[2]; } _AePointPos;
struct ae_reg { uint32_t data[32]; } _ae_reg;
struct ae_exp_th { uint32_t data[20]; } ae_exp_th;
struct ae_result { uint32_t data[6]; } _ae_result;
struct ae_comp_param { uint32_t data[6]; } ae_comp_param;
struct ae_ev_list { uint32_t data[10]; } ae1_ev_list, ae1_comp_ev_list, ae_comp_ev_list;
uint32_t ae_wdr_mode, data_a0de4, data_a0df8, data_a0dfc, ag1_new, dg1_new;
#include "t31_extract.h"

static void cp(uint32_t *d, const uint32_t *s, unsigned int words)
{
	while (words--)
		*d++ = *s++;
}

struct bo_tune { uint32_t *w[23]; };
struct bo_exp { uint32_t *w[16]; };

int bo_tisp_ae1_ctrls_update(void)
{
	int i, r;

	for (i = 8; i < 16; i++)
		ae_exp_th.data[i] = *bo_IspAeExp[i];
	r = tisp_ae1_ctrls_update();
	for (i = 8; i < 16; i++)
		*bo_IspAeExp[i] = ae_exp_th.data[i];
	return r;
}

int bo_tisp_ae1_expt(struct bo_tune t, struct bo_exp e)
{
	static const unsigned char lim[6] = { 8, 9, 11, 12, 13, 15 };
	uint32_t reg[6];
	int i, r;

	cp(reg, _ae_reg.data, 6);
	cp(_ae_result.data, t.w[5], 6);
	cp(_ae_reg.data, t.w[6], 6);
	cp(ae_comp_param.data, t.w[18], 6);
	cp(ae_comp_ev_list.data, t.w[19], 10);
	for (i = 0; i < 6; i++)
		ae_exp_th.data[lim[i]] = *e.w[lim[i]];
	r = tisp_ae1_expt();
	cp(t.w[6], _ae_reg.data, 6);
	cp(t.w[22], ae1_comp_ev_list.data, 10);
	cp(_ae_reg.data, reg, 6);
	return r;
}

void bo_tisp_set_ae1_ag(struct bo_tune t, struct bo_exp e)
{
	uint32_t reg[6], pos = _AePointPos.data[0];

	cp(reg, _ae_reg.data, 6);
	cp(_ae_result.data, t.w[5], 6);
	cp(_ae_reg.data, t.w[6], 6);
	_AePointPos.data[0] = *t.w[15];
	ae_exp_th.data[11] = *e.w[11];
	tisp_set_ae1_ag();
	cp(t.w[6], _ae_reg.data, 6);
	cp(_ae_reg.data, reg, 6);
	_AePointPos.data[0] = pos;
}

void bo_set_it_short(uint32_t time) { tisp_set_sensor_integration_time_short(time); }
