// SPDX-License-Identifier: GPL-2.0
/*
 * T32 ISP tuning controls on the live AE / AWB blocks (openimp #296, #234).
 *
 * The vendor flow of the AE / AWB / statistics tuning ids, end to end:
 *
 *   isp_core_tunning_default_ioctl -> tx_isp_core_ops_[sg]_ctrl
 *     (tx_isp_t32_txsctrl.h / txgctrl.h, glue in tx_isp_t32_tunctl.c)
 *   -> the tx_isp_*_attr .isra wrappers (t32_isra_*, tx_isp_t32_stats.h)
 *   -> the tisp_[sg]_* API (t32_g_* / t32_s_* of tx_isp_t32_api_get.h,
 *      api_set.h, api_attr.h, api_stat.h)
 *   -> the AE / AWB block API (t32_aea_* / t32_awb_*, tx_isp_t32_stats.h)
 *
 * All of those are the oracle-proven ports (t32_aeaj / aeak / aeal / aeam,
 * t32_getp / getd / geth, t32_apiset, t32_apiattr, t32_apistat, t32_aeaa ..
 * t32_aeai, t32_awbaa); this file only binds them: the block functions run on
 * the blocks the per-frame AE (tx_isp_t32_ae.c, t32_aec_api_get) and AWB
 * (tx_isp_t32_awbc.c, t32_awbc_api_get) work on, so a Set reaches the image
 * the vendor way: the AE / AWB frames read what the API wrote (tune / buf /
 * state words, the R + 1285 update flag), and a Get answers the live state
 * (statistics, exposure, scene luma, colour gains).
 *
 * The tuning attribute block (vendor tisp_tattr, *t32_data_f0904, 4532 B)
 * is built as tisp_enable_tuning does (t32_enable_tuning, tx_isp_t32_tuning.h)
 * on its first use; tisp_s/g_awb_attr, tisp_s/g_ae_exprinfo_attr and the
 * statistics config keep their per-channel words there.
 *
 * Differences (driver state that the vendor has and we do not):
 *  - Before the per-frame AE / AWB is attached (stream-on) or with its
 *    t32_ported_paths bit off, the block calls have no state: getters answer
 *    zeroed blocks, setters are dropped (the AE scene block is kept as set).
 *    The AE context built at stream-on stays attached (t32_pf_reset runs
 *    before t32_stats_init, openimp #350), so after a stream-on the AE ids
 *    work on the live blocks.
 *  - The AF part of the statistics config is the live AF block's window
 *    attribute (tisp_af_api_get_attr / _set_attr) and its GSM zone bounds go
 *    to the live GSM block (tisp_gsm_api_set), tx_isp_t32_afgsm.c; before
 *    the AF / GSM attach (or with their t32_ported_paths bit off) the AF
 *    words come from tattr and the sets are dropped.
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/vmalloc.h>
#include <linux/string.h>
#include <linux/seq_file.h>
#include <linux/mutex.h>
#include <linux/sched.h>
#include <linux/slab.h>

#include "tx_isp_t32.h"
#include "tx_isp_t32_txsctrl.h"
#include "tx_isp_t32_txgctrl.h"
#include "tx_isp_t32_stats.h"
#include "tx_isp_t32_iq.h"
#include "tx_isp_t32_aemath.h"
#include "tx_isp_t32_log2.h"
#include "tx_isp_t32_api_get.h"
#include "tx_isp_t32_api_set.h"
#include "tx_isp_t32_api_attr.h"
#include "tx_isp_t32_api_stat.h"
/* tuning.h names its hooks ioremap / iounmap (struct members), which are macros in the kernel */
#pragma push_macro("ioremap")
#pragma push_macro("iounmap")
#undef ioremap
#undef iounmap
#include "tx_isp_t32_tuning.h"
#ifdef TX_ISP_T33
#define T33_ATTRAWB_STATIC
#include "tx_isp_t33_attrAWB.h"
#include "tx_isp_t33_r13G.h"
#endif
#pragma pop_macro("iounmap")
#pragma pop_macro("ioremap")

#define TB_ISRA_LOC	512	/* >= the largest working block (AE weight 458 B) */

/* ---- tisp_tattr ---- */

static u8 tb_tattr_buf[T32_TATTR_BYTES];
static bool tb_tattr_ok;

static void *tb_tattr_alloc(u32 n) { return n <= sizeof(tb_tattr_buf) ? tb_tattr_buf : NULL; }
static void tb_tattr_free(void *p) { }
static int tb_tattr_irq(int chn, int irq, void *h) { return 0; }	/* tisp_top_frame_count: not used */
static int tb_tattr_printf(int level, const char *fmt, ...) { return 0; }

static u8 *tb_tattr(void)
{
	static const struct t32_tuning_ops k = {
		.vmalloc = tb_tattr_alloc, .vfree = tb_tattr_free, .isp_printf = tb_tattr_printf,
		.irq_func_set = tb_tattr_irq,
	};
	struct t32_tuning_state st = { 0 };

	if (!tb_tattr_ok && !t32_enable_tuning(&k, &st))
		tb_tattr_ok = true;
	return tb_tattr_buf;
}

#ifdef TX_ISP_T33
/*
 * T33: the four AE histogram bounds (vendor tisp_ae_hist_last + 0x414, which
 * api_ae_long_process copies into each frame's 5-bin split) for a new AE
 * context: the statistics config bounds (tattr), so a Set before stream-on
 * and the defaults both reach the AE as in the vendor module.
 */
void t33_tunblk_hist_bins(u32 ch, u8 *bins)
{
	memcpy(bins, tb_tattr() + ch * 72 + T32_STAT_ATTR + 20, 4);
}
#endif

/* ---- the AE / AWB block calls on the live contexts ---- */

#define TB_AE(c, none)	struct t32_aea_ctx c; if (!t32_aec_api_get(&c)) { none; }
#define TB_AWB(c, none)	struct t32_awb_ctx c; if (!t32_awbc_api_get(&c)) { none; }
/* the setters: record the set of this session (rec, #1358), then as above */
#define TB_AE_R(c, none, rec)	struct t32_aea_ctx c; rec; if (!t32_aec_api_get(&c)) { none; }
#define TB_AWB_R(c, none, rec)	struct t32_awb_ctx c; rec; if (!t32_awbc_api_get(&c)) { none; }

static u32 tb_div32(u32 sh, u32 a, u32 b) { return t32_aem_div32(sh, a, b); }
static u32 tb_mult2_32(u32 sh, u32 a, u32 b) { return t32_aem_mult2_32(sh, a, b); }
static const struct t32_ae_ops tb_ae_ops = { .div32 = tb_div32, .mult2_32 = tb_mult2_32 };

static void tb_msleep(void *p, u32 ms) { t32_aec_api_sleep(ms); }
static u32 tb_log2(void *p, u32 v, u32 iq, u32 oq) { return t32_log2_fixed_to_fixed(v, iq, oq); }
static u32 tb_exp2(void *p, u32 v, u32 iq, u32 oq) { return t32_aem_exp2(v, iq, oq); }
static void tb_warn(void *p) { isp_printf(2, "tx-isp-t32: AE API: value refused\n"); }

static int tb_zero(void *buf, u32 n) { memset(buf, 0, n); return 0; }

/*
 * openimp #1358: the vendor builds the AE / AWB contexts once per sensor
 * session (lib_tisp_init from ispcore_core_ops_init, vendor tx-isp-t32.ko
 * 0xb4cf4 -> 0x24f7c -> tisp_ae_init 0x2e2c0 / tisp_awb_init 0x38e4c) and
 * every tisp_s_* below writes into them at once (ae_info[ch] / awb_info[ch],
 * e.g. tisp_ae_api_set_scene_par 0x317cc, tisp_awb_set_mode 0x3bb88, no
 * ready check): a set made before stream-on or during an earlier stream of
 * the session stays in effect.  Here the contexts are built at every
 * stream-on (t32_pf_attach_ae / t32_awbc_attach, T33 t33_aec_attach /
 * t33_awbc_attach), so the block sets of this tuning session are kept in
 * order and replayed after the attach (t32_tunblk_replay).  The last set of
 * an op that rewrites all of its words replaces the older one; the scene
 * and exposure-info sets (fields with their own enable) stay in order.
 * tisp_awb_set_ct is not kept: tx_isp_awb_attr_s_attr writes back the CT
 * word it just read (vendor), no user value.
 */
enum tb_rop {
	TBR_AWB_WEIGHT, TBR_AWB_CTTREND, TBR_AWB_MODE, TBR_AWB_START, TBR_AWB_FRZ, TBR_AWB_STATLOC, TBR_AWB_FACE,
	TBR_AE_FIRST, TBR_AE_WEIGHT = TBR_AE_FIRST, TBR_AE_EXPR, TBR_AE_SCENE, TBR_AE_EXPLIST,
	TBR_AE_EVLIST, TBR_AE_ATLIST, TBR_AE_FACETUNE, TBR_AE_HISTBIN,
};
#define TB_LOG_N	48U

struct tb_rec {
	u8 op, ch;
	u16 len;
	u32 n;
	u8 *d;
};

static DEFINE_MUTEX(tb_log_lock);
static struct tb_rec tb_log[TB_LOG_N];
static u32 tb_log_n;
static struct task_struct *tb_replayer;	/* the replay calls the ops: they do not record */

