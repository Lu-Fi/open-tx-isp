/* SPDX-License-Identifier: GPL-2.0 */
/* check_zoom_time_2716.sh (openimp #2716): the windows measured on the cameras, through the real driver functions.
 * -DTX_ISP_T33 / -DT41: the other chips. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define isp_printf(...) ((void)0)
#define printk(...) ((void)0)
#define KERN_WARNING
#define EINVAL 22
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#include "../driver/common/tx_isp_zoom_time.h"
static u32 in_w, in_h, fps = 30 << 16 | 1, vts, mhz_isp, mhz_isps;
static u32 zoom[15];
static int bad;
#define CHECK(c, ...) do { if (!(c)) { printf("zoom_time_2716: " __VA_ARGS__); printf("\n"); bad = 1; } } while (0)
static u32 rd32(const void *p, u32 o) { u32 v; memcpy(&v, (const u8 *)p + o, 4); return v; }

#ifdef T41
struct tx_isp_frame_format_wire { u32 fcrop_enable, fcrop_height, scaler_enable, scaler_out_width, scaler_out_height; };
#define T41_MSCA_OUTPUTS 3U
#define T41_MSCA_DESC_STRIDE 26U
static u8 msca[78], t41_msca_zoom_req[60], attr_[200];
static u32 t41_msca_clk_mhz(void) { return mhz_isps; }
static u32 tisp_par_info_storage[16];
static u8 core_[400];
static u32 t41_msca_rd16(const u8 *p) { return p[0] | p[1] << 8; }
static int t41_msca_zoom_field(const u8 *r, unsigned f, unsigned c) { return (int)rd32(r, (f * 3 + c) * 4); }
static bool t41_kernel_data_ptr(const void *p) { return p != NULL; }
#define G_ISPCORE core_
#include "body.inc"
static void set(int ch, u32 ow, u32 oh, bool run)
{
	u8 *d = msca + 26 * ch;
	d[0] = run; d[4] = ow; d[5] = ow >> 8; d[6] = oh; d[7] = oh >> 8; d[16] = in_h; d[17] = in_h >> 8;
}
static void sensor(void)
{
	tisp_par_info_storage[0] = in_w; tisp_par_info_storage[1] = in_h;
	memcpy(core_ + 376, &fps, 4); attr_[182] = vts; attr_[183] = vts >> 8;
}
static bool req_ok(void) { sensor(); return t41_msca_zooms_ok((const u8 *)zoom, 0, NULL); }
static bool fmt_ok(int ch, u32 ow, u32 oh)
{
	struct tx_isp_frame_format_wire f = { 0, 0, 1, ow, oh };
	sensor(); memcpy(t41_msca_zoom_req, zoom, 60);
	return t41_msca_fmt_zoom_ok(ch, &f, in_h);
}
static bool fcrop_ok(u32 ow, u32 oh, u32 h)
{
	struct tx_isp_frame_format_wire f = { 1, h, 1, ow, oh };
	sensor(); memset(t41_msca_zoom_req, 0, 60);
	return t41_msca_fmt_zoom_ok(0, &f, in_h);
}
static bool rate_ok(void)	/* the windows that run */
{
	sensor();
	if (zoom[0] == 1) { msca[16] = zoom[12]; msca[17] = zoom[12] >> 8; }
	return t41_msca_zooms_ok(NULL, 0, NULL);
}
#else
#define T32_MSCA_CHANNELS 3
#define T32_FCH_FMT 0
#define T32_VIDEO_FPS 16
#define T32_ATTR_TOTAL_HEIGHT 0x116
#define min(a, b) ((a) < (b) ? (a) : (b))
static struct { u8 vch[116]; int nbufs, streaming; } fchan[3];
static u32 t32_g_rd32(const void *p, u32 o) { return rd32(p, o); }
static u8 vin_[32], attr_[300];
static u32 t32_clk_mhz(const char *n) { return !strcmp(n, "div_isp") ? mhz_isp : !strcmp(n, "div_isps") ? mhz_isps : 0; }
static int t32_core_sensor_size(u32 *w, u32 *h) { *w = in_w; *h = in_h; return in_w ? 0 : -19; }
static int puts_;
static int t32_core_sensor_ae_src(const u8 **v, const u8 **a)
{ u16 h = vts; memcpy(vin_ + 16, &fps, 4); memcpy(attr_ + 0x116, &h, 2); *v = vin_; *a = attr_; puts_++; return 0; }
static void t32_core_sensor_put(void) { puts_--; }
static int t32_tx_os_tisp_g_autozoom(u32 ch, void *b) { memcpy(b, zoom, 60); return 0; }
#include "body.inc"
static void fm(u8 *f, u32 ow, u32 oh, u32 fc)
{
	u32 w[29] = { 0 };
	w[1] = ow; w[2] = oh; w[18] = 1; w[19] = ow; w[20] = oh;
	if (fc) { w[23] = 1; w[26] = ow; w[27] = fc; }
	memcpy(f, w, 116);
}
static void set(int ch, u32 ow, u32 oh, bool run) { fm(fchan[ch].vch, ow, oh, 0); fchan[ch].nbufs = run ? 3 : 0; }
static bool req_ok(void) { return t32_fs_zoom_req_ok(zoom); }
static bool fmt_ok(int ch, u32 ow, u32 oh) { u8 f[116]; fm(f, ow, oh, 0); return t32_fs_zoom_fmt_ok(ch, f); }
static bool fcrop_ok(u32 ow, u32 oh, u32 h) { u8 f[116]; memset(zoom, 0, 60); fm(f, ow, oh, h); return t32_fs_zoom_fmt_ok(0, f); }
static bool rate_ok(void) { return t32_fs_zoom_time_ok(); }
#endif

