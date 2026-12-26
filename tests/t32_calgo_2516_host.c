/*
 * Host model for check_t32_calgo_2516.sh (openimp #2516): what a T32 custom AE / AWB library gets, the driver's functions
 * against the oracle-checked ports of the vendor (tx_isp_t32_blkrest.h t32_ae_algo_init, tx_isp_t32_aeinfo.h
 * t32_ae_algo_getinfo, tx_isp_t32_stats.h t32_awb_algo_init / _getinfo) on the same random blocks.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <errno.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
#include "tx_isp_t32_stats.h"
#include "tx_isp_t32_awbtg.h"
#include "tx_isp_t32_aemath.h"
#include "tx_isp_t32_blkrest.h"
#include "tx_isp_t32_aeinfo.h"
#include "tx_isp_t33_calgo.h"
#include "tx_isp_t32_tuning.h"

#ifndef T32_STAT_ATTR		/* tx_isp_t32_api_stat.h */
#define T32_STAT_ATTR		1572	/* + ch * 72 in the attribute block */
#endif
/* low addresses (-no-pie): the ports keep 32 bit pointers */
static u8 T[4096], B[16384], R[8192], H[1052], par[8192], aectx[4096];
static struct t32_awb_state st, st0;
static struct t32_awb_hw hw;
static struct t32_awb_par *apar = (void *)par;
static struct { struct t32_awb a; } ai;
static struct t32_awb_lumov lumov;
static bool awbc_calgo, ae_live, awb_live;
static struct t32_stats_write wlog[64]; static unsigned int nlog;
static void t32_hw_wr(u32 reg, u32 val) { if (nlog < 64) { wlog[nlog].reg = reg; wlog[nlog++].val = val; } }
static bool t32_aec_api_get(struct t32_aea_ctx *c) { memset(c, 0, sizeof(*c)); c->tune = T; c->buf = B; c->st = R; c->hist = H; return ae_live; }
static void t32_aec_api_put(void) { }
static bool t32_awbc_api_get(struct t32_awb_ctx *c) { memset(c, 0, sizeof(*c)); c->tune = par; c->sec = st.raw; return awb_live; }
static void t32_awbc_api_put(void) { }
static u8 attr_[512], tattr_[65536];
static u8 *tb_tattr(void) { return tattr_; }
static int t32_core_sensor_ae_src(const u8 **v, const u8 **a) { *v = attr_; *a = attr_; return 0; }
static void t32_core_sensor_put(void) { }
static u32 t32_core_sensor_fps(void) { return 25 << 16 | 1; }
static u32 t32_core_wdr(u32 ch) { return 1; }
static int t32_core_sensor_size(u32 *w, u32 *h) { *w = 2560; *h = 1440; return 0; }
#include "bodies.h"

static int fails;
#define CHECK(c, ...) do { if (!(c) && fails++ < 8) { printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
static void rnd(void *p, u32 n) { u8 *b = p; while (n--) *b++ = rand() >> 5; }
static u32 v_en[4], v_ctx[4], v_par[4]; static u8 shadow[16];
static void v_ic(void *c) { }
static u32 v_rr(u32 ch, u32 reg) { return 1024; }
static u32 v_lock(void) { return 0; } static void v_unlock(u32 f) { }
static void v_expr(u32 ch, u32 *info) { memcpy(info + 6, R + 576, 16); memcpy(info + 31, R + 592, 16); }	/* api_ae_get_exprinfo_attr */
/* the vendor's window function on its own copy of the state */
static struct t32_awb va; static struct t32_awb_lumov vlum; static struct t32_stats_write vw[64]; static unsigned int nv;
static void v_lum(u32 ch, struct t32_awb_algo_state *s)
{
	vlum.w[0] = s->mode; vlum.w[1] = s->lum_a; vlum.w[2] = s->lum_b; vlum.w[3] = s->lum_c;
	nv = t32_awb_set_lum_th_freq(&va, &vlum, vw);
	s->lum_a = vlum.w[1]; s->lum_b = vlum.w[2]; s->lum_c = vlum.w[3];
}
static void *v_alloc(u32 n) { return malloc(n); } static void v_free(void *p) { free(p); } static void v_nomem(void) { }
static void v_icp(u8 *c) { }

