/* T41 intp gain split / simple_intp: vendor tx-isp-t41.ko (md5 10534b89) tisp_simple_intp 0x18048: sltiu idx,10 (unsigned),
 * SIGNED slt of the two knots, mul, sra 16 + bit 15 rounding; tisp_{sdns,cdns,ydns,ysp,dmsc}_intp: sra 16 of the gain,
 * no upper gain limit (a gain above 16.0 or with bit 31 takes the last knot). */
#include <stdio.h>
#include <string.h>
#include "../driver/t41/tx_isp_t41_math.c"
#include "../driver/t41/tx_isp_t41_dpc.h"
#include "../driver/t41/tx_isp_t41_sdns.h"
#include "../driver/t41/tx_isp_t41_cdns.h"
#include "../driver/t41/tx_isp_t41_ydns.h"
#include "../driver/t41/tx_isp_t41_ysp.h"
#include "../driver/t41/tx_isp_t41_mdns.h"
#include "../driver/t41/tx_isp_t41_dmsc.h"
s32 isp_printf(u32 l, const char *f, ...) { (void)l; (void)f; return 0; }
static uint32_t ref_intp(int32_t idx, int32_t frac, const uint32_t *a)
{
	int32_t lo, hi, d, st; uint32_t p;
	if ((uint32_t)idx >= 10) return a[10];
	lo = (int32_t)a[idx]; hi = (int32_t)a[idx + 1];
	if (lo == hi) return lo;
	d = lo < hi ? (int32_t)((uint32_t)hi - lo) : (int32_t)((uint32_t)lo - hi);
	p = (uint32_t)d * (uint32_t)frac;
	st = ((int32_t)p >> 16) + (int32_t)((p >> 15) & 1);
	return lo < hi ? lo + st : lo - st;
}
static uint32_t seed = 1222;
static uint32_t rng(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
int main(void)
{
	static uint32_t tab[11]; unsigned int f, i, bad = 0;
	static unsigned char p[8192], s1[8192], s2[8192]; /* oversize; byte counts come from the T41_*_BYTES macros */
	static const uint32_t gains[] = {0, 0x10000, 0xa0000, 0x100000, 0x100001, 0x7fffffff, 0x80000000, 0xffffffff, 0xfffe8000};
	for (f = 0; f < 20000; f++) {
		uint32_t idx = rng() % 14, frac = f & 1 ? rng() & 0xffff : rng();
		for (i = 0; i < 11; i++) tab[i] = f % 3 == 0 ? rng() : f % 3 == 1 ? 0x7fff0000 + (rng() & 0xffff0000 & rng()) : rng() & 0x3fff;
		if ((uint32_t)tisp_simple_intp(idx, frac, (unsigned long)tab) != ref_intp(idx, frac, tab)) bad++;
	}
	if (bad) printf("simple_intp: %u deviations\n", bad);
	for (i = 0; i < sizeof(p); i++) p[i] = rng();
	for (i = 0; i < sizeof(gains) / sizeof(gains[0]); i++) {
		uint32_t g = gains[i];
		if (g <= 0xa0000)
			continue;
		/* idx >= 10 (unsigned) takes the last knot: same output as gain 0xa0000, and no refusal */
#define CHK(name, call) do { int r1, r2; \
		memset(s1, 0, sizeof s1); memset(s2, 0, sizeof s2); \
		{ uint32_t G = g; unsigned char *S = s1; r1 = (call); } \
		{ uint32_t G = 0xa0000; unsigned char *S = s2; r2 = (call); } \
		if (r1 || r2 || memcmp(s1, s2, sizeof s1)) { printf(name " gain %#x: ret %d%s\n", g, r1, memcmp(s1, s2, sizeof s1) ? " output differs" : ""); bad++; } } while (0)
		CHK("sdns", t41_sdns_interpolate(p, T41_SDNS_PARAM_BYTES, S, T41_SDNS_STATE_BYTES, G, 128));
		CHK("cdns", t41_cdns_interpolate(p, T41_CDNS_PARAM_BYTES, S, T41_CDNS_STATE_BYTES, G));
		CHK("ydns", t41_ydns_interpolate(p, T41_YDNS_PARAM_BYTES, S, T41_YDNS_STATE_BYTES, G));
		CHK("ysp", t41_ysp_interpolate(p, T41_YSP_PARAM_BYTES, S, T41_YSP_STATE_BYTES, G));
		CHK("dmsc", t41_dmsc_interpolate(p, T41_DMSC_PARAM_BYTES, S, T41_DMSC_STATE_BYTES, G, 128));
		CHK("mdns", t41_mdns_interpolate(p, T41_MDNS_PARAM_BYTES, S, T41_MDNS_STATE_BYTES, G));
	}
	printf(bad ? "t41_intp_sra: FAIL (%u)\n" : "t41_intp_sra: ok\n", bad);
	return bad != 0;
}