static void win(int ch, u32 h) { zoom[ch] = 1; zoom[9 + ch] = 64; zoom[12 + ch] = h; }
struct pt { u32 isp, isps, ow, oh, runs, stops; };
#if defined(T41)
static const struct pt tab[] = { { 270, 368, 1920, 1080, 590, 580 }, { 216, 368, 1920, 1080, 590, 580 }, { 360, 368, 1920, 1080, 590, 580 },
	{ 270, 276, 1920, 1080, 740, 700 }, { 270, 368, 1280, 720, 368, 360 }, { 270, 368, 640, 360, 164, 156 }, { 270, 368, 320, 240, 110, 100 } };
#elif defined(TX_ISP_T33)
static const struct pt tab[] = { { 325, 0, 1920, 1080, 260, 250 }, { 216, 0, 1920, 1080, 400, 380 }, { 325, 0, 1280, 720, 170, 160 },
	{ 325, 0, 640, 360, 88, 82 } };
#else
static const struct pt tab[] = { { 250, 500, 1920, 1080, 315, 308 }, { 200, 500, 1920, 1080, 364, 360 }, { 166, 500, 1920, 1080, 440, 420 },
	{ 250, 250, 1920, 1080, 540, 480 }, { 250, 333, 1920, 1080, 540, 400 }, { 250, 500, 2560, 1440, 420, 410 }, { 250, 500, 1280, 720, 202, 198 },
	{ 250, 500, 640, 360, 94, 92 }, { 250, 500, 320, 240, 58, 54 } };
#endif

