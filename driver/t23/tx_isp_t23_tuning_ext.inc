/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T23 tuning controls of the stock libimp that regtrace_t23_tuning_cid did
 * not know (they failed with -EINVAL).  Each follows the stock
 * apical_isp_core_ops_s_ctrl / g_ctrl handler of libt23-firmware-1.3.0
 * (payload size and layout, the tisp_* helper it calls); the data handling
 * is in tx_isp_t23_tuning_ext.h, host-tested.
 *
 * AE: the stock helpers work on AE globals the lifted AE0 keeps private
 * copies of (oem_*, tx_isp_t23_ae_oem.inc), so these controls need the
 * lifted AE (source_ae_oem=1, the default) and take t23_aelift_mutex like
 * the other AE setters.  With the HLIL AE substitute they fail as before.
 *
 * Returns -ENOIOCTLCMD for an id not handled here.
 */

#include "tx_isp_t23_tuning_ext.h"

#define T23X_CID_AE_ROI         0x08000024U
#define T23X_CID_EXPR           0x08000025U
#define T23X_CID_AE_WEIGHT      0x0800002dU
#define T23X_CID_AE_HIST        0x0800002eU
#define T23X_CID_AE_MIN         0x0800002fU
#define T23X_CID_AE_ZONE        0x08000030U
#define T23X_CID_AE_HIST_ORIGIN 0x08000031U
#define T23X_CID_AE_FREEZE      0x08000034U
#define T23X_CID_AE_ATTR        0x08000035U
#define T23X_CID_AE_STATE       0x08000036U
#define T23X_CID_AE_TARGET_LIST 0x08000038U
/* AF (source_af=1): stock apical_isp_af_*; ids from the stock g/s_ctrl in the emulator */
#define T23X_CID_AF_HIST        0x08000042U
#define T23X_CID_AF_METRIC      0x08000043U
#define T23X_CID_AF_WEIGHT      0x08000044U
#define T23X_CID_AF_ZONE        0x08000046U
#define T23X_CID_MASK_BLOCK     0x08000183U
#define T23X_CID_DRAW_BLOCK     0x08000180U
#define T23X_CID_OSD_ATTR       0x08000181U
#define T23X_CID_OSD_BLOCK      0x08000182U
#define T23X_CID_WB_ALGO        0x0800000cU
#define T23X_CID_AUTO_ZOOM      0x080000e8U
#define T23X_CID_AWB_CLUSTER    0x0800000eU
#define T23X_CID_AWB_CT_TREND   0x0800000fU

/*
 * tisp_ae_trig on the lifted copies: reload flags, then the AE hardware
 * parameters (stock does channel 0 and 1; only AE0 is lifted).  Before the
 * lifted AE ran, its init picks the tables up from tparams.
 */
static void t23x_aelift_trig_locked(void)
{
	uint32_t *flags = (uint32_t *)(void *)oem_IspAeFlag;

	flags[4] = 1;
	flags[5] = 1;
	flags[6] = 1;
	flags[7] = 0;
	if (!t23_aelift_ready)
		return;
	t23_aelift_set_busy(true);
	T23_AELIFT_CALL(LA_tiziano_ae_set_hardware_param, 0,
			(uint32_t)(uintptr_t)oem__ae_parameter, 1, 0);
	t23_aelift_set_busy(false);
}

/* tisp_api_ae_*_weight_set/get: reload flags 4, 5 = 1, 7 = 0 */
static void t23x_aelift_weight_flags_locked(void)
{
	uint32_t *flags = (uint32_t *)(void *)oem_IspAeFlag;

	flags[4] = 1;
	flags[5] = 1;
	flags[7] = 0;
}

/* a block in the active bank and the day and night banks; the caller did t23_sess_keep() */
static void t23x_tparams_put(unsigned int off, const void *src, size_t n)
{
	memcpy(tparams + off, src, n);
	if (tparams_day)
		memcpy((void *)(tparams_day + off - T23X_TP_BANK_BASE), src, n);
	if (tparams_night)
		memcpy((void *)(tparams_night + off - T23X_TP_BANK_BASE), src, n);
}

/* AE_SetROI / SetAeWeight (stock apical_isp_ae_s_roi, ..._zone_weight_s_attr) */
static long t23x_ae_weight_set(bool roi, uint32_t uptr)
{
	uint8_t in[T23X_ZONES];
	uint32_t *w;
	long ret;

	ret = regtrace_t23_copy_in(in, uptr, sizeof(in));
	if (ret)
		return ret;
	w = kmalloc(2U * T23X_ZONES * sizeof(uint32_t), GFP_KERNEL);
	if (!w)
		return -ENOMEM;
	ret = t23x_weight_expand(in, w);
	if (!ret) {
		t23_sess_keep();	/* #2530 */
		mutex_lock(&t23_aelift_mutex);
		if (roi) {
			uint32_t *roui = w + T23X_ZONES;

			t23x_roui_from_roi(w, roui);
			t23x_tparams_put(T23X_TP_AE_ROI_WEIGHT, w, 900);
			t23x_tparams_put(T23X_TP_AE_ROUI_WEIGHT, roui, 900);
			memcpy(oem__scene_roi_weight, w, 900);
			memcpy(oem__scene_roui_weight, roui, 900);
		} else {
			t23x_tparams_put(T23X_TP_AE_ZONE_WEIGHT, w, 900);
			memcpy(oem__ae_zone_weight, w, 900);
		}
		t23x_aelift_weight_flags_locked();
		t23x_aelift_trig_locked();
		mutex_unlock(&t23_aelift_mutex);
	}
	kfree(w);
	return ret;
}

static long t23x_ae_weight_get(bool roi, uint32_t uptr)
{
	uint8_t out[T23X_ZONES];

	mutex_lock(&t23_aelift_mutex);
	t23x_weight_pack((const uint32_t *)(void *)(roi ?
			 oem__scene_roi_weight : oem__ae_zone_weight), out);
	t23x_aelift_weight_flags_locked();  /* the stock getter sets them too */
	mutex_unlock(&t23_aelift_mutex);
	return regtrace_t23_copy_out(uptr, out, sizeof(out));
}