/* an op whose words are all rewritten by its next set */
static bool tb_rec_full(u32 op, u32 n, const u8 *d)
{
	if (op == TBR_AE_SCENE)		/* modes A / B, EV start: 0 = unchanged */
		return t32_ld32(d, 0) && t32_ld32(d, 8) && t32_ld32(d, 24);
	if (op == TBR_AE_EXPR)		/* word 1 = 1: every exposure value at once */
		return t32_ld32(d, 4) == 1;
	if (op == TBR_AE_WEIGHT)	/* a table is written only with its selector 1 */
		return t32_ld32(d, 0) == 1 && t32_ld32(d, 4) == 1;
#ifndef TX_ISP_T33
	if (op == TBR_AE_EXPLIST)	/* flag != 1 writes only the enable word */
		return n == 1;
#endif
	return true;
}

static void tb_rec_drop(u32 i)
{
	kfree(tb_log[i].d);
	memmove(&tb_log[i], &tb_log[i + 1], (tb_log_n - i - 1) * sizeof(tb_log[0]));
	tb_log_n--;
}

static void tb_rec(u32 op, u32 ch, u32 n, const void *buf, u32 len)
{
	u8 *d;
	u32 i;

	if (READ_ONCE(tb_replayer) == current || !buf)
		return;
	d = kmemdup(buf, len, GFP_KERNEL);
	if (!d)
		return;
	mutex_lock(&tb_log_lock);
	if (tb_rec_full(op, n, d))
		for (i = 0; i < tb_log_n; i++)
			if (tb_log[i].op == op && tb_log[i].ch == ch)
				tb_rec_drop(i--);
	if (tb_log_n == TB_LOG_N) {
		/* full: the oldest set that a later set of the same op follows, else the oldest */
		for (i = 0; i < tb_log_n; i++) {
			u32 k;

			for (k = i + 1; k < tb_log_n; k++)
				if (tb_log[k].op == tb_log[i].op && tb_log[k].ch == tb_log[i].ch)
					break;
			if (k < tb_log_n)
				break;
		}
		tb_rec_drop(i < tb_log_n ? i : 0);
	}
	tb_log[tb_log_n].op = op;
	tb_log[tb_log_n].ch = ch;
	tb_log[tb_log_n].len = len;
	tb_log[tb_log_n].n = n;
	tb_log[tb_log_n].d = d;
	tb_log_n++;
	mutex_unlock(&tb_log_lock);
}

static void tb_rec_face(u32 ch, const void *p0, const void *p1, const void *p2)
{
	u32 w[3];

	if (!p0 || !p1 || !p2)
		return;
	w[0] = t32_ld32(p0, 0);
	w[1] = t32_ld32(p1, 0);
	w[2] = t32_ld32(p2, 0);
	tb_rec(TBR_AE_FACETUNE, ch, 0, w, sizeof(w));
}

/* a new sensor session of VI ch (t32_tunctl_session): its sets start from the bin, as the vendor's new session */
void t32_tunblk_open(u32 ch)
{
	u32 i;

	mutex_lock(&tb_log_lock);
	for (i = tb_log_n; i--; )
		if (tb_log[i].ch == ch)
			tb_rec_drop(i);
	mutex_unlock(&tb_log_lock);
}

/*
 * SET_TIZIANO_PAR (openimp #2442): the vendor's AE / AWB tune blocks are the parsed bin itself (tparamsP[ch] + 104 / + 3392,
 * T32 ko 0x2e4f8 / 0x3cc30; + 112 / + 3400, T33 ko 0x33cd0 / 0x38f98), so every bin load replaces the sets that live there
 * and a later stream restart must not bring them back.  Kept: the sets of the context words outside the bin (AWB mode,
 * freeze and face, exposure values, face AE parameters, histogram bounds).
 */
static bool tb_rec_in_bin(u32 op)
{
	switch (op) {
	case TBR_AWB_WEIGHT: case TBR_AWB_CTTREND: case TBR_AWB_START: case TBR_AWB_STATLOC:
	case TBR_AE_WEIGHT: case TBR_AE_SCENE: case TBR_AE_EXPLIST: case TBR_AE_EVLIST: case TBR_AE_ATLIST:
		return true;
	default:
		return false;
	}
}

void t32_tunblk_bin_loaded(u32 ch)
{
	u32 i;

	mutex_lock(&tb_log_lock);
	for (i = tb_log_n; i--; )
		if (tb_log[i].ch == ch && tb_rec_in_bin(tb_log[i].op))
			tb_rec_drop(i);
	mutex_unlock(&tb_log_lock);
}

/*
 * Getters before the first attach (openimp #1358).  The vendor answers from
 * its context, which lib_tisp_init builds per sensor session (tisp_ae_init
 * 0x2e2c0 / tisp_awb_init 0x38e4c copy the IQ bin sections into the tune
 * blocks, as t32_pf_attach_ae / t33_aec_attach / t32_awbc_attach here) and
 * every set changes at once.  Without the context here: the getters that
 * read only the tune block (AWB weight, CT trend offset, AE weight; the AE
 * weight selectors start at 0 as in tisp_ae_init) run on the bin section,
 * then this session's recorded sets go on top.  Run state and statistics
 * getters stay zero (no frame yet).
 */
static const u8 *tb_bin_sec(u32 idx, u32 need)
{
	const u8 *bin;
	u32 bytes, off, len = 0;

	if (t32_core_iq_bin(&bin, &bytes))
		return NULL;
	off = t32_iq_section(bin, bytes, idx, &len);	/* T33_SEC_AE / _AWB are the same indices */
	return off && len >= need ? bin + off : NULL;
}

/*
 * tisp_g_antiflick (T32 0xac230) without the live AE and without a set of this session: the words of the bin's
 * AE section, where the vendor's tune pointer points after tisp_ae_init (openimp #2388).  -1: no bin.
 */
int t32_tunblk_bin_antiflick(void *buf)
{
	struct t32_aea_ctx c = { .tune = (u8 *)tb_bin_sec(T32_IQ_SEC_AE, T32_AEA_T_AFMODE + 2) };

	if (!c.tune)
		return -1;
	c.base = c.tune - (T32_AEA_BASE_AF - T32_AEA_T_AFVAL);
	t32_aea_get_antiflick(&c, buf);
	return 0;
}

/* the last recorded set of op on ch (tb_log_lock held) */
static const struct tb_rec *tb_rec_last(u32 op, u32 ch)
{
	u32 i;

	for (i = tb_log_n; i--; )
		if (tb_log[i].op == op && tb_log[i].ch == ch)
			return &tb_log[i];
	return NULL;
}

static int tb_pre_awb_weight(u32 ch, u8 *out)
{
	struct t32_awb_ctx c = { .tune = (u8 *)tb_bin_sec(T32_IQ_SEC_AWB, T32_AWB_T_WEIGHT + 1024) };
	const struct tb_rec *r;

	if (c.tune)
		t32_awb_get_weight(&c, out);
	else
		memset(out, 0, 1024);
	mutex_lock(&tb_log_lock);
	r = tb_rec_last(TBR_AWB_WEIGHT, ch);
	if (r)
		memcpy(out, r->d, 1024);	/* tisp_awb_set_weight / _get_weight: same 1024 bytes */
	mutex_unlock(&tb_log_lock);
	return 0;
}

static int tb_pre_awb_ct_trend(u32 ch, u8 *out)
{
	struct t32_awb_ctx c = { .tune = (u8 *)tb_bin_sec(T32_IQ_SEC_AWB, T32_AWB_T_CTTR_A + 8) };
	const struct tb_rec *r;

	if (c.tune)
		t32_awb_api_get_ct_trend_offset(&c, out);
	else
		memset(out, 0, 28);
	mutex_lock(&tb_log_lock);
	r = tb_rec_last(TBR_AWB_CTTREND, ch);
	if (r)
		memcpy(out, r->d, 28);		/* u16 0 / 2, six words 4 .. 24: read back as set */
	mutex_unlock(&tb_log_lock);
	return 0;
}

static int tb_pre_ae_weight(u32 ch, u8 *out)
{
	u8 wsel[2] = { 0, 0 };
	struct t32_aea_ctx c = { .tune = (u8 *)tb_bin_sec(T32_IQ_SEC_AE, T32_AEA_T_W1 + T32_AEA_W_N), .wsel = wsel };
	u32 i;

	if (c.tune)
		t32_aea_get_weight(&c, out);
	else
		memset(out, 0, 458);
	mutex_lock(&tb_log_lock);
	for (i = 0; i < tb_log_n; i++) {	/* api_ae_set_weight in order */
		const u8 *d = tb_log[i].d;

		if (tb_log[i].op != TBR_AE_WEIGHT || tb_log[i].ch != ch)
			continue;
		t32_wr32(out, 0, (u8)t32_ld32(d, 0));
		t32_wr32(out, 4, (u8)t32_ld32(d, 4));
		if (t32_ld32(d, 0) == 1)
			memcpy(out + 8, d + 8, T32_AEA_W_N);
		if (t32_ld32(d, 4) == 1)
			memcpy(out + 233, d + 233, T32_AEA_W_N);
	}
	mutex_unlock(&tb_log_lock);
	return 0;
}

/* AWB */
static int tb_awb_get_attr(u32 ch, void *buf)
{
	TB_AWB(c, return tb_zero(buf, 76))
	t32_awb_get_attr(&c, buf);
	t32_awbc_api_put();
	return 0;
}

