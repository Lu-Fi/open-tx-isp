// SPDX-License-Identifier: GPL-2.0
/*
 * T32 colour temperature fan-out in the driver (openimp #234), behind
 * t32_ported_paths bit 15 (T32_PP_CT).
 *
 * The vendor AWB ends every frame with event 11 (the colour temperature);
 * its handler tisp_ct_update (t32_ct_update, tx_isp_t32_dispatch.h, oracle
 * t32_dispatch_oracle) hands it to the blocks whose bypass bit (register
 * 0x40) is clear: tisp_ccm_ct_update, tisp_lsc_ct_update,
 * tisp_bcsh_ct_update, tisp_clm_ct_update.  Here, after each AWB frame
 * (t32_awbc_kick work), with force = keep = 0 (the vendor's event 11 leaves
 * those two words unset on its stack; the normal path is the one it takes
 * when they are not 1 / 0):
 *   - CCM: the state of tisp_ccm_init kept at stream-on (t32_ccm_start
 *     instead of t32_ccm_init), t32_ccm_ct_update (oracle t32_ccmf_oracle);
 *   - BCSH: the state of tisp_bcsh_init kept (t32_bcsh_start),
 *     t32_bcsh_ct_update (oracle t32_bcshf_oracle); its write request goes
 *     out right after (the vendor writes it from the frame end interrupt,
 *     tisp_bcsh_irq_frame_down = t32_bcsh_frame_done);
 *   - CLM: the state as tisp_clm_init leaves it (tables at 5000 K, zone code,
 *     threshold 1) built next to the one-shot t32_clm_init, then
 *     t32_clm_ct_update_st (tx_isp_t32_clmct.h, oracle t32_clmct_oracle);
 *   - LSC: tisp_lsc_ct_update (t32_lscct_ct_update, tx_isp_t32_lscct.h,
 *     oracle t32_lscct_oracle) on the LSC state and list of
 *     tx_isp_t32_lscct.c (also behind bit 19, T32_PP_LSCCT): a changed mesh
 *     goes into the LSC register list, which runs at the next LSC frame
 *     done interrupt.
 *
 * The AE EV (event 6) runs tisp_long_ev_update (t32_long_ev_update,
 * tx_isp_t32_blkrest.h, oracle t32_longev_oracle) here: the AWB part
 * (t32_awbc_ev, behind bit 14), CCM (t32_ccm_ev_update) and BCSH
 * (t32_bcsh_ev_update with x = the AE brightness word, its write request at
 * once) behind t32_ported_paths bit 16 (T32_PP_EV, on the states of bit 15).
 * Defog: tisp_defog_ev_update (tx_isp_t32_defogd.c, openimp #854).  Gamma, TMO and
 * WDR EV updates are not wired here.
 */
/* tx_isp_t32_blkrest.h first (its wake_up member vs the linux/wait.h macro) */
#include "tx_isp_t32_blkrest.h"
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/mutex.h>

#include "tx_isp_t32.h"
#include "tx_isp_t32_front.h"
#include "tx_isp_t32_ccm.h"
/* t32_bcsh_init is noinline in the kernel build and not used here (hw.c uses it) */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
unsigned int t32_csc_bin_mode;
module_param_named(csc_bin_mode, t32_csc_bin_mode, uint, 0644);
MODULE_PARM_DESC(csc_bin_mode, "colour space of BCSH / CLM: 0 (default) BT.601 as the stock module of 2026-02, 1 the one of the tuning bin as the stock module of 2026-06; at the next stream start");
#define T32_CSC_BIN_MODE	READ_ONCE(t32_csc_bin_mode)
#include "tx_isp_t32_bcsh.h"
#pragma GCC diagnostic pop
#include "tx_isp_t32_dispatch.h"
#include "tx_isp_t32_clmct.h"
#include "tx_isp_t32_iq.h"

extern u8 t32_data_d03a0[4];

int isp_printf(unsigned int level, const char *fmt, ...);

struct t32_ctup_drv_stats t32_ctup_stats;

