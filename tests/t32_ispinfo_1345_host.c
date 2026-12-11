/*
 * Host check (openimp #1345): the T32 isp-m0 Ae / AWB / GIB items (driver/t32/tx_isp_t32_info.h printers,
 * wired by t32_info_ae_awb_gib in tx_isp_t32_tunblk.c) print the vendor exposure lines the light-box ISP
 * sampler reads (AeIntegrationTime / AeAGain / AeDGain / AeIspDGain / ExposureValue, AWB, GIB); values from
 * fake getters: it 1350, again 32768, dgain 1024, ISP dgain 4096, EV 172800 (the vendor .136 dark-box line).
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "tx_isp_t32_info.h"

static int hp(void *m, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vfprintf((FILE *)m, fmt, ap);
	va_end(ap);
	return 0;
}

static int g_gib(u32 ch, void *b) { u16 *v = b; int i; (void)ch; for (i = 0; i < 12; i++) v[i] = (u16)(250 + i); return 0; }
static int g_gst(u32 ch, void *b) { u32 *v = b; (void)ch; v[0] = 207; v[1] = 82; v[2] = 189; v[3] = 83; return 0; }
static int g_awb(u32 ch, void *b) { u32 *v = b; (void)ch; memset(v, 0, 76); v[1] = 189; v[2] = 83; v[4] = 2711; v[17] = 170; v[18] = 404; return 0; }
static int g_expr(u32 ch, void *b)
{
	u32 *v = b;

	(void)ch;
	memset(v, 0, 55 * 4);
	v[6] = 1350; v[7] = 32768; v[8] = 1024; v[9] = 4096; v[51] = 6251; v[53] = 172800; v[54] = 649438;
	return 0;
}
static int g_zero(u32 ch, void *b) { (void)ch; memset(b, 0, 40); return 0; }
static int g_list(u32 ch, void *b) { (void)ch; memset(b, 0, 128); return 0; }
static int g_expl(u32 ch, void *b) { (void)ch; memset(b, 0, 81 * 4); return 0; }
static int g_bv(u8 ch, void *b) { (void)ch; *(u32 *)b = 1643158; return 0; }
static int g_stab(u8 ch, void *b) { u32 *v = b; (void)ch; v[0] = 1; v[1] = 40; v[2] = 40; return 0; }

int main(void)
{
	static const struct t32_info_ops os = {
		.seq_printf = hp, .gib_get_blc = g_gib, .awb_global_statis = g_gst, .awb_attr = g_awb,
		.ae_exprinfo = g_expr, .ae_scence = g_zero, .ae_bv = g_bv, .ae_at_list = g_list,
		.ae_ev_list = g_list, .ae_explist = g_expl, .ae_stable = g_stab,
	};

	t32_isp_info_ae(&os, stdout, 0);
	t32_isp_info_awb(&os, stdout, 0);
	t32_isp_info_gib(&os, stdout, 0);
	return 0;
}
