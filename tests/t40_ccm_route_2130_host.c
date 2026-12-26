/* SPDX-License-Identifier: GPL-2.0 */
/* check_t40_ccm_route_2130.sh (openimp #2130): the real Set/GetCCMAttr bodies and the real BCSH chain against the routing of stock
 * tisp_s_ccm_attr 0x72418 / tisp_g_ccm_attr 0x72354, tisp_bcsh_set_attr 0x6b050. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
struct mutex { int n; };
#define __MUTEX_INITIALIZER(x) { 0 }
#define mutex_lock(m) ((m)->n++ ? abort() : (void)0)
#define mutex_unlock(m) ((m)->n--)
#define BIT(n) (1U << (n))
#define T40C2
static struct mutex regtrace_t40_running_mode_lock;
static uint32_t top, tparamsN[2] = { 1 };
static uint32_t system_reg_read(uint32_t r) { return r == 0x40U ? top : 0; }
enum { BI_CSC_MODE = 0x122, BI_USER_CCM = 0x188, BI_USER_CCM_EN = 0x1ac, BI_USER_CCM_B = 0x1ad };
static struct { uint8_t in[460]; bool ready; } t40_bcsh;
static bool regtrace_enable_bcsh = true;
static int loads;
static uint32_t csc;
static void t40_bcsh_set_csc(uint32_t mode) { loads++; csc = mode; if (!regtrace_t40_running_mode_lock.n) abort(); }
static uint8_t t40_ccm_ctrl[40];
static struct mutex t40_ccm_attr_lock;
static int ccm_calls, ccm_ret;
static int t40_ccm_attr_to_ccm(const uint8_t *buf) { ccm_calls++; if (!ccm_ret) memcpy(t40_ccm_ctrl, buf, 40); return ccm_ret; }
#include BODY_INC

#define T(c) do { if (!(c)) { printf("FAIL line %d: %s (top 0x%x sat %d)\n", __LINE__, #c, top, sat); return 1; } } while (0)
int main(void)
{
	static const uint32_t tops[] = { 0, 0x200, 0x8000, 0x8200 };
	uint8_t u[40], g[40], w[40];
	int i, k, sat = 0;

	t40_bcsh.ready = true;
	t40_bcsh.in[BI_CSC_MODE] = 3;
	for (k = 0; k < 8; k++) {
		uint32_t *m = (uint32_t *)w + 1;
		int ccm, bcsh, both;

		top = tops[k & 3] | 0x20101010;
		sat = k >> 2;
		for (i = 0; i < 40; i++)
			u[i] = (uint8_t)(i * 7 + k);
		u[0] = 1;
		u[1] = (uint8_t)sat;
		ccm = (top & 0x8000) || !(top & 0x200);
		bcsh = !(top & 0x8000);
		both = ccm && bcsh;
		memset(t40_ccm_ctrl, 0xee, 40);
		memset(t40_bcsh.in + BI_USER_CCM, 0xdd, 38);
		loads = ccm_calls = 0;
		T(!t40_ccm_attr_set(0, u));
		T(ccm_calls == ccm && loads == bcsh);
		memcpy(w, u, 40);
		if (both)
			w[1] = 0;
		T(!ccm || !memcmp(t40_ccm_ctrl, w, 40));
		w[1] = (uint8_t)sat;
		if (both)
			for (i = 0; i < 9; i++)
				m[i] = i % 4 ? 0 : 1024;
		T(!bcsh || (!memcmp(t40_bcsh.in + BI_USER_CCM, w + 4, 36) && t40_bcsh.in[BI_USER_CCM_EN] == 1 &&
			    t40_bcsh.in[BI_USER_CCM_B] == sat && csc == 3));
		T(!t40_ccm_attr_get(0, g) && !memcmp(g, u, 40));	/* the application reads back what it set */
	}
	T(t40_ccm_attr_set(1, u) == -EINVAL && t40_ccm_attr_get(1, g) == -EINVAL);
	top = 0;
	ccm_ret = -EAGAIN;
	loads = 0;
	T(t40_ccm_attr_set(0, u) == -EAGAIN && !loads);
	ccm_ret = 0;
	t40_bcsh.ready = false;	/* kept for the BCSH init, no register write */
	u[1] = 1;
	T(!t40_ccm_attr_set(0, u) && !loads && t40_bcsh.in[BI_USER_CCM_B] == 1);
	return 0;
}
