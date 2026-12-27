/* openimp #2534: t40_ae_session_clear() (generated extract t40_session_clear_2534.inc) resets every AE / gamma set of
 * the last application.  All state is made dirty, the call has to leave the start values. */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;
typedef unsigned int uint;
#include "../driver/t40/tx_isp_t40_ae_api.h"
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define spin_lock_irqsave(l, f) do { (f) = 0; (*(l))++; } while (0)
#define spin_unlock_irqrestore(l, f) do { (void)(f); (*(l))--; } while (0)
#define mutex_lock(l) ((*(l))++)
#define mutex_unlock(l) ((*(l))--)
static int t40_ae_api_lock, t40_gamma_user_mutex;
static struct t40_ae_scence t40_ae_sc;
static struct t40_ae_expr t40_ae_ex;
static uint32_t t40_ae_ex_manual_it_lines, t40_ae_ex_manual_again_idx, t40_ae_ex_min_again_idx;
static uint regtrace_ae_user_max_it, regtrace_ae_user_max_again_x1024, regtrace_ae_user_max_isp_dgain_x1024;
static bool t40_ae_weight_on, t40_ae_weight_attr_set, t40_ae_af_req_set, t40_ae_af_req_set_n, t40_antiflick_pending_valid;
static uint8_t t40_ae_face[T40_AE_FACE_BYTES];
static uint16_t t40_ae_speed[2];
static uint32_t t40_gamma_user_mode, regtrace_awb_control_mode;
static uint regtrace_awb_manual_rgain, regtrace_awb_manual_bgain;
static bool regtrace_awb_control_frozen;
#include T40_CLEAR_INC

static int zero(const void *p, size_t n)
{
	const uint8_t *b = p;

	while (n--)
		if (*b++)
			return 0;
	return 1;
}
#define OK(c) do { if (!(c)) { printf("t40_session_clear_2534: %s\n", #c); bad = 1; } } while (0)
int main(void)
{
	int bad = 0;

	memset(&t40_ae_sc, 0x5a, sizeof(t40_ae_sc));
	memset(&t40_ae_ex, 0x5a, sizeof(t40_ae_ex));
	memset(t40_ae_face, 0x5a, sizeof(t40_ae_face));
	t40_ae_ex_manual_it_lines = t40_ae_ex_manual_again_idx = t40_ae_ex_min_again_idx = 7;
	regtrace_ae_user_max_it = regtrace_ae_user_max_again_x1024 = regtrace_ae_user_max_isp_dgain_x1024 = 2048;
	t40_ae_weight_on = t40_ae_weight_attr_set = t40_ae_af_req_set = t40_ae_af_req_set_n = t40_antiflick_pending_valid = true;
	t40_ae_speed[0] = t40_ae_speed[1] = 0x5a5a;
	t40_gamma_user_mode = 3;
	regtrace_awb_control_mode = 1;
	regtrace_awb_manual_rgain = regtrace_awb_manual_bgain = 300;
	regtrace_awb_control_frozen = true;
	t40_ae_session_clear();
	OK(t40_ae_sc.hlc_en == T40_AE_SC_DISABLE && t40_ae_sc.blc_en == T40_AE_SC_DISABLE);
	OK(t40_ae_sc.comp == T40_AE_COMP_NEUTRAL && t40_ae_sc.start_en == T40_AE_SC_DISABLE);
	OK(zero(&t40_ae_ex, sizeof(t40_ae_ex)));
	OK(!t40_ae_ex_manual_it_lines);
	OK(!t40_ae_ex_manual_again_idx);
	OK(!t40_ae_ex_min_again_idx);
	OK(!regtrace_ae_user_max_it);
	OK(!regtrace_ae_user_max_again_x1024);
	OK(!regtrace_ae_user_max_isp_dgain_x1024);
	OK(!t40_ae_weight_on);
	OK(!t40_ae_weight_attr_set);
	OK(!t40_ae_af_req_set);
	OK(!t40_ae_af_req_set_n);
	OK(!t40_antiflick_pending_valid);
	OK(zero(t40_ae_face, sizeof(t40_ae_face)));
	OK(t40_ae_speed[0] == T40_AE_SPEED_NEUTRAL);
	OK(t40_ae_speed[1] == T40_AE_SPEED_NEUTRAL);
	OK(!t40_gamma_user_mode);
	OK(!regtrace_awb_control_mode);
	OK(!regtrace_awb_manual_rgain);
	OK(!regtrace_awb_manual_bgain);
	OK(!regtrace_awb_control_frozen);
	OK(!t40_ae_api_lock && !t40_gamma_user_mutex);
	regtrace_awb_manual_rgain = 300;	/* module parameters without a manual mode stay */
	t40_ae_session_clear();
	OK(regtrace_awb_manual_rgain == 300);
	return bad;
}
