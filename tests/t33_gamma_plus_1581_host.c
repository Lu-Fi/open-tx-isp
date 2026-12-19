/* openimp #1581: oimp_gamma_plus on T33 (driver/t32/tx_isp_t33_gamma_plus.h) on the T33 vendor gamma block:
 * default = vendor (returns 2, the block untouched for any EV), armed: the plus strength in cp[0], vendor curve /
 * transform / LUT write, a write only on a change, a bin switch's strength is replaced on the next event, a user
 * curve stops the law, back to all 255 hands over to the vendor law. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int32_t s32;
#include "tx_isp_t33_gamma_plus.h"	/* -I driver/t32 */

unsigned int t32_gamma_ev_knot[TX_ISP_GAMMA_PLUS_KNOTS] = TX_ISP_GAMMA_PLUS_KNOT_INIT;
unsigned int t32_gamma_ev_str[TX_ISP_GAMMA_PLUS_KNOTS] = TX_ISP_GAMMA_PLUS_STR_INIT;
struct tx_isp_gamma_plus t32_gamma_plus_st;

static int fails, writes, dmas;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)
static int wr(u32 ch, u32 mod, u32 reg, u32 val) { (void)ch; (void)mod; (void)reg; (void)val; writes++; return 0; }
static int dma(u32 mod) { (void)mod; dmas++; return 0; }

static u8 sec[0x48], cp[T33_GV_CP_BYTES], ip[8], sp[T33_GV_SP_BYTES], cur[T33_GV_CURVE_BYTES], ap[T33_GV_AP_BYTES];
static u8 tab[3 * 0x10a];
static unsigned long g[T33_GV_BLK_WORDS];

static int ev(u32 lo, u32 hi, u8 *refresh)
{
	return t33_gamma_plus_ev_update(0, g, tab, lo, hi, 0, wr, dma, refresh, &t32_gamma_plus_st,
					t32_gamma_ev_knot, t32_gamma_ev_str);
}

int main(void)
{
	static u8 snap[6][0x110];
	unsigned int i, n;
	u8 refresh = 0;

	g[0] = (unsigned long)sec; g[1] = (unsigned long)cp; g[2] = (unsigned long)ip;
	g[3] = (unsigned long)sp; g[4] = (unsigned long)cur; g[5] = (unsigned long)ap;
	for (i = 0; i < sizeof(tab); i++)
		tab[i] = (u8)(i * 7 + 3);
	for (i = 0; i < sizeof(cur); i++)
		cur[i] = (u8)(i * 3 + 1);
	sec[0x42] = 1;	/* normal (tuned) mode */
	sec[0x46] = 1;
	cp[0] = 0xc0;	/* a vendor strength */
	/* default: every EV leaves the whole block untouched and asks for the vendor update */
	memcpy(snap[0], sec, sizeof(sec)); memcpy(snap[1], cp, sizeof(cp)); memcpy(snap[2], ip, sizeof(ip));
	memcpy(snap[3], sp, sizeof(sp)); memcpy(snap[4], cur, sizeof(cur)); memcpy(snap[5], ap, sizeof(ap));
	srand(1581);
	for (n = 0; n < 20000; n++) {
		u32 lo = (u32)rand() * 2654435761u, hi = (u32)rand() % 0x140;
		if (ev(lo, hi, &refresh) != 2) { fails++; break; }
	}
	CHECK(n == 20000, "default: not armed for every EV (returns 2)");
	CHECK(!memcmp(snap[0], sec, sizeof(sec)) && !memcmp(snap[1], cp, sizeof(cp)) && !memcmp(snap[2], ip, sizeof(ip)) &&
	      !memcmp(snap[3], sp, sizeof(sp)) && !memcmp(snap[4], cur, sizeof(cur)) && !memcmp(snap[5], ap, sizeof(ap)) &&
	      !writes && !dmas && !refresh && !t32_gamma_plus_st.set, "default: block, writes and law state untouched");
	/* armed */
	for (i = 0; i < 10; i++)
		t32_gamma_ev_str[i] = 100;
	CHECK(ev(400 << 10, 0, &refresh) == 0, "armed: written");
	CHECK(cp[0] == 100 && sp[1] == 100 && writes > 0 && refresh == 1 && t32_gamma_plus_st.updates == 1, "armed: strength 100 in cp / sp, LUT written");
	CHECK(t33_le32(ip) == 400 << 10 && t33_le32(ip + 4) == 0, "armed: EV point kept for switch / api_set");
	writes = 0;
	CHECK(ev(500 << 10, 0, &refresh) == 1 && !writes, "same strength: no second write");
	CHECK(ev(0, 0x200, &refresh) == 1 && t33_le32(ip + 4) == 0x100 && t33_le32(ip) == 0, "EV clamped to 0x100:0 like the vendor");
	cp[0] = 0xc0;	/* tisp_gamma_switch_para put the bin strength back */
	CHECK(ev(500 << 10, 0, &refresh) == 0 && cp[0] == 100 && writes > 0, "after a bin switch the plus strength is restored");
	writes = 0;
	tx_isp_gamma_plus_fix(&t32_gamma_plus_st);	/* user curve */
	cp[0] = 0xc0;
	CHECK(ev(600 << 10, 0, &refresh) == 1 && !writes && cp[0] == 0xc0, "user curve: law stands down, no write");
	t32_gamma_plus_st.fixed = 0;
	CHECK(ev(600 << 10, 0, &refresh) == 0 && cp[0] == 100, "resume after gamma_ev_fixed=0");
	for (i = 0; i < 10; i++)
		t32_gamma_ev_str[i] = 255;
	CHECK(ev(600 << 10, 0, &refresh) == 0 && cp[0] == 255, "all 255 again: one write of strength 255");
	CHECK(ev(600 << 10, 0, &refresh) == 2, "then the vendor law runs again");
	if (!fails)
		printf("t33_gamma_plus_1581_host: ok\n");
	return fails ? 1 : 0;
}
