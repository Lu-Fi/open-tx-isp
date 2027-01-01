/* SPDX-License-Identifier: GPL-2.0 */
/* check_t32_fmt_fits_2542.sh (openimp #2542): SET_FMT refuses a picture larger than pix (or none) and changes nothing;
 * every channel start programs exactly the queued buffer's size.  Real t32_fs_remote_event, t32_fs_msca_attr and
 * t32_hw_msca_start (T32 and -DTX_ISP_T33). */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;
#define EINVAL 22
#define min(a, b) ((a) < (b) ? (a) : (b))
#define isp_printf(...) ((void)0)
#define T32_EV_GET_FMT 0x3000001
#define T32_EV_SET_FMT 0x3000002
#define T32_MSCA_CHANNELS 3
#define T32_FSFMT_BYTES 116
#define T32_FCH_FMT 0
#include "msca.inc"
static struct { u8 vch[116]; } fchan[3];
static u32 t32_g_rd32(const void *p, u32 o) { u32 v; memcpy(&v, (const u8 *)p + o, 4); return v; }
static u8 t32_fs_core_fmt[3][116];
static u32 sen_w = 2560, sen_h = 1440, ivdc;
static int t32_core_sensor_size(u32 *w, u32 *h) { *w = sen_w; *h = sen_h; return sen_w ? 0 : -19; }
static int t32_ivdc_direct(u32 c) { return c == 0; }
static int t32_ivdc_set_fmt(const u8 *d) { ivdc++; return 0; }
static int t32_fsfmt_set(u8 *st, u8 *d) { memcpy(st, d, 116); return 0; }
static void t32_fsfmt_get(const u8 *st, u32 b, u8 *d) { }
static u32 t32_core_bypass(u32 i) { return 0; }
static bool t32_fs_zoom_fmt_ok(u32 ch, const u8 *f) { return true; }	/* check_zoom_time_2716.sh */
static struct { u32 in_w, in_h, w, h; bool on; } curve_geom[3];
static u32 pic_w, pic_h, starts, vendor, fail_vendor, joint;
static u32 reg[64], step_n, step[4];
static void ch_wr(int c, u32 r, u32 v) { reg[r / 4] = v; if (r == T32_MSCA_CROP_SIZE) { pic_w = v >> 16; pic_h = v & 0xffff; starts++; } }
static u32 isp_rd(u32 r) { return 0; }
static void isp_wr(u32 r, u32 v) { }
static void t32_isposd_msca_start(u32 w, u32 h) { }
static unsigned long t32_isposd_ram_lock(void) { return 0; }
static void t32_isposd_ram_unlock(unsigned long f) { }
static void t32_hw_msca_load_curves(void) { }
static u32 t32_msca_step(u32 a, u32 b) { step[step_n & 3] = a << 16 | b; return step_n++; }
static u32 got[13];
static int start(u32 ch, const u32 *a) { if (fail_vendor) return -1; memcpy(got, a, sizeof(got)); pic_w = a[6]; pic_h = a[7]; starts++; vendor++; return 0; }
#ifdef TX_ISP_T33
#define T33_MOD_MSCA 0
static u64 t33_mod_built = 1;
static u32 list[0x200] = { 0x12d }, t33_msca_direct, t33_msca_direct_starts, t33_msca_listed, t33_msca_vendor_starts, t33_msca_refresh;
static u32 *t33_mod_buf(int i) { return list; }
static u32 t33_msca_stride(u32 ch, u32 w, u32 top) { return (w + 15) & ~15u; }
static void t33_msca_dma_stride(u32 ch, u32 s) { joint++; }
static int t33_msca_chx_start(u32 ch, const u32 *a) { return start(ch, a); }
#else
static u32 t32_msca_listed, t32_msca_vendor_starts, t32_msca_direct_starts;
static int t32_isposd_msca_chx_start(u32 ch, const u32 *a, u32 s) { return start(ch, a); }
#endif
#include "body.inc"

/* the direct start programs the front crop, the scaler output and the crop of the format (openimp #2455) */
static int direct_bad(int ch, u32 w, u32 h, const u32 *crop, const u32 *scl, const u32 *fcrop)
{
	u32 iw = fcrop[0] ? fcrop[3] : sen_w, ih = fcrop[0] ? fcrop[4] : sen_h, ow, oh;

	ow = scl[0] ? scl[1] : crop[0] || fcrop[0] ? iw : w;
	oh = scl[0] ? scl[2] : crop[0] || fcrop[0] ? ih : h;
	if (reg[T32_MSCA_CTRL / 4] != (fcrop[0] ? fcrop[2] << 16 | fcrop[1] : 0) || reg[T32_MSCA_SCL_SIZE / 4] != (ow << 16 | oh) ||
	    reg[T32_MSCA_CROP_POS / 4] != (crop[0] ? crop[2] << 16 | crop[1] : 0) || step_n != 2 || step[0] != (iw << 16 | ow) ||
	    step[1] != (ih << 16 | oh) || curve_geom[ch].in_w != iw || curve_geom[ch].in_h != ih || curve_geom[ch].w != ow || curve_geom[ch].h != oh)
		return 1;
#ifdef TX_ISP_T33
	return reg[0x70 / 4] != (fcrop[0] ? iw : T32_MSCA_PARAM0_DEFAULT);
#else
	return reg[0x78 / 4] != iw;
#endif
}

static u32 rnd(u32 a, u32 b) { return a + (u32)rand() % (b - a + 1); }

