/*
 * #1133 M5: hold point hygiene of the beyond-vendor AWB hold (T31 awb_gw_fallback modes 2 / 3, Apical awb_hold_last).
 *  - the hold point is the mean of the last 4 good detections (a single transitional detection is not frozen alone);
 *  - a bank reload / AWB re-init drops it (the next failed frame keeps the vendor answer);
 *  - switch 0 still only counts.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/t41/tx_isp_t41_awb_gray.h"
#include "../driver/t31/tx_isp_t31_awb_gwfb.h"
#include "../driver/common/tx_isp_awb_hold.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)

static struct t31_awb_gwfb_ws ws;

static int t31_frame(unsigned int mode, unsigned int st, unsigned int rg, unsigned int bg, unsigned int ct,
		     unsigned int out[3])
{
	unsigned int status = st, rgbg[2] = { rg, bg }, c = ct;
	struct t31_awb_gwfb_stat s;
	int r;

	memset(&s, 0, sizeof(s));
	r = t31_awb_gwfb_apply(mode, NULL, &status, rgbg, &c, &s, &ws);
	out[0] = rgbg[0]; out[1] = rgbg[1]; out[2] = c;
	return r < 0 ? -1 : (int)status;
}

int main(void)
{
	unsigned int o[3], i, r, b;
	struct tx_isp_awb_hold h;

	/* T31 mode 2: four steady detections, then one transitional (object slides in), then the detector fails */
	memset(&ws, 0, sizeof(ws));
	for (i = 0; i < 4; i++)
		t31_frame(2, 0, 400, 300, 5000, o);
	t31_frame(2, 0, 480, 220, 4000, o);		/* transitional */
	CHECK(t31_frame(2, 1, 256, 256, 6500, o) == 0, "mode 2 holds");
	CHECK(o[0] == 420 && o[1] == 280 && o[2] == 4750, "hold = mean of the last 4 good (400 x 3 + 480) / 4");
	/* fewer than 4 good frames: mean of what there is */
	memset(&ws, 0, sizeof(ws));
	t31_frame(2, 0, 400, 300, 5000, o);
	t31_frame(2, 0, 410, 290, 5100, o);
	t31_frame(2, 1, 256, 256, 6500, o);
	CHECK(o[0] == 405 && o[1] == 295 && o[2] == 5050, "hold = mean of 2");
	/* bank reload (day/night, stream start): the hold point is gone */
	t31_awb_gwfb_invalidate(&ws);
	CHECK(t31_frame(2, 1, 256, 256, 6500, o) == 1 && o[0] == 256 && o[1] == 256 && o[2] == 6500,
	      "after invalidate: vendor answer kept (status 1, static point)");
	t31_frame(2, 0, 300, 350, 3000, o);
	CHECK(t31_frame(2, 1, 256, 256, 6500, o) == 0 && o[0] == 300 && o[2] == 3000, "new light state recorded afresh");
	/* switch 0: nothing changes */
	CHECK(t31_frame(0, 1, 256, 256, 6500, o) == 1 && o[0] == 256 && o[2] == 6500, "mode 0 count only");

	/* Apical leaf, default depth 4 */
	memset(&h, 0, sizeof(h));
	for (i = 0; i < 4; i++) {
		r = 300; b = 200;
		tx_isp_awb_hold_point(1, 0, &r, &b, &h);
	}
	r = 380; b = 120;
	tx_isp_awb_hold_point(1, 0, &r, &b, &h);	/* transitional */
	r = 256; b = 256;
	CHECK(tx_isp_awb_hold_point(1, 1, &r, &b, &h) == 1 && r == 320 && b == 180, "apical hold = mean of the last 4");
	tx_isp_awb_hold_invalidate(&h);
	r = 256; b = 256;
	CHECK(tx_isp_awb_hold_point(1, 1, &r, &b, &h) == 0 && r == 256 && b == 256 && h.fallback == 2,
	      "apical after invalidate: vendor fallback kept, counters kept");
	r = 256; b = 256;
	CHECK(tx_isp_awb_hold_point(0, 1, &r, &b, &h) == 0 && r == 256, "apical switch 0 count only");

	printf("%s: AWB hold hygiene (#1133 M5), %d failures\n", fails ? "FAIL" : "PASS", fails);
	return fails != 0;
}