static struct t32_ccm ccm;
static struct t32_bcsh bcsh;
static u8 *ccm_mem, *bcsh_mem;	/* section copy + knots behind it */
static bool ccm_on, bcsh_on, clm_on;
static struct t32_clm_ctx clm;
static u8 *clm_mem;
static int clm_m1[9];		/* the front end's RGB -> YCbCr matrix of the CSC mode (tisp_csc_api_get) */
static u64 ev_last[1];		/* tisp_long_ev_update's last EV (vendor dd678) */
static const u8 ev_pipe[T32_LEV_PIPE_STRIDE];	/* WDR byte of the pipe: read on the forced path only */
static struct t32_front_write ct_w[T32_CTUP_MAX_WRITES];
static DEFINE_MUTEX(ctup_lock);

static void ct_flush(int n)
{
	int i;

	/* the blocks do not know the size of ct_w: their largest lists fit (openimp #2185) */
	BUILD_BUG_ON(T32_CLM_MAX_WRITES > T32_CTUP_MAX_WRITES || T32_CCM_MAX_WRITES > T32_CTUP_MAX_WRITES ||
		     T32_BCSH_MAX_WRITES > T32_CTUP_MAX_WRITES);
	if (n <= 0)
		return;
	if (n > T32_CTUP_MAX_WRITES) {
		isp_printf(2, "tx-isp-t32: ct update write list overflow (%d)\n", n);
		return;
	}
	for (i = 0; i < n; i++)
		t32_hw_wr(ct_w[i].reg, ct_w[i].val);
	t32_ctup_stats.writes += n;
}

static u32 ct_rd(u32 ch, u32 reg) { (void)ch; return t32_hw_rd(reg); }
static void ct_wr(u32 ch, u32 reg, u32 val) { (void)ch; t32_hw_wr(reg, val); }

static void ct_ccm(u32 ch, u64 ct)
{
	(void)ch;
	if (ccm_on)
		ct_flush(t32_ccm_ct_update(&ccm, (u32)ct, ct_w));
}

static void ct_bcsh(u32 ch, u64 ct)
{
	(void)ch;
	if (!bcsh_on)
		return;
	t32_bcsh_ct_update(&bcsh, (u32)ct);
	ct_flush(t32_bcsh_frame_done(&bcsh, ct_w));
}

static void ct_clm(u32 ch, u64 ct)
{
	(void)ch;
	if (clm_on)
		ct_flush(t32_clm_ct_update_st(&clm, T32_CLMCT_THR, (u32)ct, ct_w));
}

static void ct_lsc(u32 ch, u64 ct)
{
	t32_lsc_drv_ct(ch, (u32)ct);
}

static void ct_none(u32 ch, u64 v) { (void)ch; (void)v; }
static void ct_none32(u32 ch, u32 v) { (void)ch; (void)v; }

static const struct t32_dispatch_ops ct_ops = {
	.reg_read = ct_rd,
	.reg_write = ct_wr,
	.ccm_ct_update = ct_ccm,
	.lsc_ct_update = ct_lsc,
	.bcsh_ct_update = ct_bcsh,
	.clm_ct_update = ct_clm,
	.gib_again_s_update = ct_none32,
	.dpc_s_gain_update = ct_none,
	.lsc_tgain_update_s = ct_none,
	.wdr_short_ev_update = ct_none,
};

/* one copy: the section (len bytes) and need bytes of the knots behind it */
static u8 *ct_copy(const u8 *sec, u32 len, u32 need, u32 avail)
{
	u8 *m;

	if (need > avail)
		return NULL;
	m = kmalloc(len + need, GFP_KERNEL);
	if (m)
		memcpy(m, sec, len + need);
	return m;
}

/* stream-on, CCM section (len bytes, then avail bytes of the bin): tisp_ccm_init keeping its state */
int t32_ctup_attach_ccm(const u8 *sec, u32 len, u32 avail)
{
	int n = -1;

	mutex_lock(&ctup_lock);
	ccm_on = false;
	kfree(ccm_mem);
	ccm_mem = len > 0x364 ? ct_copy(sec, len, (u32)sec[0x364] * 40U, avail) : NULL;
	memset(&ccm, 0, sizeof(ccm));	/* the vendor state is .bss */
	if (ccm_mem)
		n = t32_ccm_start(&ccm, ccm_mem, ccm_mem + len, (u32)sec[0x364] * 40U, ct_w);
	if (n > 0) {
		ct_flush(n);
		ccm_on = true;
	}
	mutex_unlock(&ctup_lock);
	return n < 0 ? -EINVAL : 0;
}