/* tisp_ae_manual_set's tail */
static void t23x_ae_ctrls_done_locked(void)
{
	((uint32_t *)(void *)oem_IspAeFlag)[7] = 0;
}

/*
 * openimp #1358: stock builds the AE once per IMP session (tisp_init ->
 * tiziano_ae_init, vendor tx-isp-t23.ko, Ghidra t23 0x59c18: memset tisp_ae_ctrls
 * 0xb0, tisp_ae_hist -> tisp_ae_hist_last, tiziano_ae_params_refresh 0x5868c
 * reloads _at_list, tiziano_ae_init_exp_th 0x5988c ae_exp_th) and its setters
 * (tisp_s_ae_attr 0x76840, tisp_s_ae_hist 0x766f8, tisp_s_ae_at_list
 * 0x76760, tisp_s_ae_min 0x7697c, freeze / expr on tisp_ae_ctrls) write the
 * live objects: a set before the first stream-on stays.  This driver runs
 * tiziano_ae_init at a fresh stream start (t23_aelift_start), after the
 * streamer's sets, so the sets of this session are kept in order and
 * replayed after it.  A day/night or bin refresh (tiziano_ae_dn_params_
 * refresh 0x5a50c -> params_refresh / init_exp_th) puts the at list and the
 * AE minimum back to the bank in stock as here, so those records go.  The
 * last set of an id that rewrites all of its words replaces the older one.
 */
enum { T23X_REC_ATTR, T23X_REC_FREEZE, T23X_REC_EXPR, T23X_REC_HIST, T23X_REC_ATL, T23X_REC_MIN };
#define T23X_REC_N	32U

struct t23x_rec {
	uint8_t id;
	uint32_t w[T23X_AE_CTRLS_WORDS];
};

/* t23_aelift_mutex; own section: the checked object keeps its .bss layout (check-soc) */
#define T23X_REC_BSS __attribute__((section(".bss.t23_1358")))
static struct t23x_rec t23x_rec_log[T23X_REC_N] T23X_REC_BSS;
static unsigned int t23x_rec_n T23X_REC_BSS;
static const char t23x_rec_msg[] __attribute__((section(".rodata.t23_1358"))) =
	KERN_WARNING "t23: %u AE tuning set(s) of this session replayed (#1358)\n";

static void t23x_rec_drop(unsigned int i)
{
	memmove(&t23x_rec_log[i], &t23x_rec_log[i + 1],
		(t23x_rec_n - i - 1U) * sizeof(t23x_rec_log[0]));
	t23x_rec_n--;
}

static void t23x_rec_put_locked(unsigned int id, bool full, const void *w, size_t n)
{
	unsigned int i, k;

	if (full)
		for (i = 0; i < t23x_rec_n; i++)
			if (t23x_rec_log[i].id == id)
				t23x_rec_drop(i--);
	if (t23x_rec_n == T23X_REC_N) {
		/* full: the oldest set that a later set of the same id follows, else the oldest */
		for (i = 0; i < t23x_rec_n; i++) {
			for (k = i + 1U; k < t23x_rec_n; k++)
				if (t23x_rec_log[k].id == t23x_rec_log[i].id)
					break;
			if (k < t23x_rec_n)
				break;
		}
		t23x_rec_drop(i < t23x_rec_n ? i : 0U);
	}
	memset(&t23x_rec_log[t23x_rec_n], 0, sizeof(t23x_rec_log[0]));
	t23x_rec_log[t23x_rec_n].id = (uint8_t)id;
	memcpy(t23x_rec_log[t23x_rec_n].w, w, n);
	t23x_rec_n++;
}

/* the setters' work on the lifted copies (t23_aelift_mutex held); also the replay */
static unsigned int t23x_ae_min_apply_locked(const uint32_t *m)
{
	unsigned int taken = t23x_ae_min_set((uint32_t *)(void *)oem_ae_exp_th,
					     (uint32_t *)(void *)oem_ae_extra_at_list_wdr,
					     m[0], m[1]);

	t23x_ae_ctrls_done_locked();
	return taken;
}

static void t23x_ae_atl_apply_locked(const uint32_t *list)
{
	memcpy(oem__at_list, list, 40);
	t23x_aelift_weight_flags_locked();
}

/* line_us: regtrace_t23_ev_info_get, called without t23_aelift_mutex (it takes it) */
static long t23x_expr_apply_locked(const uint32_t *e, uint32_t line_us)
{
	long ret;

	ret = t23x_expr_set((uint32_t *)(void *)oem_tisp_ae_ctrls, e[0], e[1],
			    (uint16_t)e[2], line_us);
	if (!ret)
		t23x_ae_ctrls_done_locked();
	return ret;
}

static void t23x_rec_ae_replay_locked(uint32_t line_us)
{
	uint32_t *ctrls = (uint32_t *)(void *)oem_tisp_ae_ctrls;
	unsigned int i;

	for (i = 0; i < t23x_rec_n; i++) {
		const uint32_t *w = t23x_rec_log[i].w;

		switch (t23x_rec_log[i].id) {
		case T23X_REC_ATTR:
			t23x_ae_manual_set(ctrls, w);
			t23x_ae_ctrls_done_locked();
			break;
		case T23X_REC_FREEZE:
			if (!t23x_ae_freeze(ctrls, w[0]))
				t23x_ae_ctrls_done_locked();
			break;
		case T23X_REC_EXPR:
			t23x_expr_apply_locked(w, line_us);
			break;
		case T23X_REC_HIST:
			memcpy(oem_tisp_ae_hist_last + T23X_AE_HIST_THRESH, w, 4);
			break;
		case T23X_REC_ATL:
			t23x_ae_atl_apply_locked(w);
			break;
		case T23X_REC_MIN:
			t23x_ae_min_apply_locked(w);
			break;
		}
	}
	if (t23x_rec_n)
		printk(t23x_rec_msg, t23x_rec_n);
}

static void t23x_rec_ae_dn_refresh(void)
{
	unsigned int i;

	mutex_lock(&t23_aelift_mutex);
	for (i = 0; i < t23x_rec_n; i++)
		if (t23x_rec_log[i].id == T23X_REC_ATL || t23x_rec_log[i].id == T23X_REC_MIN)
			t23x_rec_drop(i--);
	mutex_unlock(&t23_aelift_mutex);
}

