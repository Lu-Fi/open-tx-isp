/* SPDX-License-Identifier: MIT */
/*
 * openimp #2502: masks, ISP OSD and draw units of an ended session must not
 * reach the next one.  Session 1 sets them and its frames are emitted, then
 * the session reset runs, then the next start and frame are emitted into the
 * same register model.
 */
#include <stdio.h>
#include <string.h>
#include "tx_isp_t41_msca_ctl.h"
#include "tx_isp_t41_osd.h"
#include "tx_isp_t41_isp_extra.h"

static unsigned int reg[0x1000];
static int fails;

static int wr(void *ctx, unsigned int v, unsigned int r)
{
	(void)ctx;
	reg[r - 0xf0000U >> 2] = v;
	return 0;
}
static unsigned int rd(unsigned int r) { return reg[r - 0xf0000U >> 2]; }
static void ck(int ok, const char *what, unsigned int i)
{
	if (!ok) {
		printf("FAIL %s %u\n", what, i);
		fails++;
	}
}

int main(void)
{
	static struct t41_msca_mask_state m;
	static struct t41_osd_state o;
	static struct t41_draw_state d;
	unsigned char req[32], out[32];
	unsigned int ch, i, skipped = 0;

	for (ch = 0; ch < 3; ch++)
		for (i = 0; i < 4; i++) {
			memset(req, 0, sizeof(req));
			req[0] = ch; req[1] = i; req[2] = 1;
			t41_msca_wr16(req + 4, 16); t41_msca_wr16(req + 6, 32 * i);
			t41_msca_wr16(req + 8, 64); t41_msca_wr16(req + 10, 48);
			req[19] = 0x80;
			ck(!t41_msca_mask_set(&m, req), "mask set", i);
		}
	for (i = 0; i < T41_OSD_BLOCKS; i++) {
		o.block[i].en = 1; o.block[i].width = 64; o.block[i].height = 32;
		o.block[i].addr = 0x3000000; o.block[i].stride = 256;
	}
	o.type = 1; o.order = 2; o.alpha_dis = 1; o.dirty = 0xff;
	for (i = 0; i < T41_DRAW_UNITS; i++) {
		memset(req, 0, sizeof(req));
		req[0] = i; req[12] = 1; t41_draw_wr16(req + 18, 40); req[25] = 0x90;
		ck(!t41_draw_set(&d, req), "draw set", i);
	}
	/* session 1 */
	t41_msca_mask_mark_enabled(&m, 7);
	t41_msca_mask_emit(&m, 7, wr, NULL);
	t41_osd_emit(&o, wr, NULL);
	t41_draw_emit(&d, wr, NULL, &skipped);
	ck(rd(0xf013c) == (64U << 16 | 48) && rd(0xf0014) == 7 && rd(0xf0018) != 0 && (rd(0xf040c) & 1), "session 1 visible", 0);

	t41_msca_mask_session(&m);
	t41_osd_session(&o);
	t41_draw_session(&d);

	/* session 2 sets nothing */
	for (ch = 0; ch < 3; ch++)
		for (i = 0; i < 4; i++) {
			memset(out, 0xff, sizeof(out));
			out[0] = ch; out[1] = i;
			t41_msca_mask_get(&m, out);
			ck(!t41_msca_rd16(out + 8) && !t41_msca_rd16(out + 10) && !out[19], "mask get", ch * 4 + i);
		}
	t41_msca_mask_mark_enabled(&m, 7);
	t41_msca_mask_emit(&m, 7, wr, NULL);
	t41_osd_mark_enabled(&o);
	t41_osd_emit(&o, wr, NULL);
	t41_draw_emit(&d, wr, NULL, &skipped);
	for (ch = 0; ch < 3; ch++)
		for (i = 0; i < 4; i++)
			ck(!rd(0xf013c + ch * 0x100 + i * 12), "mask size", ch * 4 + i);
	ck(!rd(0xf0014), "mask output enable", 0);
	ck(!rd(0xf0018), "OSD enable", 0);
	for (i = 0; i < T41_OSD_BLOCKS; i++)
		ck(!rd(0xf0608 + 16 * i), "OSD address", i);
	ck(rd(0xf0064) == 0 && rd(0xf0060) == T41_OSD_CFG_FIXED, "OSD attributes", 0);
	for (i = 0; i < T41_DRAW_UNITS; i++)
		ck(!(rd(0xf040c + 16 * i) & 0xff), "draw enable", i);
	/* a second reset writes nothing more */
	t41_msca_mask_session(&m); t41_osd_session(&o); t41_draw_session(&d);
	ck(!m.dirty && !o.dirty && !d.dirty, "idle session dirty", 0);
	/* session 2 sets one mask: only that one shows */
	memset(req, 0, sizeof(req));
	req[2] = 1; t41_msca_wr16(req + 8, 64); t41_msca_wr16(req + 10, 48);
	t41_msca_mask_set(&m, req);
	t41_msca_mask_emit(&m, 7, wr, NULL);
	ck(rd(0xf013c) == (64U << 16 | 48) && !rd(0xf0148) && rd(0xf0014) == 1, "own mask", 0);
	printf("t41_mscaler_session_2502: %s\n", fails ? "FAILED" : "ok");
	return !!fails;
}