static int tb_awb_get_weight(u32 ch, void *buf)
{
	TB_AWB(c, return tb_pre_awb_weight(ch, buf))
	t32_awb_get_weight(&c, buf);
	t32_awbc_api_put();
	return 0;
}

static int tb_awb_set_weight(u32 ch, const void *buf)
{
	TB_AWB_R(c, return 0, tb_rec(TBR_AWB_WEIGHT, ch, 0, buf, 1024))
	t32_awb_set_weight(&c, buf);
	t32_awbc_api_put();
	return 0;
}

static int tb_awb_get_zone(u32 ch, void *buf)
{
	TB_AWB(c, return tb_zero(buf, 3 * 4096))
	t32_awb_get_zone(&c, buf);
	t32_awbc_api_put();
	return 0;
}

static int tb_awb_get_global_statis(u32 ch, void *buf)
{
	TB_AWB(c, return tb_zero(buf, 16))
	t32_awb_get_global_statis(&c, buf);
	t32_awbc_api_put();
	return 0;
}

static int tb_awb_get_ct_trend_offset(u32 ch, void *buf)
{
	TB_AWB(c, return tb_pre_awb_ct_trend(ch, buf))
	t32_awb_api_get_ct_trend_offset(&c, buf);
	t32_awbc_api_put();
	return 0;
}

static int tb_awb_set_ct_trend_offset(u32 ch, const void *buf)
{
	TB_AWB_R(c, return 0, tb_rec(TBR_AWB_CTTREND, ch, 0, buf, 28))
	t32_awb_api_set_ct_trend_offset(&c, buf);
	t32_awbc_api_put();
	return 0;
}

static int tb_awb_set_mode(u32 ch, const u32 *mode3)
{
	TB_AWB_R(c, return 0, tb_rec(TBR_AWB_MODE, ch, 0, mode3, 12))
	t32_awb_set_mode(&c, mode3);
	t32_awbc_api_put();
	return 0;
}

static void tb_awb_gain(void *p, u32 ch, const u32 *in, u32 pad2, u32 pad3) { t32_awbc_api_set_gain(); }

static int tb_awb_set_start(u32 ch, const void *start)
{
	TB_AWB_R(c, return 0, tb_rec(TBR_AWB_START, ch, 0, start, 8))
	t32_awb_set_start(&c, ch, start, tb_awb_gain, NULL);
	t32_awbc_api_put();
	return 0;
}

static int tb_awb_set_frz(u32 ch, u32 frz)
{
	TB_AWB_R(c, return 0, tb_rec(TBR_AWB_FRZ, ch, frz, &frz, 4))
	t32_awb_set_frz(&c, frz);
	t32_awbc_api_put();
	return 0;
}

static int tb_awb_set_ct(u32 ch, const void *ct)
{
	TB_AWB(c, return 0)
	t32_awb_set_ct(&c, t32_ld32(ct, 0));
	t32_awbc_api_put();
	return 0;
}

static int tb_awb_set_statis_location(u32 ch, const u8 *loc)
{
	u32 w[3];

	TB_AWB_R(c, return 0, tb_rec(TBR_AWB_STATLOC, ch, 0, loc, 12))
	memcpy(w, loc, sizeof(w));
	t32_awb_set_statis_localtion(&c, w);
	t32_awbc_api_put();
	return 0;
}

/*
 * Face AWB (s_ctrl 0x14, IMP_ISP_Tuning_SetFaceAwb, openimp #1359).  The
 * vendor wrappers tisp_awb_face_set / _get (T32 0xacee0 / 0xaceb8, T33
 * 0xf9af8 / 0xf9ad0) call tisp_awb_api_set_face / _get_face and return 0,
 * no ready check.  T32 tisp_awb_api_set_face (0x3be54): tisp_awb_face_pos
 * (0x3b224: AWB window 0x160e0 / 0x160e4, system_reg_set_awb_trig(1) =
 * 0x16010, the spec sampling flags) and the five words at sec + 0x1d470.
 * T33 (0x3bc44): the same window through list 29 slots 37 / 38 and
 * tispAwbRefresh, the words in the .bss table awb_face_info, which the get
 * reads without the AWB context.  Recorded and replayed after the AWB attach.
 */
#ifdef TX_ISP_T33
void t33_awb_list_slot(int slot, u32 v);		/* tx_isp_t32_hw.c: AWB list 29 slot */
void t33_awb_list_refresh(void);			/* tx_isp_t32_hw.c: run list 29 at the next AWB irq */

static u8 tb_awb_face_tab[3 * 20];	/* awb_face_info */
static u8 tb_awb_face_cnt, tb_awb_face_refresh;	/* main_face_en_cnt, tispAwbRefresh */

static void tb_awb_face_reg(u32 ch, u32 mod, u32 slot, u32 val) { t33_awb_list_slot(slot, val); }
static void tb_awb_face_trig(u32 a, u32 b) { t33_awb_list_slot(1, 1); }	/* system_reg_set_awb_trig(1): list 29 slot 1 */

static int tb_awb_set_face(u32 ch, const u8 *in)
{
	static const struct t33_awbm_ops o = { .reg_write = tb_awb_face_reg, .awb_trig = tb_awb_face_trig };
	struct t32_awb_ctx c;
	u32 info[2];

	ch %= 3;
	tb_rec(TBR_AWB_FACE, ch, 0, in, 20);
	if (!t32_awbc_api_get(&c)) {
		/* the table part of tisp_awb_api_set_face; the window follows with the replay */
		memcpy(tb_awb_face_tab + 20 * ch, in + 4, 16);
		memcpy(tb_awb_face_tab + 20 * ch + 16, in, 4);
		return 0;
	}
	info[0] = 0;
	info[1] = (u32)(unsigned long)c.sec;	/* awbInfo[ch] word 1: the run state */
	t33_awbm_set_face(&o, ch, (const u8 *)info, tb_awb_face_tab, &tb_awb_face_cnt, &tb_awb_face_refresh, in);
	if (tb_awb_face_refresh)
		t33_awb_list_refresh();
	tb_awb_face_refresh = 0;
	t32_awbc_api_put();
	return 0;
}

static int tb_awb_get_face(u32 ch, u8 *out)
{
	t33_awbm_get_face(tb_awb_face_tab, ch % 3, out);
	return 0;
}
#else
static void tb_awb_face_wr(void *p, u32 reg, u32 val) { t32_hw_wr(reg, val); }
static void tb_awb_face_trig(void *p, u32 kind, u32 arg) { t32_hw_wr(T32_AWB_TRIG, 1); }	/* mode 1, cfgMode 0 */

static void tb_awb_face_pos(void *priv, u32 ch, u32 flag, u32 face_x0, u32 face_x1, u32 face_y0, u32 face_y1)
{
	t32_awb_face_pos(priv, flag, face_x0, face_x1, face_y0, face_y1, tb_awb_face_wr, tb_awb_face_trig, NULL);
}

/* -1 without the AWB context: the caller keeps its copy, the replay applies the set */
static int tb_awb_set_face(u32 ch, const u8 *in)
{
	TB_AWB_R(c, return -1, tb_rec(TBR_AWB_FACE, ch, 0, in, 20))
	t32_awb_api_set_face(&c, ch, in, tb_awb_face_pos, &c);
	t32_awbc_api_put();
	return 0;
}

/* -1 without the AWB context: the caller answers its copy of the last set */
static int tb_awb_get_face(u32 ch, u8 *out)
{
	TB_AWB(c, return -1)
	t32_awb_api_get_face(&c, out);
	t32_awbc_api_put();
	return 0;
}
#endif

int t32_tunblk_awb_face_set(u32 ch, const void *buf) { return tb_awb_set_face(ch, buf); }
int t32_tunblk_awb_face_get(u32 ch, void *buf) { return tb_awb_get_face(ch, buf); }

/* AE */
static int tb_ae_get_weight(u32 ch, void *buf)
{
	TB_AE(c, return tb_pre_ae_weight(ch, buf))
	t32_aea_get_weight(&c, buf);
	t32_aec_api_put();
	return 0;
}

static int tb_ae_set_weight(u32 ch, const void *buf)
{
	TB_AE_R(c, return 0, tb_rec(TBR_AE_WEIGHT, ch, 0, buf, 458))
	t32_aea_set_weight(&c, buf);
	t32_aec_api_put();
	return 0;
}

/* api_ae_get_exprinfo_attr: the number of 10 ms waits (50 = the AE update flag stayed set) */
static int tb_ae_get_exprinfo(u32 ch, void *buf)
{
	u32 n;

	TB_AE(c, return tb_zero((u8 *)buf + 4, 216))
	n = t32_aea_get_exprinfo_attr(&c, buf, tb_msleep, tb_log2, NULL);
#ifdef TX_ISP_T33
	/* the T33 2.0.2.1 getter (0x30d4c) fills words 0 .. 25 and 51 .. 54 only:
	 * the short-frame words 26 .. 50 (no WDR on the T33) are zero here instead
	 * of the vendor's stale kernel buffer (#527) */
	if (n < 50)
		memset((u8 *)buf + 104, 0, 100);
#endif
	t32_aec_api_put();
	return n;
}