static long t23x_ae_control(bool get, uint32_t id, uint32_t *value)
{
	uint32_t *ctrls = (uint32_t *)(void *)oem_tisp_ae_ctrls;
	uint32_t v = *value;
	long ret = 0;

	switch (id) {
	case T23X_CID_AE_ROI:
	case T23X_CID_AE_WEIGHT:
	case T23X_CID_AE_HIST:
	case T23X_CID_AE_HIST_ORIGIN:
	case T23X_CID_AE_ZONE:
	case T23X_CID_AE_STATE:
	case T23X_CID_AE_TARGET_LIST:
	case T23X_CID_AE_MIN:
	case T23X_CID_AE_ATTR:
	case T23X_CID_AE_FREEZE:
		break;
	case T23X_CID_EXPR:
		if (get)
			return -ENOIOCTLCMD;	/* the GET_EXPR route serves it */
		break;
	default:
		return -ENOIOCTLCMD;
	}
	if (!regtrace_t23_source_ae_oem)
		return -EINVAL;

	switch (id) {
	case T23X_CID_AE_ROI:
	case T23X_CID_AE_WEIGHT:
		return get ? t23x_ae_weight_get(id == T23X_CID_AE_ROI, v) :
			     t23x_ae_weight_set(id == T23X_CID_AE_ROI, v);
	case T23X_CID_AE_HIST: {
		/* stock: 16 bytes in, the thresholds (bytes 0..3) used */
		uint8_t buf[16];

		if (get) {
			mutex_lock(&t23_aelift_mutex);
			t23x_ae_hist_pack(oem_tisp_ae_hist_last, buf);
			mutex_unlock(&t23_aelift_mutex);
			return regtrace_t23_copy_out(v, buf, sizeof(buf));
		}
		if (!v)
			return -EINVAL;	/* stock: NULL fails */
		ret = regtrace_t23_copy_in(buf, v, sizeof(buf));
		if (ret)
			return ret;
		mutex_lock(&t23_aelift_mutex);
		memcpy(oem_tisp_ae_hist_last + T23X_AE_HIST_THRESH, buf, 4);
		t23x_rec_put_locked(T23X_REC_HIST, true, buf, 4);
		mutex_unlock(&t23_aelift_mutex);
		return 0;
	}
	case T23X_CID_AE_HIST_ORIGIN: {
		uint32_t *bins;

		if (!get)
			return -EINVAL;
		bins = kmalloc(T23X_AE_HIST_BINS, GFP_KERNEL);
		if (!bins)
			return -ENOMEM;
		mutex_lock(&t23_aelift_mutex);
		memcpy(bins, oem_tisp_ae_hist_last, T23X_AE_HIST_BINS);
		mutex_unlock(&t23_aelift_mutex);
		ret = regtrace_t23_copy_out(v, bins, T23X_AE_HIST_BINS);
		kfree(bins);
		return ret;
	}
	case T23X_CID_AE_ZONE: {
		uint32_t *zone;

		if (!get)
			return -EINVAL;
		zone = kmalloc(900, GFP_KERNEL);
		if (!zone)
			return -ENOMEM;
		mutex_lock(&t23_aelift_mutex);
		memcpy(zone, oem_IspAeStatic + T23X_AE_ZONE_OFF, 900);
		mutex_unlock(&t23_aelift_mutex);
		ret = regtrace_t23_copy_out(v, zone, 900);
		kfree(zone);
		return ret;
	}
	case T23X_CID_AE_STATE: {
		uint8_t buf[12];

		if (!get)
			return -EINVAL;
		mutex_lock(&t23_aelift_mutex);
		t23x_ae_state_pack((const uint32_t *)(void *)oem__ae_stat, buf);
		mutex_unlock(&t23_aelift_mutex);
		return regtrace_t23_copy_out(v, buf, sizeof(buf));
	}
	case T23X_CID_AE_TARGET_LIST: {
		uint32_t list[10];

		if (get) {
			mutex_lock(&t23_aelift_mutex);
			memcpy(list, oem__at_list, sizeof(list));
			mutex_unlock(&t23_aelift_mutex);
			return regtrace_t23_copy_out(v, list, sizeof(list));
		}
		ret = regtrace_t23_copy_in(list, v, sizeof(list));
		if (ret)
			return ret;
		mutex_lock(&t23_aelift_mutex);
		t23x_ae_atl_apply_locked(list);
		t23x_rec_put_locked(T23X_REC_ATL, true, list, sizeof(list));
		mutex_unlock(&t23_aelift_mutex);
		return 0;
	}
	case T23X_CID_AE_MIN: {
		uint32_t m[4];
		unsigned int k;

		if (get) {
			const uint32_t *th = (const uint32_t *)(void *)oem_ae_exp_th;

			memset(m, 0, sizeof(m));
			mutex_lock(&t23_aelift_mutex);
			m[0] = th[4];
			m[1] = th[5];
			mutex_unlock(&t23_aelift_mutex);
			return regtrace_t23_copy_out(v, m, sizeof(m));
		}
		if (!v)
			return -EINVAL;	/* stock: NULL fails */
		ret = regtrace_t23_copy_in(m, v, sizeof(m));
		if (ret)
			return ret;
		mutex_lock(&t23_aelift_mutex);
		k = t23x_ae_min_apply_locked(m);
		if (k != 3U)
			printk(KERN_WARNING
			       "t23: AE min it=%u again=%u partly out of range (kept)\n",
			       m[0], m[1]);
		t23x_rec_put_locked(T23X_REC_MIN, k == 3U, m, sizeof(m));
		mutex_unlock(&t23_aelift_mutex);
		return 0;
	}
	case T23X_CID_AE_ATTR: {
		uint32_t *blk;

		blk = kmalloc(T23X_AE_CTRLS_WORDS * sizeof(uint32_t), GFP_KERNEL);
		if (!blk)
			return -ENOMEM;
		if (get) {
			mutex_lock(&t23_aelift_mutex);
			memcpy(blk, ctrls, T23X_AE_CTRLS_WORDS * sizeof(uint32_t));
			mutex_unlock(&t23_aelift_mutex);
			ret = regtrace_t23_copy_out(v, blk,
				T23X_AE_CTRLS_WORDS * sizeof(uint32_t));
		} else {
			ret = regtrace_t23_copy_in(blk, v,
				T23X_AE_CTRLS_WORDS * sizeof(uint32_t));
			if (!ret) {
				mutex_lock(&t23_aelift_mutex);
				t23x_ae_manual_set(ctrls, blk);
				t23x_ae_ctrls_done_locked();
				t23x_rec_put_locked(T23X_REC_ATTR, false, blk,
					T23X_AE_CTRLS_WORDS * sizeof(uint32_t));
				mutex_unlock(&t23_aelift_mutex);
			}
		}
		kfree(blk);
		return ret;
	}
	case T23X_CID_AE_FREEZE:
		if (get)
			return -EINVAL;
		mutex_lock(&t23_aelift_mutex);
		ret = t23x_ae_freeze(ctrls, v);
		if (!ret) {
			t23x_ae_ctrls_done_locked();
			t23x_rec_put_locked(T23X_REC_FREEZE, false, &v, sizeof(v));
		}
		mutex_unlock(&t23_aelift_mutex);
		return ret;
	case T23X_CID_EXPR: {
		struct regtrace_t23_ev_info info;
		uint32_t e[3];

		ret = regtrace_t23_copy_in(e, v, sizeof(e));
		if (ret)
			return ret;
		regtrace_t23_ev_info_get(&info);
		mutex_lock(&t23_aelift_mutex);
		ret = t23x_expr_apply_locked(e, info.line_us);
		if (!ret)
			t23x_rec_put_locked(T23X_REC_EXPR, false, e, sizeof(e));
		mutex_unlock(&t23_aelift_mutex);
		return ret;
	}
	default:
		return -ENOIOCTLCMD;
	}
}