/* stream-on, BCSH section and the CSC section: tisp_bcsh_init keeping its state */
int t32_ctup_attach_bcsh(const u8 *sec, u32 len, u32 avail, const u8 *csc)
{
	int n = -1;

	mutex_lock(&ctup_lock);
	bcsh_on = false;
	kfree(bcsh_mem);
	bcsh_mem = len > 0x4af ? ct_copy(sec, len, (u32)sec[0x4af] * 40U, avail) : NULL;
	if (bcsh_mem)
		n = t32_bcsh_start(&bcsh, bcsh_mem, bcsh_mem + len, (u32)sec[0x4af] * 40U, csc, ct_w);
	if (n > 0) {
		ct_flush(n);
		bcsh_on = true;
	}
	mutex_unlock(&ctup_lock);
	return n < 0 ? -EINVAL : 0;
}

/*
 * tisp_set_brightness / _contrast / _saturation / _hue (tx_isp_core_ops_s_ctrl 0x92 / 0x95 / 0x94 / 0x81,
 * openimp #716): the byte into tisp_bcsh_api_set_* (ap[which], exposure forced, calc mode 0, write
 * request) on the block state of this stream; the request goes out at once, as the CT / EV paths here do
 * (the vendor writes it from tisp_bcsh_irq_frame_down).  which: 0 brightness, 1 contrast, 2 saturation,
 * 3 hue.  Without the state (before stream-on / block bypassed in the bin) nothing happens.
 */
void t32_ctup_bcsh_set(u32 ch, u32 which, u8 v)
{
	if (ch)
		return;
	mutex_lock(&ctup_lock);
	if (bcsh_on) {
		switch (which) {
		case 0: t32_bcsh_api_set_brightness(&bcsh, v); break;
		case 1: t32_bcsh_api_set_contrast(&bcsh, v); break;
		case 2: t32_bcsh_api_set_saturation(&bcsh, v); break;
		default: t32_bcsh_api_set_hue(&bcsh, v); break;
		}
		ct_flush(t32_bcsh_frame_done(&bcsh, ct_w));
	}
	mutex_unlock(&ctup_lock);
}

/*
 * tisp_set_csc_attr after tisp_csc_api_set (openimp #1808): tisp_bcsh_refresh_by_csc
 * (tisp_csc_api_get into ap + 44, the 8 bytes behind the 92 byte set kept) and
 * tisp_clm_refresh_by_csc on the block states of this stream; ap = the CSC set
 * tisp_csc_api_get returns.  The BCSH request goes out at once, as the other paths here.
 */
void t32_ctup_csc_refresh(u32 ch, const u8 *ap)
{
	u8 b[T32_BCSH_CSC_AP_BYTES];
	unsigned int n;

	if (ch)
		return;
	mutex_lock(&ctup_lock);
	if (bcsh_on) {
		memcpy(b, bcsh.ap + 44, sizeof(b));
		memcpy(b, ap, T32_CSC_API_BYTES);
		t32_bcsh_refresh_by_csc(&bcsh, b);
		ct_flush(t32_bcsh_frame_done(&bcsh, ct_w));
	}
	if (clm_on) {
		n = 0;
		t32_clm_refresh_by_csc(&clm, ap, clm_m1, ct_w, &n);
		ct_flush((int)n);
	}
	mutex_unlock(&ctup_lock);
}

/* stream-on, CLM section 20 (after the one-shot t32_clm_init): the block state tisp_clm_init leaves */
int t32_ctup_attach_clm(const u8 *sec, u32 len, u32 avail, u32 mode)
{
	u32 need = len > 0x23 ? (u32)sec[0x23] * (T32_CLM_ZONE_BYTES + T32_CLM_TABLE) : 0;
	int ret = -EINVAL;

	mutex_lock(&ctup_lock);
	clm_on = false;
	kfree(clm_mem);
	clm_mem = need ? ct_copy(sec, len, need, avail) : NULL;
	memset(&clm, 0, sizeof(clm));
	if (clm_mem) {
		clm.sec = clm_mem;
		clm.lut = clm_mem + len;
		clm.lutbytes = need;
		/* tisp_clm_init: ct 5000, zone 0xff, threshold 1, then the forced interp at 5000 K */
		clm.ct = T32_CLM_CT;
		clm.zone = T32_CLMCT_ZONE_INIT;
		/* tisp_csc_api_get: the CSC module's mode and matrices (the vendor has no CSC dn refresh) */
		clm.mode = mode < 6 ? mode : 0;
		memcpy(clm_m1, t32_csc_modes[clm.mode].m, sizeof(clm_m1));
		(void)t32_csc_inverse(clm.mode, clm.csc);
		(void)t32_clm_ct_interp(&clm, T32_CLMCT_THR, T32_CLM_CT, 1);	/* -1: tables kept, as the vendor */
		clm_on = true;
		ret = 0;
	}
	mutex_unlock(&ctup_lock);
	return ret;
}

