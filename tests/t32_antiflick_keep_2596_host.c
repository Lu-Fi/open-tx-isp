// SPDX-License-Identifier: GPL-2.0
/*
 * Host model for check_t32_antiflick_keep_2596.sh (openimp #2596): the anti-flicker request of a session over a
 * day / night bank switch.  cut.inc holds the driver functions; the AE tune block T is filled from the bin section.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
#define READ_ONCE(x)		(x)
#define WRITE_ONCE(x, v)	((x) = (v))
#define mutex_lock(l)		(locks++)
#define mutex_unlock(l)		(locks--)
#define T32_TC_CH		3
#define T32_AEI_T_BYTES		3288
#define T32_AEC_R_PAR_TRIG	1285
#define T32_AEA_T_AFEN		2920U
#define T32_AEA_T_AFMODE	2922U
#define T32_AEA_T_AFVAL		1660U
static int locks;
static u32 t32_ld32(const u8 *p, u32 o) { u32 v; memcpy(&v, p + o, 4); return v; }
static u32 t32_st16(const u8 *p, u32 o) { u16 v; memcpy(&v, p + o, 2); return v; }
static void t32_wr32(u8 *p, u32 o, u32 v) { memcpy(p + o, &v, 4); }
static void t32_wr16(u8 *p, u32 o, u32 v) { u16 h = (u16)v; memcpy(p + o, &h, 2); }
struct t32_aea_ctx { u8 *tune, *buf, *st; };
struct t32_tc_attr { u8 antiflick[8]; };
static struct t32_tc_attr t32_tc[T32_TC_CH];
static bool t32_tc_af_pend, attached;
static u8 T[3288], B[12848], R[2184], sec[3288];
/* the anti-flicker words of the last deflicker table */
static u32 tab[3], tables;
static struct { struct { u8 *T, *B, *R; } b; } aec = { { T, B, R } };
static void table(void)
{
	tab[0] = t32_st16(T, 2920); tab[1] = t32_st16(T, 2922); tab[2] = t32_ld32(T, 1660);
	tables++;
}
static int t32_tc_put(void *d, const void *s, u32 n) { memcpy(d, s, n); return 0; }
static int t32_tc_af_live(u32 ch, u32 get, void *buf);
static void t32_tunblk_bin_loaded(u32 ch) { (void)ch; }
static void t32_tunblk_replay(bool ae) { (void)ae; }
static bool t32_tc_face_pend;
#define face_ae antiflick
static int t32_tc_face_live(void *b) { (void)b; return 0; }
#ifdef TX_ISP_T33
#define ready attached
static u8 *stAeInfo[1] = { R }, *ae_cache[1] = { R };
static void t32_aec_bind(void *a) { (void)a; }
static void aew_deflicker(u32 ch) { (void)ch; table(); }
/* t33_ae_set_antiflick (tx_isp_t33_r12D.h, oracle r12D) on this host's pointers */
static void t33_ae_set_antiflick(u8 *const *i, u8 *const *c, u32 ch, const u8 *in, void (*d)(u32 ch))
{
	u32 m = t32_ld32(in, 0);

	(void)i;
	t32_wr16(T, 2920, m != 0);
	if (m) {
		t32_wr16(T, 2922, m != 2);
		t32_wr32(T, 1660, in[4]);
	}
	d(ch);
	c[ch][1285] = 1;
}
#else
#define aec_ready attached
static struct { u32 dn_refreshes; } t32_aec_stats;
static const int t32_aec_iops;
static void t32_ae_clac_deflicker_cfg(void *b, const void *o) { (void)b; (void)o; table(); }
static void aec_deflicker(void *p, u32 ch) { (void)p; (void)ch; table(); }
static void t32_ae_zone_sizes(void *b) { (void)b; }
static void t32_hw_wr(u32 a, u32 v) { (void)a; (void)v; }
static void aec_af_stat(void) { }
static u32 aec_zone4(const u8 *b, u32 o) { (void)b; return o; }
static u32 aec_zone3(const u8 *b, u32 o) { (void)b; return o; }
#endif
#include "cut.inc"
static int t32_tc_af_live(u32 ch, u32 get, void *buf)
{
	u32 m = t32_ld32(buf, 0);

	if (ch || !attached || get)
		return -1;
	t32_wr16(T, 2920, m != 0);
	if (m) {
		t32_wr16(T, 2922, m != 2);
		t32_wr32(T, 1660, ((u8 *)buf)[4]);
	}
	table();
	R[1285] = 1;
	return 0;
}
static int fails;
static void want(const char *n, u32 en, u32 sel, u32 hz)
{
	if (t32_st16(T, 2920) == en && (!en || (t32_st16(T, 2922) == sel && t32_ld32(T, 1660) == hz)) && tab[0] == en &&
	    (!en || (tab[1] == sel && tab[2] == hz)) && R[1285] == 1 && !locks)
		return;
	fails++;
	printf("  %s: on %u sel %u hz %u (table %u %u %u), wanted %u %u %u\n", n, t32_st16(T, 2920), t32_st16(T, 2922),
	       t32_ld32(T, 1660), tab[0], tab[1], tab[2], en, sel, hz);
}
static void bank(u32 en, u32 sel, u32 hz)	/* SET_TIZIANO_PAR, then the live switch */
{
	t32_wr16(sec, 2920, en);
	t32_wr16(sec, 2922, sel);
	t32_wr32(sec, 1660, hz);
	R[1285] = 0;
	t32_tunctl_bin_loaded(0);
#ifdef TX_ISP_T33
	t33_aec_switch_sec(sec, sizeof(sec));
	R[1285] = 1;	/* normal_ae_dn_par_refresh runs next: table and trigger */
	table();
#else
	if (t32_aec_dn_refresh(sec, sizeof(sec)) != attached)
		fails++;
#endif
}
static void set(u32 ch, u32 mode, u32 hz)
{
	u32 af[2] = { mode, hz };

	t32_tx_os_tisp_s_antiflick(ch, af);
}
int main(void)
{
	attached = true;
	bank(1, 0, 60); want("no request: the bin's words", 1, 0, 60);
	set(1, 1, 50); bank(1, 0, 60); want("a set of input 1", 1, 0, 60);
	set(0, 1, 50);
	bank(0, 0, 60); want("50 Hz to night", 1, 1, 50);
	bank(0, 0, 60); want("50 Hz to day", 1, 1, 50);
	set(0, 2, 60); bank(0, 0, 50); want("mode 2, 60 Hz", 1, 0, 60);
	set(0, 0, 0); bank(1, 1, 50); want("off", 0, 0, 0);
	/* set and bin load before the stream-on: the attach replays it */
	attached = false;
	set(0, 1, 50); bank(0, 0, 60);
	memcpy(T, sec, sizeof(T)); attached = true; t32_tunctl_ae_attached();
	want("start with a bin after the set", 1, 1, 50);
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return !!fails;
}