/* ---- AWB --------------------------------------------------------------- */

#define T23X_CID_AWB_RGB_COEFFT 0x08000008U
#define T23X_CID_AWB_ZONE       0x0800000bU
#define T23X_CID_AWB_CT         0x0800000dU
#define T23X_CID_AWB_ZONE_WEIGHT 0x08000010U

/* GetAwbZone from the last statistics snapshot of the HLIL AWB (every
 * source_awb_hlil_interval-th statistics frame, default 1 = every one) */
static long t23x_awb_zone_get(uint32_t uptr)
{
	struct regtrace_t23_awb_hlil_snapshot *snap;
	unsigned long flags;
	uint8_t *out;
	long ret;

	snap = kmalloc(sizeof(*snap) + T23X_AWB_ZONE_BYTES, GFP_KERNEL);
	if (!snap)
		return -ENOMEM;
	out = (uint8_t *)(snap + 1);
	spin_lock_irqsave(&regtrace_t23_awb_hlil_lock, flags);
	memcpy(snap, &regtrace_t23_awb_hlil_snapshot_data, sizeof(*snap));
	spin_unlock_irqrestore(&regtrace_t23_awb_hlil_lock, flags);
	/* only a snapshot of the running stream taken within the last
	 * TX_ISP_AWB_ZONE_MAX_AGE_MS (the stock copies the static block) */
	if (!tx_isp_awb_zone_fresh(snap->stamp, jiffies,
				   TX_ISP_AWB_ZONE_MAX_AGE_MS)) {
		kfree(snap);
		return -EAGAIN;
	}
	t23x_awb_zone_pack(snap->r, snap->g, snap->b, snap->pixels, out);
	ret = regtrace_t23_copy_out(uptr, out, T23X_AWB_ZONE_BYTES);
	kfree(snap);
	return ret;
}

/* SetAwbZoneWeight (stock isp_tlib_api_s_awb_zone_weight): 225 words to
 * the active, day and night banks and the AWB's zone weight table
 * (_awb_wght, here the HLIL zone weight mesh) */
static long t23x_awb_zone_weight(bool get, uint32_t uptr)
{
	uint32_t *w;
	long ret;

	w = kmalloc(900, GFP_KERNEL);
	if (!w)
		return -ENOMEM;
	if (get) {
		memcpy(w, regtrace_t23_awb_hlil_zone_weight_mesh, 900);
		ret = regtrace_t23_copy_out(uptr, w, 900);
	} else {
		ret = regtrace_t23_copy_in(w, uptr, 900);
		if (!ret) {
			t23_sess_keep();	/* #2530 */
			t23x_tparams_put(T23X_TP_AWB_ZONE_WEIGHT, w, 900);
			memcpy(regtrace_t23_awb_hlil_zone_weight_mesh, w, 900);
		}
	}
	kfree(w);
	return ret;
}

/* Awb_Set/GetRgbCoefft (stock tisp_bcsh_s/g_rgb_coefft): three u16 into
 * the BCSH RGB offsets in use, then the BCSH update */
static long t23x_awb_rgb_coefft(bool get, uint32_t uptr)
{
	uint32_t *now = (uint32_t *)(uintptr_t)tisp_BCSH_au32OffsetRGB_now;
	uint16_t c[3];
	long ret;

	if (!regtrace_t23_valid_ptr((uintptr_t)now))
		now = (uint32_t *)(void *)tisp_BCSH_au32OffsetRGB;
	if (get) {
		c[0] = (uint16_t)now[0];
		c[1] = (uint16_t)now[1];
		c[2] = (uint16_t)now[2];
		return regtrace_t23_copy_out(uptr, c, sizeof(c));
	}
	ret = regtrace_t23_copy_in(c, uptr, sizeof(c));
	if (ret)
		return ret;
	now[0] = c[0];
	now[1] = c[1];
	now[2] = c[2];
	if (regtrace_t23_source_bcsh_runtime)
		tiziano_bcsh_update();
	return 0;
}

/*
 * Set/GetAwbClust, Set/GetAwbCtTrend on the stock objects (_awb_cluster,
 * _awb_trend and their api_para / api_status), see tx_isp_t23_tuning_ext.h.
 * The user block is exactly the public struct (40 / 24 bytes).  Beyond
 * stock: a failing copy-out is reported (stock ignores it).  The AWB run
 * reads the objects (tx_isp_t23_awb_runtime.inc, tx_isp_t23_awb_cluster.h),
 * and the IQ bank reload (stream start, day/night) replaces them as in
 * stock tiziano_awb_params_refresh.  The mutex t23x_awb_api_mutex is defined
 * in tx_isp_t23_awb_runtime.inc.
 */