/* want: 0 taken and started the vendor way, 1 taken, -1 refused, 2 = as the independent rule says */
static int run(const char *what, u32 w, u32 h, const u32 *crop, const u32 *scl, const u32 *fcrop, int ch, int want)
{
	u32 f[29] = { 1, w, h }, k, ow, oh, any = crop[0] | scl[0] | fcrop[0], fits, equal;
	u8 keep[116];
	int r;

	for (k = 0; k < 5; k++) { f[13 + k] = crop[k]; f[23 + k] = fcrop[k]; }
	for (k = 0; k < 3; k++) f[18 + k] = scl[k];
	ow = !any && w <= sen_w && h <= sen_h ? w : scl[0] ? scl[1] : fcrop[0] ? fcrop[3] : sen_w;
	oh = !any && w <= sen_w && h <= sen_h ? h : scl[0] ? scl[2] : fcrop[0] ? fcrop[4] : sen_h;
	if (crop[0]) {
		ow = crop[2] >= ow ? 0 : crop[2] + crop[3] > ow ? ow - crop[2] : crop[3];
		oh = crop[1] >= oh ? 0 : crop[1] + crop[4] > oh ? oh - crop[1] : crop[4];
	}
	fits = ow && oh && ow <= w && oh <= h;
	equal = ow == w && oh == h;
	memset(t32_fs_core_fmt[ch], 0x5a, 116); memcpy(keep, t32_fs_core_fmt[ch], 116); ivdc = 0;
	r = t32_fs_remote_event(ch, T32_EV_SET_FMT, (u8 *)f);
	if (r != (fits ? 0 : -EINVAL) || (want != 2 && (want < 0) != (r < 0))) { printf("FAIL %s: SET_FMT %d, picture %ux%u, pix %ux%u\n", what, r, ow, oh, w, h); return 1; }
	if (r) {
		if (ivdc || memcmp(keep, t32_fs_core_fmt[ch], 116)) { printf("FAIL %s: a refused format changed something\n", what); return 1; }
		return 0;
	}
	memcpy(fchan[ch].vch, f, sizeof(fchan[ch].vch));
#ifdef TX_ISP_T33
	t33_msca_direct = 0;
#endif
	starts = vendor = pic_w = pic_h = step_n = 0;
	t32_hw_msca_start(ch, w, h, ((w + 15) & ~15u) + (rand() & 1) * 64, sen_w, sen_h);
	if (starts != 1 || pic_w != w || pic_h != h) { printf("FAIL %s: buffer %ux%u, %u starts, picture %ux%u\n", what, w, h, starts, pic_w, pic_h); return 1; }
	if (vendor != ((equal || (w <= sen_w && h <= sen_h)) && !fail_vendor) || (!want && !vendor)) { printf("FAIL %s: vendor start %u\n", what, vendor); return 1; }
	/* a format for another picture: the whole sensor picture scaled to the buffer, on the vendor path (#2455) */
	if (!equal && vendor && (got[0] != 1 || got[1] != w || got[2] != h || got[3] || got[4] || got[5] || got[8] || got[9] || got[10] ||
				 got[11] != sen_w || got[12] != sen_h)) { printf("FAIL %s: attribute of a smaller picture\n", what); return 1; }
	if (equal && !vendor && direct_bad(ch, w, h, crop, scl, fcrop)) { printf("FAIL %s: direct start of ch%d ignores a window\n", what, ch); return 1; }
	return 0;
}

int main(void)
{
	static const u32 no[5], big[5] = { 1, 0, 0, 1920, 1080 }, c[5] = { 1, 90, 160, 640, 352 }, up[3] = { 1, 1280, 720 };
	static const u32 sensor[5] = { 1, 0, 0, 2560, 1440 }, sub[3] = { 1, 640, 360 }, off[5] = { 1, 0, 1280, 640, 352 }, fc[5] = { 1, 180, 320, 1280, 720 };
	u32 i;

	if (run("crop", 640, 352, c, no, no, 0, 0) || run("scaler and crop", 640, 352, c, up, no, 1, 0) ||
	    run("scaler", 1280, 720, no, up, no, 2, 0) || run("full picture", 2560, 1440, no, no, no, 0, 0) ||
	    run("pix alone, scaled to pix", 640, 360, no, no, no, 1, 0) || run("front crop", 1280, 720, no, no, fc, 1, 0) ||
	    run("sensor size as crop next to a scaler", 640, 360, sensor, sub, no, 1, 0) ||
	    run("crop larger than pix", 1280, 720, big, no, no, 0, -1) || run("scaler larger than pix", 640, 360, no, up, no, 1, -1) ||
	    run("front crop larger than pix", 640, 360, no, no, fc, 1, -1) || run("crop outside the output", 640, 352, off, up, no, 1, -1))
		return 1;
	for (i = 0; i < 200000; i++) {
		u32 cr[5] = { rand() & 1, rnd(0, 1400), rnd(0, 2500), rnd(1, 2560), rnd(1, 1440) }, sc[3] = { rand() & 1, rnd(16, 2560), rnd(16, 1440) };
		u32 f[5] = { !(rand() & 3), rnd(0, 700), rnd(0, 900), rnd(16, 2560), rnd(16, 1440) }, w = rnd(16, 2600), h = rnd(16, 1500);

		if (rand() & 1) { w = cr[0] ? cr[3] : sc[0] ? sc[1] : w; h = cr[0] ? cr[4] : sc[0] ? sc[2] : h; }
		if (!(rand() & 7)) { cr[1] = cr[2] = 0; cr[3] = 2560; cr[4] = 1440; }
		fail_vendor = !(rand() & 7);
		if (run("random", w, h, cr, sc, f, rand() % 3, 2)) return 1;
	}
	sen_w = 0;	/* no sensor yet: taken */
	fail_vendor = 0;
	return t32_fs_remote_event(1, T32_EV_SET_FMT, (u8 *)fchan[1].vch) != 0;
}