static int tb_ae_set_exprinfo(u32 ch, const void *buf)
{
	TB_AE_R(c, return 0, tb_rec(TBR_AE_EXPR, ch, 0, buf, 220))
	t32_aea_set_exprinfo_attr(&c, buf, tb_exp2, NULL);
	t32_aec_api_put();
	return 0;
}

/* without the AE context the scene block is kept as set (AE start EV words 6 / 7 read back) */
static u8 tb_scene[3][40];

static int tb_ae_get_scene(u32 ch, void *buf)
{
	TB_AE(c, memcpy(buf, tb_scene[ch % 3], 40); return 0)
	t32_aea_get_scene_par(&c, buf, &tb_ae_ops);
	t32_aec_api_put();
	return 0;
}

static int tb_ae_set_scene(u32 ch, const void *buf)
{
	TB_AE_R(c, memcpy(tb_scene[ch % 3], buf, 40); return 0, tb_rec(TBR_AE_SCENE, ch, 0, buf, 40))
	t32_aea_set_scene_par(&c, buf);
	t32_aec_api_put();
	return 0;
}

static int tb_ae_get_exp_list(u32 ch, void *flag, void *list)
{
	TB_AE(c, tb_zero(flag, 4); return tb_zero(list, 320))
	t32_aea_get_exp_list(&c, flag, list);
	t32_aec_api_put();
	return 0;
}

static int tb_ae_set_exp_list(u32 ch, u32 n, const void *list)
{
	TB_AE_R(c, return 0, tb_rec(TBR_AE_EXPLIST, ch, n, list, 320))
	t32_aea_set_exp_list(&c, t32_aec_api_dcw(), n, list, tb_warn, NULL);
	t32_aec_api_put();
	return 0;
}

static int tb_ae_get_ev_list(u32 ch, void *buf)
{
	TB_AE(c, return tb_zero(buf, 128))
	t32_aea_get_ev_list(&c, buf);
	t32_aec_api_put();
	return 0;
}

static int tb_ae_set_ev_list(u32 ch, u32 n, const void *list)
{
	TB_AE_R(c, return 0, tb_rec(TBR_AE_EVLIST, ch, n, list, 120))
	t32_aea_set_ev_list(&c, n, list);
	t32_aec_api_put();
	return 0;
}

static int tb_ae_get_at_list(u32 ch, void *buf)
{
	TB_AE(c, return tb_zero(buf, 128))
	t32_aea_get_at_list(&c, buf);
	t32_aec_api_put();
	return 0;
}

static int tb_ae_set_at_list(u32 ch, u32 n, const void *list)
{
	TB_AE_R(c, return 0, tb_rec(TBR_AE_ATLIST, ch, n, list, 120))
	t32_aea_set_at_list(&c, n, list);
	t32_aec_api_put();
	return 0;
}

static int tb_ae_get_bv(u32 ch, void *buf)
{
	u32 bv;

	TB_AE(c, return 0)
	bv = t32_aec_api_bv();
	t32_aec_api_put();
	return bv;
}

static int tb_ae_get_stable(u32 ch, void *buf)
{
	TB_AE(c, return tb_zero(buf, 12))
	t32_aea_get_stable(&c, buf);
	t32_aec_api_put();
	return 0;
}

static int tb_ae_get_ae_statis(u32 ch, void *buf)
{
	TB_AE(c, return tb_zero(buf, 1934))
	t32_aea_get_ae_statis(&c, buf);
	t32_aec_api_put();
	return 0;
}

static int tb_ae_get_flicker_flag(u32 ch, void *buf)
{
	TB_AE(c, return tb_zero(buf, 4))
	t32_wr32(buf, 0, t32_aea_get_flicker_flag(&c));
	t32_aec_api_put();
	return 0;
}

static int tb_ae_get_roi_luma(u32 ch, void *o1, void *o2)
{
	TB_AE(c, tb_zero(o1, 4); return tb_zero(o2, 4))
	t32_aea_get_gobal_roi_luma(&c, o1, o2);
	t32_aec_api_put();
	return 0;
}

static int tb_ae_get_face_tune(u32 ch, void *o1, void *o2, void *o3)
{
	TB_AE(c, tb_zero(o1, 4); tb_zero(o2, 4); return tb_zero(o3, 4))
	t32_aea_get_face_ae_tune_params(&c, o1, o2, o3);
	t32_aec_api_put();
	return 0;
}

/*
 * openimp #350 (beyond vendor, user-approved 2026-11-11): the third word
 * (R + 1540) is the length of the AE smoothing window at R + 1300 (20 words
 * before R + 1380; default 15). The vendor bounds it nowhere; a value above
 * 221 makes the next AE frame (tx_isp_t32_aefu.h, nR) write past the 2184 B
 * state block (kernel oops). t32_aea_set_face_ae_tune_params refuses > 20
 * with -EINVAL; 0..20 behave like the vendor (0 -> 1, return 0).
 */
static int tb_ae_set_face_tune(u32 ch, const void *p0, const void *p1, const void *p2)
{
	int rc;

	TB_AE_R(c, return 0, tb_rec_face(ch, p0, p1, p2))
	rc = t32_aea_set_face_ae_tune_params(&c, p0, p1, (u32 *)p2, tb_warn, NULL);	/* the vendor writes 1 back */
	t32_aec_api_put();
	return rc;
}

static int tb_ae_set_hist_bin(u32 ch, const u8 *bins)
{
	TB_AE_R(c, return 0, tb_rec(TBR_AE_HISTBIN, ch, 0, bins, 4))
	t32_aea_set_hist_bin(&c, bins);
	t32_aec_api_put();
	return 0;
}

/*
 * After the AE (ae = true) or the AWB context of a stream-on is attached:
 * the sets of this tuning session in their order (openimp #1358).
 */
void t32_tunblk_replay(bool ae)
{
	u32 i, k = 0;

	mutex_lock(&tb_log_lock);
	WRITE_ONCE(tb_replayer, current);
	for (i = 0; i < tb_log_n; i++) {
		const struct tb_rec *r = &tb_log[i];
		const u32 *w = (const u32 *)r->d;

		if ((r->op >= TBR_AE_FIRST) != ae)
			continue;
		k++;
		switch (r->op) {
		case TBR_AWB_WEIGHT: tb_awb_set_weight(r->ch, r->d); break;
		case TBR_AWB_CTTREND: tb_awb_set_ct_trend_offset(r->ch, r->d); break;
		case TBR_AWB_MODE: tb_awb_set_mode(r->ch, w); break;
		case TBR_AWB_START: tb_awb_set_start(r->ch, r->d); break;
		case TBR_AWB_FRZ: tb_awb_set_frz(r->ch, r->n); break;
		case TBR_AWB_STATLOC: tb_awb_set_statis_location(r->ch, r->d); break;
		case TBR_AWB_FACE: tb_awb_set_face(r->ch, r->d); break;
		case TBR_AE_WEIGHT: tb_ae_set_weight(r->ch, r->d); break;
		case TBR_AE_EXPR: tb_ae_set_exprinfo(r->ch, r->d); break;
		case TBR_AE_SCENE: tb_ae_set_scene(r->ch, r->d); break;
		case TBR_AE_EXPLIST: tb_ae_set_exp_list(r->ch, r->n, r->d); break;
		case TBR_AE_EVLIST: tb_ae_set_ev_list(r->ch, r->n, r->d); break;
		case TBR_AE_ATLIST: tb_ae_set_at_list(r->ch, r->n, r->d); break;
		case TBR_AE_FACETUNE: {
			u32 p2 = w[2];

			tb_ae_set_face_tune(r->ch, &w[0], &w[1], &p2);
			break;
		}
		case TBR_AE_HISTBIN: tb_ae_set_hist_bin(r->ch, r->d); break;
		}
	}
	WRITE_ONCE(tb_replayer, NULL);
	mutex_unlock(&tb_log_lock);
	if (k)
		isp_printf(1, "tx-isp-t32: %u %s tuning set(s) of this session replayed (#1358)\n", k, ae ? "AE" : "AWB");
}

/* tisp_af_api_get_attr on the live AF block; before it: the attribute as the statistics config holds it */
static int tb_af_get_attr(u32 ch, void *buf)
{
	const u8 *a = tb_tattr() + ch * 72 + T32_STAT_ATTR;
	u8 *af = buf;

	if (t32_afgsm_af_get_attr(ch, af))
		return 0;
	memset(af, 0, 24);
	af[8] = a[44];
	af[9] = a[60];
	memcpy(af + 10, a + 62, 8);
	af[18] = a[48];
	af[19] = a[52];
	af[20] = a[56];
	af[21] = a[57];
	memcpy(af + 22, a + 70, 2);
	return 0;
}

static int tb_af_set_attr(u32 ch, const u8 *af) { t32_afgsm_af_set_attr(ch, af); return 0; }
static int tb_gsm_api_set(u32 ch, const u8 *scratch) { t32_afgsm_gsm_api_set(ch, scratch); return 0; }
static void *tb_vmalloc(u32 n) { return vzalloc(n); }
static void tb_vfree(void *p) { vfree(p); }