/*
 * openimp #1358: SetAwbClust / SetAwbCtTrend of this session.  Stock loads
 * the objects from the IQ in tiziano_awb_init (tisp_init, once per session)
 * and in the day/night refresh; this driver loads them at every stream start
 * (regtrace_t23_source_core_set_stream_unlocked), so the last set of the
 * session goes back on top there and is dropped by a day/night refresh.
 */
static uint32_t t23x_awb_rec_cl[T23X_AWB_CLUSTER_USER_BYTES / 4U] T23X_REC_BSS;
static uint32_t t23x_awb_rec_tr[T23X_AWB_TREND_USER_BYTES / 4U] T23X_REC_BSS;
static bool t23x_awb_rec_cl_on T23X_REC_BSS, t23x_awb_rec_tr_on T23X_REC_BSS;	/* t23x_awb_api_mutex */

static void t23x_rec_awb_replay(void)
{
	mutex_lock(&t23x_awb_api_mutex);
	if (t23x_awb_rec_cl_on)
		t23x_awb_cluster_set((uint32_t *)(void *)_awb_cluster,
				     (uint32_t *)(void *)awb_cluster_api_status,
				     (uint32_t *)(void *)awb_cluster_api_para, t23x_awb_rec_cl);
	if (t23x_awb_rec_tr_on)
		t23x_awb_trend_set((uint32_t *)(void *)&_awb_trend,
				   (uint32_t *)(void *)&awb_trend_api_status,
				   (uint32_t *)(void *)awb_trend_api_para, t23x_awb_rec_tr);
	mutex_unlock(&t23x_awb_api_mutex);
}

static void t23x_rec_awb_dn_refresh(void)
{
	mutex_lock(&t23x_awb_api_mutex);
	t23x_awb_rec_cl_on = false;
	t23x_awb_rec_tr_on = false;
	mutex_unlock(&t23x_awb_api_mutex);
}

/* a new IMP session (first /dev/tx-isp open): stock starts from the bin */
static void t23x_rec_session_open(void)
{
	mutex_lock(&t23_aelift_mutex);
	t23x_rec_n = 0;
	mutex_unlock(&t23_aelift_mutex);
	t23x_rec_awb_dn_refresh();
}

static long t23x_awb_cluster(bool get, uint32_t uptr)
{
	uint32_t blk[T23X_AWB_CLUSTER_USER_BYTES / 4U];
	long ret;

	if (get) {
		mutex_lock(&t23x_awb_api_mutex);
		t23x_awb_cluster_get((const uint32_t *)(void *)_awb_cluster,
				     blk);
		mutex_unlock(&t23x_awb_api_mutex);
		return regtrace_t23_copy_out(uptr, blk, sizeof(blk));
	}
	ret = regtrace_t23_copy_in(blk, uptr, sizeof(blk));
	if (ret)
		return ret;
	mutex_lock(&t23x_awb_api_mutex);
	t23x_awb_cluster_set((uint32_t *)(void *)_awb_cluster,
			     (uint32_t *)(void *)awb_cluster_api_status,
			     (uint32_t *)(void *)awb_cluster_api_para, blk);
	memcpy(t23x_awb_rec_cl, blk, sizeof(t23x_awb_rec_cl));
	t23x_awb_rec_cl_on = true;
	mutex_unlock(&t23x_awb_api_mutex);
	return 0;
}

static long t23x_awb_ct_trend(bool get, uint32_t uptr)
{
	uint32_t blk[T23X_AWB_TREND_USER_BYTES / 4U];
	long ret;

	if (get) {
		mutex_lock(&t23x_awb_api_mutex);
		t23x_awb_trend_get((const uint32_t *)(void *)&_awb_trend, blk);
		mutex_unlock(&t23x_awb_api_mutex);
		return regtrace_t23_copy_out(uptr, blk, sizeof(blk));
	}
	ret = regtrace_t23_copy_in(blk, uptr, sizeof(blk));
	if (ret)
		return ret;
	mutex_lock(&t23x_awb_api_mutex);
	t23x_awb_trend_set((uint32_t *)(void *)&_awb_trend,
			   (uint32_t *)(void *)&awb_trend_api_status,
			   (uint32_t *)(void *)awb_trend_api_para, blk);
	memcpy(t23x_awb_rec_tr, blk, sizeof(t23x_awb_rec_tr));
	t23x_awb_rec_tr_on = true;
	mutex_unlock(&t23x_awb_api_mutex);
	return 0;
}

static long t23x_awb_control(bool get, uint32_t id, uint32_t *value)
{
	uint32_t v = *value;

	switch (id) {
	case T23X_CID_AWB_ZONE:
		return get ? t23x_awb_zone_get(v) : -EINVAL;
	case T23X_CID_AWB_ZONE_WEIGHT:
		return t23x_awb_zone_weight(get, v);
	case T23X_CID_AWB_RGB_COEFFT:
		return t23x_awb_rgb_coefft(get, v);
	case T23X_CID_AWB_CLUSTER:
		return t23x_awb_cluster(get, v);
	case T23X_CID_AWB_CT_TREND:
		return t23x_awb_ct_trend(get, v);
	case T23X_CID_AWB_CT: {
		uint32_t ct;
		long ret;

		if (get) {
			ct = ACCESS_ONCE(regtrace_t23_source_awb_hlil_ct);
			return regtrace_t23_copy_out(v, &ct, sizeof(ct));
		}
		ret = regtrace_t23_copy_in(&ct, v, sizeof(ct));
		if (ret)
			return ret;
		ACCESS_ONCE(regtrace_t23_awb_custom_ct) = ct;
		return 0;
	}
	default:
		return -ENOIOCTLCMD;
	}
}

/* ---- Mask blocks --------------------------------------------------------- */

/*
 * Set/GetMaskBlock (0x08000183) on the stock mscaler table, see
 * tx_isp_t23_tuning_ext.h.  The user block is exactly the public struct (20
 * bytes).  Set stores the block and marks it dirty; the core frame-done
 * interrupt writes it into the MSCA (t23_osd_commit -> t23_mask_emit,
 * tx_isp_t23_osd.h; stock tisp_msca_Shd_ctrl -> tisp_msca_set_omi_api ->
 * tisp_msca_api_set_mask), so the table is changed under t23_osd_lock.
 */
