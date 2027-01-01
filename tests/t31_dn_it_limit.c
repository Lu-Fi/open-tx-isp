/* A day / night switch keeps the integration time limit in force.  Real functions of tx_isp_tuning.c, sc4336p numbers:
 * bank limit 2246 (day) / 1796 (night), sensor limit 2996 at 15 fps, 1796 at 25 fps, 50 Hz step 450 lines. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef int32_t s32;
struct words { uint32_t data[20]; };
static struct words ae_exp_th, _ae_parameter, _flicker_t, _deflick_lut, _nodes_num;
static struct { uint32_t max_integration_time, max_again, max_dgain, min_integration_time, max_integration_time_short,
	max_again_short, min_integration_time_short, integration_time_apply_delay, again_apply_delay, dgain_apply_delay; } tisp_sensor_ctrl;
static uint32_t tisp_ae_ctrls[44], ae_wdr_mode, data_a0c08, ae_comp_default, ae_comp_x, bank_it;
static uint32_t IspAeFlag, data_a0de4, data_a0de8, data_a0df0, data_a0df4, data_a0df8, data_a0e04, data_a0e08, data_a0dfc;
static int sensor_info;
#define pr_info(...) do { } while (0)
#define tisp_math_exp2(a, b, c) 0x3e800u
#define tisp_si_fps(x) 0xf0001u
#define tisp_si_total_height(x) 3000u
#define tisp_si_total_width(x) 1u
#define tiziano_deflicker_expt(a, b, c, d, e, f) ((void)(f))
#define tiziano_ae_para_addr() 0
#define tiziano_ae_set_hardware_param(a, b, c) 0
#define tisp_ae_s_comp(x) 0
static int tiziano_ae_params_refresh(void) { ae_exp_th.data[0] = bank_it; return 0; }
#include "x.h"

static int bad;
static void is(const char *what, uint32_t want)
{
	if (tisp_ae_ctrls[7] == want && ae_exp_th.data[0] == want)
		return;
	printf("%s: limit %u / %u, want %u\n", what, tisp_ae_ctrls[7], ae_exp_th.data[0], want);
	bad = 1;
}
static void sw(int night) { bank_it = night ? 1796 : 2246; tiziano_ae_dn_params_refresh(); }
static void fps(uint32_t max) { tisp_sensor_ctrl.max_integration_time = tisp_ae_ctrls[7] = max; }
static void start(void) { memset(tisp_ae_ctrls, 0, sizeof(tisp_ae_ctrls)); sw(0); }

int main(void)
{
	tisp_sensor_ctrl.max_integration_time = 2996;
	start(); is("start", 2246);
	sw(1); is("no frame rate set, night", 1796);	/* as stock */
	sw(0); is("no frame rate set, day", 2246);
	fps(2996); sw(1); is("15 fps, night", 2996);
	sw(0); is("15 fps, night -> day", 2996);
	if (ae_exp_th.data[0] < 2700) { puts("the 2700 line step is out of reach"); bad = 1; }
	fps(1796); sw(0); is("25 fps, day", 1796);
	fps(2996); sw(0); is("back to 15 fps", 2996);
	tisp_ae_ctrls[7] = 1000; sw(1); is("user limit", 1000);
	tisp_ae_ctrls[7] = 5000; sw(1); is("user limit above the sensor", 2996);
	start(); is("new session", 2246);
	return bad;
}