static void ae(void)
{
	static const struct t32_aea_ops aops = { v_ic, v_rr };
	static const struct t32_aeinfo_ops iops = { .lock = v_lock, .unlock = v_unlock, .g_exprinfo = v_expr };
	struct t32_aea a = { &aops, v_en, v_ctx, shadow, H };
	struct t32_aeinfo_dev d = { &iops, v_ctx, v_par, H };
	u8 init[T33_CALGO_AE_INIT], info[T33_CALGO_AE_INFO]; struct t32_aea_info vi; const u8 *v; u32 p, k;

	rnd(T, sizeof(T)); rnd(B, sizeof(B)); rnd(R, sizeof(R)); rnd(H, sizeof(H));
	for (k = 0; k < 4; k++) { R[576 + 4 * k] |= 1; R[592 + 4 * k] |= 1; }
	H[1047] |= 1;
	memcpy(B + 8608, R + 576, 32);		/* the vendor reads the copy that the exprinfo get refreshes from the state */
	p = (u32)(uintptr_t)T; memcpy(aectx, &p, 4); p = (u32)(uintptr_t)B; memcpy(aectx + 4, &p, 4);
	v_ctx[0] = (u32)(uintptr_t)aectx;
	memset(&vi, 0, sizeof(vi));
	t32_ae_algo_init(&a, 0, 1, &vi);
	t33_tb_calgo_ae_init(0, init);
	CHECK(!memcmp(init, (u8 *)&vi + 8, 100), "AE init: values / limits");
	CHECK(t32_ld32(init, 100) == t32_core_sensor_fps(), "AE init: fps");
	CHECK(!memcmp(init + 104, (u8 *)&vi + 112, 14) && !memcmp(init + 124, vi.zone, 4), "AE init: statistics attribute");
	v = t32_ae_algo_getinfo(&d, 0);
	t33_tb_calgo_ae_info(0, info);
	CHECK(!memcmp(info, v, 1934), "AE info: histograms / zones");
	CHECK(!memcmp(info + 1940, v + 1940, 32), "AE info: exposure long / short");
	CHECK(t32_ld32(info, 1972) == 1 && t32_ld32(info, 1984) == t32_core_sensor_fps() && t32_ld32(info, 1988) == 2560, "AE info: WDR, sensor");
}

static void awb(void)
{
	static const struct t32_awb_algo_ops ops = { v_icp, v_alloc, v_free, 0, v_lum, v_nomem };
	struct t32_awb_algo_ctx c = { par, st.raw, 0, 0 };
	struct t32_awb_algo_state s = { 0 };
	u8 init[T33_CALGO_AWB_INIT], vinit[T33_CALGO_AWB_INIT] = { 0 };
	static u8 info[T33_CALGO_AWB_INFO];
	u32 out[9], k, lo, hi; u8 *z;

	rnd(par, sizeof(par)); rnd(&st, sizeof(st));
	st.tgain = (rand() % 9) << 16 | (rand() & 0xffff);
	for (k = 0; k < 33; k++) { par[4764 + 2 * k] = (k < 11 ? 2 : k < 22 ? 100 : 200) + rand() % 20; par[4765 + 2 * k] = 0; }
	/* automatic mode: the vendor words; a library result (mode 1): the gain it set, beyond the vendor */
	hw.fixed = 0; hw.gain_r = st.hist[0]; hw.gain_b = st.hist[1]; st.mode = rand() & 1;
	ai.a.par = va.par = (void *)par; ai.a.st = va.st = &st; ai.a.hw = va.hw = &hw;
	memset(&lumov, 0, sizeof(lumov));
	t32_awb_algo_init(&c, &s, 1, vinit, &ops);
	t33_tb_calgo_awb_init(0, init);
	awbc_calgo = true;
	CHECK(!memcmp(init, vinit, sizeof(init)), "AWB init");
	memset(info, 0, 28); memset(out, 0, sizeof(out));
	for (k = 0; k < 6; k++) {
		if (k & 1) {	/* the library asks for a window; else it hands back the one in use */
			lo = rand() % 256; hi = rand() % 256;
			t32_wr32(info, 16, lo); t32_wr32(info, 20, hi); out[6] = lo; out[7] = hi;
		}
		nlog = nv = 0;
		z = t32_awb_algo_getinfo(&c, &s, out, &ops);
		if (st.mode) { out[2] = st.man_r; out[3] = st.man_b; }
		CHECK(!t33_tb_calgo_awb_info(0, info), "AWB info rc");
		CHECK(!memcmp(info, out + 2, 28), "AWB info %u: words %u %u | %u %u", k, t32_ld32(info, 16), t32_ld32(info, 20), out[6], out[7]);
		/* the vendor copies its state + 0xe4a8; ours keeps that block at T32_AWB_SO(0xe4a8) */
		CHECK(z && !memcmp(info + 28, st.raw + T32_AWB_SO(T32_AWB_ALG_ZONE_SRC), T32_AWB_ALG_ZONE_BYTES), "AWB info: zones");
		CHECK(nlog == nv && !memcmp(wlog, vw, nv * sizeof(vw[0])), "AWB window: %u / %u register writes", nlog, nv);
	}
	free(c.zone);
}

int main(void)
{
	int i;
	u8 init[T33_CALGO_AE_INIT], ai5[T33_CALGO_AWB_INIT];

	srand(2516);
	/* before the first stream: limits and values of the sensor attribute, the 32 x 32 grid */
	rnd(attr_, sizeof(attr_)); rnd(tattr_, sizeof(tattr_));
	t33_tb_calgo_ae_init(0, init); t33_tb_calgo_awb_init(0, ai5);
	CHECK(t32_ld32(init, 4) == t32_ld32(attr_, 216) && t32_ld32(init, 36) == t32_ld32(attr_, 224), "AE init before the stream");
	CHECK(ai5[0] == 1 && ai5[12] == 32 && ai5[13] == 32 && ai5[16] == 1, "AWB init before the stream");
	CHECK(t33_tb_calgo_ae_info(0, init) == -EAGAIN && t33_tb_calgo_awb_info(0, init) == -EAGAIN, "info before the stream");
	ae_live = awb_live = true;
	for (i = 0; i < 300; i++) { ae(); awb(); }
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return !!fails;
}