static DEFINE_MUTEX(t23x_mask_mutex);

static long t23x_mask_block(bool get, uint32_t uptr)
{
	uint8_t blk[T23X_MASK_BLOCK_BYTES];
	uint8_t out[T23X_MASK_BLOCK_BYTES];
	long ret;

	BUILD_BUG_ON(sizeof(mscaler) < T23X_MSCA_BYTES);
	ret = regtrace_t23_copy_in(blk, uptr, sizeof(blk));
	if (ret)
		return ret;
	mutex_lock(&t23x_mask_mutex);
	{
		unsigned long flags;

		spin_lock_irqsave(&t23_osd_lock, flags);
		if (get)
			ret = t23x_mask_block_get(mscaler, blk, out);
		else
			ret = t23x_mask_block_set(mscaler, blk);
		spin_unlock_irqrestore(&t23_osd_lock, flags);
	}
	mutex_unlock(&t23x_mask_mutex);
	if (ret)
		return ret;
	return get ? regtrace_t23_copy_out(uptr, out, sizeof(out)) : 0;
}

/* ---- ISP OSD attribute / OSD block / draw block -------------------------- */

/*
 * Set/Get OSDAttr (0x08000181, 12 bytes), OSDBlock (0x08000182, 20 bytes)
 * and DrawBlock (0x08000180, 32 bytes) on the stock mscaler object, see
 * tx_isp_t23_tuning_ext.h (emulator audit: audit/osd_draw_emu.py).  The
 * OSD pictures (attribute + blocks) are written into the MSCA by the next
 * frame-done interrupt (t23_osd_commit, tx_isp_t23_osd.h, stock
 * tisp_msca_api_set_osd); the draw blocks and the mask blocks go out in
 * the same update (t23_draw_emit / t23_mask_emit, stock
 * tisp_msca_api_set_line / _set_mask).
 * Shares the mask mutex: the three controls and the mask blocks work on
 * the same object.
 */
static long t23x_osd_draw(bool get, uint32_t id, uint32_t uptr)
{
	uint8_t blk[T23X_DRAW_BLOCK_BYTES];
	uint8_t out[T23X_DRAW_BLOCK_BYTES];
	size_t n = id == T23X_CID_OSD_ATTR ? T23X_OSD_ATTR_BYTES :
		   id == T23X_CID_OSD_BLOCK ? T23X_OSD_BLOCK_BYTES :
					      T23X_DRAW_BLOCK_BYTES;
	unsigned long flags;
	long ret = 0;
	int quirk = 0;

	BUILD_BUG_ON(sizeof(mscaler) < T23X_MSCA_BYTES);
	BUILD_BUG_ON(sizeof(msca) <= T23X_MSCA_LIMIT_H_OFF + 4U);
	memset(blk, 0, sizeof(blk));
	memset(out, 0, sizeof(out));
	/* the getters read the user's block first (the index), the attribute getter has none */
	if (!get || id != T23X_CID_OSD_ATTR) {
		ret = regtrace_t23_copy_in(blk, uptr, n);
		if (ret)
			return ret;
	}
	mutex_lock(&t23x_mask_mutex);
	/* the OSD state is also read by the frame-done interrupt (t23_osd_commit) */
	spin_lock_irqsave(&t23_osd_lock, flags);
	switch (id) {
	case T23X_CID_OSD_ATTR:
		if (get)
			t23x_osd_attr_get(mscaler, out);
		else
			t23x_osd_attr_set(mscaler, blk);
		break;
	case T23X_CID_OSD_BLOCK:
		ret = get ? t23x_osd_block_get(mscaler, blk, out) :
			    t23x_osd_block_set(mscaler, msca, blk, &quirk);
		break;
	default:
		ret = get ? t23x_draw_block_get(mscaler, blk, out) :
			    t23x_draw_block_set(mscaler, blk);
		break;
	}
	spin_unlock_irqrestore(&t23_osd_lock, flags);
	mutex_unlock(&t23x_mask_mutex);
	if (quirk)
		printk(KERN_WARNING
		       "tx_isp_t23_recovered: SetOSDBlock %u: stored size above the channel limits, request ignored (stock)\n",
		       blk[0]);
	if (ret == -ERANGE) {
		/* stock: logged, nothing stored, and s_ctrl returns 0 */
		printk(KERN_WARNING
		       "tx_isp_t23_recovered: SetOSDBlock %u: block beyond the channel limits, request ignored (stock)\n",
		       blk[0]);
		return 0;
	}
	if (ret)
		return ret;
	return get ? regtrace_t23_copy_out(uptr, out, n) : 0;
}

/* ---- SwitchBin ----------------------------------------------------------- */

/*
 * SwitchBin (0x08000185): stock s_ctrl copies the 68 byte IMPISPBinAttr
 * { u32 enable, char bname[64] }, a zero enable logs and fails (-1), else
 * tisp_switch_bin loads the IQ bin (see tisp_switch_bin in the core).  The
 * name is terminated here (stock does not).  Host build only, device test
 * pending.
 */
static long t23x_switch_bin_request(uint32_t uptr, uint8_t *blk)
{
	long ret;

	ret = regtrace_t23_copy_in(blk, uptr, T23X_SWITCH_BIN_BYTES);
	if (ret)
		return ret;
	if (!t23x_le32_get(blk)) {
		printk(KERN_ERR "tx_isp_t23_recovered: SwitchBin: enable is 0\n");
		return -EINVAL;
	}
	blk[T23X_SWITCH_BIN_BYTES - 1U] = 0;
	return 0;
}

/* inside the tuning mutex (the generic route) */
static long t23x_switch_bin(uint32_t uptr)
{
	uint8_t blk[T23X_SWITCH_BIN_BYTES];
	long ret;

	ret = t23x_switch_bin_request(uptr, blk);
	if (ret)
		return ret;
	return (int32_t)tisp_switch_bin((uint32_t)(uintptr_t)blk);
}