/* one copy of a new bin's section and its knots: NULL when absent, too short or the knots missing */
static u8 *ct_dn_copy(const u8 *bin, u32 bytes, unsigned int idx, u32 need_sec, u32 cnt_off, u32 per,
		      u32 *len, u32 *knots)
{
	u32 off = t32_iq_section(bin, bytes, idx, len);

	if (!off || !T32_IQ_SEC_OK(*len, need_sec) || *len <= cnt_off)
		return NULL;
	*knots = (u32)bin[off + cnt_off] * per;
	if (!*knots)
		return NULL;
	return ct_copy(bin + off, *len, *knots, bytes - off - *len);
}

/*
 * lib_tisp_refresh_para's colour blocks (openimp #534) in the vendor order, on the states the ct / EV fan-out
 * keeps.  The vendor re-points each state at tparamsP + its offset, which tisp_bin_data_parse rewrote with the
 * new bin (section and the knot payload behind it); here a copy of the new section + knots replaces the old.
 *  - tisp_ccm_dn_params_refresh (vendor tx-isp-t32.ko 0x894c0): sec = tuning base + 0x7e40, byte 0x361 = 0,
 *    interp_by_ct (state ct, forced), interp_by_ev (state EV, forced), calc_para_refresh, write_reg(0).
 *  - tisp_clm_dn_params_refresh (0x8680c): sec = tuning base + 0xd608, tisp_csc_api_get, write_csc_para,
 *    tisp_clm_ct_interp(state ct +0x60, forced), write_lut (cfgMode 0), calc_para_refresh, write_reg.
 *  - tisp_bcsh_dn_params_refresh: sec = tuning base + 0xd154, get_new_para, interp_by_ev / _by_ct (state),
 *    calc_para_refresh(0), write request; the request goes out at once here (as the CT / EV paths do).
 * Returns the number of blocks refreshed.  A block without its state (not attached / bypassed) is skipped.
 */
int t32_ctup_dn_refresh(const u8 *bin, u32 bytes)
{
	u32 len = 0, need = 0;
	unsigned int n;
	int done = 0;
	u8 *m;

	mutex_lock(&ctup_lock);
	if (ccm_on && (m = ct_dn_copy(bin, bytes, T32_SEC_CCM, T32_CCM_SEC_BYTES, T32_CCM_SEC_KNOTS, 40, &len, &need))) {
		kfree(ccm_mem);
		ccm_mem = m;
		ccm.lut = m + len;
		ccm.lutbytes = need;
		ct_flush(t32_ccm_dn_params_refresh(&ccm, m - 0x7e40, ct_w));
		done++;
	}
	if (clm_on && (m = ct_dn_copy(bin, bytes, T32_SEC_CLM, T32_CLM_SEC_BYTES, T32_CLM_SEC_ZONES,
				      T32_CLM_ZONE_BYTES + T32_CLM_TABLE, &len, &need))) {
		kfree(clm_mem);
		clm_mem = m;
		clm.sec = m;
		clm.lut = m + len;
		clm.lutbytes = need;
		n = 0;
		t32_clm_csc_para(&clm, clm_m1, ct_w, &n);
		ct_flush((int)n);
		(void)t32_clm_ct_interp(&clm, T32_CLMCT_THR, clm.ct, 1);
		n = 0;
		t32_clm_lut(&clm, ct_w, &n);
		ct_flush((int)n);
		t32_clm_ratio((int)t32_tp_le16(clm.sec + T32_CLM_SEC_RNG0 + 2) - (int)t32_tp_le16(clm.sec + T32_CLM_SEC_RNG0),
			      &clm.ratio[0], &clm.shift[0]);
		t32_clm_ratio((int)t32_tp_le16(clm.sec + T32_CLM_SEC_RNG1 + 2) - (int)t32_tp_le16(clm.sec + T32_CLM_SEC_RNG1),
			      &clm.ratio[1], &clm.shift[1]);
		n = 0;
		t32_clm_regs(&clm, clm_m1, ct_w, &n);
		ct_flush((int)n);
		done++;
	}
	if (bcsh_on && (m = ct_dn_copy(bin, bytes, T32_SEC_BCSH, T32_BCSH_SEC_BYTES, T32_BCSH_SEC_KNOTS, T32_BCSH_KNOT_BYTES, &len, &need))) {
		kfree(bcsh_mem);
		bcsh_mem = m;
		bcsh.lut = m + len;
		bcsh.lutbytes = need;
		t32_bcsh_dn_params_refresh(&bcsh, 0, m - 0xd154);
		ct_flush(t32_bcsh_frame_done(&bcsh, ct_w));
		done++;
	}
	mutex_unlock(&ctup_lock);
	return done;
}