static const struct t32_get_ops tb_get = {
	.awb_get_attr = tb_awb_get_attr,
	.awb_get_weight = tb_awb_get_weight,
	.awb_get_zone = tb_awb_get_zone,
	.awb_get_global_statis = tb_awb_get_global_statis,
	.awb_api_get_ct_trend_offset = tb_awb_get_ct_trend_offset,
	.api_ae_get_weight = tb_ae_get_weight,
	.api_ae_get_exprinfo_attr = tb_ae_get_exprinfo,
	.ae_api_get_scene_par = tb_ae_get_scene,
	.ae_get_ev_list = tb_ae_get_ev_list,
	.ae_get_at_list = tb_ae_get_at_list,
	.ae_get_bv = tb_ae_get_bv,
	.ae_api_get_stable = tb_ae_get_stable,
	.ae_get_ae_statis = tb_ae_get_ae_statis,
	.ae_api_get_flicker_flag = tb_ae_get_flicker_flag,
	.af_api_get_attr = tb_af_get_attr,
	.ae_api_get_exp_list = tb_ae_get_exp_list,
	.ae_api_get_gobal_roi_luma = tb_ae_get_roi_luma,
	.ae_api_get_face_ae_tune_params = tb_ae_get_face_tune,
};

static const struct t32_api_set_ops tb_set = {
	.awb_set_weight = tb_awb_set_weight,
	.awb_api_set_ct_trend_offset = tb_awb_set_ct_trend_offset,
	.ae_set_weight = tb_ae_set_weight,
	.ae_set_exprinfo_attr = tb_ae_set_exprinfo,
	.ae_api_set_scene_par = tb_ae_set_scene,
	.ae_api_set_exp_list = tb_ae_set_exp_list,
	.ae_set_ev_list = tb_ae_set_ev_list,
	.ae_set_at_list = tb_ae_set_at_list,
	.ae_api_set_face_ae_tune_params = tb_ae_set_face_tune,
};

static const struct t32_api_attr_ops tb_attr = {
	.awb_set_mode = tb_awb_set_mode,
	.awb_set_start = tb_awb_set_start,
	.awb_set_frz = tb_awb_set_frz,
	.awb_set_ct = tb_awb_set_ct,
};

static const struct t32_api_stat_ops tb_stat = {
	.vmalloc = tb_vmalloc, .vfree = tb_vfree, .ae_set_hist_bin = tb_ae_set_hist_bin,
	.gsm_api_set = tb_gsm_api_set, .awb_set_statis_location = tb_awb_set_statis_location,
	.af_api_set_attr = tb_af_set_attr,
};

/* ---- the tisp_[sg]_* entry points (vendor names) ---- */

static int tb_g_awb_attr(u32 ch, u8 *buf) { return t32_g_awb_attr(&tb_get, ch, buf, tb_tattr()); }
static int tb_s_awb_attr(u32 ch, u8 *buf) { return t32_s_awb_attr(&tb_attr, tb_tattr(), ch, buf); }
static int tb_g_awb_weight_attr(u32 ch, u8 *buf) { return t32_g_awb_weight_attr(&tb_get, ch, buf); }
static int tb_s_awb_weight_attr(u32 ch, u8 *buf) { return t32_s_awb_weight_attr(&tb_set, ch, buf); }
static int tb_g_ae_weight_attr(u32 ch, u8 *buf) { return t32_g_ae_weight_attr(&tb_get, ch, buf); }
static int tb_s_ae_weight_attr(u32 ch, u8 *buf) { return t32_s_ae_weight_attr(&tb_set, ch, buf); }
static int tb_g_ae_exprinfo_attr(u32 ch, u8 *buf) { return t32_g_ae_exprinfo_attr(&tb_get, ch, buf, tb_tattr()); }
static int tb_s_ae_exprinfo_attr(u32 ch, u8 *buf) { return t32_s_ae_exprinfo_attr(&tb_set, tb_tattr(), ch, buf); }
static int tb_g_ae_scence_attr(u32 ch, u8 *buf) { return t32_g_ae_scence_attr(&tb_get, ch, buf); }
static int tb_s_ae_scence_attr(u32 ch, u8 *buf) { return t32_s_ae_scence_attr(&tb_set, ch, buf); }
static int tb_g_ae_explist(u32 ch, u8 *buf) { return t32_g_ae_explist(&tb_get, ch, buf); }
static int tb_s_ae_explist(u32 ch, u8 *buf) { return t32_s_ae_explist(&tb_set, ch, buf); }
static int tb_g_at_list(u32 ch, u8 *buf) { return t32_g_at_list(&tb_get, ch, buf); }
static int tb_s_at_list(u32 ch, u8 *buf) { return t32_s_at_list(&tb_set, ch, buf); }
static int tb_g_ev_list(u32 ch, u8 *buf) { return t32_g_ev_list(&tb_get, ch, buf); }
static int tb_s_ev_list(u32 ch, u8 *buf) { return t32_s_ev_list(&tb_set, ch, buf); }
static int tb_g_bv(u32 ch, u8 *buf) { return t32_g_bv(&tb_get, ch, (u32 *)buf); }
static int tb_get_ae_stable(u32 ch, u8 *buf) { return t32_get_ae_stable(&tb_get, ch, buf); }

/* ---- the .isra wrappers (t32_isra_*): user copies, prints, calls ---- */

struct tb_call {
	const char *fn;
	int (*f[4])(u32 ch, u8 *buf);
};

static int tb_in(void *p, u8 *dst, u32 user, u32 n) { return (int)t32_tx_os_copy_from_user(dst, user, n); }
static int tb_out(void *p, u32 user, const u8 *src, u32 n) { return (int)t32_tx_os_copy_to_user(user, src, n); }

static void tb_print(void *p, u32 level)
{
	const struct tb_call *c = p;

	isp_printf(level, level == 2 ? "[ %s ] copy error!!!\n" : "[ %s ] control failed!!!\n", c->fn);
}

static int tb_call1(void *p, u32 ch, u8 *buf) { return ((struct tb_call *)p)->f[0](ch, buf); }
static int tb_call2(void *p, u32 ch, u8 *buf) { return ((struct tb_call *)p)->f[1](ch, buf); }
static int tb_calln(void *p, u32 id, u32 ch, u8 *buf) { return ((struct tb_call *)p)->f[id - 1](ch, buf); }

#define TB_OPS(name, call)	struct t32_isra_ops name = { tb_in, tb_out, tb_print, tb_call1, (void *)&(call), \
							     tb_call2, tb_calln }

/* the vendor's working blocks are its zeroed stack frames: static here (callers hold the tuning lock) */
static u8 tb_loc[TB_ISRA_LOC], tb_io[TB_ISRA_LOC], tb_l2[128], tb_l3[128], tb_l4[16];

static void tb_clear(void)
{
	memset(tb_loc, 0, sizeof(tb_loc));
	memset(tb_io, 0, sizeof(tb_io));
	memset(tb_l2, 0, sizeof(tb_l2));
	memset(tb_l3, 0, sizeof(tb_l3));
	memset(tb_l4, 0, sizeof(tb_l4));
}

static u32 tb_user(u32 arg) { return t32_tx_ld(arg, 0); }