/* from regtrace_isp_m0_ext_control: the file is read before the tuning mutex */
static long t23x_switch_bin_prelock(uint32_t uptr)
{
	uint8_t blk[T23X_SWITCH_BIN_BYTES];
	unsigned char *day, *night;
	long ret;

	ret = t23x_switch_bin_request(uptr, blk);
	if (ret)
		return ret;
	ret = regtrace_t23_switch_bin_prepare((const char *)blk + 4, &day,
					      &night);
	if (ret)
		return ret;
	mutex_lock(&regtrace_t23_tuning_mutex);
	t23_iq_lock();
	ret = regtrace_t23_switch_bin_commit(day, night);
	t23_iq_unlock();
	mutex_unlock(&regtrace_t23_tuning_mutex);
	return ret;
}

/* ---- SetWB_ALGO ---------------------------------------------------------- */

/*
 * SetWB_ALGO (0x0800000c, inline mode): stock tisp_s_awb_algo ->
 * tiziano_s_wb_algo stores the mode in the AWB light-source object
 * (_light_src + 76: 1 for mode 1, 0 for modes 0 and 2), logs "Can not
 * support this awb algo mode" for any other mode, and reprograms the four
 * AWB threshold registers (0xb028..0xb034).  The control always returns 0.
 * The same here: the flag is stored and t23x_awb_set_hardware_param
 * rewrites the thresholds (mode 1: whole range; modes 0 / 2: the IQ window
 * or the low-light window by ModeFlag, #1013).  The bin value comes back
 * with the next bank refresh, as in stock.  There is no getter in stock (-1).
 */
static long t23x_wb_algo_set(uint32_t mode)
{
	uint32_t flag = mode == 1U;

	if (mode > 2U) {
		printk(KERN_WARNING
		       "tx_isp_t23_recovered: SetWB_ALGO: Can not support this awb algo mode!!! (%u)\n",
		       mode);
		return 0;
	}
	memcpy(_light_src + 76, &flag, sizeof(flag));
	if (regtrace_t23_core_started && regtrace_t23_source_awb_stats_init)
		t23x_awb_set_hardware_param();
	return 0;
}

/* ---- AutoZoom ---------------------------------------------------------- */

/*
 * SetAutoZoom (stock apical_isp_autozoom_s_attr -> tisp_s_autozoom_control):
 * the channel record of the MSCA takes the crop window and the scaler
 * output (data handling in tx_isp_t23_tuning_ext.h), then the channel is
 * recomputed.  A channel that is running is reloaded the way the front
 * crop does it (same lock, same channel load, then the shadow latch); a
 * channel that is not running keeps the values for its next start.  The
 * channel start/stop paths are not touched.
 */
static long t23x_autozoom_set(uint32_t uptr)
{
	uint8_t blk[T23X_AUTOZOOM_BYTES];
	struct t23x_autozoom_req r;
	uint8_t next[56];
	unsigned long flags;
	uint8_t *cfg;
	long ret;
	int err;

	ret = regtrace_t23_copy_in(blk, uptr, sizeof(blk));
	if (ret)
		return ret;
	memcpy(&r, blk, sizeof(r));
	if (r.chan > 2U)
		return -EINVAL;
	cfg = msca + r.chan * 56U;
	spin_lock_irqsave(&regtrace_t23_msca_lock, flags);
	err = t23x_autozoom_apply(next, cfg,
				  t23x_le16_get(mscaler + r.chan * 2U),
				  t23x_le16_get(mscaler + (r.chan + 3U) * 2U),
				  &r, regtrace_t23_source_sensor_width,
				  regtrace_t23_source_sensor_height);
	if (!err) {
		memcpy(cfg, next, sizeof(next));
		if (cfg[0] && regtrace_t23_core_started)
			err = tisp_msca_chx_cfg_load(0, r.chan, (uintptr_t)cfg);
		system_reg_write(0xd010U, 1);
	}
	spin_unlock_irqrestore(&regtrace_t23_msca_lock, flags);
	return err;
}

/*
 * GetAutoZoom (stock apical_isp_autozoom_g_attr + tisp_g_autozoom_control):
 * the 36-byte IMPISPAutoZoom of the channel named in its first word comes
 * back from the channel record of the MSCA, the fields the Set writes: scaler
 * enable (+4), scaler output width/height (+0x20/+0x24), crop enable (+3),
 * crop window (+0x10, +0x14, +0x18, +0x1c).  The stock code answers a channel
 * above 2 with zeros; here it is refused like the Set (-EINVAL).
 */
static long t23x_autozoom_get(uint32_t uptr)
{
	uint8_t blk[T23X_AUTOZOOM_BYTES];
	unsigned long flags;
	uint8_t *cfg;
	uint32_t chan;
	long ret;

	ret = regtrace_t23_copy_in(blk, uptr, sizeof(blk));
	if (ret)
		return ret;
	chan = t23x_u32_get(blk);
	if (chan > 2U)
		return -EINVAL;
	cfg = msca + chan * 56U;
	spin_lock_irqsave(&regtrace_t23_msca_lock, flags);
	t23x_u32_put(blk + 4, cfg[4]);
	t23x_u32_put(blk + 8, t23x_u32_get(cfg + 0x20));
	t23x_u32_put(blk + 12, t23x_u32_get(cfg + 0x24));
	t23x_u32_put(blk + 16, cfg[3]);
	t23x_u32_put(blk + 20, t23x_u32_get(cfg + 0x10));
	t23x_u32_put(blk + 24, t23x_u32_get(cfg + 0x14));
	t23x_u32_put(blk + 28, t23x_u32_get(cfg + 0x18));
	t23x_u32_put(blk + 32, t23x_u32_get(cfg + 0x1c));
	spin_unlock_irqrestore(&regtrace_t23_msca_lock, flags);
	return regtrace_t23_copy_out(uptr, blk, sizeof(blk));
}

/* ---- Gamma ------------------------------------------------------------- */

#define T23X_CID_GAMMA 0x0800002bU
#define T23X_CID_FIXED_CONTRAST 0x08000102U