void t32_ctup_detach(void)
{
	mutex_lock(&ctup_lock);
	ccm_on = bcsh_on = clm_on = false;
	kfree(ccm_mem);
	kfree(bcsh_mem);
	kfree(clm_mem);
	ccm_mem = bcsh_mem = clm_mem = NULL;
	ev_last[0] = 0;
	mutex_unlock(&ctup_lock);
}

/* event 11 of the vendor AWB: tisp_ct_update(ch 0, ct, force 0, keep 0) */
void t32_ctup_run(u32 ct)
{
	if (!t32_pp_on(T32_PP_CT))
		return;
	mutex_lock(&ctup_lock);
	if (ccm_on || bcsh_on || clm_on || t32_lsc_drv_on()) {
		t32_ct_update(&ct_ops, 0, ct, 0, 0);
		t32_ctup_stats.runs++;
		t32_ctup_stats.ct = ct;
	}
	mutex_unlock(&ctup_lock);
}

/* ---- AE event 6: tisp_long_ev_update ---- */
static u32 ev_rd(u32 ch, u32 reg) { (void)ch; return t32_hw_rd(reg); }

static void ev_block(enum t32_lev_blk blk, u32 ch, u64 ev, u32 x, u32 y)
{
	switch (blk) {
	case T32_LEV_AWB:	/* tisp_awb_ev_update: the low word */
		t32_awbc_ev((u32)ev);
		return;
	case T32_LEV_CCM:
		if (ccm_on && t32_pp_on(T32_PP_EV))
			ct_flush(t32_ccm_ev_update(&ccm, (u32)ev, (u32)(ev >> 32), ct_w));
		return;
	case T32_LEV_BCSH:
		if (bcsh_on && t32_pp_on(T32_PP_EV)) {
			/* stock writes at the next frame end, with the colour temperature of this frame in it: ct_bcsh, or here (openimp #2750) */
			ct_flush(t32_bcsh_frame_done(&bcsh, ct_w));
			t32_bcsh_ev_update(&bcsh, (u32)ev, (u32)(ev >> 32), x, y);
		}
		return;
	case T32_LEV_DEFOG:	/* tisp_defog_ev_update(ch, ev lo, ev hi, x, y) (tx_isp_t32_defogd.c, #854) */
		if (t32_pp_on(T32_PP_EV))
			t32_defog_ev((u32)ev, (u32)(ev >> 32), x, y);
		return;
	case T32_LEV_TMO:	/* tisp_tmo_ev_update(ch, ev lo, ev hi, x) (tx_isp_t32_tmo.c, #1321) */
		t32_tmo_ev(ch, (u32)ev, (u32)(ev >> 32), x);
		return;
	case T32_LEV_GAMMA:	/* tisp_gamma_ev_update(ch, ev lo, ev hi) (tx_isp_t32_tisp.c, #1341) */
		if (t32_pp_on(T32_PP_EV))
			t32_pf_gamma_ev(ch, (u32)ev, (u32)(ev >> 32));
		return;
	default:		/* WDR: not wired here */
		return;
	}
}

static const struct t32_lev_ops ev_ops = { ev_rd, ev_block };

/* AE event 6 (handler words: EV lo / hi, brightness, 0): tisp_long_ev_update(ch 0, ev, x, y, 0, 0) */
void t32_ctup_ev(u32 lo, u32 hi, u32 x, u32 y)
{
	mutex_lock(&ctup_lock);
	t32_long_ev_update(&ev_ops, t32_data_d03a0, ev_last, ev_pipe, 0, lo | (u64)hi << 32, x, y, 0, 0);
	t32_ctup_stats.ev_runs++;
	mutex_unlock(&ctup_lock);
}
