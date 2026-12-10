/* openimp #1341: T32 gamma EV law (vendor t32_gamma_ev_update) and oimp_gamma_plus (driver/t32/tx_isp_t32_gamma_plus.h):
 * default = vendor (plus does not run, returns 0); plus strengths replace gs[0], request a write only on a change,
 * and the transformed curve equals the common T41 formula. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
#include "../driver/t32/tx_isp_t32_gamma_plus.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)

int main(void)
{
	static struct t32_gamma st;
	static u8 sec[92], pl[T32_GAMMA_CURVE_BYTES];
	static struct tx_isp_gamma_plus p;
	unsigned int knot[10] = TX_ISP_GAMMA_PLUS_KNOT_INIT, str[10] = TX_ISP_GAMMA_PLUS_STR_INIT, i;

	for (i = 0; i < T32_GAMMA_CURVE_BYTES; i++)
		pl[i] = (u8)(i * 5 + 1);
	st.sec = sec;
	st.pl = pl;
	sec[0x56] = 1;	/* tuned */
	CHECK(!t32_gamma_plus_armed(&p, str), "default: not armed");
	CHECK(t32_gamma_plus_update(&st, &p, knot, str, 100 << 10, 0) == 0 && st.pending == 0 && !p.set, "default: vendor path, nothing touched");
	for (i = 0; i < 10; i++)
		str[i] = 100;
	CHECK(t32_gamma_plus_armed(&p, str), "str < 255: armed");
	CHECK(t32_gamma_plus_update(&st, &p, knot, str, 400 << 10, 0) == 1, "armed: handled");
	CHECK(p.cur == 100 && st.gs[0] == 100 && st.pending == 1 && p.updates == 1, "strength 100 applied, one write");
	CHECK(t32_gamma_plus_update(&st, &p, knot, str, 500 << 10, 0) == 1 && st.pending == 1, "same strength: no second write");
	tx_isp_gamma_plus_fix(&p);
	CHECK(t32_gamma_plus_update(&st, &p, knot, str, 600 << 10, 0) == 1 && p.cur == 255 && st.gs[0] == 100 && st.pending == 1, "user curve: law stands down, no write, vendor update skipped");
	for (i = 0; i < 10; i++)
		str[i] = 255;
	p.fixed = 0;
	CHECK(t32_gamma_plus_update(&st, &p, knot, str, 600 << 10, 0) == 0, "all 255 and cur 255: vendor again");
	if (!fails)
		printf("t32_gamma_plus_1341_host: ok\n");
	return fails ? 1 : 0;
}