/*
 * SetGamma (stock tisp_s_Gamma): the 129-point curve goes to the active,
 * day and night banks and tiziano_gamma_lut.
 *
 * Beyond stock: the stock module leaves the LUT registers to the next
 * gamma refresh (day/night or custom-mode switch, stream start); here a
 * running core gets the curve at once, written by the same LUT writer the
 * refresh uses (tiziano_gamma_lut_parameter), under the tuning mutex that
 * also serialises the day/night refresh and stream start/stop, so a refresh
 * and this write never interleave.  A curve the refresh would refuse
 * (above 12 bit or falling) is rejected instead of stored.
 */
static long t23x_gamma(bool get, uint32_t uptr)
{
	uint16_t lut[T23X_GAMMA_BYTES / 2U];
	long ret;

	if (get) {
		memcpy(lut, tiziano_gamma_lut, sizeof(lut));
		return regtrace_t23_copy_out(uptr, lut, sizeof(lut));
	}
	ret = regtrace_t23_copy_in(lut, uptr, sizeof(lut));
	if (ret)
		return ret;
	if (t23x_gamma_valid(lut))
		return -EINVAL;
	tx_isp_gamma_plus_fix(&t23_gamma_plus_st);	/* #1163: a user curve stops the EV law */
	t23_sess_keep();	/* #2530 */
	t23x_tparams_put(T23X_TP_GAMMA, lut, sizeof(lut));
	memcpy(tiziano_gamma_lut, lut, sizeof(lut));
	if (regtrace_t23_source_gamma_tuning_init && regtrace_t23_core_started)
		tiziano_gamma_lut_parameter();
	return 0;
}

/* ---- WaitFrame --------------------------------------------------------- */

/*
 * Stock isp_frame_done_wait / isp_frame_done_wakeup: the core frame-done
 * interrupt (status bit 0) counts frames and wakes the waiters; the timeout
 * is passed to the scheduler as is (jiffies).  Stock clears one common
 * condition word, so a second waiter could take the wake-up of the first;
 * here every waiter waits for a count above its own start (openimp #2109).
 */
static DECLARE_WAIT_QUEUE_HEAD(t23x_frame_wq);
static DEFINE_SPINLOCK(t23x_frame_lock);
static uint64_t t23x_frame_cnt;
static uint32_t t23x_frame_seq;	/* low word of t23x_frame_cnt */

static void t23x_frame_done_wakeup(void)
{
	unsigned long flags;

	spin_lock_irqsave(&t23x_frame_lock, flags);
	t23x_frame_cnt++;
	t23x_frame_seq = (uint32_t)t23x_frame_cnt;
	spin_unlock_irqrestore(&t23x_frame_lock, flags);
	wake_up_interruptible(&t23x_frame_wq);
}

static long t23x_wait_frame(uint32_t uptr)
{
	uint32_t blk[T23X_WAIT_FRAME_BYTES / 4U];
	unsigned long flags;
	uint32_t start;
	uint64_t cnt;
	long wret;
	long ret;
	int cond;

	ret = regtrace_t23_copy_in(blk, uptr, sizeof(blk));
	if (ret)
		return ret;
	start = ACCESS_ONCE(t23x_frame_seq);
	/* a value beyond LONG_MAX (negative as long) would make the
	 * scheduler complain; it waits without a limit instead */
	wret = wait_event_interruptible_timeout(t23x_frame_wq,
						ACCESS_ONCE(t23x_frame_seq) != start,
						blk[0] > (uint32_t)LONG_MAX ?
						MAX_SCHEDULE_TIMEOUT :
						(long)blk[0]);
	spin_lock_irqsave(&t23x_frame_lock, flags);
	cnt = t23x_frame_cnt;
	cond = (uint32_t)cnt != start;
	spin_unlock_irqrestore(&t23x_frame_lock, flags);
	ret = t23x_wait_frame_result(wret, cond);
	memcpy(&blk[2], &cnt, sizeof(cnt));
	if (regtrace_t23_copy_out(uptr, blk, sizeof(blk)))
		return -EFAULT;
	return ret;
}

static long regtrace_t23_tuning_ext(bool get, uint32_t id, uint32_t *value)
{
	long ret;

	ret = t23x_ae_control(get, id, value);
	if (ret != -ENOIOCTLCMD)
		return ret;
	ret = t23x_awb_control(get, id, value);
	if (ret != -ENOIOCTLCMD)
		return ret;
	if (regtrace_t23_source_af) {
		switch (id) {
		case T23X_CID_AF_HIST:
			return get ? t23_af_hist_get(*value) : t23_af_hist_set(*value);
		case T23X_CID_AF_METRIC:
			return get ? t23_af_metric_get(*value) : -EINVAL;
		case T23X_CID_AF_WEIGHT:
			return get ? t23_af_weight_get(*value) : t23_af_weight_set(*value);
		case T23X_CID_AF_ZONE:
			return get ? t23_af_zone_get(*value) : -EINVAL;
		}
	}
	switch (id) {
	case T23X_CID_AUTO_ZOOM:
		return get ? t23x_autozoom_get(*value) : t23x_autozoom_set(*value);
	case T23X_CID_MASK_BLOCK:
		return t23x_mask_block(get, *value);
	case T23X_CID_DRAW_BLOCK:
	case T23X_CID_OSD_ATTR:
	case T23X_CID_OSD_BLOCK:
		return t23x_osd_draw(get, id, *value);
	case T23X_CID_SWITCH_BIN:
		return get ? -EINVAL : t23x_switch_bin(*value);
	case T23X_CID_WB_ALGO:
		return get ? -EINVAL : t23x_wb_algo_set(*value);
	case T23X_CID_GAMMA:
		return t23x_gamma(get, *value);
	case T23X_CID_FIXED_CONTRAST: {
		/* stock tisp_set_bcsh_fixed_contrast: 3 bytes {mode, y low,
		 * y high} -> tisp_bcsh_set_mjpeg_contrast + BCSH update */
		uint8_t fc[3];
		long ret2;

		if (get)
			return -EINVAL;
		ret2 = regtrace_t23_copy_in(fc, *value, sizeof(fc));
		if (ret2)
			return ret2;
		tisp_bcsh_set_mjpeg_contrast(0, fc[0], fc[1], fc[2]);
		return 0;
	}
	case T23X_CID_WAIT_FRAME:
		return get ? t23x_wait_frame(*value) : -EINVAL;
	default:
		return -ENOIOCTLCMD;
	}
}
