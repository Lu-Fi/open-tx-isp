// SPDX-License-Identifier: GPL-2.0
/*
 * Anti-flicker start state of a sensor session, T32 / T33 (Lu-Fi/openimp#2388), see check_t32_af_session_2388.sh.
 * The driver functions are cut out of the source (cut.inc); the AE here is a tune block that the attach fills from
 * the bin, as t32_pf_attach_ae / t33_aec_attach do.  Reference: the vendor, one tune block per S_INPUT session.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define READ_ONCE(x)		(x)
#define WRITE_ONCE(x, v)	((x) = (v))
#define mutex_lock(l)		((void)0)
#define mutex_unlock(l)		((void)0)
#define T32_TC_CH		3
#define T32_IQ_SEC_AE		1
#define T32_AEA_T_AFEN		2920U
#define T32_AEA_T_AFMODE	2922U
#define T32_AEA_T_AFVAL		1660U
#define T32_AEA_BASE_AF		1764U
#define T_BYTES			3288

static u32 t32_ld32(const u8 *p, u32 o) { u32 v; memcpy(&v, p + o, 4); return v; }
static u32 t32_st16(const u8 *p, u32 o) { u16 v; memcpy(&v, p + o, 2); return v; }
static void t32_wr32(u8 *p, u32 o, u32 v) { memcpy(p + o, &v, 4); }
static void t32_wr16(u8 *p, u32 o, u32 v) { u16 h = (u16)v; memcpy(p + o, &h, 2); }

struct t32_aea_ctx { u8 *tune, *st; const u8 *base; };
struct t32_tc_attr {
	u8 antiflick[8], face_ae[24], face_awb[24], coefft_wb[8], csccr[12], mask[24], osd[32], osd_block[20], draw[36];
};
static struct t32_tc_attr t32_tc[T32_TC_CH];
static u32 t32_tc_isp[64];

static u8 bin[T_BYTES], live[T_BYTES], live_st[1400], ven[T_BYTES], ven_st[1400];
static bool attached;

static const u8 *tb_bin_sec(u32 idx, u32 need) { return idx == T32_IQ_SEC_AE && need <= T_BYTES ? bin : NULL; }
static int t32_tc_put(void *d, const void *s, u32 n) { memcpy(d, s, n); return 0; }
static void t32_tunblk_replay(bool ae) { (void)ae; }
static int t32_tc_face_live(void *b) { (void)b; return 0; }
static void deflicker(void *p, u32 ch) { (void)p; (void)ch; }
/* the block log is not part of the model; the old code called it without a channel */
#define t32_tunblk_open(...)	((void)0)
#define t32_tc_ratio_default(...)	((void)0)	/* #2539: the module ratio cache, check_t3x_ratio_2539.sh */

static int t32_tc_af_live(u32 ch, u32 get, void *buf);
#include "cut.inc"

static void af(u8 *tune, u8 *st, u32 get, void *buf)
{
	struct t32_aea_ctx c = { .tune = tune, .st = st, .base = tune - (T32_AEA_BASE_AF - T32_AEA_T_AFVAL) };

	if (get)
		t32_aea_get_antiflick(&c, buf);
	else
		t32_aea_set_antiflick(&c, 0, buf, deflicker, NULL);
}

static int t32_tc_af_live(u32 ch, u32 get, void *buf)
{
	if (ch || !attached)
		return -1;
	af(live, live_st, get, buf);
	return 0;
}

static unsigned int errs, checks;
static void cmp(const char *what, u32 n)
{
	u8 a[8] = { 0 }, b[8] = { 0 };

	t32_tx_os_tisp_g_antiflick(0, a);
	af(ven, ven_st, 1, b);
	checks++;
	if (memcmp(a, b, 5) && errs++ < 8)
		printf("  %s (step %u): mode %u freq %u, vendor mode %u freq %u\n", what, n,
		       t32_ld32(a, 0), a[4], t32_ld32(b, 0), b[4]);
}

static void set(u32 mode, u8 hz)
{
	u8 b[8] = { 0 };

	t32_wr32(b, 0, mode);
	b[4] = hz;
	t32_tx_os_tisp_s_antiflick(0, b);
	af(ven, ven_st, 0, b);
}

static void s_input_on(void) { SESSION(0); memcpy(ven, bin, T_BYTES); }
static void stream(bool on)
{
	attached = on;
	if (on) {
		memcpy(live, bin, T_BYTES);
		t32_tunctl_ae_attached();
	}
}
static void new_bin(u32 en, u32 mode, u32 hz)
{
	t32_wr16(bin, T32_AEA_T_AFEN, en);
	t32_wr16(bin, T32_AEA_T_AFMODE, mode);
	t32_wr32(bin, T32_AEA_T_AFVAL, hz);
}

/* the plain copies of the BCSH / CSCCR / MSCA sets end with the session, those of the other inputs stay (openimp #2442) */
static void copies(void)
{
	struct t32_tc_attr *a = &t32_tc[1];
	u8 z[sizeof(*a)] = { 0 };
	unsigned int bad;

	memset(t32_tc, 0xff, sizeof(t32_tc));
	SESSION(1);
	bad = memcmp(a->coefft_wb, z, sizeof(a->coefft_wb)) || memcmp(a->csccr, z, sizeof(a->csccr));
#ifndef TX_ISP_T33
	bad |= memcmp(a->mask, z, sizeof(a->mask)) || memcmp(a->osd, z, sizeof(a->osd)) ||
	       memcmp(a->osd_block, z, sizeof(a->osd_block)) || memcmp(a->draw, z, sizeof(a->draw));
#endif
	bad |= t32_tc[0].coefft_wb[0] != 0xff || t32_tc[2].draw[0] != 0xff;
	checks++;
	if (bad) {
		errs++;
		printf("  a new session keeps the plain copies of the old one\n");
	}
	memset(t32_tc, 0, sizeof(t32_tc));
}

int main(void)
{
	u32 i, k, n;

	copies();

	/* the issue: a streamer that sets 50 Hz, then three clients that set nothing (gc4653 bin: off) */
	new_bin(0, 0, 50);
	for (i = 0; i < 4; i++) {
		s_input_on();
		cmp("after S_INPUT", i);
		stream(true);			/* EnableSensor, before isp-m0 is opened */
		cmp("after the first stream-on", i);
		t32_tunctl_open();
		cmp("after EnableTuning", i);
		if (!i) {
			set(1, 50);
			cmp("after a set", i);
			stream(false);
			cmp("stream off in the session", i);
			t32_tunctl_open();	/* the vendor's tuning open leaves the AE alone */
			stream(true);
			cmp("stream on again in the session", i);
		}
		stream(false);
	}
	/* a bin with the anti-flicker on (gc2083: 1 / mode 0 / 50 Hz), and random sequences */
	srand(2388);
	for (n = 0; n < 20000; n++) {
		new_bin(rand() % 3 != 0, rand() & 1, rand() & 1 ? 50 : 60);
		s_input_on();
		cmp("random: after S_INPUT", n);
		for (k = rand() % 8; k; k--) {
			switch (rand() % 4) {
			case 0: t32_tunctl_open(); break;
			case 1: set(rand() % 4, rand() & 1 ? 50 : 60); break;
			case 2: stream(!attached); break;
			default: break;
			}
			cmp("random", n);
		}
		if (attached)
			stream(false);
	}
	printf("  %u checks, %u errors\n", checks, errs);
	return errs != 0;
}