int main(void)
{
	unsigned i, h;

#if defined(T41)
	u32 a = (u32)(uintptr_t)attr_;
	memcpy(core_ + 360, &a, 4); in_w = 2880; in_h = 1620; vts = 1800;
#elif defined(TX_ISP_T33)
	in_w = 1920; in_h = 1080; vts = 1584; fps = 25 << 16 | 1;
#else
	in_w = 2560; in_h = 1440; vts = 1500;
#endif
	for (i = 0; i < ARRAY_SIZE(tab); i++) {
		const struct pt *p = &tab[i];

		mhz_isp = p->isp; mhz_isps = p->isps;
		memset(zoom, 0, sizeof(zoom)); set(0, p->ow, p->oh, true); set(1, 640, 360, true); set(2, 0, 0, false);
		for (h = p->stops; h; h -= 2) {	/* nothing that stops the camera may pass */
			win(0, h); CHECK(!req_ok(), "%ux%u at %u / %u MHz: window of %u lines taken", p->ow, p->oh, p->isp, p->isps, h);
			if (h < 4) break;
		}
		for (h = p->stops; h < p->oh && (win(0, h), !req_ok()); h++) ;
		CHECK(h * 100 <= p->runs * 130, "%ux%u at %u / %u MHz: %u lines run, refused below %u", p->ow, p->oh, p->isp, p->isps, p->runs, h);
		win(0, h); CHECK(fmt_ok(0, p->ow, p->oh), "set format at the limit refused");
		win(0, h - 1); CHECK(!fmt_ok(0, p->ow, p->oh), "set format below the limit taken");
		CHECK(fmt_ok(1, p->ow, p->oh), "set format: window of another channel used");
		CHECK(fcrop_ok(p->ow, p->oh, h) && !fcrop_ok(p->ow, p->oh, h - 1), "front crop of the format");
		/* the same windows at a shorter line (more frames, same number of lines) and a longer frame */
		memset(zoom, 0, sizeof(zoom)); win(0, h); CHECK(rate_ok(), "running window refused");
		fps += fps & 0xffff0000; CHECK(!rate_ok(), "twice the rate taken"); vts /= 2; CHECK(rate_ok(), "same line time refused"); fps -= (fps >> 17) << 16; vts *= 2;
	}
	/* other outputs: idle ones do not count, each running one is checked */
	mhz_isp = tab[0].isp; mhz_isps = tab[0].isps; memset(zoom, 0, sizeof(zoom));
	set(0, 1920, 1080, true); set(1, 640, 360, true); win(1, 20); CHECK(!req_ok(), "second output not checked");
	set(1, 640, 360, false); CHECK(req_ok(), "idle output checked");
	set(0, 640, 360, true); set(1, 640, 360, true); memset(zoom, 0, sizeof(zoom)); win(0, 360); win(1, 720); CHECK(req_ok(), "no enlargement refused");
	mhz_isp = mhz_isps = 0; win(0, 2); CHECK(req_ok(), "unknown clock refused");
	mhz_isp = tab[0].isp; mhz_isps = tab[0].isps; vts = 0; CHECK(req_ok(), "unknown line time refused");
	CHECK(tx_isp_zoom_time_ok(720, 720, 30000, 20000), "slow clock without enlargement refused");
#ifdef T41
	{	/* two enlarged outputs together: the second from a, then b lines runs / stops */
		static const u32 p2[][6] = { { 620, 640, 360, 230, 200 }, { 760, 640, 360, 190, 174 }, { 640, 640, 360, 240, 182 }, { 620, 1280, 720, 520, 440 } };
		vts = 1800; memset(zoom, 0, sizeof(zoom));
		for (i = 0; i < 4; i++) {
			set(0, 1920, 1080, true); set(1, p2[i][1], p2[i][2], true); win(0, p2[i][0]);
			win(1, p2[i][3]); CHECK(req_ok(), "two outputs %u: refused", i);
			win(1, p2[i][4]); CHECK(!req_ok(), "two outputs %u: taken", i);
		}
		set(1, 640, 360, true); msca[16] = 620 & 255; msca[17] = 620 >> 8; memset(zoom, 0, sizeof(zoom)); win(1, 174); CHECK(req_ok(), "a window the request takes back counts");
		mhz_isps = 60; memset(zoom, 0, sizeof(zoom)); set(0, 1920, 1080, true); set(1, 1280, 720, true); set(2, 1280, 720, true);
		CHECK(req_ok(), "no enlargement refused (slow clock)");
	}
#else
	CHECK(!puts_, "sensor reference leaked");
#endif
	return bad;
}