int t32_tx_os_awb_attr_g_attr(u32 ch, u32 arg)
{
	static const struct tb_call c = { "tx_isp_awb_attr_g_attr", { tb_g_awb_attr } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_awb_attr_g(&o, ch, tb_user(arg), tb_loc, tb_io);
}

int t32_tx_os_awb_attr_s_attr(u32 ch, u32 user)
{
	static const struct tb_call c = { "tx_isp_awb_attr_s_attr", { tb_g_awb_attr, tb_s_awb_attr } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_awb_attr_s(&o, ch, user, tb_io, tb_loc);
}

#ifdef TX_ISP_T33
/*
 * T33: the oracle-proven vendor glue of tx_isp_awb_only_read_attr /
 * tx_isp_awb_weight_g_attr / tx_isp_awb_weight_s_attr (tx_isp_t33_attrAWB.h,
 * block attrAWB) on the tisp_[gs]_awb_* entry points above (openimp #99
 * wiring group 10b).
 */
static const char *tb_awa_fn;
static int tb_awa_g_awb(u32 ch, u8 *buf) { return tb_g_awb_attr(ch, buf); }
static int tb_awa_g_weight(u32 ch, u8 *buf) { return tb_g_awb_weight_attr(ch, buf); }
static int tb_awa_s_weight(u32 ch, const u8 *buf) { return tb_s_awb_weight_attr(ch, (u8 *)buf); }
static int tb_awa_g_ccm(u32 ch, u8 *buf) { (void)ch; (void)buf; return 0; }	/* not used here */
static int tb_awa_out(u32 user, const u8 *src, u32 n) { return (int)t32_tx_os_copy_to_user(user, src, n); }
static int tb_awa_in(u8 *dst, u32 user, u32 n) { return (int)t32_tx_os_copy_from_user(dst, user, n); }
static void tb_awa_print(u32 level)
{
	isp_printf(level, level == 2 ? "[ %s ] copy error!!!\n" : "[ %s ] control failed!!!\n", tb_awa_fn);
}
static const struct t33_awbattr_ops tb_awa_ops = {
	tb_awa_g_awb, tb_awa_g_weight, tb_awa_s_weight, tb_awa_g_ccm, tb_awa_out, tb_awa_in, tb_awa_print,
};

int t32_tx_os_awb_only_read_attr(u32 ch, u32 arg)
{
	tb_clear();
	tb_awa_fn = "tx_isp_awb_only_read_attr";
	return t33_awb_only_read_attr(&tb_awa_ops, ch, tb_user(arg));
}

int t32_tx_os_awb_weight_g_attr(u32 ch, u32 arg)
{
	tb_awa_fn = "tx_isp_awb_weight_g_attr";
	return t33_awb_weight_g_attr(&tb_awa_ops, ch, tb_user(arg));
}

int t32_tx_os_awb_weight_s_attr(u32 ch, u32 user)
{
	tb_awa_fn = "tx_isp_awb_weight_s_attr";
	return t33_awb_weight_s_attr(&tb_awa_ops, ch, user);
}
#else
int t32_tx_os_awb_only_read_attr(u32 ch, u32 arg)
{
	static const struct tb_call c = { "tx_isp_awb_only_read_attr", { tb_g_awb_attr } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_awb_only_read(&o, ch, tb_user(arg), tb_loc);
}

int t32_tx_os_awb_weight_g_attr(u32 ch, u32 arg)
{
	static u8 w[T32_ISRA_AWB_WEIGHT];
	static const struct tb_call c = { "tx_isp_awb_weight_g_attr", { tb_g_awb_weight_attr } };
	TB_OPS(o, c);

	memset(w, 0, sizeof(w));
	return t32_isra_awb_weight_g(&o, ch, tb_user(arg), w);
}

int t32_tx_os_awb_weight_s_attr(u32 ch, u32 user)
{
	static u8 w[T32_ISRA_AWB_WEIGHT];
	static const struct tb_call c = { "tx_isp_awb_weight_s_attr", { tb_s_awb_weight_attr } };
	TB_OPS(o, c);

	memset(w, 0, sizeof(w));
	return t32_isra_awb_weight_s(&o, ch, user, w);
}

#endif

int t32_tx_os_ae_weight_g_attr(u32 ch, u32 arg)
{
	static const struct tb_call c = { "tx_isp_ae_weight_g_attr", { tb_g_ae_weight_attr } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_ae_weight_g(&o, ch, tb_user(arg), tb_loc, tb_io);
}

int t32_tx_os_ae_weight_s_attr(u32 ch, u32 user)
{
	static const struct tb_call c = { "tx_isp_ae_weight_s_attr", { tb_s_ae_weight_attr } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_ae_weight_s(&o, ch, user, tb_io, tb_loc);
}

int t32_tx_os_ae_expoinfo_g_attr(u32 ch, u32 arg)
{
	static const struct tb_call c = { "tx_isp_ae_expoinfo_g_attr", { tb_g_ae_exprinfo_attr } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_ae_expoinfo_g(&o, ch, tb_user(arg), tb_loc, tb_io);
}

int t32_tx_os_ae_expoinfo_s_attr(u32 ch, u32 user)
{
	static const struct tb_call c = { "tx_isp_ae_expoinfo_s_attr", { tb_s_ae_exprinfo_attr } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_ae_expoinfo_s(&o, ch, user, tb_io, tb_loc);
}

int t32_tx_os_ae_scence_g_attr(u32 ch, u32 arg)
{
	static const struct tb_call c = { "tx_isp_ae_scence_g_attr", { tb_g_ae_scence_attr } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_ae_scence_g(&o, ch, tb_user(arg), tb_loc);
}

int t32_tx_os_ae_explist_g_attr(u32 ch, u32 arg)
{
	static const struct tb_call c = { "tx_isp_ae_explist_g_attr", { tb_g_ae_explist } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_ae_explist_g(&o, ch, tb_user(arg), tb_loc);
}

int t32_tx_os_ae_explist_s_attr(u32 ch, u32 user)
{
	static const struct tb_call c = { "tx_isp_ae_explist_s_attr", { tb_s_ae_explist } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_ae_explist_s(&o, ch, user, tb_loc);
}

int t32_tx_os_ae_target_g_attr(u32 ch, u32 arg)
{
	static const struct tb_call c = { "tx_isp_ae_target_g_attr", { tb_g_ae_scence_attr, tb_g_at_list, tb_g_ev_list } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_ae_target_g(&o, ch, tb_user(arg), tb_loc, tb_l2, tb_l3, tb_io);
}

int t32_tx_os_ae_target_s_attr(u32 ch, u32 user)
{
	static const struct tb_call c = { "tx_isp_ae_target_s_attr",
					  { tb_g_ae_scence_attr, tb_s_ae_scence_attr, tb_s_at_list, tb_s_ev_list } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_ae_target_s(&o, ch, user, tb_io, tb_loc, tb_l2, tb_l3);
}

int t32_tx_os_ae_hlc_or_blc_g_attr(u32 ch, u32 arg)
{
	static const struct tb_call c = { "tx_isp_ae_hlc_or_blc_g_attr", { tb_g_ae_scence_attr } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_ae_hlc_or_blc_g(&o, ch, tb_user(arg), tb_loc, tb_io);
}

int t32_tx_os_ae_only_read_g_attr(u32 ch, u32 arg)
{
	static const struct tb_call c = { "tx_isp_ae_only_read_g_attr",
					  { tb_g_ae_exprinfo_attr, tb_g_ae_scence_attr, tb_g_bv, tb_get_ae_stable } };
	TB_OPS(o, c);

	tb_clear();
	return t32_isra_ae_only_read_g(&o, ch, tb_user(arg), tb_loc, tb_l2, tb_l3, tb_l4, tb_io);
}

/* ---- the tisp_[sg]_* hooks the dispatchers call directly ---- */

int t32_tx_os_tisp_g_ae_scence_attr(u32 ch, void *buf) { return tb_g_ae_scence_attr(ch, buf); }
int t32_tx_os_tisp_s_ae_scence_attr(u32 ch, void *buf) { return tb_s_ae_scence_attr(ch, buf); }
int t32_tx_os_tisp_g_awb_statis_attr(u32 ch, void *buf) { return t32_g_awb_statis_attr(&tb_get, ch, buf); }
int t32_tx_os_tisp_g_awb_global_statis_attr(u32 ch, void *buf) { return t32_g_awb_global_statis_attr(&tb_get, ch, buf); }
int t32_tx_os_tisp_g_awb_ct_trend_offset(u32 ch, void *buf) { return t32_g_awb_ct_trend_offset(&tb_get, ch, buf); }
int t32_tx_os_tisp_s_awb_ct_trend_offset(u32 ch, void *buf) { return t32_s_awb_ct_trend_offset(&tb_set, ch, buf); }
int t32_tx_os_tisp_g_ae_statis_attr(u32 ch, void *buf) { return t32_g_ae_statis_attr(&tb_get, ch, buf); }
int t32_tx_os_tisp_g_ae_flicker_flag(u32 ch, void *buf) { return t32_g_ae_flicker_flag(&tb_get, ch, buf); }
int t32_tx_os_tisp_g_face_ae_luma(u32 ch, void *buf) { return t32_g_face_ae_luma(&tb_get, ch, buf); }
int t32_tx_os_tisp_g_face_ae_weiget(u32 ch, void *buf) { return t32_g_face_ae_weiget(&tb_get, ch, buf); }
int t32_tx_os_tisp_s_face_ae_weiget(u32 ch, void *buf) { return t32_s_face_ae_weiget(&tb_set, ch, buf); }
int t32_tx_os_tisp_g_statis_config(u32 ch, void *buf) { return t32_g_statis_config_attr(&tb_get, ch, buf, tb_tattr()); }
int t32_tx_os_tisp_s_statis_config(u32 ch, void *buf) { return t32_s_statis_config_attr(&tb_stat, tb_tattr(), ch, buf); }

#ifdef TX_ISP_T33
/*
 * openimp #659: the "Ae Info" / "AWB Info" parts of the vendor ISP INFO block of /proc/jz/isp/isp-m0
 * (vendor tx-isp-t33.ko isp_info_ae 0xfad80, isp_info_awb 0xfac2c, Ghidra project t33) on the same getters
 * the tuning API answers from, with the vendor's buffers, order, labels and units.  The T33 AE part has no
 * "AeShort*" / "TotalGainDbShort" lines (the T32 one has) and adds AeStaticErrCnt / AeHistErrCnt
 * (lib_tisp_api_get_ae_static_error_cunt: stAeInfo +0x4de0 / +0x4de4, here the zone / histogram tag error
 * counts of the AE statistics front); the AWB part adds AWBStaticErrCnt (awbInfo[ch] word 5).
 */
static void t33_info_list(struct seq_file *m, const char *name, const u32 *list, const u32 *words)
{
	u32 i;

	seq_printf(m, "%s", name);
	if (!list[0])
		seq_printf(m, "Disable");
	else
		for (i = 0; i < 30; i += 2)	/* vendor: stride 8 bytes over 120 bytes, the first word printed */
			seq_printf(m, " %d", words[i]);
	seq_printf(m, "\n");
}

void t33_info_ae_awb(struct seq_file *m, u32 ch)
{
	static const char *const fmt[26] = {
		"AeIntegrationTimeUnit", "AeMode", "AeIntegrationTimeMode", "AeAGainManualMode",
		"AeDGainManualMode", "AeIspDGainManualMode", "AeIntegrationTime", "AeAGain", "AeDGain",
		"AeIspDGain", "AeMinIntegrationTimeMode", "AeMinAGainMode", "AeMinDgainMode",
		"AeMinIspDGainMode", "AeMaxIntegrationTimeMode", "AeMaxAGainMode", "AeMaxDgainMode",
		"AeMaxIspDGainMode", "AeMinIntegrationTime", "AeMinAGain", "AeMinDgain", "AeMinIspDGain",
		"AeMaxIntegrationTime", "AeMaxAGain", "AeMaxDgain", "AeMaxIspDGain",
	};
	static u32 expr[55], ev[32], at[32], scene[10], stable[3], explist[81], awb[19], gst[4];
	static DEFINE_MUTEX(info_lock);	/* the buffers (vendor: stack, 0x380 bytes; too big for a kernel stack) */
	const u8 *sc = (const u8 *)scene;
	u32 bv = 0, zerr = 0, herr = 0, i;

	mutex_lock(&info_lock);
	memset(expr, 0, sizeof(expr));
	memset(ev, 0, sizeof(ev));
	memset(at, 0, sizeof(at));
	memset(scene, 0, sizeof(scene));
	memset(stable, 0, sizeof(stable));
	memset(explist, 0, sizeof(explist));
	memset(awb, 0, sizeof(awb));
	memset(gst, 0, sizeof(gst));

	seq_printf(m, "********* Ae Info *********\n");
	tb_g_ae_exprinfo_attr(ch, (u8 *)expr);
	for (i = 0; i < 26; i++)
		seq_printf(m, "%s : %d\n", fmt[i], expr[i]);
	seq_printf(m, "TotalGainDb : %d\n", expr[51]);
	seq_printf(m, "ExposureValue : %d\n", expr[53]);
	seq_printf(m, "EVLog2 : %d\n", expr[54]);
	tb_g_ae_scence_attr(ch, (u8 *)scene);
	tb_g_bv(ch, (u8 *)&bv);
	tb_g_at_list(ch, (u8 *)at);
	tb_g_ev_list(ch, (u8 *)ev);
	tb_g_ae_explist(ch, (u8 *)explist);
	t33_aec_stat_err(&zerr, &herr);
	tb_get_ae_stable(ch, (u8 *)stable);
	seq_printf(m, "AeStable : %d\n", stable[0]);
	seq_printf(m, "AeTarget : %d\n", stable[1]);
	seq_printf(m, "AeMean : %d\n", stable[2]);
	seq_printf(m, "AeLuma : %d\n", scene[8]);
	seq_printf(m, "AeStaticErrCnt : %d\n", zerr);
	seq_printf(m, "AeHistErrCnt : %d\n", herr);
	/* HLC: strength byte 4 with mode word 0 == 3; BLC: strength byte 12 with mode word 2 == 3 (vendor branches) */
	if (!sc[4] && !sc[12]) {
		seq_printf(m, "AeHLCEn : disable\n");
		seq_printf(m, "AeBLCEn : disable\n");
	} else if (scene[0] == 3 && !sc[12]) {
		seq_printf(m, "AeHLCEn : enable\n");
		seq_printf(m, "AeHLCStrength : %d\n", sc[4]);
		seq_printf(m, "AeBLCEn : disable\n");
	} else if (scene[2] == 3 && !sc[4]) {
		seq_printf(m, "AeHLCEn : disable\n");
		seq_printf(m, "AeBLCEn : enable\n");
		seq_printf(m, "AeBLCStrength : %d\n", sc[12]);
	}
	seq_printf(m, "AeTargetComp : %d, Strength : %d\n", scene[4], scene[5]);
	seq_printf(m, "AeStartEV\xe3\x80\x81" "EvValue : %d\n", scene[6]);
	seq_printf(m, "AeBV : %d\n", bv);
	t33_info_list(m, "AeEvList : ", ev, ev + 2);
	t33_info_list(m, "AeAtList : ", at, at + 2);
	if (!explist[0]) {
		seq_printf(m, "AeExpoList : Disable");	/* vendor: no newline, "AWB Info" follows on the same line */
	} else {
		static const char *const en[3] = { "us", "again", "dgain" };

		for (i = 0; i < 3; i++) {
			u32 k;

			seq_printf(m, "AeExpoList - %s :", en[i]);
			for (k = 0; k < 16; k++)	/* vendor: the first entry 16 times */
				seq_printf(m, " %d", explist[2 + i]);
			seq_printf(m, "\n");
		}
	}

	seq_printf(m, "********* AWB Info *********\n");
	t32_g_awb_global_statis_attr(&tb_get, ch, gst);
	tb_g_awb_attr(ch, (u8 *)awb);
	seq_printf(m, "AWBGlobal R/G : %d\n", gst[0]);
	seq_printf(m, "AWBGlobal B/G : %d\n", gst[1]);
	seq_printf(m, "AWBWeighted R/G : %d\n", gst[2]);
	seq_printf(m, "AWBWeighted B/G : %d\n", gst[3]);
	seq_printf(m, "AWBWeightedRgain : %d\n", awb[1]);
	seq_printf(m, "AWBWeightedBgain : %d\n", awb[2]);
	seq_printf(m, "AWBStartRgain : %d\n", awb[17]);
	seq_printf(m, "AWBStartBgain : %d\n", awb[18]);
	seq_printf(m, "AWBColorTemperature : %d\n", awb[4]);
	seq_printf(m, "AWBStaticErrCnt : %d\n", t33_awbc_stat_err());
	mutex_unlock(&info_lock);
}

#endif

/* tisp_get_tuning (tisp_tattr) for the Base Info BCSH bytes; NULL before the tuning block exists */
const u8 *t33_info_tuning(void)
{
	return tb_tattr();
}

#ifndef TX_ISP_T33
/*
 * openimp #1345: the Ae / AWB / GIB items of the vendor tx-isp-t32.ko ISP INFO block (isp_info_ae 0xb36e8,
 * isp_info_awb 0xb35c0, isp_info_gib 0xb3498, in the isp_debug_infos order 9, 10, (11 lsc: nothing), 12) through
 * the oracle-checked printers of tx_isp_t32_info.h, on the getters the tuning API answers from.  The getter
 * buffers are cleared first (the vendor prints its stack when a getter fails).
 */
#include "tx_isp_t32_info.h"

static int ti_printf(void *m, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	seq_vprintf(m, fmt, ap);
	va_end(ap);
	return 0;
}

static int ti_gib(u32 ch, void *b) { memset(b, 0, 24); return t32_pf_gib_get_blc(b); }
static int ti_awb_gst(u32 ch, void *b) { memset(b, 0, 20); return t32_g_awb_global_statis_attr(&tb_get, ch, b); }
static int ti_awb_attr(u32 ch, void *b) { memset(b, 0, 76); return tb_g_awb_attr(ch, b); }
static int ti_ae_expr(u32 ch, void *b) { memset(b, 0, 55 * 4); return tb_g_ae_exprinfo_attr(ch, b); }
static int ti_ae_scene(u32 ch, void *b) { memset(b, 0, 10 * 4); return tb_g_ae_scence_attr(ch, b); }
static int ti_ae_bv(u8 ch, void *b) { memset(b, 0, 4); return tb_g_bv(ch, b); }
static int ti_ae_at(u32 ch, void *b) { memset(b, 0, 32 * 4); return tb_g_at_list(ch, b); }
static int ti_ae_ev(u32 ch, void *b) { memset(b, 0, 32 * 4); return tb_g_ev_list(ch, b); }
static int ti_ae_explist(u32 ch, void *b) { memset(b, 0, 81 * 4); return tb_g_ae_explist(ch, b); }
static int ti_ae_stable(u8 ch, void *b) { memset(b, 0, 3 * 4); return tb_get_ae_stable(ch, b); }

static const struct t32_info_ops ti_ops = {
	.seq_printf = ti_printf,
	.gib_get_blc = ti_gib,
	.awb_global_statis = ti_awb_gst,
	.awb_attr = ti_awb_attr,
	.ae_exprinfo = ti_ae_expr,
	.ae_scence = ti_ae_scene,
	.ae_bv = ti_ae_bv,
	.ae_at_list = ti_ae_at,
	.ae_ev_list = ti_ae_ev,
	.ae_explist = ti_ae_explist,
	.ae_stable = ti_ae_stable,
};

void t32_info_ae_awb_gib(struct seq_file *m, u32 ch)
{
	t32_isp_info_ae(&ti_ops, m, ch);
	t32_isp_info_awb(&ti_ops, m, ch);
	t32_isp_info_gib(&ti_ops, m, ch);
}
#endif

/*
 * Custom AE / AWB libraries of the T33 (openimp #805, beyond the vendor: the vendor
 * tx-isp-t33.ko has no algorithm behind core commands 0x1000014..0x100001b) and
 * the T32 (#2516: the vendor tx-isp-t32.ko has it, tisp_ae_algo_* 0x3597c.. and
 * tisp_awb_algo_* 0x3fd00.., reached from ispcore_core_ops_ioctl 0xbbb80; same
 * blocks to and from libimp).
 * The live AE / AWB blocks give the statistics and the current state, and the
 * library result goes through the blocks' own manual paths: the AE exposure
 * info manual mode (all four values, as tisp_s_ae_exprinfo_attr with AeMode 1)
 * and the AWB manual mode (tisp_awb_set_mode mode 1), so the per-frame AE / AWB
 * keep running on the statistics but no longer choose the values.  The state
 * before the first result is saved and restored at the close
 * (tx_isp_t32_calgo.c).
 */
#define TB_CA_IT	576U	/* AE state R: integration time (lines), again, dgain, ISP dgain (x 1024) */

/* IMPISPAeInfo (1996 B): statistics 0..1933, current exposure +1936.., sensor attribute +1976.. */
int t33_tb_calgo_ae_info(u32 ch, u8 *info)
{
	const u8 *vin, *attr;
	u32 w = 0, h = 0, k;

	TB_AE(c, return -EAGAIN)
	memset(info, 0, T33_CALGO_AE_INFO);
	t32_aea_get_ae_statis(&c, info);
	for (k = 0; k < 4; k++)
		t32_wr32(info, 1940 + 4 * k, t32_ld32(c.st, TB_CA_IT + 4 * k));
#ifndef TX_ISP_T33
	for (k = 0; k < 4; k++)		/* short frame of the WDR mode (0x35d70..0x35d8c) */
		t32_wr32(info, 1956 + 4 * k, t32_ld32(c.st, TB_CA_IT + 16 + 4 * k));
#endif
	t32_aec_api_put();
#ifndef TX_ISP_T33
	t32_wr32(info, 1972, t32_core_wdr(ch));
#endif
	if (!t32_core_sensor_ae_src(&vin, &attr)) {
		t32_wr32(info, 1976, t32_st16(attr, 276));	/* hts */
		t32_wr32(info, 1980, t32_st16(attr, 278));	/* vts */
		t32_core_sensor_put();
	}
	t32_wr32(info, 1984, t32_core_sensor_fps());
	t32_core_sensor_size(&w, &h);
	t32_wr32(info, 1988, w);
	t32_wr32(info, 1992, h);
	return 0;
}

/* IMPISPAeInitAttr (128 B): current values, limits, fps, statistics attribute */
void t33_tb_calgo_ae_init(u32 ch, u8 *init)
{
	struct t32_aea_ctx c;
	u32 k;

	const u8 *vin, *attr;

	memset(init, 0, T33_CALGO_AE_INIT);
	if (t32_aec_api_get(&c)) {
		for (k = 0; k < 4; k++)
			t32_wr32(init, 4 + 4 * k, t32_ld32(c.st, TB_CA_IT + 4 * k));
		for (k = 0; k < 8; k++)	/* min / max integration time, again, dgain, ISP dgain */
			t32_wr32(init, 20 + 4 * k, t32_ld32(c.tune, 448 + 4 * k));
#ifndef TX_ISP_T33
		for (k = 0; k < 4; k++)	/* short frame, vendor tisp_ae_algo_init 0x3597c */
			t32_wr32(init, 52 + 4 * k, t32_ld32(c.st, TB_CA_IT + 16 + 4 * k));
		for (k = 0; k < 8; k++)
			t32_wr32(init, 68 + 4 * k, t32_ld32(c.tune, 480 + 4 * k));
		memcpy(init + 124, c.hist + 1044, 4);
#endif
		t32_aec_api_put();
	} else if (!t32_core_sensor_ae_src(&vin, &attr)) {
		/* before the first stream (libimp opens in EnableSensor): the limits of the sensor attribute
		 * (tx_isp_t32_aesns.h: integration time min / max +220 / +224, max again / dgain log2 Q16 +160 / +192) */
		t32_wr32(init, 20, t32_ld32(attr, 220));
		t32_wr32(init, 24, 1024);
		t32_wr32(init, 28, 1024);
		t32_wr32(init, 32, 1024);
		t32_wr32(init, 36, t32_ld32(attr, 224));
		t32_wr32(init, 40, t32_aem_exp2(t32_ld32(attr, 160), 16, 10));
		t32_wr32(init, 44, t32_aem_exp2(t32_ld32(attr, 192), 16, 10));
		t32_wr32(init, 48, 1024);
#ifndef TX_ISP_T33
		/* current values of the sensor attribute, as the vendor's open (0xbc284..0xbc36c) */
		t32_wr32(init, 4, t32_ld32(attr, 216));
		t32_wr32(init, 8, t32_aem_exp2(t32_ld32(attr, 152), 16, 10));
		t32_wr32(init, 12, t32_aem_exp2(t32_ld32(attr, 184), 16, 10));
		t32_wr32(init, 16, 1024);
#endif
		t32_core_sensor_put();
	}
	t32_wr32(init, 100, t32_core_sensor_fps());
	t32_wr32(init, 104, 1);		/* AeStatis.ae_sta_en */
#ifndef TX_ISP_T33
	t32_wr32(init, 108, 1);		/* start_h / start_v */
	t32_wr32(init, 112, 1);
#endif
	init[116] = 15;			/* node_h */
	init[117] = 15;			/* node_v */
#ifdef TX_ISP_T33
	t33_tunblk_hist_bins(ch, init + 124);
#else
	if (!init[127])	/* no AE yet: the bounds of the statistics config */
		memcpy(init + 124, tb_tattr() + ch * 72 + T32_STAT_ATTR + 20, 4);
#endif
}

/* the AE manual words of B (12833..12841 = the trigger bytes, 8608..8639 = the values) */
int t33_tb_calgo_ae_apply(u32 ch, const u32 *v, u8 *save, bool first)
{
	u32 k;

	TB_AE(c, return -EAGAIN)
	if (first) {
		memcpy(save, c.buf + 12833, 9);
		memcpy(save + 9, c.buf + 8608, 32);
	}
	c.buf[12841] = 1;
	for (k = 0; k < 4; k++) {
		u32 val = v[k] ? v[k] : t32_ld32(c.st, TB_CA_IT + 4 * k);	/* 0 = keep the current value */

		t32_wr32(c.buf, 8608 + 4 * k, val);
		t32_wr32(c.buf, 8624 + 4 * k, val);
	}
	c.st[1285] = 1;		/* tisp_ae_par_update_trig at the next AE frame */
	t32_aec_api_put();
	return 0;
}

void t33_tb_calgo_ae_restore(u32 ch, const u8 *save)
{
	TB_AE(c, return)
	memcpy(c.buf + 12833, save, 9);
	memcpy(c.buf + 8608, save + 9, 32);
	c.st[1285] = 1;
	t32_aec_api_put();
}

#ifdef TX_ISP_T33
/* IMPISPAwbInfo (12316 B): current gains, global statistics gains, zone statistics */
int t33_tb_calgo_awb_info(u32 ch, u8 *info)
{
	u32 a[3], g[4];

	TB_AWB(c, return -EAGAIN)
	memset(info, 0, T33_CALGO_AWB_INFO);
	t33_awbc_cur_gain(&a[1], &a[2]);	/* the applied gains (GetAwbAttr's auto words are the weighted statistics gains) */
	t32_awb_get_global_statis(&c, g);
	t32_awb_get_zone(&c, info + 28);
	t32_awbc_api_put();
	t32_wr32(info, 0, a[1]);
	t32_wr32(info, 4, a[2]);
	t32_wr32(info, 8, g[0]);
	t32_wr32(info, 12, g[1]);
	return 0;
}
#else
/* IMPISPAwbInitAttr (20 B), vendor tisp_awb_algo_init 0x3fe90: the zone grid of the tuning bin, limited statistics */
void t33_tb_calgo_awb_init(u32 ch, u8 *init)
{
	struct t32_awb_ctx c;

	memset(init, 0, T33_CALGO_AWB_INIT);
	init[0] = 1;
	init[12] = 32;		/* before the first stream (libimp opens in EnableSensor) */
	init[13] = 32;
	init[16] = 1;
	if (!t32_awbc_api_get(&c))
		return;
	t32_wr32(init, 4, t32_st16(c.tune, 3188));
	t32_wr32(init, 8, t32_st16(c.tune, 3184));
	init[12] = (u8)t32_st16(c.tune, 3190);
	init[13] = (u8)t32_st16(c.tune, 3186);
	t32_awbc_api_put();
}

/*
 * IMPISPAwbInfo (12316 B), vendor tisp_awb_algo_getinfo 0x3fd6c: applied gains, global gains, the brightness window
 * (words 4 / 5 in: the library's minimum / maximum, 0 = tuning bin), zone statistics
 */
int t33_tb_calgo_awb_info(u32 ch, u8 *info)
{
	u32 th[3] = { t32_ld32(info, 16), t32_ld32(info, 20), 0 }, g[2];

	TB_AWB(c, return -EAGAIN)
	memset(info, 0, 28);
	t33_awbc_cur_gain(&g[0], &g[1]);
	memcpy(info, g, sizeof(g));
	t32_wr32(info, 8, t32_st16(c.sec, T32_AWB_SEC_A0));
	t32_wr32(info, 12, t32_st16(c.sec, T32_AWB_SEC_A1));
	t32_awbc_calgo_lum(th);
	memcpy(info + 16, th, sizeof(th));
	/* the raw zone sums R / G / B, not the averages of GetAwbZoneStatis */
	memcpy(info + 28, c.sec + T32_AWB_SO(T32_AWB_ALG_ZONE_SRC), T32_AWB_ALG_ZONE_BYTES);
	t32_awbc_api_put();
	return 0;
}
#endif

int t33_tb_calgo_awb_apply(u32 ch, u32 r, u32 b, u32 *save, bool first)
{
	u32 m[3] = { 1, r, b };

	TB_AWB(c, return -EAGAIN)
	if (first)
		memcpy(save, c.mode, 3 * sizeof(u32));
	t32_awb_set_mode(&c, m);
	t32_awbc_api_put();
	return 0;
}

void t33_tb_calgo_awb_restore(u32 ch, const u32 *save)
{
	TB_AWB(c, return)
	t32_awb_set_mode(&c, save);
	t32_awbc_api_put();
}
