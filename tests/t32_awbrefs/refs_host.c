/* openimp #1322: t32_awb_ct_detect_refs (zone by zone) against the plain point by point form of the vendor's phase 2 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "t32_oracle_env.h"
#include "tx_isp_t32_awbdet.h"

static u32 cls(const struct t32_awb_state *st, u32 d)
{
	return d >= 818 ? 0 : d >= 679 ? 1 : d >= 615 ? 2 : d >= 572 ? 3 : d >= 540 ? 4 : d >= 514 ? 5 : st->gw_tab[d];
}

static void plain(const struct t32_awb_par *par, struct t32_awb_state *st, const struct t32_awb_ctd *d)
{
	u32 os = par->out_shift & 31, set, i, r, c, n;

	for (set = 0; set < 2; set++)
		for (i = 0, n = set ? st->sel_b : st->sel_a; i < n; i++)
			for (r = 0; r < par->zones_h; r++)
				for (c = 0; c < par->zones_w; c++) {
					const u16 *p = (const u16 *)(par->raw + (set ? 3362 : 3322)) + 2 * i;
					u32 z = r * 32 + c, x = (d->half + st->zstat[0][0][z]) >> os, y = (d->half + st->zstat[0][1][z]) >> os;
					u32 dr = x < p[0] ? p[0] - x : x - p[0], db = y < p[1] ? p[1] - y : y - p[1];
					u32 k = cls(st, dr * dr + db * db);

					if (!set && st->gw_map[z] < k << os)
						st->gw_map[z] = k << os;
					if (set && (256 - k) << os < st->gw_map[z])
						st->gw_map[z] = (256 - k) << os;
				}
}

int main(void)
{
	static struct t32_awb_par par;
	static struct t32_awb_state a, b;
	struct t32_awb ctx = { 0 };
	struct t32_awb_ctd d;
	u32 it, i, moved = 0;

	srand(1322);
	for (it = 0; it < 3000; it++) {
		u32 span = it % 3 == 0 ? 60 : it % 3 == 1 ? 400 : 65536;

		par.out_shift = it % 7 == 0 ? 0 : 2 + rand() % 11;
		par.zones_h = 1 + rand() % 32;
		par.zones_w = 1 + rand() % 32;
		memset(&d, 0, sizeof(d));
		d.half = par.out_shift ? 1u << (par.out_shift - 1) : 0;
		a.sel_a = rand() % 11;
		a.sel_b = rand() % 11;
		for (i = 0; i < 514; i++)
			a.gw_tab[i] = rand() % 257;
		for (i = 0; i < 20; i++) {
			((u16 *)(par.raw + 3322))[i] = rand() % span;
			((u16 *)(par.raw + 3362))[i] = rand() % span;
		}
		for (i = 0; i < 1024; i++) {
			a.zstat[0][0][i] = it % 50 ? (u32)(rand() % span) << par.out_shift : (u32)rand() * 3u;
			a.zstat[0][1][i] = it % 50 ? (u32)(rand() % span) << par.out_shift : (u32)rand() * 5u;
			a.gw_map[i] = (rand() % 300) << par.out_shift;
		}
		memcpy(&b, &a, sizeof(a));
		ctx.par = &par;
		ctx.st = &a;
		if (t32_awb_ct_detect_refs(&ctx, &d) != 0)
			return printf("awbrefs: refused\n"), 1;
		moved += !!memcmp(a.gw_map, b.gw_map, sizeof(a.gw_map));
		plain(&par, &b, &d);
		if (memcmp(&a, &b, sizeof(a)))
			return printf("awbrefs: case %u differs\n", it), 1;
	}
	a.sel_a = 11;
	if (t32_awb_ct_detect_refs(&ctx, &d) != -1)
		return printf("awbrefs: 11 points accepted\n"), 1;
	printf("awbrefs: 3000 cases equal (%u changed the map)\n", moved);
	return moved < 2000;
}
