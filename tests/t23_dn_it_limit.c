/* A day / night switch keeps the integration time limit in force (T23).  Real functions of tx_isp_t23_ae_oem.inc and the
 * start lines of t23_aelift_start; bank limit 2246 (day) / 1796 (night), sensor limit 2996 at 15 fps. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <ucontext.h>
#include <sys/mman.h>
#define noinline __attribute__((noinline))
#define __aligned(n) __attribute__((aligned(n)))
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define WARN_ONCE(...) ((void)0)	/* addresses of functions, not used here */
static int bad;
static uint32_t bank_it, regtrace_t23_sensor_fps_request;
#define NOP(f) static uint64_t f(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return 0; }
NOP(LA_tiziano_deflicker_expt) NOP(LA_tiziano_ae_para_addr) NOP(LA_tiziano_ae_set_hardware_param) NOP(LA_tisp_ae_s_comp)
static uint64_t LA_tisp_math_exp2(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return 0x3e800; }
static uint64_t LA_dispatch(uint32_t f, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { return 0x3e800; }
static uint64_t LA_tiziano_ae_params_refresh(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
#include "x.h"
static uint64_t LA_tiziano_ae_params_refresh(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
{ T23_AE_WORDS(oem_ae_exp_th)[0] = bank_it; return 0; }

static void is(const char *what, uint32_t want)
{
	uint32_t c = T23_AE_WORDS(oem_tisp_ae_ctrls)[7];

	if (c == want)
		return;
	printf("%s: limit %u, want %u\n", what, c, want);
	bad = 1;
}
static void sw(int night)
{
	bank_it = night ? 1796 : 2246;
	LA_tiziano_ae_dn_params_refresh(0, 0, 0, 0, 0);
	if (T23_AE_WORDS(oem_ae_exp_th)[0] != T23_AE_WORDS(oem_tisp_ae_ctrls)[7]) { puts("the two limits differ"); bad = 1; }
}
static void fps(uint32_t max)
{ regtrace_t23_sensor_fps_request = 1; T23_AE_WORDS(oem_sensor_ctrl)[11] = T23_AE_WORDS(oem_tisp_ae_ctrls)[7] = max; }
static void start(void)
{
	int ret = 0;
	bool resume = false;

	memset(oem_tisp_ae_ctrls, 0, sizeof(oem_tisp_ae_ctrls));
	T23_AE_WORDS(oem_ae_exp_th)[0] = 2246;
	LA_tiziano_ae_init_exp_th(0, 0, 0, 0, 0);
#include "start.h"
}
static void run(void)
{
	T23_AE_WORDS(oem_sensor_ctrl)[11] = 2996;
	T23_AE_WORDS(oem_sensor_ctrl)[21] = 180;
	start(); is("start", 2246);
	sw(1); is("no frame rate set, night", 1796);	/* as stock */
	sw(0); is("no frame rate set, day", 2246);
	fps(2996); sw(1); is("15 fps, night", 2996);
	sw(0); is("15 fps, night -> day", 2996);
	T23_AE_WORDS(oem_sensor_ctrl)[11] = 1796; sw(0); is("limit above the sensor", 1796);
	fps(2996); start(); is("frame rate set before the start", 2996);
	if (T23_AE_WORDS(oem_tisp_ae_ctrls)[23] != 180) { puts("short limit not set at the start"); bad = 1; }
	sw(1); is("frame rate set before the start, night", 2996);
}
static ucontext_t uc_main, uc_run;
int main(void)
{
	/* the lift packs stack and object addresses into 32-bit words: stack below 4 GiB, -no-pie */
	void *stk = mmap(NULL, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);

	if (stk == MAP_FAILED)
		return 3;
	getcontext(&uc_run); uc_run.uc_stack.ss_sp = stk; uc_run.uc_stack.ss_size = 1 << 20; uc_run.uc_link = &uc_main;
	makecontext(&uc_run, run, 0); swapcontext(&uc_main, &uc_run);
	return bad;
}
