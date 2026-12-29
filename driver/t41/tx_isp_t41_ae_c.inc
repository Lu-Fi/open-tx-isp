/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T41 vendor AE (t41_vendor_ae=1): the functions of the H20250310a AE chain that are rewritten into readable C
 * (openimp #539 / #1480).  Each one replaces its register-form translation in tx_isp_t41_vae_gen.inc and is
 * proven against it and the vendor module with tools/ko_emu/oracle_t41_vae_direct_1480.py (same results in
 * every AE object, fewer instructions).  tools/t41_vae/c_functions.txt lists them.
 *
 * Rules of this file:
 * - same arithmetic as the vendor instruction for instruction where it matters: 32-bit wrap, unsigned/signed
 *   divide, shift counts masked like the CPU does (& 31, & 63);
 * - a divide by zero gives 0 and a "vendor AE guard" note (the vendor traps), see t41ae_udiv();
 * - callers outside this file (tx_isp_t41_vae.h, tx_isp_t41_recovered.c, the sensor_ctrl_main table) reach a function
 *   here through the small register-form entry vae_<name>() at the end of the file (o32 argument words).
 * Included by tx_isp_t41_vae_gen.inc after its prototypes.
 */

#define T41_AE_ZONES	15	/* statistics grid: at most 15 x 15 zones, arrays are always 15 wide */

/* one step of the exposure list (tisp_ae_ev_list_alloc_calc) */
struct t41_vae_list_entry {
	u32 it;			/* bank: integration time in microseconds; cache: in lines */
	u32 again;
	u32 dgain;
	u32 rsv;
};

/* AE tuning bank: ae_info[ch] word 0, 2320 bytes.  Only the fields used by the functions below are named. */
struct t41_vae_bank {
	u64 short_ev[T41_AE_ZONES];	/* 0x000: short exposure value per entry of the target table (short_by_ratio == 0) */
	u64 ev_work[T41_AE_ZONES];	/* 0x078: target table of this frame, exposure values (written by tisp_ae_tune) */
	u64 short_ev_work[T41_AE_ZONES];	/* 0x0f0: short_ev scaled for this frame, never 0 (written by tisp_ae_short_expt) */
	u64 start_ev;		/* 0x168: exposure value of the first frame (<< 10) */
	u8 rsv_170[0x1b8 - 0x170];
	u32 user_min[4];	/* 0x1b8: exposure limits asked for: integration time, analog gain, -, digital gain; */
	u32 user_max[4];	/* 0x1c8: used when the matching min_en / max_en byte is 1, and replaced by the limits in use */
	u32 user_min_short[4];	/* 0x1d8: the same for the short exposure */
	u32 user_max_short[4];	/* 0x1e8 */
	u8 rsv_1f8[0x208 - 0x1f8];
	u32 luma_work[T41_AE_ZONES];	/* 0x208: target table of this frame, target luma (written by tisp_ae_tune) */
	u8 rsv_244[0x258 - 0x244];
	struct t41_vae_list_entry ev_list[T41_AE_ZONES];	/* 0x258: exposure list */
	u8 rsv_348[0x384 - 0x348];
	u8 list_short[256];	/* 0x384: copied to the cache in WDR mode (tisp_ae_par_update_trig) */
	u8 rsv_484[0x4c4 - 0x484];
	u16 short_by_ratio;	/* 0x4c4: not 0 = short exposure value = long one / short_ratio; 0 = from the short_ev table */
	u16 short_ratio;	/* 0x4c6: long / short exposure ratio; always used for the start value of the short exposure */
	u16 short_ag_fixed;	/* 0x4c8: 1 = the short analog gain is the long one (limits too); tisp_ae_short_ev_alloc leaves it alone */
	u8 rsv_4ca[0x4da - 0x4ca];
	u8 min_en[4];		/* 0x4da: 1 = user_min[i] counts */
	u8 max_en[4];		/* 0x4de */
	u8 min_en_short[4];	/* 0x4e2 */
	u8 max_en_short[4];	/* 0x4e6 */
	u8 rsv_4ea[4];
	u8 roi_weight[T41_AE_ZONES][T41_AE_ZONES];	/* 0x4ee: 0..8 per zone */
	u8 rsv_5cf;
	u64 target_ev[T41_AE_ZONES];	/* 0x5d0: target table, exposure values */
	u32 rsv_648;
	u32 limit_frames;	/* 0x64c: more frames than this at the end of the exposure range: the AE counts as stable */
	u8 rsv_650[0x664 - 0x650];
	u32 speed_sel1;		/* 0x664: convergence speed argument when speed_sel == 1 (low 16 bits) */
	u32 speed_other;	/* 0x668: convergence speed argument otherwise (low 16 bits) */
	u32 rsv_66c;
	u32 apply_delay;	/* 0x670: frames until a sensor setting shows in the picture (low 16 bits, signed) */
	u32 flicker_hz;		/* 0x674: mains frequency; the light flickers at twice this */
	u32 fps;		/* 0x678: frame rate to ask the sensor for (fix_pos fraction bits), see t41ae_set_sensor_fps() */
	u32 fps_max_code;	/* 0x67c: frame rate limits as the sensor takes them, (2 * numerator) << 16 | 2 */
	u32 fps_min_code;	/* 0x680 */
	u8 rsv_684[0x68c - 0x684];
	u32 comp_en;		/* 0x68c: 1 = bright-band gain and histogram compensation of the mean */
	u32 hist_high_bin;	/* 0x690: bins above this one count as highlights */
	u32 hist_high_thr;	/* 0x694: highlight pixels above this allow a band state change (luma >= target) */
	u32 hist_low_bins;	/* 0x698: this many bins from 0 count as shadows */
	u32 hist_low_thr;	/* 0x69c: shadow pixels above this allow a band state change (luma < target) */
	u8 rsv_6a0[0x6c0 - 0x6a0];
	u32 fix_pos;		/* 0x6c0: fraction bits of the AE fixed-point values (low 16 bits) */
	u32 ev_list_en;		/* 0x6c4: 1 = split the exposure with tisp_ae_ev_list_alloc_calc */
	u32 list_unlimited;	/* 0x6c8: not 0 = tisp_ae_par_calc leaves the exposure list of the cache outside the limits */
	u8 rsv_6cc[0x70a - 0x6cc];
	u16 zone_rows;		/* 0x70a */
	u16 rsv_70c;
	u16 zone_cols;		/* 0x70e */
	u16 rsv_710;
	u16 hist_knee;		/* 0x712: histogram compensation starts at 2/3 of this bin */
	u8 rsv_714[0x75c - 0x714];
	u16 speed_down;		/* 0x75c: start value of the convergence speed towards darker */
	u16 speed_up;		/* 0x75e: ... towards brighter */
	u16 min_step;		/* 0x760: smallest exposure step, / 1024 */
	u16 up_square_thr;	/* 0x762: brighter: luma error up to this is squared */
	u16 down_square_thr;	/* 0x764: darker: luma error below this is squared */
	u16 stable_ratio_hi;	/* 0x766: stable ends when target / luma leaves ]lo, hi[ */
	u16 stable_ratio_lo;	/* 0x768 */
	u16 tol_below;		/* 0x76a: luma within target - below .. target + above is stable */
	u16 tol_above;		/* 0x76c */
	u16 target_luma[T41_AE_ZONES];	/* 0x76e: target table, target luma */
	u8 rsv_78c[0x7a0 - 0x78c];
	u16 speed_sel;		/* 0x7a0: 1 = anti-flicker: integration times from the deflicker table (and speed_sel1) */
	u16 deflick_short;	/* 0x7a2: below one flicker period: 0 = any time, 1 = one period, else see deflick_luma */
	u16 deflick_luma;	/* 0x7a4: one period x deflick_luma / target luma is the longest time below one period */
	u8 rsv_7a6[0x7ac - 0x7a6];
	u16 band_down_lo;	/* 0x7ac: band state thresholds, see t41ae_band_state() */
	u16 band_up_lo;		/* 0x7ae */
	u16 band_down_hi;	/* 0x7b0 */
	u16 band_up_hi;		/* 0x7b2 */
	u16 band_gain;		/* 0x7b4: gain of the bright band (numerator) */
	u16 hist_gain;		/* 0x7b6: gain of the histogram compensation (numerator) */
	u16 gain_den;		/* 0x7b8: denominator of both gains */
	u8 rsv_7ba[0x7c4 - 0x7ba];
	u16 target_scale_en;	/* 0x7c4: 1 = scale the target table */
	u16 target_scale;	/* 0x7c6: / 128, exposure values and luma */
	u16 target_luma_scale;	/* 0x7c8: luma only */
	u16 short_ev_scale;	/* 0x7ca: / 128, the short_ev table (with target_scale_en) */
	u8 rsv_7cc[0x7d4 - 0x7cc];
	u16 target_luma_weight[T41_AE_ZONES];	/* 0x7d4: luma only, per table entry; both together / 16384 */
	u8 rsv_7f2[0x82e - 0x7f2];
	u8 zone_weight[T41_AE_ZONES][T41_AE_ZONES];	/* 0x82e: metering weight per zone */
	u8 rsv_90f[2320 - 0x90f];
};

/* exposure of a custom AE library (tx_isp_set_ae_algo_handle: words 4..11 of the ioctl block); gains are x.10 fixed point */
struct t41_vae_custom_expo {
	u32 it;			/* integration time, lines */
	u32 again;
	u32 dgain;
	u32 isp_dgain;
	u32 it_short;		/* second exposure, only used when the WDR word of ae_info[ch] is 1 */
	u32 again_short;
	u32 dgain_short;
	u32 isp_dgain_short;
};

/* AE statistics and state: ae_info[ch] word 1, 9752 bytes. */
struct t41_vae_state {
	u32 hist[256];						/* 0x000: luma histogram */
	u8 rsv_400[0x800 - 0x400];
	u32 zone_sum[3][T41_AE_ZONES][T41_AE_ZONES];		/* 0x800: luma sum per zone, bright band first */
	u32 zone_cnt[2][T41_AE_ZONES][T41_AE_ZONES];		/* 0x128c: pixels per zone in the bright band, 0x1610: in the second band */
	u8 rsv_1994[0x1d18 - 0x1994];
	u32 bv_sum[3];						/* 0x1d18 */
	u8 rsv_1d24[0x1d30 - 0x1d24];
	u64 evt_ev;		/* 0x1d30: custom AE: what the last event of each kind carried (tisp_ae_algo_handle) */
	u64 evt_tgain;		/* 0x1d38: log2, 16.16 */
	u64 evt_again;		/* 0x1d40: log2, 16.16 */
	u64 rsv_1d48;
	u64 evt_ev_short;	/* 0x1d50 */
	u64 evt_tgain_short;	/* 0x1d58: log2, 16.16 */
	u64 evt_again_short;	/* 0x1d60: log2, 16.16 */
	u8 rsv_1d68[0x1d70 - 0x1d68];
	u32 lim_min[4];		/* 0x1d70: what the sensor can do: integration time, analog gain, sensor digital gain, */
	u32 lim_max[4];		/* 0x1d80: ISP digital gain (gains x.10) */
	u32 lim_min_short[4];	/* 0x1d90 */
	u32 lim_max_short[4];	/* 0x1da0 */
	u8 rsv_1db0[0x1dc0 - 0x1db0];
	u32 cur_it;		/* 0x1dc0: exposure the sensor has: integration time, analog gain, digital gain; */
	u32 cur_again;		/* 0x1dc4: EV = (cur_it << fix_pos) * cur_again * cur_dgain */
	u32 rsv_1dc8;
	u32 cur_dgain;		/* 0x1dcc */
	u32 cur_it_short;	/* 0x1dd0: the same for the short exposure */
	u32 cur_again_short;	/* 0x1dd4 */
	u32 rsv_1dd8;
	u32 cur_dgain_short;	/* 0x1ddc */
	u32 zone_mean[T41_AE_ZONES][T41_AE_ZONES];		/* 0x1de0: mean luma per zone */
	u16 stat_w;		/* 0x2164: stat_w x stat_h = pixels the histogram counts */
	u16 stat_h;		/* 0x2166 */
	u16 rsv_2168;
	u16 frame_lines;	/* 0x216a: lines per frame at the current frame rate */
	u16 par_h72;		/* 0x216c: tisp_par_info + ch * 160 + 72 (the word before frame_lines there) */
	u8 rsv_216e[0x2176 - 0x216e];
	u16 started;		/* 0x2176: 0 until the first tisp_ae_tune */
	u16 stable;		/* 0x2178: luma is at the target, exposure is kept */
	u16 target;		/* 0x217a: target luma */
	u16 tuned_luma;		/* 0x217c: luma of the last tisp_ae_tune */
	u16 band_state;		/* 0x217e: 0, 1 or 2, result of tisp_ae_tune */
	u16 list_n;		/* 0x2180: first entry of the cache's exposure list whose successor has the same EV; 15 = none */
	u8 rsv_2182[0x21a0 - 0x2182];
	struct t41_vae_custom_expo real;			/* 0x21a0: custom AE: the exposure the sensor realized */
	u8 rsv_21c0[0x21e8 - 0x21c0];
	u32 line_us;		/* 0x21e8: microseconds per line (fix_pos fraction bits) */
	u32 slow_max_it;	/* 0x21ec: longest integration time at the lowest frame rate (bank.fps_min_code) */
	u32 base_max_it;	/* 0x21f0: longest integration time at the frame rate the sensor started with */
	u32 base_fps;		/* 0x21f4: that frame rate (cache.cur_fps when the AE was set up) */
	u32 rsv_21f8;
	u16 zone_h[T41_AE_ZONES];				/* 0x21fc: zone height in pixels, per row */
	u16 zone_w[T41_AE_ZONES];				/* 0x221a: zone width in pixels, per column */
	union {
		u16 luma_hist[256];				/* 0x2238: metered luma of the last frames, newest last */
		struct {
			u16 rsv_2238[255];
			u16 metered_luma;			/* 0x2436: mean luma tisp_ae_tune worked on */
		};
	};
	u16 deflick_it[120];	/* 0x2438: integration time (lines) of 1, 2, .. flicker periods; padded with the last one */
	u8 rsv_2528[0x2609 - 0x2528];
	u8 keep_cfg[9];		/* 0x2609: copied to cache.keep by tisp_ae_par_update_trig */
	u8 deflick_n;		/* 0x2612: index of the last entry that fits into the longest frame */
	u8 rsv_2613;
	u32 bv;							/* 0x2614: brightness value, 16.16 log2 */
};

/* AE working values: ae_cache[ch], 1672 bytes. */
struct t41_vae_cache {
	u64 ev_delay[10];	/* 0x000: delay lines of the applied exposure, newest first: exposure value, */
	u64 list_ev[16];	/* 0x050: exposure value of each entry of list[], before the limits */
	u8 rsv_0d0[0xf8 - 0xd0];
	u32 again_delay[10];	/* 0x0f8: analog gain, */
	u32 dgain_delay[10];	/* 0x120: digital gain, */
	u32 tgain_delay[10];	/* 0x148: analog x digital gain */
	u32 ev_short_delay[10];	/* 0x170: the same for the short exposure */
	u8 rsv_198[0x1e8 - 0x198];
	u32 dgain_short_delay[10];	/* 0x1e8 */
	u32 tgain_short_delay[10];	/* 0x210 */
	u8 rsv_238[0x240 - 0x238];
	u32 expo[4];		/* 0x240: exposure factors; [0] << 10, [1] and [3] multiply to the current EV */
	u32 expo_short[4];	/* 0x250: the same for the short exposure */
	u32 min_it;		/* 0x260: limits in use (sensor and user limits together, tisp_ae_sensor_par_ctrls_update) */
	u32 min_again;		/* 0x264 */
	u32 min_sensor_dgain;	/* 0x268 */
	u32 min_dgain;		/* 0x26c */
	u32 max_it;		/* 0x270: longest integration time at the current frame rate */
	u32 max_again;		/* 0x274 */
	u32 max_sensor_dgain;	/* 0x278 */
	u32 max_dgain;		/* 0x27c */
	u32 min_it_short;	/* 0x280: the same for the short exposure */
	u32 min_again_short;	/* 0x284 */
	u32 min_sensor_dgain_short;	/* 0x288 */
	u32 min_dgain_short;	/* 0x28c */
	u32 max_it_short;	/* 0x290 */
	u32 max_again_short;	/* 0x294 */
	u32 max_sensor_dgain_short;	/* 0x298 */
	u32 max_dgain_short;	/* 0x29c */
	u32 rsv_2a0;
	struct t41_vae_list_entry list[16];	/* 0x2a4: exposure list: [0] = the lower limits, [1..15] = bank.ev_list in lines */
	u8 rsv_3a4[0x4a0 - 0x3a4];
	u32 limit_count;	/* 0x4a0: frames in a row at the end of the exposure range (anti-flicker) */
	u8 rsv_4a4[0x4ec - 0x4a4];
	u32 cur_fps;		/* 0x4ec */
	u32 fps_min;		/* 0x4f0: limits of bank.fps */
	u32 fps_max;		/* 0x4f4 */
	union {
		u8 keep[9];	/* 0x4f8: from state.keep_cfg */
		struct {
			u8 rsv_4f8[3];
			u8 keep_dgain;		/* 0x4fb: not 0 = the digital gain does not follow the analog gain the sensor realized */
			u8 rsv_4fc[3];
			u8 keep_dgain_short;	/* 0x4ff */
			u8 keep_dgain_all;	/* 0x500 */
		};
	};
	u8 retune;		/* 0x501: not 0 = tune every frame, never stable */
	u8 retune_seen;		/* 0x502: a frame ran with retune set; retune is cleared after it */
	u8 rsv_503;
	u32 bv_div;		/* 0x504 */
	u32 rsv_508;
	u8 fixed_target;	/* 0x50c: target luma while bv_mix_en is set, kept in 10..200 */
	u8 bv_mix_en;		/* 0x50d: mix the zone mean with the BV mean */
	u8 rsv_50e[2];
	u32 ev_hist[20];	/* 0x510: last exposure values, ev_hist_len used, newest last */
	u32 mix_hist[31];	/* 0x560: bv_mix_en of the last frames that changed the exposure, newest last */
	u8 rsv_5dc[0x5ec - 0x5dc];
	u32 bv_mix_mode;	/* 0x5ec: 1 = tisp_ae_roi_point switches bv_mix_en on, anything else: off */
	u32 zone_mean;		/* 0x5f0: weighted zone mean of the frame */
	u32 bv_mean;		/* 0x5f4 */
	u32 mix_w_zone;		/* 0x5f8 */
	u32 mix_w_bv;		/* 0x5fc */
	u32 ev_hist_len;	/* 0x600 */
	u8 rsv_604[0x67c - 0x604];
	u32 flicker;		/* 0x67c: decision of the flicker detector */
	u8 start_frames;	/* 0x680: this many frames still report the start exposure value */
	u8 start_frames_short;	/* 0x681 */
	u8 rsv_682[1672 - 0x682];
};

/* BV reference table: ae_info[ch] word 2, 452 bytes. */
struct t41_vae_bv_ref {
	u8 rsv_000[0x40];
	u32 ev[16];		/* 0x40: exposure value of the reference point */
	u32 lux[16];		/* 0x80: its brightness, BV base = log2(lux * 64 / 68) + 24 */
	u32 luma[16];		/* 0xc0: its metered luma */
	u8 rsv_100[452 - 0x100];
};

/* one entry of ae_ceguang (metering points derived from the BV reference table) */
struct t41_vae_meter_point {
	u32 ev;
	u32 bv_base;		/* 16.16 */
	u32 luma;
};

/* flicker detector history: fliker_info, 10864 bytes */
#define T41_AE_NZONES	(T41_AE_ZONES * T41_AE_ZONES)
struct t41_vae_fliker {
	s32 frame;			/* 1..10; frame % 10 == 0 restarts the window */
	s32 prev[T41_AE_NZONES];	/* zone luma (x16) of the frame before */
	s32 cur[T41_AE_NZONES];
	s32 rsv[T41_AE_NZONES];
	s32 diff[9][T41_AE_NZONES];	/* frame-to-frame differences of one window, clamped to +-2000 */
	s32 level;			/* flicker level the decision uses */
	s32 flicker;			/* decision, copied to the AE cache */
	s32 history[10];		/* levels of the last windows, newest first */
	s32 vote[3];
};

/* flicker detector constants: fliker_para */
struct t41_vae_fliker_para {
	s32 level_thr;		/* level >= this: flicker */
	s32 stable_tol;		/* history counts as stable within this */
	s32 strong_zones;	/* strongest zones of a row that are averaged */
	s32 history_len;
};

#define T41AE_AT(type, field, off) _Static_assert(offsetof(struct type, field) == (off), #type "." #field)
T41AE_AT(t41_vae_bank, roi_weight, 0x4ee); T41AE_AT(t41_vae_bank, comp_en, 0x68c); T41AE_AT(t41_vae_bank, fix_pos, 0x6c0);
T41AE_AT(t41_vae_bank, zone_rows, 0x70a); T41AE_AT(t41_vae_bank, zone_cols, 0x70e); T41AE_AT(t41_vae_bank, hist_knee, 0x712);
T41AE_AT(t41_vae_bank, band_gain, 0x7b4); T41AE_AT(t41_vae_bank, gain_den, 0x7b8); T41AE_AT(t41_vae_bank, zone_weight, 0x82e);
T41AE_AT(t41_vae_state, zone_sum, 0x800); T41AE_AT(t41_vae_state, zone_cnt, 0x128c); T41AE_AT(t41_vae_state, bv_sum, 0x1d18);
T41AE_AT(t41_vae_state, zone_mean, 0x1de0); T41AE_AT(t41_vae_state, zone_h, 0x21fc); T41AE_AT(t41_vae_state, zone_w, 0x221a);
T41AE_AT(t41_vae_cache, bv_div, 0x504); T41AE_AT(t41_vae_cache, bv_mix_en, 0x50d); T41AE_AT(t41_vae_cache, zone_mean, 0x5f0);
T41AE_AT(t41_vae_cache, mix_w_bv, 0x5fc); T41AE_AT(t41_vae_cache, expo, 0x240); T41AE_AT(t41_vae_cache, flicker, 0x67c);
T41AE_AT(t41_vae_state, metered_luma, 0x2436); T41AE_AT(t41_vae_state, bv, 0x2614); T41AE_AT(t41_vae_bv_ref, luma, 0xc0);
T41AE_AT(t41_vae_bank, ev_work, 0x78); T41AE_AT(t41_vae_bank, start_ev, 0x168); T41AE_AT(t41_vae_bank, luma_work, 0x208);
T41AE_AT(t41_vae_bank, target_ev, 0x5d0); T41AE_AT(t41_vae_bank, speed_sel1, 0x664); T41AE_AT(t41_vae_bank, hist_high_bin, 0x690);
T41AE_AT(t41_vae_bank, ev_list_en, 0x6c4); T41AE_AT(t41_vae_bank, speed_down, 0x75c); T41AE_AT(t41_vae_bank, target_luma, 0x76e);
T41AE_AT(t41_vae_bank, speed_sel, 0x7a0); T41AE_AT(t41_vae_bank, band_down_lo, 0x7ac); T41AE_AT(t41_vae_bank, target_scale_en, 0x7c4);
T41AE_AT(t41_vae_bank, target_luma_weight, 0x7d4); T41AE_AT(t41_vae_state, cur_it, 0x1dc0); T41AE_AT(t41_vae_state, started, 0x2176);
T41AE_AT(t41_vae_state, band_state, 0x217e); T41AE_AT(t41_vae_state, luma_hist, 0x2238); T41AE_AT(t41_vae_cache, retune, 0x501);
T41AE_AT(t41_vae_cache, fixed_target, 0x50c); T41AE_AT(t41_vae_cache, ev_hist, 0x510); T41AE_AT(t41_vae_cache, mix_hist, 0x560);
T41AE_AT(t41_vae_cache, ev_hist_len, 0x600);
T41AE_AT(t41_vae_state, evt_ev, 0x1d30); T41AE_AT(t41_vae_state, evt_again_short, 0x1d60); T41AE_AT(t41_vae_state, real, 0x21a0);
T41AE_AT(t41_vae_bank, fps, 0x678); T41AE_AT(t41_vae_state, frame_lines, 0x216a); T41AE_AT(t41_vae_cache, expo_short, 0x250);
T41AE_AT(t41_vae_cache, max_dgain, 0x27c); T41AE_AT(t41_vae_cache, max_dgain_short, 0x29c); T41AE_AT(t41_vae_cache, cur_fps, 0x4ec);
T41AE_AT(t41_vae_cache, keep_dgain, 0x4fb); T41AE_AT(t41_vae_cache, keep_dgain_all, 0x500);
T41AE_AT(t41_vae_bank, short_ratio, 0x4c6); T41AE_AT(t41_vae_bank, apply_delay, 0x670); T41AE_AT(t41_vae_cache, again_delay, 0xf8);
T41AE_AT(t41_vae_cache, ev_short_delay, 0x170); T41AE_AT(t41_vae_cache, tgain_short_delay, 0x210); T41AE_AT(t41_vae_cache, start_frames, 0x680);
T41AE_AT(t41_vae_state, cur_dgain_short, 0x1ddc);
T41AE_AT(t41_vae_bank, flicker_hz, 0x674); T41AE_AT(t41_vae_state, deflick_it, 0x2438); T41AE_AT(t41_vae_state, deflick_n, 0x2612);
T41AE_AT(t41_vae_cache, retune_seen, 0x502);
T41AE_AT(t41_vae_fliker, level, 0xa8d * 4); T41AE_AT(t41_vae_fliker, vote, 0xa99 * 4);
T41AE_AT(t41_vae_bank, short_ev_work, 0xf0); T41AE_AT(t41_vae_bank, short_by_ratio, 0x4c4); T41AE_AT(t41_vae_bank, short_ev_scale, 0x7ca);
T41AE_AT(t41_vae_bank, user_min, 0x1b8); T41AE_AT(t41_vae_bank, ev_list, 0x258); T41AE_AT(t41_vae_bank, list_short, 0x384);
T41AE_AT(t41_vae_bank, min_en, 0x4da); T41AE_AT(t41_vae_bank, fps_max_code, 0x67c); T41AE_AT(t41_vae_bank, list_unlimited, 0x6c8);
T41AE_AT(t41_vae_state, lim_min, 0x1d70); T41AE_AT(t41_vae_state, par_h72, 0x216c); T41AE_AT(t41_vae_state, list_n, 0x2180);
T41AE_AT(t41_vae_state, line_us, 0x21e8); T41AE_AT(t41_vae_state, keep_cfg, 0x2609); T41AE_AT(t41_vae_cache, list_ev, 0x50);
T41AE_AT(t41_vae_cache, min_it, 0x260); T41AE_AT(t41_vae_cache, min_it_short, 0x280); T41AE_AT(t41_vae_cache, list, 0x2a4);
T41AE_AT(t41_vae_cache, keep, 0x4f8); T41AE_AT(t41_vae_cache, keep_dgain_all, 0x500);
T41AE_AT(t41_vae_bank, limit_frames, 0x64c); T41AE_AT(t41_vae_bank, deflick_luma, 0x7a4); T41AE_AT(t41_vae_cache, limit_count, 0x4a0);
T41AE_AT(t41_vae_state, stat_w, 0x2164);
T41AE_AT(t41_vae_cache, bv_mix_mode, 0x5ec);
T41AE_AT(t41_vae_state, slow_max_it, 0x21ec); T41AE_AT(t41_vae_state, zone_h, 0x21fc);
_Static_assert(sizeof(struct t41_vae_bank) == 2320 && sizeof(struct t41_vae_state) == 9752 && sizeof(struct t41_vae_cache) == 1672,
	       "T41 AE block sizes");
_Static_assert(sizeof(struct t41_vae_bv_ref) == 452 && sizeof(struct t41_vae_fliker) == 10864, "T41 AE block sizes 2");

/* ae_info[ch] points at three words: bank, state, third block */
static inline struct t41_vae_bank *t41ae_bank(u32 ch)
{
	return (struct t41_vae_bank *)(uintptr_t)((u32 *)(uintptr_t)ae_info[ch])[0];
}
static inline struct t41_vae_state *t41ae_state(u32 ch)
{
	return (struct t41_vae_state *)(uintptr_t)((u32 *)(uintptr_t)ae_info[ch])[1];
}
static inline struct t41_vae_bv_ref *t41ae_bv_ref(u32 ch)
{
	return (struct t41_vae_bv_ref *)(uintptr_t)((u32 *)(uintptr_t)ae_info[ch])[2];
}
static inline struct t41_vae_cache *t41ae_cache(u32 ch)
{
	return (struct t41_vae_cache *)(uintptr_t)((u32 *)(void *)ae_cache)[ch];
}

/* x / y; y == 0 gives 0 and one guard note (site = vendor .text offset of the function) */
static inline u32 t41ae_udiv(u32 x, u32 y, u32 site)
{
	return (u32)vae_divu(x, y, site);
}

/* call a function that is still in register form: o32 caller frame (4 home slots + 4 stack argument words) */
static inline u64 t41ae_lifted(vae_fn_t fn, u32 w0, u32 w1, u32 w2, u32 w3)
{
	u32 frame[8] __aligned(8);

	return vae_call((u32)(uintptr_t)fn, w0, w1, w2, w3, (u32)(uintptr_t)frame, 0);
}

/* the same with o32 stack arguments (5th .. 8th argument word) */
static inline u64 t41ae_lifted_stk(vae_fn_t fn, u32 w0, u32 w1, u32 w2, u32 w3, u32 stk4, u32 stk5, u32 stk6, u32 stk7)
{
	u32 frame[8] __aligned(8);

	frame[4] = stk4;
	frame[5] = stk5;
	frame[6] = stk6;
	frame[7] = stk7;
	return vae_call((u32)(uintptr_t)fn, w0, w1, w2, w3, (u32)(uintptr_t)frame, 0);
}

/* ---- fixed-point helpers ---- */

/* a * b with pos fraction bits, 32-bit wrap (vendor fix_point_mult2_32).  pos == 0: the mask is all ones. */
static u32 t41ae_fix_mult2_32(u32 pos, u32 a, u32 b)
{
	u32 sh = pos & 31;
	u32 mask = 0xffffffffU >> ((0U - pos) & 31);
	u32 ah = a >> sh, bh = b >> sh;
	u32 al = a & mask, bl = b & mask;

	return ((ah * bh) << sh) + al * bh + ah * bl + ((al * bl) >> sh);
}

/* vendor fix_point_mult3_32 */
static u32 t41ae_fix_mult3_32(u32 pos, u32 a, u32 b, u32 c)
{
	return t41ae_fix_mult2_32(pos, t41ae_fix_mult2_32(pos, a, b), c);
}

/* num / den with pos fraction bits (vendor fix_point_div_32): integer part by divide, fraction by long division;
 * a remainder that equals the divisor ends the division with a one bit (vendor quirk, kept). */
/* openimp #1501: a zero divisor notes addr = 0x1501 << 12 | the source line of the call (t41ae_fix_div_32 macro
 * below), so a device dmesg names the caller.
 * openimp #1860: the stock divu at 0x174e0 has no trap; on the XBurst2 x / 0 leaves lo = 0, hi = x (measured, #1501),
 * so the long division runs on rem = num, quot = 0 (pos 10, 25 << 10, 0: 0x3ff). */
static u32 t41ae_fix_div_32_at(u32 pos, u32 num, u32 den, u32 line)
{
	u64 qr = likely(den) ? vae_divu(num, den, 0x174e0) :
		(vae_fault_note(0x1501000U | (line & 0xfff), 0x174e0), (u64)num << 32);
	u32 quot = (u32)qr, rem = (u32)(qr >> 32);
	u32 frac = 0, i;

	for (i = 0; i != pos; i++) {
		rem <<= 1;
		frac <<= 1;
		if (den < rem) {
			frac |= 1;
			rem -= den;
		} else if (den == rem) {
			frac = (frac | 1) << ((pos - 1 - i) & 31);
			break;
		}
	}
	return frac | (u32)((u64)quot << (pos & 63));
}
#define t41ae_fix_div_32(pos, num, den) t41ae_fix_div_32_at(pos, num, den, __LINE__)

/* 64-bit a * b with pos fraction bits (vendor fix_point_mult2).  pos == 0: no low parts (mask 0). */
static u64 t41ae_fix_mult2(u32 pos, u64 a, u64 b)
{
	u32 sh = pos & 63;
	u64 mask = pos ? ~0ULL >> ((64 - pos) & 63) : 0;
	u64 ah = a >> sh, bh = b >> sh;
	u64 al = a & mask, bl = b & mask;

	return ((ah * bh) << sh) + ah * bl + al * bh + ((al * bl) >> sh);
}

/* vendor fix_point_mult3 */
static u64 t41ae_fix_mult3(u32 pos, u64 a, u64 b, u64 c)
{
	return t41ae_fix_mult2(pos, t41ae_fix_mult2(pos, a, b), c);
}

/* 64-bit num / den with pos fraction bits (vendor fix_point_div, also fix_point_div_64); den == 0 gives a
 * zero integer part and a guard note. */
static u64 t41ae_fix_div(u32 pos, u64 num, u64 den)
{
	u64 quot, rem, frac = 0;
	u32 i;

	if (unlikely(!den)) {
		vae_fault_note(0, 4);
		quot = 0;
	} else {
		quot = div64_u64(num, den);
	}
	rem = num - quot * den;
	for (i = 0; i != pos; i++) {
		rem <<= 1;
		frac <<= 1;
		if (rem > den) {
			rem -= den;
			frac |= 1;
		} else if (rem == den) {
			frac = (frac | 1) << ((pos - 1 - i) & 63);
			break;
		}
	}
	return (quot << (pos & 63)) | frac;
}

/* signed x >> shift, rounded to nearest (vendor tisp_round_int64); shift outside 1..62: x unchanged */
static s64 t41ae_round_int64(s64 x, u32 shift)
{
	if (shift - 1 >= 62)
		return x;
	return (s64)((u64)(x >> shift) + ((u64)(x >> (shift - 1)) & 1));
}

/* a + (b - a) * frac / 4096, rounded, as s16 (vendor tisp_clm_itp); the product is taken as unsigned 32 bit */
static s32 t41ae_clm_itp(u32 a, u32 b, u32 frac)
{
	return (s16)(a + (u32)t41ae_round_int64((s64)(u64)((b - a) * frac), 12));
}

/* vendor tisp_max: the larger of two signed 64-bit values */
static s64 t41ae_max(s64 x, s64 y)
{
	return x > y ? x : y;
}

/* log2(val) with prec fraction bits, shifted left by out_shift with the next mantissa bits below
 * (vendor tisp_log2_int_to_fixed); val == 0 gives 0 */
static u32 t41ae_log2_int_to_fixed(u32 val, s32 prec, u32 out_shift)
{
	u32 msb, frac = 0, sq;
	s32 i;

	if (!val)
		return 0;
	msb = 31 - __builtin_clz(val);
	if (msb < 16)
		val <<= 15 - msb;
	else
		val >>= msb - 15;
	for (i = 0; i < prec; i++) {
		sq = val * val;
		frac <<= 1;
		if ((s32)sq < 0) {
			val = sq >> 16;
			frac++;
		} else {
			val = sq >> 15;
		}
	}
	return (((msb << (prec & 31)) + frac) << (out_shift & 31)) | ((val & 0x7fff) >> ((15 - out_shift) & 31));
}

/* log2 of a value with in_fix fraction bits, result with prec fraction bits (vendor tisp_log2_fixed_to_fixed) */
static u32 t41ae_log2_fixed_to_fixed(u32 val, u32 in_fix, u32 prec)
{
	return t41ae_log2_int_to_fixed(val, (s32)prec, 0) - (in_fix << (prec & 31));
}

/* vendor system_reg_set_ae_trig */
static u32 t41ae_reg_set_ae_trig(void)
{
	return (u32)system_reg_write(0x19000, 1);
}

/* x / y, signed; y == 0 (or INT_MIN / -1) gives 0 and one guard note */
static inline s32 t41ae_sdiv(s32 x, s32 y, u32 site)
{
	return (s32)(u32)vae_divs((u32)x, (u32)y, site);
}

/* 64-bit a * b with pos fraction bits (vendor fix_point_mult2_64): like fix_point_mult2, but pos == 0 keeps the
 * full mask (every partial product counts) */
static u64 t41ae_fix_mult2_64(u32 pos, u64 a, u64 b)
{
	u32 sh = pos & 63;
	u64 mask = ~0ULL >> ((64 - pos) & 63);
	u64 ah = a >> sh, bh = b >> sh;
	u64 al = a & mask, bl = b & mask;

	return ((ah * bh) << sh) + ah * bl + al * bh + ((al * bl) >> sh);
}

/* vendor fix_point_mult3_64 */
static u64 t41ae_fix_mult3_64(u32 pos, u64 a, u64 b, u64 c)
{
	return t41ae_fix_mult2_64(pos, t41ae_fix_mult2_64(pos, a, b), c);
}

/* a / low word of b (vendor tisp_ae_lib_div_64); b == 0 gives 0 */
static u64 t41ae_lib_div_64(u64 a, u64 b)
{
	u32 den = (u32)b;

	if (!b)
		return 0;
	if (!(a >> 32))
		return t41ae_udiv((u32)a, den, 0x18990);
	if (unlikely(!den)) {
		vae_fault_note(0, 3);
		return a;
	}
	do_div(a, den);
	return a;
}

/* 2^(i/32) in 2.30 fixed point (vendor __pow2_lut) */
static const u32 t41ae_pow2_tab[33] = {
	0x40000000, 0x4166c34c, 0x42d561b4, 0x444c0740, 0x45cae0f2, 0x47521cc6,
	0x48e1e9ba, 0x4a7a77d4, 0x4c1bf829, 0x4dc69cdd, 0x4f7a9930, 0x51382182,
	0x52ff6b55, 0x54d0ad5a, 0x56ac1f75, 0x5891fac1, 0x5a82799a, 0x5c7dd7a4,
	0x5e8451d0, 0x60962665, 0x62b39509, 0x64dcdec3, 0x6712460b, 0x69540ec9,
	0x6ba27e65, 0x6dfddbcc, 0x70666f76, 0x72dc8374, 0x75606374, 0x77f25cce,
	0x7a92be8b, 0x7d41d96e, 0x80000000,
};

/* 2^val scaled to out_shift bits, val with frac_bits fraction bits (vendor tisp_math_exp2): table of 2^(i/32)
 * in 2.30 fixed point, linear between entries */
static u32 t41ae_math_exp2(u32 val, u32 frac_bits, u32 out_shift)
{
	const u32 *pow2 = t41ae_pow2_tab;
	u32 frac = val & ((1U << (frac_bits & 31)) - 1);
	u32 down = 30 - out_shift - (val >> (frac_bits & 31));
	u32 r;

	if (frac_bits < 6) {
		r = pow2[frac << ((5 - frac_bits) & 31)];
	} else {
		u32 sub_bits = frac_bits - 5;
		u32 i = frac >> (sub_bits & 31);
		u32 sub = frac & ((1U << (sub_bits & 31)) - 1);

		r = pow2[i] + (u32)(((u64)(pow2[i + 1] - pow2[i]) * sub) >> (sub_bits & 63));
	}
	return r >> (down & 31);
}

/* 64-bit variant of t41ae_log2_int_to_fixed (vendor tisp_log2_int_to_fixed_64) */
static u32 t41ae_log2_int_to_fixed_64(u64 val, s32 prec, u32 out_shift)
{
	u64 x, sq, frac = 0;
	s32 msb, i;

	if (!val)
		return 0;
	msb = 63 - __builtin_clzll(val);
	if (msb < 16)
		x = val << ((15 - msb) & 63);
	else
		x = val >> ((msb - 15) & 63);
	for (i = 0; i < prec; i++) {
		sq = x * x;
		frac <<= 1;
		if ((sq & 0x80000000U) || (sq >> 32)) {
			frac++;
			x = sq >> 16;
		} else {
			x = sq >> 15;
		}
	}
	frac += (u64)(s64)(s32)((u32)msb << (prec & 31));
	return (u32)(frac << (out_shift & 63)) | (u32)((u64)((u32)x & 0x7fff) >> ((15 - out_shift) & 63));
}

/* vendor tisp_log2_fixed_to_fixed_64 */
static u32 t41ae_log2_fixed_to_fixed_64(u64 val, u32 in_fix, u32 prec)
{
	return t41ae_log2_int_to_fixed_64(val, (s32)prec, 0) - (in_fix << (prec & 31));
}

/* |val[]| sorted from high to low, idx[] permuted with it (vendor tisp_ae_sort_H2L, 15 entries, bubble sort) */
static void t41ae_sort_h2l(s32 val[T41_AE_ZONES], s32 idx[T41_AE_ZONES])
{
	s32 n, i, t;

	for (i = 0; i < T41_AE_ZONES; i++)
		if (val[i] < 0)
			val[i] = (s32)(0U - (u32)val[i]);
	for (n = T41_AE_ZONES - 1; n >= 0; n--) {
		for (i = 0; i < n; i++) {
			if (val[i] < val[i + 1]) {
				t = val[i]; val[i] = val[i + 1]; val[i + 1] = t;
				t = idx[i]; idx[i] = idx[i + 1]; idx[i + 1] = t;
			}
		}
	}
}

/* a - b within +-tol */
static inline bool t41ae_within(s32 a, s32 b, s32 tol)
{
	s32 d = (s32)((u32)a - (u32)b);

	return d <= tol && (s32)(0U - (u32)tol) <= d;
}

/*
 * Flicker level of a finished window of 9 frame differences (vendor tisp_ae_fliker_detect, second half):
 * per difference frame and zone row the mean of the strongest zones, then per row the mean square over the 9
 * frames, then the mean over the rows without the highest and the lowest.
 */
static s32 t41ae_fliker_level(const struct t41_vae_fliker *fl, const struct t41_vae_fliker_para *para)
{
	enum { SITE = 0x29380 };
	s32 row_mean[T41_AE_ZONES][9], row_ms[T41_AE_ZONES];
	s32 val[T41_AE_ZONES], idx[T41_AE_ZONES];
	s32 n = para->strong_zones, sum, half, max, min;
	u32 k, row, i, sq;
	u8 u;

	memset(row_mean, 0, sizeof(row_mean));
	for (k = 0; k < 9; k++) {
		for (row = 0; row < T41_AE_ZONES; row++) {
			const s32 *d = &fl->diff[k][row * T41_AE_ZONES];

			for (i = 0; i < T41_AE_ZONES; i++) {
				idx[i] = i;
				val[i] = d[i];
			}
			t41ae_sort_h2l(val, idx);
			sum = 0;
			for (u = 0; (s32)u < n; u++)
				sum = (s32)((u32)sum + (u32)d[idx[u]]);
			half = n / 2;
			if (sum < 0)
				half = -half;
			row_mean[row][k] = t41ae_sdiv((s32)((u32)sum * 16 + (u32)half), n, SITE);
		}
	}
	for (row = 0; row < T41_AE_ZONES; row++) {
		sq = 0;
		for (k = 0; k < 9; k++)
			sq += (u32)row_mean[row][k] * (u32)row_mean[row][k];
		row_ms[row] = (s32)(sq + 4) / 9;
	}
	max = min = row_ms[0];
	sum = 0;
	for (row = 0; row < T41_AE_ZONES; row++) {
		if (max < row_ms[row])
			max = row_ms[row];
		if (row_ms[row] < min)
			min = row_ms[row];
		sum = (s32)((u32)sum + (u32)row_ms[row]);
	}
	return ((s32)((u32)sum - (u32)min - (u32)max) / 256 + 6) / 13;
}

/*
 * Flicker detector (vendor tisp_ae_fliker_detect, .text+0x29380): y = zone luma of the frame (15 x 15 words).
 * Every 10 frames one window: 9 clamped frame differences give a level; the level history is replaced when it
 * agrees with the history, else shifted; two equal votes in a row change the decision in the AE cache (+0x67c).
 */
static void t41ae_fliker_detect(u32 ch, const void *y)
{
	struct t41_vae_fliker *fl = (struct t41_vae_fliker *)(uintptr_t)fliker_info;
	const struct t41_vae_fliker_para *para;
	s32 history[10], vote[3];
	s32 phase = fl->frame % 10, level, agree, now, d;
	u32 i;
	u8 u;

	memcpy(history, fl->history, sizeof(history));
	memcpy(vote, fl->vote, sizeof(vote));

	if (phase == 0) {
		memset(fl, 0, sizeof(*fl));
		fl = (struct t41_vae_fliker *)(uintptr_t)fliker_info;
		para = (const struct t41_vae_fliker_para *)(uintptr_t)fliker_para;
		fl->level = history[para->history_len - 1];
		memcpy(fl->history, history, sizeof(history));
		memcpy(fl->vote, vote, sizeof(vote));
		memcpy(fl->prev, y, sizeof(fl->prev));
		memcpy(fl->cur, y, sizeof(fl->cur));
	} else {
		memcpy(fl->prev, fl->cur, sizeof(fl->prev));
		memcpy(fl->cur, y, sizeof(fl->cur));
	}
	if (phase > 0) {
		for (i = 0; i < T41_AE_NZONES; i++) {
			d = (s32)((u32)fl->cur[i] - (u32)fl->prev[i]);
			fl->diff[phase - 1][i] = d < -2000 ? -2000 : d > 2000 ? 2000 : d;
		}
	}
	if (phase == 9) {
		para = (const struct t41_vae_fliker_para *)(uintptr_t)fliker_para;
		level = t41ae_fliker_level(fl, para);

		agree = 0;
		for (u = 0; (s32)u < para->history_len - 2; u++)
			if (t41ae_within(history[u + 1], history[u], para->stable_tol))
				agree++;
		if (t41ae_within(history[0], level, para->stable_tol))
			agree++;
		if (para->history_len - 1 == agree) {
			for (u = 0; (s32)u < para->history_len; u++)
				history[u] = level;
			fl->level = level;
		} else {
			for (u = (u8)(para->history_len - 2); u != 0; u--)
				history[u] = history[u - 1];
			history[0] = level;
		}
		memcpy(fl->history, history, sizeof(history));

		now = !(fl->level < para->level_thr);
		if (fl->vote[0] == now && fl->vote[1] == fl->vote[0]) {
			fl->vote[2] = fl->vote[1];
			fl->flicker = fl->vote[1];
		} else {
			fl->flicker = fl->vote[2];
			fl->vote[1] = fl->vote[0];
			fl->vote[0] = now;
		}
		t41ae_cache(ch)->flicker = (u32)fl->flicker;
	}
	fl->frame++;
}

/*
 * Brightness value of the scene (vendor tisp_ae_get_bv, .text+0x23ec8), 16.16 log2:
 * log2(luma) + log2(ev_ref) - log2(luma_ref) - log2(ev) + bv_base of the reference point (first or last of 16).
 * Refreshes ae_ceguang from the BV reference table on every call.
 */
static void t41ae_get_bv(u32 ch)
{
	const struct t41_vae_cache *cache = t41ae_cache(ch);
	struct t41_vae_meter_point *pt = (struct t41_vae_meter_point *)(void *)vae_ae_ceguang;
	u32 expo0 = cache->expo[0], expo1 = cache->expo[1], expo3 = cache->expo[3];
	u32 luma = t41ae_state(ch)->metered_luma;
	u64 ev, ref_ev[16];
	u32 i, sel, bv;

	for (i = 0; i < 16; i++) {
		const struct t41_vae_bv_ref *ref = t41ae_bv_ref(ch);

		pt[i].ev = ref->ev[i];
		pt[i].bv_base = t41ae_log2_fixed_to_fixed(t41ae_fix_div_32(16, ref->lux[i] << 6, 68 << 16), 16, 16) + (24 << 16);
		pt[i].luma = ref->luma[i];
	}
	ev = t41ae_fix_mult3(10, (u64)(expo0 << 10), expo1, expo3);
	for (i = 0; i < 16; i++)
		ref_ev[i] = (u64)pt[i].ev << 10;
	sel = (ref_ev[0] < ev && ev >= ref_ev[15]) ? 15 : 0;

	bv = t41ae_log2_fixed_to_fixed(luma << 16, 16, 16);
	bv += t41ae_log2_fixed_to_fixed_64(ref_ev[sel] << 6, 16, 16);
	bv -= t41ae_log2_fixed_to_fixed(pt[sel].luma << 16, 16, 16);
	bv -= t41ae_log2_fixed_to_fixed_64(ev << 6, 16, 16);
	t41ae_state(ch)->bv = bv + pt[sel].bv_base;
}

/* ---- metering ---- */

/*
 * Weighted mean luma of the frame (vendor tisp_ae_weight_mean, .text+0x29938), returned clamped to 255.
 * band_ratio[0..1]: share of the second-band / gained bright-band pixels in fix_pos fixed point;
 * roi_mean[0..1]: mean weighted with roi_weight and with 8 - roi_weight.
 * Also fills state zone_mean, y_arr (for the flicker detector) and cache zone_mean / bv_mean.
 */
static u32 t41ae_weight_mean(u32 ch, u32 band_ratio[2], u32 band_gain, u16 hist_gain, u32 roi_mean[2])
{
	enum { SITE = 0x29938 };
	const struct t41_vae_bank *par = t41ae_bank(ch);
	struct t41_vae_state *st = t41ae_state(ch);
	struct t41_vae_cache *cache;
	const u8 *zone_weight = &par->zone_weight[0][0], *roi_weight = &par->roi_weight[0][0];
	const u32 *sum_bright = &st->zone_sum[0][0][0], *sum_b = &st->zone_sum[1][0][0], *sum_c = &st->zone_sum[2][0][0];
	const u32 *cnt_bright = &st->zone_cnt[0][0][0], *cnt_second = &st->zone_cnt[1][0][0];
	u32 *zone_mean = &st->zone_mean[0][0], *y = (u32 *)(void *)y_arr_storage;
	u32 rows = par->zone_rows, cols = par->zone_cols, comp_en = par->comp_en;
	u32 hist_knee = par->hist_knee, gain_den = par->gain_den;
	u32 pos = (u16)par->fix_pos, sh = pos & 31;
	u32 zone_h0 = st->zone_h[0], zone_w0 = st->zone_w[0];
	u32 num = 0, den = 0, second = 0, bright = 0;
	u32 roi_num = 0, roi_den = 0, inv_num = 0, inv_den = 0;
	u32 row, col, mean, bv;

	for (row = 0; row < rows; row++) {
		for (col = 0; col < cols; col++) {
			u32 z = row * T41_AE_ZONES + col;	/* the 15-wide arrays */
			u32 packed = row * cols + col;		/* y_arr: cols wide */
			u32 pixels = (u32)st->zone_h[row] * st->zone_w[col];
			u32 total = sum_bright[z] + sum_b[z] + sum_c[z];
			u32 w = zone_weight[z], rw = roi_weight[z];
			u32 second_w, bright_w;

			zone_mean[z] = t41ae_udiv(total, pixels, SITE);
			/* the vendor reads the mean back at the packed index (same zone only with 15 columns) */
			y[packed] = zone_mean[packed] << 4;

			roi_num += total * rw;
			roi_den += rw * pixels;
			inv_num += total * (8 - rw);
			inv_den += (8 - rw) * pixels;

			second_w = w * cnt_second[z];
			bright_w = t41ae_udiv((band_gain - 1) * cnt_bright[z], gain_den, SITE) + w * cnt_bright[z];
			num += t41ae_udiv((band_gain - 1) * sum_bright[z], gain_den, SITE) + total * w;
			den += second_w + bright_w + (pixels - (cnt_bright[z] + cnt_second[z])) * w;
			second += second_w;
			bright += bright_w;
		}
	}

	t41ae_fliker_detect(ch, y_arr_storage);

	cache = t41ae_cache(ch);
	mean = t41ae_udiv(num, den, SITE);
	cache->zone_mean = mean;
	if (!mean)
		mean = 1;
	roi_mean[0] = t41ae_udiv(roi_num, roi_den, SITE);
	roi_mean[1] = t41ae_udiv(inv_num, inv_den, SITE);

	t41ae_get_bv(ch);

	st = t41ae_state(ch);
	bv = t41ae_udiv(st->bv_sum[0] + st->bv_sum[1] + st->bv_sum[2], cache->bv_div, SITE);
	cache->bv_mean = bv;
	if (cache->bv_mix_en)
		mean = t41ae_udiv(cache->mix_w_bv * bv + cache->mix_w_zone * cache->zone_mean,
				  cache->mix_w_bv + cache->mix_w_zone, SITE);

	band_ratio[0] = t41ae_fix_div_32(pos, second << sh, den << sh);
	band_ratio[1] = t41ae_fix_div_32(pos, bright << sh, den << sh);

	if (comp_en == 1) {
		/* add the histogram above the knee, weighted with gain * ((bin - knee) / (256 - knee))^2 */
		u32 knee = hist_knee < 255 ? (u16)(hist_knee * 2 / 3) : 255;
		u32 gain = t41ae_fix_div_32(16, ((u32)hist_gain - 1) << 16, gain_den << 16);
		u32 span = (256 - knee) << 16;
		u32 frame_pixels = cols * rows * zone_h0 * zone_w0;
		u32 extra = 0, bin = knee, t;

		do {
			t = t41ae_fix_div_32(16, (bin - knee) << 16, span);
			t = t41ae_fix_mult2_32(16, t, t);
			t = t41ae_fix_mult2_32(16, gain, t);
			extra += t41ae_fix_mult2_32(5, t41ae_state(ch)->hist[bin] << 5, t >> 11) >> 5;
		} while (++bin != 256);
		mean = (t41ae_fix_div_32(pos, frame_pixels + extra, frame_pixels) * mean) >> sh;
	}
	return mean < 256 ? mean : 255;
}

/* ---- tisp_ae_tune ---- */

/* y at x on the line (x0, y0)..(x1, y1), all unsigned (vendor tisp_ae_lib_bilinear_intp); x0 == x1 gives y0 and a
 * guard note */
static u32 t41ae_bilinear_intp(u64 x, u64 x0, u64 x1, u32 y0, u32 y1)
{
	u64 dx = x1 < x0 ? x0 - x1 : x1 - x0;
	u64 d = x0 < x ? x - x0 : x0 - x;
	u32 dy = y1 < y0 ? y0 - y1 : y1 - y0;
	u32 q = (u32)t41ae_lib_div_64(d * dy, dx);

	return y1 < y0 ? y0 - q : y0 + q;
}

/* ---- exposure value -> integration time, analog gain, digital gain (tisp_ae_ev_alloc_calc) ---- */

/* a fixed (manual) factor: the cache's value held inside the limits replaces the state's; inside them the state's stays */
static u32 t41ae_fixed_from(u32 want, u32 min, u32 max, u32 *real)
{
	if (max < want)
		*real = max;
	else if (want < min)
		*real = min;
	return *real;
}

/* a fixed (manual) factor: the state's value, held inside the limits */
static u32 t41ae_fixed_keep(u32 *real, u32 min, u32 max)
{
	if (max < *real)
		*real = max;
	else if (*real < min)
		*real = min;
	return *real;
}

/* x without its fraction bits (the vendor shifts right as 64 bit, left as 32 bit) */
static inline u32 t41ae_whole(u32 x, u32 pos)
{
	return (u32)((u64)x >> (pos & 63)) << (pos & 31);
}

/* q fits into 32 bits and is at most lim */
static inline bool t41ae_upto(u64 q, u32 lim)
{
	return !(q >> 32) && (u32)q <= lim;
}

/* the factor left for one gain when the other factors are fixed: all of it inside min..max, max when it does not fit */
static u32 t41ae_rest_gain(u64 q, u32 min, u32 max)
{
	if (q >> 32)
		return max;
	if ((u32)q < min)
		return min;
	return (u32)q < max ? (u32)q : max;
}

/* gain (as a multiple of the lowest gain) to analog first, the rest to digital; beyond both ranges: both at the end */
static void t41ae_split_gain(u32 pos, u32 gain, u32 *again, u32 *dgain)
{
	if (!(*again < gain)) {
		*again = gain;
		*dgain = 1U << (pos & 31);
	} else if (!(t41ae_fix_mult2_32(pos, *again, *dgain) < gain)) {
		*dgain = t41ae_fix_div_32(pos, gain, *again);
	}
}

/* limits and fixed values of one exposure (long or short) for the split of an exposure value */
struct t41ae_split {
	u32 pos;
	u32 min_it, max_it, min_again, max_again, min_dgain, max_dgain;
	u32 want_it, want_dgain;		/* the cache's exposure, asked for when the factor is fixed */
	u32 *real_it, *real_again, *real_dgain;	/* the state's exposure: the fixed values, held inside the limits */
	bool wide;				/* long exposure: 64-bit products */
	u32 dgain_span, min_gain, again_span;	/* max / min; lowest analog x digital gain */
};

static void t41ae_split_init(struct t41ae_split *split)
{
	split->dgain_span = t41ae_fix_div_32(split->pos, split->max_dgain, split->min_dgain);
	split->min_gain = t41ae_fix_mult2_32(split->pos, split->min_again, split->min_dgain);
	split->again_span = t41ae_fix_div_32(split->pos, split->max_again, split->min_again);
}

/* keep flags of time, analog gain, digital gain -> 0 (automatic) or 1..7 (bit 0 / 1 / 2: fixed) */
static u32 t41ae_split_mode(u32 keep_it, u32 keep_again, u32 keep_dgain, u32 keep_all)
{
	u32 mode = keep_it | keep_again << 1 | keep_dgain << 2;

	if (keep_all == 1)
		return 7;
	return mode - 1 < 7 ? mode : 0;
}

static u64 t41ae_split_prod(const struct t41ae_split *split, u32 a, u32 b)
{
	return split->wide ? t41ae_fix_mult2_64(split->pos, a, b) : t41ae_fix_mult2_32(split->pos, a, b);
}

/*
 * Some factors fixed (mode 1..7): the others take the rest of ev.  Vendor quirks, kept: the divisions are repeated
 * where the vendor repeats them; with the time fixed the analog gain is compared as an absolute value but written
 * as a multiple of the lowest gain; a rest that is the lowest gain is still multiplied by the lowest gain.
 */
static void t41ae_split_fixed(const struct t41ae_split *split, u32 mode, u64 ev, u32 *out_it, u32 *out_again, u32 *out_dgain)
{
	u32 pos = split->pos, sh = pos & 31, one = 1U << sh;
	u32 it_fx = split->max_it << sh, min_it_fx = split->min_it << sh, again = 0, dgain = 0, gain;
	u64 q;

	if (mode == 7) {
		it_fx = t41ae_fixed_keep(split->real_it, split->min_it, split->max_it) << sh;
		again = t41ae_fixed_keep(split->real_again, split->min_again, split->max_again);
		dgain = t41ae_fixed_keep(split->real_dgain, split->min_dgain, split->max_dgain);
		*out_it = it_fx >> sh;
		*out_again = again;
		*out_dgain = dgain;
		return;
	}
	if (mode & 1)
		it_fx = t41ae_fixed_from(split->want_it, split->min_it, split->max_it, split->real_it) << sh;
	if (mode & 2)
		again = t41ae_fixed_keep(split->real_again, split->min_again, split->max_again);
	if (mode & 4)
		dgain = t41ae_fixed_from(split->want_dgain, split->min_dgain, split->max_dgain, split->real_dgain);

	switch (mode) {
	case 1:		/* time fixed */
		q = t41ae_fix_div(pos, ev, it_fx);
		again = one;
		dgain = one;
		if (q > (u64)(s64)(s32)one) {
			if (t41ae_upto(q, split->max_again)) {
				again = (u32)t41ae_fix_div(pos, ev, it_fx);
			} else {
				again = split->max_again;
				dgain = split->max_dgain;
				if (t41ae_upto(q, t41ae_fix_mult2_32(pos, split->max_again, split->max_dgain)))
					dgain = (u32)t41ae_fix_div(pos, (u32)q, split->max_again);
			}
		}
		*out_again = t41ae_fix_mult2_32(pos, again, split->min_again);
		*out_dgain = t41ae_fix_mult2_32(pos, dgain, split->min_dgain);
		break;
	case 2:		/* analog gain fixed */
	case 4:		/* digital gain fixed */
		q = t41ae_fix_div(pos, ev, mode == 2 ? again : dgain);
		gain = mode == 2 ? one : split->min_again;		/* the free gain */
		if (t41ae_upto(q, t41ae_fix_mult2_32(pos, split->min_gain, min_it_fx))) {
			it_fx = min_it_fx;
		} else if (t41ae_upto(q, it_fx)) {
			it_fx = t41ae_whole((u32)q, pos);
		} else {
			gain = mode == 2 ? split->dgain_span : split->again_span;
			if (t41ae_upto(q, t41ae_fix_mult2_32(pos, it_fx, gain)))
				gain = mode == 4 && !split->wide ? t41ae_fix_div_32(pos, (u32)q, it_fx) :
				       (u32)t41ae_fix_div(pos, (u32)q, it_fx);
		}
		if (mode == 2) {
			*out_again = again;
			*out_dgain = t41ae_fix_mult2_32(pos, gain, split->min_dgain);
		} else {
			*out_again = t41ae_fix_mult2_32(pos, gain, split->min_again);
			*out_dgain = dgain;
		}
		break;
	case 3:		/* time and analog gain fixed */
		q = t41ae_fix_div(pos, ev, t41ae_split_prod(split, it_fx, again));
		*out_again = again;
		*out_dgain = t41ae_fix_mult2_32(pos, t41ae_rest_gain(q, split->min_dgain, split->max_dgain), split->min_dgain);
		break;
	case 5:		/* time and digital gain fixed */
		q = t41ae_fix_div(pos, ev, t41ae_split_prod(split, it_fx, dgain));
		*out_again = t41ae_fix_mult2_32(pos, t41ae_rest_gain(q, split->min_again, split->max_again), split->min_again);
		*out_dgain = dgain;
		break;
	default:	/* 6: both gains fixed */
		q = t41ae_fix_div(pos, ev, t41ae_split_prod(split, again, dgain));
		gain = t41ae_fix_mult2_32(pos, split->min_gain, min_it_fx);
		if (!(q >> 32)) {
			if ((u32)q <= gain)
				it_fx = min_it_fx;
			else if ((u32)q <= it_fx)
				it_fx = t41ae_whole((u32)q, pos);
		}
		*out_again = again;
		*out_dgain = dgain;
		break;
	}
	*out_it = it_fx >> sh;
}

/*
 * Nothing fixed, no anti-flicker: time (with fraction bits) is the time wanted at the lowest gain; whole lines up
 * to *it_fx (the longest time), then analog gain, then digital gain (both as multiples of the lowest gain; they
 * come in as their spans).  Returns true when even all three at their end are not enough.
 */
static bool t41ae_split_auto(const struct t41ae_split *split, u64 time, u32 *it_fx, u32 *again, u32 *dgain)
{
	u32 pos = split->pos, one = 1U << (pos & 31);

	if (t41ae_upto(time, *it_fx)) {
		*it_fx = t41ae_whole((u32)time, pos);
		t41ae_split_gain(pos, (u32)t41ae_fix_div(pos, (u32)time, *it_fx), again, dgain);
		return false;
	}
	if (split->wide ? !(t41ae_fix_mult2_64(pos, *it_fx, *again) < time) : t41ae_upto(time, t41ae_fix_mult2_32(pos, *it_fx, *again))) {
		*again = (u32)t41ae_fix_div(pos, time, *it_fx);
		*dgain = one;
		return false;
	}
	if (split->wide ? t41ae_fix_mult3_64(pos, *it_fx, *again, *dgain) < time :
		       !t41ae_upto(time, t41ae_fix_mult3_32(pos, *it_fx, *again, *dgain)))
		return true;
	*dgain = (u32)t41ae_fix_div(pos, time, t41ae_split_prod(split, *it_fx, *again));
	return false;
}

/*
 * Vendor tisp_ae_ev_alloc_calc: split the exposure value ev (fix_pos fraction bits) into integration time (lines),
 * analog gain and ISP digital gain inside the limits of the cache.  The cache's keep flags fix factors at the
 * state's "real" exposure.  With anti-flicker the time is a multiple of the flicker period (deflicker table);
 * frames at the end of that range are counted, and after limit_frames of them the AE is called stable.
 * Beyond vendor (openimp #1502, user OK 2026-12-16): the vendor's period search reads entry 65535 for deflick_n == 0
 * and never ends for deflick_n == 255 (and reads past the 120 entries above 119); here the count is clamped to the
 * table and the loops are bounded.  Same result for every valid deflick_n (1 .. 119).
 */
#define T41AE_DFK_MAX 119	/* last entry of deflick_it[120] (openimp #1502) */

static u32 t41ae_deflick_n(u32 n)
{
	return n > T41AE_DFK_MAX ? T41AE_DFK_MAX : n;
}

/* first period count 1 .. k whose time is above the wanted one, else k + 1; bounded (the vendor's index wrapped at 255) */
static u32 t41ae_deflick_find(const u16 *period, u32 sh, u32 k, u64 time)
{
	u32 j;

	for (j = 1; j <= k; j++)
		if (!(time >> 32) && (u32)time < (u32)period[j] << sh)
			break;
	return j;
}

static void t41ae_ev_alloc_calc(u32 ch, u64 ev, u32 *out_it, u32 *out_again, u32 *out_dgain, u32 target)
{
	const u32 *info = (const u32 *)(uintptr_t)ae_info[ch];
	const struct t41_vae_bank *par = (const struct t41_vae_bank *)(uintptr_t)info[0];
	struct t41_vae_state *st = (struct t41_vae_state *)(uintptr_t)info[1];
	struct t41_vae_cache *cache = t41ae_cache(ch);
	struct t41ae_split split = {
		.pos = (u16)par->fix_pos, .min_it = cache->min_it, .max_it = cache->max_it, .min_again = cache->min_again,
		.max_again = cache->max_again, .min_dgain = cache->min_dgain, .max_dgain = cache->max_dgain,
		.want_it = cache->expo[0], .want_dgain = cache->expo[3], .real_it = &st->real.it,
		.real_again = &st->real.again, .real_dgain = &st->real.isp_dgain, .wide = true,
	};
	u32 antiflicker = par->speed_sel, deflick_short = par->deflick_short, deflick_luma = par->deflick_luma;
	u32 pos = split.pos, sh = pos & 31, one = 1U << sh, n = t41ae_deflick_n(st->deflick_n);
	u32 it_fx = split.max_it << sh, min_it_fx = split.min_it << sh, again, dgain, mode, gain;
	bool limit = false;
	u64 time;

	t41ae_split_init(&split);
	mode = t41ae_split_mode(cache->keep[0], cache->keep[1], cache->keep[3], cache->keep_dgain_all);
	if (mode) {
		t41ae_split_fixed(&split, mode, ev, out_it, out_again, out_dgain);
		cache->limit_count = 0;
		return;
	}

	time = t41ae_fix_div(pos, ev, split.min_gain);	/* the time at the lowest gain */
	if (time <= min_it_fx)
		time = min_it_fx;
	again = split.again_span;
	dgain = split.dgain_span;
	if (antiflicker == 1) {
		/* plain pointer to the table */
		const u16 *period = (const u16 *)(const void *)((const u8 *)st + offsetof(struct t41_vae_state, deflick_it));
		u32 first = (u32)period[0] << sh, k, j, v;

		if (!(time >> 32) && (u32)time < first) {	/* shorter than one flicker period */
			if (!deflick_short) {
				v = t41ae_whole((u32)time, pos);
				if (v < it_fx)
					it_fx = v;
				t41ae_split_gain(pos, t41ae_fix_div_32(pos, (u32)time, it_fx), &again, &dgain);
			} else {
				if (first < it_fx)
					it_fx = first;
				again = one;
				dgain = one;
				if (deflick_short != 1) {
					v = t41ae_fix_div_32(pos, deflick_luma << sh, target << sh);
					v = (t41ae_fix_mult2_32(pos, first, v) >> sh) << sh;
					if (v < it_fx)
						it_fx = v;
					if (!((u32)time < it_fx)) {
						it_fx = t41ae_whole((u32)time, pos);
						again = t41ae_fix_div_32(pos, (u32)time, it_fx);
					}
				}
			}
		} else {
			/* the highest period count that fits, then the first one above the wanted time */
			k = n;
			v = t41ae_fix_div_32(pos, (u32)period[n] << sh, min_it_fx);
			while (it_fx + (20U << sh) < v) {
				if (k <= 1) {
					k = 1;
					break;
				}
				k--;
				v = (u32)period[k] << sh;
			}
			j = t41ae_deflick_find(period, sh, k, time);
			v = (u32)period[j - 1] << sh;
			if (v < it_fx)
				it_fx = v;
			gain = (u32)t41ae_fix_div(pos, time, it_fx);
			if (again < gain) {
				v = t41ae_fix_div_32(pos, gain, again);
				if (v < dgain)
					dgain = v;
				limit = true;
			} else {
				again = gain;
				dgain = one;
			}
		}
	} else if (t41ae_upto(ev, t41ae_fix_mult2_32(pos, split.min_gain, min_it_fx))) {
		it_fx = min_it_fx;
		again = split.min_again;
		dgain = split.min_dgain;
	} else {
		limit = t41ae_split_auto(&split, time, &it_fx, &again, &dgain);
	}
	*out_it = it_fx >> sh;
	*out_again = t41ae_fix_mult2_32(pos, again, split.min_again);
	*out_dgain = t41ae_fix_mult2_32(pos, dgain, split.min_dgain);

	if (!limit)
		cache->limit_count = 0;
	else if (par->limit_frames < ++cache->limit_count)
		st->stable = 1;
}

/*
 * Vendor tisp_ae_short_ev_alloc_calc: the same split for the short exposure (WDR), without anti-flicker.  With
 * short_ag_fixed the short analog gain is fixed at the long one.
 */
static void t41ae_short_ev_alloc_calc(u32 ch, u64 ev, u32 *out_it, u32 *out_again, u32 *out_dgain)
{
	const u32 *info = (const u32 *)(uintptr_t)ae_info[ch];
	const struct t41_vae_bank *par = (const struct t41_vae_bank *)(uintptr_t)info[0];
	struct t41_vae_state *st = (struct t41_vae_state *)(uintptr_t)info[1];
	struct t41_vae_cache *cache = t41ae_cache(ch);
	struct t41ae_split split = {
		.pos = (u16)par->fix_pos, .min_it = cache->min_it_short, .max_it = cache->max_it_short,
		.min_again = cache->min_again_short, .max_again = cache->max_again_short, .min_dgain = cache->min_dgain_short,
		.max_dgain = cache->max_dgain_short, .want_it = cache->expo_short[0], .want_dgain = cache->expo_short[3],
		.real_it = &st->real.it_short, .real_again = &st->real.again_short, .real_dgain = &st->real.isp_dgain_short,
		.wide = false,
	};
	u32 pos = split.pos, sh = pos & 31, it_fx = split.max_it << sh, min_it_fx = split.min_it << sh, again, dgain, mode;
	u64 time;

	t41ae_split_init(&split);
	if (par->short_ag_fixed == 1) {
		cache->keep[5] = 1;
		st->real.again_short = cache->expo[1];
	}
	mode = t41ae_split_mode(cache->keep[4], cache->keep[5], cache->keep[7], cache->keep_dgain_all);
	if (mode) {
		t41ae_split_fixed(&split, mode, ev, out_it, out_again, out_dgain);
		return;
	}
	if (t41ae_upto(ev, t41ae_fix_mult2_32(pos, split.min_gain, min_it_fx))) {
		it_fx = min_it_fx;
		again = split.min_again;
		dgain = split.min_dgain;
	} else {
		time = t41ae_fix_div(pos, ev, split.min_gain);
		if (time <= min_it_fx)
			time = min_it_fx;
		again = split.again_span;
		dgain = split.dgain_span;
		t41ae_split_auto(&split, time, &it_fx, &again, &dgain);
	}
	*out_it = it_fx >> sh;
	*out_again = t41ae_fix_mult2_32(pos, again, split.min_again);
	*out_dgain = t41ae_fix_mult2_32(pos, dgain, split.min_dgain);
}

/* Target luma for an exposure value (vendor tisp_ae_long_target): interpolated in the target table of 15
 * (exposure value, luma) points; the table values have no fraction bits, ev has pos.  Outside the table: the
 * first / last luma.  A table that is not ascending falls back to its first segment. */
static u32 t41ae_long_target(u64 ev, const u64 *tab_ev, const u16 *tab_luma, u32 pos)
{
	const u32 sh = pos & 63;
	u32 i;

	if (!(tab_ev[0] << sh < ev))
		return tab_luma[0];
	if (!(ev < tab_ev[T41_AE_ZONES - 1] << sh))
		return tab_luma[T41_AE_ZONES - 1];
	for (i = 0; i < T41_AE_ZONES - 1; i++)
		if (!(ev < tab_ev[i] << sh) && !(tab_ev[i + 1] << sh < ev))
			break;
	if (i == T41_AE_ZONES - 1)
		i = 0;
	return t41ae_bilinear_intp(ev >> sh, tab_ev[i], tab_ev[i + 1], tab_luma[i], tab_luma[i + 1]);
}

/* Convergence speed of this step for both directions (vendor tisp_ae_calc_convergence_speed):
 * speed += gain * ratio^2 / 128 with the two band ratios of the weight mean, each ratio limited so that
 * ratio + speed stays within limit. */
static void t41ae_convergence_speed(const u32 *band_ratio, u16 *speed_down, u16 *speed_up, u32 gain, u32 pos, u32 limit)
{
	const u32 sh = pos & 31, unit = 128U << sh;
	u32 r0 = band_ratio[0], r1 = band_ratio[1];

	if (limit < r0 + *speed_down)
		r0 = limit - *speed_down;
	if (limit < r1 + *speed_up)
		r1 = limit - *speed_up;
	gain <<= sh;
	*speed_down += t41ae_fix_div_32(pos, t41ae_fix_mult3_32(pos, gain, r0, r0), unit);
	*speed_up += t41ae_fix_div_32(pos, t41ae_fix_mult3_32(pos, gain, r1, r1), unit);
}

/* The target table of this frame: (exposure value, target luma) points, optionally scaled.  Copied to the bank
 * for the callers of the API; tisp_ae_long_target interpolates in it. */
static void t41ae_tune_targets(struct t41_vae_bank *par, u64 *ev, u16 *luma)
{
	u32 i;

	for (i = 0; i < T41_AE_ZONES; i++) {
		ev[i] = par->target_ev[i];
		luma[i] = par->target_luma[i];
	}
	if (par->target_scale_en == 1) {
		for (i = 0; i < T41_AE_ZONES; i++) {
			u32 scale = par->target_scale;
			u32 l = (luma[i] * scale) >> 7;

			ev[i] = (ev[i] * scale) >> 7;
			l = l * par->target_luma_weight[i] * par->target_luma_scale;
			luma[i] = (u16)((s32)l / 16384);
			if (!ev[i])
				ev[i] = 1;
			if (!luma[i])
				luma[i] = 1;
		}
	}
	for (i = 0; i < T41_AE_ZONES; i++) {
		par->ev_work[i] = ev[i];
		par->luma_work[i] = luma[i];
	}
}

/* The exposure factor of one step, 2 * pos fraction bits: 1 +- speed * error (error squared while it is small),
 * moved at least min_step / 1024 away from 1.  error = |target - luma| / luma. */
static u64 t41ae_tune_factor(u32 pos, bool brighter, u32 error, u32 speed, u32 min_step,
			     u32 up_square_thr, u32 down_square_thr)
{
	const u32 pos2 = pos << 1;
	const u64 unit = 1024ULL << (pos & 63);		/* min_step is in 1/1024 */
	const u64 one = 1ULL << (pos2 & 63);
	const u64 s = (u64)speed << (pos & 63), e = (u64)error << (pos & 63);
	u64 fac, lim, q;

	if (brighter) {
		fac = up_square_thr < error ? t41ae_fix_mult2_64(pos2, s, e) : t41ae_fix_mult3_64(pos2, s, e, e);
		fac += one;
		lim = ((u64)min_step << (pos & 63)) + unit;
		if (fac < lim && one < fac)
			fac = lim;
		return fac;
	}
	if (0U - down_square_thr < 0U - error)
		q = t41ae_fix_div(pos2, t41ae_fix_mult3_64(pos2, s, e, e), (u64)(1024U - error) << (pos & 63));
	else
		q = t41ae_fix_mult2_64(pos2, s, e);
	/* a step of more than the whole exposure: the vendor takes 3/4 in pos fraction bits (kept) */
	fac = q > one ? unit - (1ULL << ((pos + 8) & 63)) : one - q;
	lim = unit - ((u64)min_step << (pos & 63));
	if (lim < fac && fac < one)
		fac = lim;
	return fac;
}

/* Band state for the caller (0, 1, 2) from the two ROI means; changes only while the AE is moving and enough
 * pixels sit in the shadows (luma below the target) or in the highlights. */
static u32 t41ae_band_state(const struct t41_vae_state *st, u32 pos, bool brighter, const u32 *roi_mean, u32 old,
			    const u32 *hist_par, const u32 *band_par)
{
	const u32 *hist = st->hist;
	const u32 sh = pos & 31;
	u32 low = 0, high = 0, i;

	for (i = 0; i != hist_par[2]; i++)		/* hist_low_bins */
		low += hist[i];
	for (i = hist_par[0] + 1; i < 256; i++)		/* hist_high_bin */
		high += hist[i];
	if (brighter) {
		if (!(hist_par[3] < low))		/* hist_low_thr */
			return old;
		if (t41ae_fix_mult2_32(pos, roi_mean[1] << sh, band_par[2]) < roi_mean[0] << sh && roi_mean[0] >= 41)
			return 2;
		if (t41ae_fix_mult2_32(pos, roi_mean[0] << sh, band_par[0]) < roi_mean[1] << sh)
			return roi_mean[1] >= 41;
		return 0;
	}
	if (!(hist_par[1] < high))			/* hist_high_thr */
		return old;
	if (t41ae_fix_mult2_32(pos, roi_mean[1] << sh, band_par[3]) < roi_mean[0] << sh)
		return 2;
	return t41ae_fix_mult2_32(pos, roi_mean[0] << sh, band_par[1]) < roi_mean[1] << sh;
}

static void t41ae_ev_list_alloc_calc(u32 ch, u64 ev, u32 *out_it, u32 *out_again, u32 *out_dgain, u32 target);

/* One exposure step (vendor tisp_ae_tune): find the target luma for the metered luma, and while the luma is
 * outside the tolerance around it, scale the exposure value towards it and split it into time and gains.
 * Returns the band state.  The tuning values are read once at the start like the vendor does. */
static u32 t41ae_tune(u32 ch, u32 luma, const u32 *band_ratio, const u32 *roi_mean)
{
	struct t41_vae_bank *par = t41ae_bank(ch);
	struct t41_vae_state *st = t41ae_state(ch);
	struct t41_vae_cache *cache = t41ae_cache(ch);
	const u32 pos = par->fix_pos & 0xffff, sh = pos & 31;
	const u32 ratio_hi = par->stable_ratio_hi, ratio_lo = par->stable_ratio_lo;
	const u32 tol_below = par->tol_below, tol_above = par->tol_above;
	const u32 min_step = par->min_step, up_square_thr = par->up_square_thr, down_square_thr = par->down_square_thr;
	const u32 speed_arg = (par->speed_sel == 1 ? par->speed_sel1 : par->speed_other) & 0xffff;
	const u32 hist_par[4] = { par->hist_high_bin, par->hist_high_thr, par->hist_low_bins, par->hist_low_thr };
	const u32 band_par[4] = { par->band_down_lo, par->band_up_lo, par->band_down_hi, par->band_up_hi };
	const u32 was_stable = st->stable, old_band = st->band_state;
	const u32 ev_hist_len = cache->ev_hist_len;
	u16 speed_down = par->speed_down, speed_up = par->speed_up;
	u64 ev = t41ae_fix_mult3_64(pos, st->cur_again, st->cur_dgain, (u64)st->cur_it << (pos & 63));
	u64 tab_ev[T41_AE_ZONES], ev_scaled, ev_next;
	u16 tab_luma[T41_AE_ZONES];
	u32 target = 0, ratio, band, i;

	t41ae_tune_targets(par, tab_ev, tab_luma);
	memmove(st->luma_hist, st->luma_hist + 1, 255 * sizeof(u16));
	st->luma_hist[255] = (u16)luma;

	if (!st->started) {
		u64 start = par->start_ev << 10;

		ev = (u64)(s64)(s32)(1U << sh);
		if (start > ev)
			ev = start;
		st->started = 1;
		st->stable = 0;
		st->target = (u16)t41ae_long_target(ev, tab_ev, tab_luma, pos);
	}

	ratio = t41ae_fix_div_32(pos, (u32)st->target << sh, luma << sh);
	ev_scaled = t41ae_fix_mult2_64(pos, ev, ratio);
	if (st->stable == 1) {
		if (ratio < ratio_hi && ratio_lo < ratio)
			target = st->target;
		else
			st->stable = 0;
	}
	st->tuned_luma = (u16)luma;

	if (st->stable && !cache->retune) {
		/* stays stable */
	} else if (!(luma < st->target - tol_below) && !(tol_above + st->target < luma) && !cache->retune) {
		st->stable = 1;
	} else {
		bool brighter;
		u32 error, out_time = 0, out_gain2 = 0, out_gain = 0, mixed = 0, avg = 0;
		u64 one = 1ULL << (pos & 63);
		u32 *ev_hist = cache->ev_hist;

		if (!cache->bv_mix_en) {
			target = t41ae_long_target(ev_scaled, tab_ev, tab_luma, pos);
		} else {
			if (cache->fixed_target < 10)
				cache->fixed_target = 10;
			else if (cache->fixed_target >= 201)
				cache->fixed_target = 200;
			target = cache->fixed_target;
		}
		st->target = (u16)target;
		brighter = luma < target;
		error = t41ae_fix_div_32(pos, (brighter ? target - luma : luma - target) << sh, luma << sh);
		t41ae_convergence_speed(band_ratio, &speed_down, &speed_up, speed_arg, pos, pos << 10);
		ev_next = t41ae_fix_mult2_64(pos << 1,
					     t41ae_tune_factor(pos, brighter, error, brighter ? speed_up : speed_down,
							       min_step, up_square_thr, down_square_thr),
					     ev << (pos & 63)) >> (pos & 63);

		/* after 16 of the last 30 steps with the BV mix: use the mean of the last exposure values instead */
		memmove(cache->mix_hist, cache->mix_hist + 1, 30 * sizeof(u32));
		cache->mix_hist[30] = cache->bv_mix_en;
		for (i = 0; i < 30; i++)
			mixed += cache->mix_hist[i];
		for (i = 0; i < ev_hist_len - 1; i++)
			ev_hist[i] = ev_hist[i + 1];
		ev_hist[ev_hist_len - 1] = (u32)ev_next;
		for (i = 0; i != ev_hist_len; i++)
			avg += t41ae_udiv(ev_hist[i], ev_hist_len, 0x27440);
		if (mixed >= 16)
			ev_next = avg;
		if (ev_next < one)
			ev_next = one;

		if (par->ev_list_en == 1)
			t41ae_ev_list_alloc_calc(ch, ev_next, &out_time, &out_gain2, &out_gain, target);
		else
			t41ae_ev_alloc_calc(ch, ev_next, &out_time, &out_gain2, &out_gain, target);
		cache->expo[0] = out_time;
		cache->expo[1] = out_gain2;
		cache->expo[3] = out_gain;
	}

	band = old_band;
	if (!st->stable && was_stable != 1)
		band = t41ae_band_state(st, pos, luma < target, roi_mean, old_band, hist_par, band_par);
	st->band_state = (u16)band;
	return band;
}

/* One AE step: meter the frame, then tune the exposure (vendor tisp_ae_algorithm).  The vendor also copies
 * a state word to fliker_ae_stable here, which nothing reads. */
static void t41ae_algorithm(u32 ch)
{
	const struct t41_vae_bank *par = t41ae_bank(ch);
	u32 band_ratio[2] = { 0, 0 }, roi_mean[2] = { 0, 0 };
	u32 band_gain = 1, hist_gain = 1, mean;

	if (par->comp_en == 1) {
		band_gain = par->band_gain;
		hist_gain = par->hist_gain;
	}
	mean = t41ae_weight_mean(ch, band_ratio, band_gain, (u16)hist_gain, roi_mean);
#ifdef T41_AE_TUNE_DUMP
	t41ae_lifted(vae_tisp_ae_tune, ch, mean, (u32)(uintptr_t)band_ratio, (u32)(uintptr_t)roi_mean);	/* vae_call records it */
#else
	t41ae_tune(ch, mean, band_ratio, roi_mean);
#endif
}

#define T41AE_U64(lo, hi) (((u64)(hi) << 32) | (lo))
/* ---- sensor control: the callbacks behind sensor_ctrl_main + 332 .. 384 ---- */

/* sensor block of a channel, *(g_ispcore + ch * 96 + 360).  Only the fields used here are named. */
struct t41_vae_sensor {
	u8 rsv_000[160];
	u32 again;		/* 160: analog gain code that was set last */
	u32 dgain;		/* 164 */
	u8 rsv_168[176 - 168];
	u32 it;			/* 176: integration time that was set last */
	u8 rsv_180[196 - 180];
	u32 alloc_again;	/* 196: sensor driver functions (log2 gain 16.16, 16, &code) -> realized log2 gain */
	u32 alloc_again_short;	/* 200 */
	u32 alloc_dgain;	/* 204 */
	u32 alloc_dgain_short;	/* 208 */
	u32 alloc_it;		/* 212: (lines, 0, &code) -> realized lines; 0 = the sensor takes any value */
	u32 alloc_it_short;	/* 216 */
	u8 rsv_220[272 - 220];
	u32 it_short;		/* 272 */
	u32 rsv_276;
	u32 again_short;	/* 280 */
	u32 rsv_284;
	u32 expo;		/* 288: again << 16 | integration time */
	u32 expo_short;		/* 292 */
	u8 rsv_296[308 - 296];
	u32 dgain_short;	/* 308 */
};

/* values the frame interrupt hands to the sensor driver, g_ispcore + 476 + ch * 80: flag and value */
struct t41_vae_sensor_change {
	u32 again_set, again;			/* 476 */
	u32 again_short_set, again_short;	/* 484 */
	u32 dgain_set, dgain;			/* 492 */
	u32 it_set, it;				/* 500 */
	u32 it_short_set, it_short;		/* 508 */
	u32 rsv_516[2];
	u32 expo_set, expo;			/* 524 */
	u32 expo_short_set, expo_short;		/* 532 */
	u32 dgain_short_set, dgain_short;	/* 540 */
	u32 rsv_548[2];
};

/* what the AE asks for, filled by the alloc callbacks with the sensor's register codes */
struct t41_vae_sensor_ctl {
	u32 ch;
	u16 again;		/* 4 */
	u16 dgain;		/* 6 */
	u8 rsv_08[10];
	u16 again_short;	/* 18 */
	u16 it;			/* 20 */
	u16 it_short;		/* 22 */
	u16 dgain_short;	/* 24 */
	u16 rsv_1a;
};

/* the integration time setters get the channel 12 bytes into their argument (another vendor structure) */
struct t41_vae_sensor_time_ctl {
	u32 rsv[3];
	struct t41_vae_sensor_ctl ctl;
};

/* sensor_ctrl_main + 332: function pointers, called with (value, control block) */
struct t41_vae_sensor_ops {
	u32 alloc_again;	/* 332 */
	u32 alloc_again_short;
	u32 alloc_dgain;
	u32 alloc_dgain_short;	/* 344 */
	u32 alloc_it;
	u32 alloc_it_short;
	u32 set_it;		/* 356 */
	u32 set_it_short;
	u32 start_changes;
	u32 end_changes;
	u32 set_again;		/* 372 */
	u32 set_again_short;
	u32 set_dgain;
	u32 set_dgain_short;	/* 384 */
};

T41AE_AT(t41_vae_sensor, alloc_again, 196); T41AE_AT(t41_vae_sensor, it_short, 272); T41AE_AT(t41_vae_sensor, dgain_short, 308);
T41AE_AT(t41_vae_sensor_change, expo_set, 524 - 476); T41AE_AT(t41_vae_sensor_change, dgain_short, 544 - 476);
T41AE_AT(t41_vae_sensor_ctl, again_short, 18); T41AE_AT(t41_vae_sensor_ctl, dgain_short, 24);
T41AE_AT(t41_vae_sensor_time_ctl, ctl, 12); T41AE_AT(t41_vae_sensor_ops, set_dgain_short, 384 - 332);
_Static_assert(sizeof(struct t41_vae_sensor_change) == 80, "T41 sensor change record");

static inline u32 t41ae_core(void)
{
	return *(u32 *)(void *)g_ispcore;
}
static inline struct t41_vae_sensor *t41ae_sensor(u32 ch)
{
	return (struct t41_vae_sensor *)(uintptr_t)*(u32 *)(uintptr_t)(t41ae_core() + ch * 96 + 360);
}
static inline struct t41_vae_sensor_change *t41ae_sensor_change(u32 ch)
{
	return (struct t41_vae_sensor_change *)(uintptr_t)(t41ae_core() + ch * 80 + 476);
}
static inline const struct t41_vae_sensor_ops *t41ae_sensor_ops(void)
{
	return (const struct t41_vae_sensor_ops *)(void *)(sensor_ctrl_main_storage + 332);
}

/* call through a function pointer of the sensor block or of sensor_ctrl_main; a pointer that is not a kernel
 * address gives 0 and a guard note (the vendor jumps to it) */
static u32 t41ae_call_ptr(u32 fn, u32 w0, u32 w1, u32 w2, u32 site)
{
	u32 frame[8] __aligned(8);

	return (u32)vae_call(fn, w0, w1, w2, 0, (u32)(uintptr_t)frame, site);
}

/* ask the sensor driver for the nearest gain it can do: its register code goes to *code, the realized gain is returned */
static u32 t41ae_sensor_alloc_gain(u32 fn, u32 log_gain, u16 *code, u32 site)
{
	u32 out = 0;
	u32 real = t41ae_call_ptr(fn, log_gain, 16, (u32)(uintptr_t)&out, site);

	*code = (u16)out;
	return real;
}

static u32 t41ae_sensor_alloc_again(u32 log_gain, struct t41_vae_sensor_ctl *ctl)
{
	return t41ae_sensor_alloc_gain(t41ae_sensor(ctl->ch)->alloc_again, log_gain, &ctl->again, 0x12508);
}

static u32 t41ae_sensor_alloc_again_short(u32 log_gain, struct t41_vae_sensor_ctl *ctl)
{
	return t41ae_sensor_alloc_gain(t41ae_sensor(ctl->ch)->alloc_again_short, log_gain, &ctl->again_short, 0x12560);
}

static u32 t41ae_sensor_alloc_dgain(u32 log_gain, struct t41_vae_sensor_ctl *ctl)
{
	return t41ae_sensor_alloc_gain(t41ae_sensor(ctl->ch)->alloc_dgain, log_gain, &ctl->dgain, 0x125b8);
}

/* the same for an integration time; check = the pointer that decides whether the sensor has such a function */
static u32 t41ae_sensor_alloc_time(u32 check, u32 fn, u32 lines, u16 *code, u32 site)
{
	u32 out = 0, real;

	if (!check) {
		*code = (u16)lines;
		return lines;
	}
	real = t41ae_call_ptr(fn, lines, 0, (u32)(uintptr_t)&out, site);
	*code = (u16)out;
	return real;
}

static u32 t41ae_sensor_alloc_it(u32 lines, struct t41_vae_sensor_ctl *ctl)
{
	const struct t41_vae_sensor *sn = t41ae_sensor(ctl->ch);

	return t41ae_sensor_alloc_time(sn->alloc_it, sn->alloc_it, lines, &ctl->it, 0x12674);
}

/* vendor quirk, kept: the short function is called when the long one exists */
static u32 t41ae_sensor_alloc_it_short(u32 lines, struct t41_vae_sensor_ctl *ctl)
{
	const struct t41_vae_sensor *sn = t41ae_sensor(ctl->ch);

	return t41ae_sensor_alloc_time(sn->alloc_it, sn->alloc_it_short, lines, &ctl->it_short, 0x126dc);
}

/* the set callbacks: remember the value and, when it changed, flag it for the frame interrupt */
static void t41ae_sensor_set_it(u32 it, u32 ch)
{
	struct t41_vae_sensor *sn = t41ae_sensor(ch);
	struct t41_vae_sensor_change *chg = t41ae_sensor_change(ch);

	sn->expo = (sn->expo & 0xffff0000) + it;
	if (it == sn->it)
		return;
	sn->it = it;
	chg->it_set = 1;
	chg->it = it;
	chg->expo_set = 1;
	chg->expo = sn->expo;
}

static void t41ae_sensor_set_it_short(u32 it, u32 ch)
{
	struct t41_vae_sensor *sn = t41ae_sensor(ch);
	struct t41_vae_sensor_change *chg = t41ae_sensor_change(ch);

	sn->expo_short = (sn->expo_short & 0xffff0000) + it;
	if (it == sn->it_short)
		return;
	sn->it_short = it;
	chg->it_short_set = 1;
	chg->it_short = it;
	chg->expo_short_set = 1;
	chg->expo_short = sn->expo_short;
}

static void t41ae_sensor_set_again(u32 gain, u32 ch)
{
	struct t41_vae_sensor *sn = t41ae_sensor(ch);
	struct t41_vae_sensor_change *chg = t41ae_sensor_change(ch);

	sn->expo = (sn->expo & 0xffff) | (gain << 16);
	if (gain == sn->again)
		return;
	sn->again = gain;
	chg->again_set = 1;
	chg->again = gain;
	chg->expo_set = 1;
	chg->expo = sn->expo;
}

static void t41ae_sensor_set_again_short(u32 gain, u32 ch)
{
	struct t41_vae_sensor *sn = t41ae_sensor(ch);
	struct t41_vae_sensor_change *chg = t41ae_sensor_change(ch);

	sn->expo_short = (sn->expo_short & 0xffff) | (gain << 16);
	if (gain == sn->again_short)
		return;
	sn->again_short = gain;
	chg->again_short_set = 1;
	chg->again_short = gain;
	chg->expo_short_set = 1;
	chg->expo_short = sn->expo_short;
}

static void t41ae_sensor_set_dgain(u32 gain, u32 ch)
{
	struct t41_vae_sensor *sn = t41ae_sensor(ch);
	struct t41_vae_sensor_change *chg = t41ae_sensor_change(ch);

	if (gain == sn->dgain)
		return;
	sn->dgain = gain;
	chg->dgain_set = 1;
	chg->dgain = gain;
}

/* ---- ISP digital gain registers (black level block, green balance block) ---- */

/* gain * base >> 12, rounded; the product wraps at 32 bits like the vendor's */
static inline u32 t41ae_dgain_scale(u32 base, u32 gain)
{
	return (u32)t41ae_round_int64((s64)(u64)(u32)(base * gain), 12);
}

static inline u32 t41ae_umax3(u32 a, u32 b, u32 c)
{
	u32 m = a < b ? b : a;

	return c < m ? m : c;
}

/* register format for the largest gain: 0 = x.10 .. 2 = x.12 with two bits less each, 3 = out of range */
static inline u32 t41ae_dgain_range(u32 max)
{
	return max >> 17 ? 3 : max >> 16 ? 2 : max >> 15 ? 1 : 0;
}

/* a gain in that format, not below 1.0; out of range: 16384 */
static u32 t41ae_dgain_code(u32 gain, u32 range)
{
	if (range == 3)
		return 16384;
	return (u32)t41ae_max((s64)(u64)(u32)t41ae_round_int64((s64)(u64)gain, range), 1024 << range);
}

/* vendor tisp_blc_ae_write_dgain: three gains (x.10) times the base of the long or short exposure; the middle one
 * only counts for the range (its register value is computed by the vendor and dropped) */
static void t41ae_blc_write_dgain(u32 ch, u32 short_exp, u32 gain0, u32 gain1, u32 gain2)
{
	u32 base = *(const u32 *)(uintptr_t)(blc_info[ch] + (short_exp << 5) + 12);
	u32 reg = short_exp ? 0x2030 : 0x2024;
	u32 d0 = t41ae_dgain_scale(base, gain0), d1 = t41ae_dgain_scale(base, gain1), d2 = t41ae_dgain_scale(base, gain2);
	u32 range = t41ae_dgain_range(t41ae_umax3(d0, d1, d2));
	u32 lo = t41ae_dgain_code(d0, range), hi = t41ae_dgain_code(d2, range);

	system_reg_write(reg, ((hi << 16) & 0x7fff0000) | (lo & 0x7fff));
	system_reg_write(reg + 4, (hi & 0x7fff) | (1024 << 16));
	system_reg_write(reg + 8, range);
	system_reg_write(0x2000, 1);
}

/* vendor tisp_gib_ae_write_dgain: four gains (x.10) times the base of the block; the fourth one counts for the range
 * only when the block says so */
static void t41ae_gib_write_dgain(u32 ch, u32 gain0, u32 gain1, u32 gain2, u32 gain3)
{
	const u8 *gib = (const u8 *)(uintptr_t)gib_info[ch];
	u32 base = *(const u32 *)(const void *)(gib + 16), with3 = gib[41];
	u32 d0 = t41ae_dgain_scale(base, gain0), d1 = t41ae_dgain_scale(base, gain1);
	u32 d2 = t41ae_dgain_scale(base, gain2), d3 = t41ae_dgain_scale(base, gain3);
	u32 max = t41ae_umax3(d0, d1, d2), range;

	if (with3 && max < d3)
		max = d3;
	range = t41ae_dgain_range(max);
	d0 = t41ae_dgain_code(d0, range);
	d1 = t41ae_dgain_code(d1, range);
	d2 = t41ae_dgain_code(d2, range);
	d3 = t41ae_dgain_code(d3, range);
	system_reg_write(0x803c, range);
	system_reg_write(0x8000, ((d1 << 16) & 0x7fff0000) | (d0 & 0x7fff));
	system_reg_write(0x8004, ((d3 << 16) & 0x7fff0000) | (d2 & 0x7fff));
	system_reg_write(0x8040, 1);
}

/* ---- custom AE library: apply its exposure (tx_isp_set_ae_algo_handle) ---- */

/* event record of tisp_event_push, 48 bytes */
struct t41_vae_event {
	u32 rsv_00[2];
	u32 id;
	u32 rsv_0c;
	u32 arg[2];
	u32 rsv_18[6];
};

/* push event id with one 64-bit value; returns the two argument words as they are after the push */
static u64 t41ae_push_event(u32 ch, u32 id, u64 val)
{
	struct t41_vae_event ev = { .id = id, .arg = { (u32)val, (u32)(val >> 32) } };

	vae_x_tisp_event_push(ch, (u32)(uintptr_t)&ev, 0, 0, 0);
	return T41AE_U64(ev.arg[0], ev.arg[1]);
}

/* gain (x.10) -> the gain the sensor realizes for it (alloc_fn: a sensor_ctrl_main callback); *raw gets it with
 * 6 more fraction bits */
static u32 t41ae_sensor_gain(u32 gain, u32 alloc_fn, struct t41_vae_sensor_ctl *ctl, u32 *raw, u32 site)
{
	u32 log_gain = t41ae_log2_fixed_to_fixed(gain << 6, 16, 16);
	u32 real = t41ae_math_exp2(t41ae_call_ptr(alloc_fn, log_gain, (u32)(uintptr_t)ctl, 0, site), 16, 16);

	if (raw)
		*raw = real;
	return real >> 6;
}

/* gain (x.10) as the events carry it: log2, 16.16 */
static inline u32 t41ae_custom_log_gain(u32 gain)
{
	return t41ae_log2_fixed_to_fixed(gain << 6, 16, 16);
}

/*
 * Vendor tisp_ae_algo_handle: hand the exposure of the custom AE library to the sensor (through the
 * sensor_ctrl_main callbacks), give the part the sensor cannot do to the ISP digital gain, keep the realized
 * values in the AE state and push an event for every value that changed since the last call.
 * Vendor quirks, kept: the short analog gain is compared with a constant zero table (ta_custom_again_short is
 * read-only data) and remembered in the slot of the long analog gain; the short total gain event goes to channel 0;
 * without WDR the short analog gain of the library is taken as it came.
 */
static void t41ae_algo_handle(u32 ch, const struct t41_vae_custom_expo *in)
{
	const struct t41_vae_sensor_ops *ops = t41ae_sensor_ops();
	const u32 *info = (const u32 *)(uintptr_t)ae_info[ch];
	struct t41_vae_state *st = (struct t41_vae_state *)(uintptr_t)info[1];
	struct t41_vae_sensor_time_ctl tm = { .ctl = { .ch = ch } };
	struct t41_vae_sensor_ctl gn = { .ch = ch };
	u32 again = in->again, again_short = in->again_short, isp_dgain = in->isp_dgain;
	u32 it, again_raw, dgain, ev, tgain, ev_short = 0, tgain_short = 0, wdr, log_gain;

	it = t41ae_call_ptr(ops->alloc_it, in->it, (u32)(uintptr_t)&tm.ctl, 0, 0x2c0f4);
	if (in->it != it)	/* fewer lines than asked for: the analog gain makes up for it */
		again = t41ae_fix_div_32(10, t41ae_fix_mult2_32(10, again, in->it << 10), it << 10);
	t41ae_call_ptr(ops->set_it, tm.ctl.it, (u32)(uintptr_t)&tm, 0, 0x2c0f4);
	st->real.it = it;

	again = t41ae_sensor_gain(again, ops->alloc_again, &gn, &again_raw, 0x2c0f4);
	t41ae_call_ptr(ops->set_again, gn.again, (u32)(uintptr_t)&gn, 0, 0x2c0f4);
	gn.ch = ch;
	st->real.again = again;

	dgain = t41ae_sensor_gain(in->dgain, ops->alloc_dgain, &gn, NULL, 0x2c0f4);
	t41ae_call_ptr(ops->set_dgain, gn.dgain, (u32)(uintptr_t)&gn, 0, 0x2c0f4);
	st->real.dgain = dgain;

	wdr = info[3];
	if (wdr)
		t41ae_blc_write_dgain(ch, 0, isp_dgain, isp_dgain, isp_dgain);
	else
		t41ae_gib_write_dgain(ch, isp_dgain, isp_dgain, isp_dgain, isp_dgain);
	t41ae_reg_set_ae_trig();
	st->real.isp_dgain = isp_dgain;
	ev = t41ae_fix_mult2_32(10, t41ae_fix_mult3_32(10, it << 10, again, dgain), isp_dgain);
	tgain = t41ae_fix_mult3_32(10, again, dgain, isp_dgain);

	if (wdr == 1) {
		u32 it_short, dgain_short, isp_dgain_short, asked, real;

		tm.ctl.ch = ch;
		it_short = t41ae_call_ptr(ops->alloc_it_short, in->it_short, (u32)(uintptr_t)&tm.ctl, 0, 0x2c0f4);
		if (in->it_short != it_short)
			again_short = t41ae_fix_div_32(10, t41ae_fix_mult2_32(10, again_short, in->it_short << 10),
						       it_short << 10);
		t41ae_call_ptr(ops->set_it_short, tm.ctl.it_short, (u32)(uintptr_t)&tm, 0, 0x2c0f4);
		st->real.it_short = it_short;

		gn.ch = ch;
		again_short = t41ae_sensor_gain(again_short, ops->alloc_again_short, &gn, NULL, 0x2c0f4);
		t41ae_call_ptr(ops->set_again_short, gn.again_short, (u32)(uintptr_t)&gn, 0, 0x2c0f4);
		gn.ch = ch;
		st->real.again_short = again_short;

		dgain_short = t41ae_sensor_gain(in->dgain_short, ops->alloc_dgain_short, &gn, NULL, 0x2c0f4);
		t41ae_call_ptr(ops->set_dgain_short, gn.dgain_short, (u32)(uintptr_t)&gn, 0, 0x2c0f4);
		st->real.dgain_short = dgain_short;

		/* the ISP digital gain takes what the sensor gains could not do (asked: the library's analog gain,
		 * not the one corrected for the integration time) */
		asked = t41ae_fix_mult2_32(10, in->again_short, in->dgain_short);
		real = t41ae_fix_mult2_32(10, again_short, dgain_short);
		isp_dgain_short = t41ae_fix_mult2_32(10, in->isp_dgain_short, t41ae_fix_div_32(10, asked, real));
		t41ae_blc_write_dgain(ch, 1, isp_dgain_short, isp_dgain_short, isp_dgain_short);
		t41ae_reg_set_ae_trig();
		st->real.isp_dgain_short = isp_dgain_short;
		ev_short = t41ae_fix_mult2_32(10, t41ae_fix_mult3_32(10, it_short << 10, again_short, dgain_short),
					      isp_dgain_short);
		tgain_short = t41ae_fix_mult3_32(10, again_short, dgain_short, isp_dgain_short);
	}

	if (vae_ta_custom_ev[ch] != ev) {
		st->evt_ev = t41ae_push_event(ch, 6, ev);
		vae_ta_custom_ev[ch] = ev;
	}
	if (vae_ta_custom_tgain[ch] != tgain) {
		log_gain = t41ae_custom_log_gain(tgain);
		t41ae_push_event(ch, 4, log_gain);
		st->evt_tgain = log_gain;
		vae_ta_custom_tgain[ch] = tgain;
	}
	if (vae_ta_custom_again[ch] != again) {
		log_gain = t41ae_log2_fixed_to_fixed(again_raw & ~63U, 16, 16);
		t41ae_push_event(ch, 5, log_gain);
		vae_ta_custom_again[ch] = again;
		st->real.again = again;
		st->evt_again = log_gain;
	}
	if (vae_ta_custom_ev_short[ch] != ev_short) {
		st->evt_ev_short = t41ae_push_event(ch, 10, ev_short);
		vae_ta_custom_ev_short[ch] = ev_short;
	}
	if (vae_ta_custom_tgain_short[ch] != tgain_short) {
		log_gain = t41ae_custom_log_gain(tgain_short);
		t41ae_push_event(0, 8, log_gain);
		vae_ta_custom_tgain_short[ch] = tgain_short;
		st->evt_tgain_short = log_gain;
	}
	if (again_short != 0) {	/* vendor: != ta_custom_again_short[ch], read-only zeros */
		log_gain = t41ae_custom_log_gain(again_short);
		t41ae_push_event(ch, 9, log_gain);
		vae_ta_custom_again[ch] = again_short;
		st->real.again_short = again_short;
		st->evt_again_short = log_gain;
	}
}

/* ---- the AE's own exposure to the sensor ---- */

/* vendor tisp_set_sensor_analog_gain / tisp_set_sensor_short_analog_gain: gain (x.10) to the sensor through the two
 * callbacks, returns the gain the sensor does.  (The vendor passes all of sensor_ctrl_main by value for them.) */
static u32 t41ae_set_sensor_again(u32 ch, u32 gain, u32 alloc_fn, u32 set_fn)
{
	struct t41_vae_sensor_ctl ctl = { .ch = ch };
	u32 real = t41ae_sensor_gain(gain, alloc_fn, &ctl, NULL, 0x275f8);

	t41ae_call_ptr(set_fn, ctl.again, (u32)(uintptr_t)&ctl, 0, 0x275f8);
	return real;
}

static u32 t41ae_set_sensor_again_short(u32 ch, u32 gain, u32 alloc_fn, u32 set_fn)
{
	struct t41_vae_sensor_ctl ctl = { .ch = ch };
	u32 real = t41ae_sensor_gain(gain, alloc_fn, &ctl, NULL, 0x277a4);

	t41ae_call_ptr(set_fn, ctl.again_short, (u32)(uintptr_t)&ctl, 0, 0x277a4);
	return real;
}

/* vendor tisp_set_ae_long_ag: when the wanted analog gain (cache expo[1]) is not the one the sensor has, set it,
 * keep what the sensor does and let the digital gain (expo[3]) make up for the difference, up to its limit.
 */
static void t41ae_set_long_ag(u32 ch)
{
	const struct t41_vae_sensor_ops *ops = t41ae_sensor_ops();
	struct t41_vae_cache *cache = t41ae_cache(ch);
	u32 pos = t41ae_bank(ch)->fix_pos & 0xffff;
	u32 gain = cache->expo[1], dgain = cache->expo[3], real;

	if (t41ae_state(ch)->cur_again == gain)
		return;
	real = t41ae_set_sensor_again(ch, gain, ops->alloc_again, ops->set_again);
	cache->expo[1] = real;
	if (cache->keep_dgain || cache->keep_dgain_all)
		return;
	dgain = t41ae_fix_div_32(pos, t41ae_fix_mult2_32(pos, gain, dgain), real);
	cache->expo[3] = dgain < cache->max_dgain ? dgain : cache->max_dgain;
}

/* vendor tisp_set_ae_short_ag: the same for the short exposure (the sensor's short gain: AE state + 0x1dd4) */
static void t41ae_set_short_ag(u32 ch)
{
	const struct t41_vae_sensor_ops *ops = t41ae_sensor_ops();
	struct t41_vae_cache *cache = t41ae_cache(ch);
	u32 pos = t41ae_bank(ch)->fix_pos & 0xffff;
	u32 gain = cache->expo_short[1], dgain = cache->expo_short[3], real;

	if (t41ae_state(ch)->cur_again_short == gain)
		return;
	real = t41ae_set_sensor_again_short(ch, gain, ops->alloc_again_short, ops->set_again_short);
	cache->expo_short[1] = real;
	if (cache->keep_dgain_short || cache->keep_dgain_all)
		return;
	dgain = t41ae_fix_div_32(pos, t41ae_fix_mult2_32(pos, gain, dgain), real);
	cache->expo_short[3] = dgain < cache->max_dgain_short ? dgain : cache->max_dgain_short;
}

/* vendor tisp_ae_long_set_sensor_integration_time / ..short..: cache expo[0] (16 bits) to the sensor */
static void t41ae_long_set_sensor_it(u32 ch)
{
	struct t41_vae_sensor_time_ctl tm;	/* only the channel is set, as in the vendor's */

	tm.ctl.ch = ch;
	t41ae_call_ptr(t41ae_sensor_ops()->set_it, t41ae_cache(ch)->expo[0] & 0xffff, (u32)(uintptr_t)&tm, 0, 0x27568);
}

static void t41ae_short_set_sensor_it(u32 ch)
{
	struct t41_vae_sensor_time_ctl tm;

	tm.ctl.ch = ch;
	t41ae_call_ptr(t41ae_sensor_ops()->set_it_short, t41ae_cache(ch)->expo_short[0] & 0xffff, (u32)(uintptr_t)&tm, 0, 0x275b0);
}

/* lines per frame at frame rate 1 (pos fraction bits): frame_lines * current frame rate */
static inline u32 t41ae_lines_per_second(u32 ch, u32 pos)
{
	return t41ae_fix_mult2_32(pos, (u32)t41ae_state(ch)->frame_lines << (pos & 31), t41ae_cache(ch)->cur_fps);
}

/* vendor tisp_ae_fps_calc_max_exp: longest integration time at frame rate fps: the frame grows, the lines the
 * sensor needs for itself (frame_lines - its longest integration time, sensor_ctrl_main + ch * 108 + 52) stay */
static u32 t41ae_fps_calc_max_exp(u32 ch, u32 fps)
{
	u32 pos = (u16)t41ae_bank(ch)->fix_pos;
	u32 blank = t41ae_state(ch)->frame_lines - *(const u32 *)(const void *)(sensor_ctrl_main_storage + ch * 108 + 52);
	u32 lines = t41ae_fix_div_32(pos, t41ae_lines_per_second(ch, pos), fps) >> (pos & 31);

	return lines < blank ? 0 : lines - blank;
}

/* vendor tisp_ae_max_exp_calc_fps: frame rate at which exp is the longest integration time */
static u32 t41ae_max_exp_calc_fps(u32 ch, u32 exp)
{
	u32 pos = (u16)t41ae_bank(ch)->fix_pos;
	u32 lines = t41ae_state(ch)->frame_lines + (exp - t41ae_cache(ch)->max_it);

	return t41ae_fix_div_32(pos, t41ae_lines_per_second(ch, pos), lines << (pos & 31));
}

/* vendor tisp_set_ae_sensor_fps: with the exposure list on, keep bank.fps inside the limits and hand it to the
 * sensor as (2 * fps) << 16 | 2 when that is not the frame rate of tisp_par_info (sensor_ctrl_main + 420) */
static void t41ae_set_sensor_fps(u32 ch)
{
	struct t41_vae_bank *par = t41ae_bank(ch);
	const struct t41_vae_cache *cache = t41ae_cache(ch);
	struct t41_vae_sensor_time_ctl tm;
	u32 fps;

	if (par->ev_list_en != 1)
		return;
	if (cache->fps_max < par->fps)
		par->fps = cache->fps_max;
	else if (par->fps < cache->fps_min)
		par->fps = cache->fps_min;
	fps = (((par->fps << 1) >> (par->fix_pos & 31)) << 16) + 2;
	if (*(const u32 *)(const void *)(tisp_par_info_storage + ch * 160 + 48) == fps)
		return;
	tm.ctl.ch = ch;
	t41ae_call_ptr(*(const u32 *)(const void *)(sensor_ctrl_main_storage + 420), fps, (u32)(uintptr_t)&tm, 0, 0x22870);
}

/* a delay line of the AE cache as a plain pointer into the cache block (see tisp_ae_long_ev_alloc) */
#define T41AE_LINE(type, cache, member) ((type *)(void *)((u8 *)(cache) + offsetof(struct t41_vae_cache, member)))

/*
 * Vendor tisp_ae_long_ev_alloc, every AE frame: time and analog gain of the cache go to the sensor, the exposure is
 * pushed into the delay lines, and what the picture shows now (apply_delay frames old) goes to the ISP digital gain
 * and, as events, to the other ISP blocks.  Vendor quirks, kept: the digital gain is taken apply_delay frames back,
 * exposure value and gains one frame more; the two gain events go to channel 0.  The lines are shifted pairwise as
 * the vendor does; a delay above 8 runs one line into the next (and the short ones into expo_short), so they are
 * addressed through T41AE_LINE(), not through the 10-entry array members.
 */
static void t41ae_long_ev_alloc(u32 ch)
{
	const u32 *info = (const u32 *)(uintptr_t)ae_info[ch];
	const struct t41_vae_bank *par = (const struct t41_vae_bank *)(uintptr_t)info[0];
	struct t41_vae_state *st = (struct t41_vae_state *)(uintptr_t)info[1];
	struct t41_vae_cache *cache = t41ae_cache(ch);
	u32 delay = par->apply_delay, pos = par->fix_pos & 0xffff, at = delay & 0xffff, dgain, log_gain;
	u64 *ev_line = T41AE_LINE(u64, cache, ev_delay), ev;
	u32 *again_line = T41AE_LINE(u32, cache, again_delay), *dgain_line = T41AE_LINE(u32, cache, dgain_delay);
	u32 *tgain_line = T41AE_LINE(u32, cache, tgain_delay);
	s32 i;

	t41ae_long_set_sensor_it(ch);
	t41ae_set_long_ag(ch);
	st->cur_it = cache->expo[0];
	st->cur_again = cache->expo[1];
	st->cur_dgain = cache->expo[3];

	for (i = (s16)delay; i >= 0; i--) {
		ev_line[i + 1] = ev_line[i];
		tgain_line[i + 1] = tgain_line[i];
	}
	ev_line[0] = t41ae_fix_mult3_64(pos, (u64)cache->expo[0] << (pos & 63), cache->expo[1], cache->expo[3]);
	tgain_line[0] = t41ae_fix_mult2_32(pos, cache->expo[1], cache->expo[3]);
	for (i = (s16)delay; i >= 0; i--) {
		again_line[i + 1] = again_line[i];
		dgain_line[i + 1] = dgain_line[i];
	}
	again_line[0] = cache->expo[1];
	dgain_line[0] = cache->expo[3];

	dgain = dgain_line[at];
	if (info[3] == 1)
		t41ae_blc_write_dgain(ch, 0, dgain, dgain, dgain);
	else
		t41ae_gib_write_dgain(ch, dgain, dgain, dgain, dgain);

	ev = ev_line[at + 1];
	st->evt_ev = ev;
	if (cache->start_frames) {
		cache->start_frames--;
		ev = par->start_ev << 10;
	}
	t41ae_push_event(ch, 6, ev);
	log_gain = t41ae_custom_log_gain(tgain_line[at + 1]);
	st->evt_tgain = log_gain;
	t41ae_push_event(0, 4, log_gain);
	log_gain = t41ae_custom_log_gain(again_line[at + 1]);
	st->evt_again = log_gain;
	t41ae_push_event(0, 5, log_gain);
}

/*
 * Vendor tisp_ae_short_expt: the short exposure (WDR) for the long one of the cache.  Its exposure value is the long
 * one / short_ratio, or it is read from the short_ev table at the long exposure value (ev_work is the x axis; the
 * first / last value outside the table, entry 0's segment when no segment fits); at least 1.  The table values and
 * the interpolation have no fraction bits (the vendor interpolates the low words of the table).
 */
static void t41ae_short_expt(u32 ch)
{
	struct t41_vae_bank *par = t41ae_bank(ch);
	struct t41_vae_cache *cache = t41ae_cache(ch);
	u32 pos = (u16)par->fix_pos, sh = pos & 63, it = 1, again = 1024, dgain = 1024, i;
	u64 ev = t41ae_fix_mult3_64(pos, (u64)cache->expo[0] << sh, cache->expo[1], cache->expo[3]);
	u64 one = (u64)(s64)(s32)(1U << (pos & 31)), ev_short;

	if (par->short_by_ratio) {
		ev_short = t41ae_fix_div(pos, ev, (u64)par->short_ratio << sh);
	} else {
		for (i = 0; i < T41_AE_ZONES; i++) {
			u64 v = par->short_ev[i];

			if (par->target_scale_en == 1)
				v = (v * par->short_ev_scale) >> 7;
			par->short_ev_work[i] = v ? v : 1;
		}
		if (ev <= par->ev_work[0] << sh) {
			ev_short = par->short_ev_work[0];
		} else if (ev >= par->ev_work[T41_AE_ZONES - 1] << sh) {
			ev_short = par->short_ev_work[T41_AE_ZONES - 1];
		} else {
			for (i = 0; i < T41_AE_ZONES - 1; i++)
				if (ev >= par->ev_work[i] << sh && ev <= par->ev_work[i + 1] << sh)
					break;
			if (i == T41_AE_ZONES - 1)
				i = 0;
			ev_short = t41ae_bilinear_intp(ev >> sh, par->ev_work[i], par->ev_work[i + 1], (u32)par->short_ev_work[i],
						       (u32)par->short_ev_work[i + 1]);
		}
		ev_short <<= sh;
	}
	if (ev_short <= one)
		ev_short = one;
	t41ae_short_ev_alloc_calc(ch, ev_short, &it, &again, &dgain);
	cache->expo_short[0] = it;
	cache->expo_short[1] = again;
	cache->expo_short[3] = dgain;
}

/* Vendor tisp_ae_short_ev_alloc: the same for the short exposure (WDR); skipped while the AE is stable */
static void t41ae_short_ev_alloc(u32 ch)
{
	const u32 *info = (const u32 *)(uintptr_t)ae_info[ch];
	const struct t41_vae_bank *par = (const struct t41_vae_bank *)(uintptr_t)info[0];
	struct t41_vae_state *st = (struct t41_vae_state *)(uintptr_t)info[1];
	struct t41_vae_cache *cache = t41ae_cache(ch);
	u32 delay = par->apply_delay, pos = (u16)par->fix_pos, at = delay & 0xffff, dgain, log_gain, ev;
	u32 start = t41ae_fix_div_32(pos, (u32)par->start_ev << 10, (u32)par->short_ratio << (pos & 31)) >> (pos & 31);
	u32 *ev_short_line = T41AE_LINE(u32, cache, ev_short_delay), *dgain_short_line = T41AE_LINE(u32, cache, dgain_short_delay);
	u32 *tgain_short_line = T41AE_LINE(u32, cache, tgain_short_delay);
	s32 i;

	if (!start)
		start = 1;
	if (st->stable && !cache->retune)
		return;
	t41ae_short_expt(ch);
	t41ae_short_set_sensor_it(ch);
	if (par->short_ag_fixed != 1)
		t41ae_set_short_ag(ch);
	st->cur_it_short = cache->expo_short[0];
	st->cur_again_short = cache->expo_short[1];
	st->cur_dgain_short = cache->expo_short[3];

	for (i = (s16)delay; i >= 0; i--) {
		ev_short_line[i + 1] = ev_short_line[i];
		tgain_short_line[i + 1] = tgain_short_line[i];
		dgain_short_line[i + 1] = dgain_short_line[i];
	}
	ev_short_line[0] = t41ae_fix_mult3_32(pos, cache->expo_short[0] << (pos & 31), cache->expo_short[1],
						     cache->expo_short[3]);
	tgain_short_line[0] = t41ae_fix_mult2_32(pos, cache->expo_short[1], cache->expo_short[3]);
	dgain_short_line[0] = cache->expo_short[3];

	dgain = dgain_short_line[at];
	t41ae_blc_write_dgain(ch, 1, dgain, dgain, dgain);

	ev = ev_short_line[at + 1];
	st->evt_ev_short = ev;
	if (cache->start_frames_short) {
		cache->start_frames_short--;
		ev = start << 10;
	}
	t41ae_push_event(ch, 10, ev);
	log_gain = t41ae_custom_log_gain(tgain_short_line[at + 1]);
	st->evt_tgain_short = log_gain;
	t41ae_push_event(0, 8, log_gain);
}

/*
 * Vendor tisp_ae_clac_deflicker_cfg: table of the integration times that are whole flicker periods (k / (2 * mains
 * frequency), in lines at the current frame rate), as many as fit into the frame at the lowest frame rate (1..120),
 * the rest of the 120 entries repeats the last one.  The vendor divides lines by the flicker rate again for every
 * entry; it is the same quotient, taken once here.
 */
static void t41ae_clac_deflicker_cfg(u32 ch)
{
	const struct t41_vae_bank *par = t41ae_bank(ch);
	const struct t41_vae_cache *cache = t41ae_cache(ch);
	struct t41_vae_state *st = t41ae_state(ch);
	u32 pos = (u16)par->fix_pos, sh = pos & 31;
	u32 rate = (par->flicker_hz << 1) << sh, fps = cache->cur_fps, lines = (u32)st->frame_lines << sh;
	u32 n = (t41ae_fix_div_32(pos, rate, cache->fps_min) >> sh) & 255;
	u32 half = (u32)((s32)(1U << sh) / 2), period, k;

	n = n > 120 ? 120 : n ? n : 1;
	st->deflick_n = n;
	period = t41ae_fix_div_32(pos, lines, rate);
	for (k = 1; k <= n; k++)
		st->deflick_it[k - 1] = (t41ae_fix_mult3_32(pos, k << sh, fps, period) + half) >> sh;
	for (k = n; k < 120; k++)
		st->deflick_it[k] = st->deflick_it[n - 1];
	st->deflick_n = n - 1;
}

/* ---- sensor parameters: limits, frame rates, exposure list (tisp_ae_par_update_trig) ---- */

/* per channel in sensor_ctrl_main (108 bytes each) */
struct t41_vae_sensor_lim {
	u8 rsv_00[40];
	u32 max_again;		/* 40: log2, 16.16 */
	u32 max_dgain;		/* 44: log2, 16.16 */
	u32 min_it;		/* 48 */
	u32 max_it;		/* 52 */
	u8 rsv_56[88 - 56];
	u32 min_it_short;	/* 88 */
	u32 max_it_short;	/* 92 */
	u32 max_again_short;	/* 96: log2, 16.16 */
	u32 max_dgain_short;	/* 100: log2, 16.16 */
	u32 rsv_104;
};
_Static_assert(sizeof(struct t41_vae_sensor_lim) == 108, "T41 sensor limits");

/* per channel in tisp_par_info (160 bytes each): frame rates as numerator << 16 | denominator */
struct t41_vae_par_info {
	u8 rsv_00[48];
	u32 fps;		/* 48 */
	u32 fps_min;		/* 52 */
	u32 fps_max;		/* 56 */
	u8 rsv_60[72 - 60];
	u16 h72;		/* 72 */
	u16 frame_lines;	/* 74 */
	u8 rsv_76[160 - 76];
};
T41AE_AT(t41_vae_par_info, frame_lines, 74);

/*
 * One limit pair in use: starts as the sensor's; the user's minimum can only raise it, the user's maximum can only
 * lower it.  Vendor quirk, kept: a user maximum below the sensor's minimum gives the user's MINIMUM as the maximum.
 * A maximum below the minimum pulls the minimum down.
 */
static void t41ae_limit(bool min_en, bool max_en, u32 user_min, u32 user_max, u32 sensor_min, u32 sensor_max, u32 *min, u32 *max)
{
	if (min_en)
		*min = user_min < sensor_min ? sensor_min : user_min;
	if (max_en) {
		if (sensor_max < user_max)
			*max = sensor_max;
		else
			*max = user_max < sensor_min ? user_min : user_max;
	}
	if (*max < *min)
		*min = *max;
}

/* numerator << 16 | denominator as a fixed-point frame rate */
static inline u32 t41ae_fps_value(u32 pos, u32 code)
{
	return t41ae_fix_div_32(pos, (code >> 16) << (pos & 31), (code & 0xffff) << (pos & 31));
}

/*
 * Vendor tisp_ae_sensor_par_ctrls_update(ch, sensor_ctrl_main by value): the sensor's exposure limits go to the state
 * and, narrowed by the user's limits, to the cache and back into the bank; frame geometry and frame rates are read
 * from tisp_par_info.  With the exposure list on, the user's longest integration time is the sensor's.
 * The vendor also warns when a frame rate limit has numerator 0 (isp_printf, not available here) and stores a
 * default code that it overwrites at the end; left out.
 */
static void t41ae_sensor_par_ctrls_update(u32 ch, const u8 *sensor_ctrl)
{
	const struct t41_vae_sensor_lim *lim = (const struct t41_vae_sensor_lim *)(const void *)(sensor_ctrl + ch * 108);
	const struct t41_vae_par_info *info = (const struct t41_vae_par_info *)(const void *)(tisp_par_info_storage + ch * 160);
	struct t41_vae_bank *par = t41ae_bank(ch);
	struct t41_vae_state *st = t41ae_state(ch);
	struct t41_vae_cache *cache = t41ae_cache(ch);
	u32 pos = (u16)par->fix_pos;
	u32 user_min_it = par->user_min[0], user_min_again = par->user_min[1], user_min_dgain = par->user_min[3];
	u32 user_max_it = par->ev_list_en == 1 ? lim->max_it : par->user_max[0];
	u32 user_max_again = par->user_max[1], user_max_dgain = par->user_max[3];

	st->lim_min[0] = lim->min_it;
	st->lim_min[1] = 1024;
	st->lim_min[2] = 1024;
	st->lim_min[3] = 1024;
	st->lim_max[0] = lim->max_it;
	st->lim_max[1] = t41ae_math_exp2(lim->max_again, 16, 10);
	st->lim_max[2] = t41ae_math_exp2(lim->max_dgain, 16, 10);
	st->lim_max[3] = 32767;
	cache->min_it = st->lim_min[0];
	cache->min_again = st->lim_min[1];
	cache->min_sensor_dgain = st->lim_min[2];
	cache->min_dgain = st->lim_min[3];
	cache->max_it = st->lim_max[0];
	cache->max_again = st->lim_max[1];
	cache->max_sensor_dgain = st->lim_max[2];
	cache->max_dgain = st->lim_max[3];

	t41ae_limit(par->min_en[0] == 1, par->max_en[0] == 1, user_min_it, user_max_it, st->lim_min[0], st->lim_max[0],
		    &cache->min_it, &cache->max_it);
	par->user_min[0] = cache->min_it;
	par->user_max[0] = cache->max_it;
	t41ae_limit(par->min_en[1] == 1, par->max_en[1] == 1, user_min_again, user_max_again, st->lim_min[1], st->lim_max[1],
		    &cache->min_again, &cache->max_again);
	par->user_min[1] = cache->min_again;
	par->user_max[1] = cache->max_again;
	t41ae_limit(par->min_en[3] == 1, par->max_en[3] == 1, user_min_dgain, user_max_dgain, st->lim_min[3], st->lim_max[3],
		    &cache->min_dgain, &cache->max_dgain);
	par->user_min[3] = cache->min_dgain;
	par->user_max[3] = cache->max_dgain;

	st->frame_lines = info->frame_lines;
	st->par_h72 = info->h72;
	cache->cur_fps = t41ae_fps_value(pos, info->fps);
	cache->fps_min = t41ae_fps_value(pos, info->fps_min);
	cache->fps_max = t41ae_fps_value(pos, info->fps_max);
	par->fps_max_code = ((info->fps_max << 1) & 0xffff0000) + 2;
	par->fps_min_code = ((info->fps_min << 1) & 0xffff0000) + 2;
}

/* Vendor tisp_ae_short_sensor_par_ctrls_update(ch, sensor_ctrl_main by value): the limits of the short exposure (WDR) */
static void t41ae_short_sensor_par_ctrls_update(u32 ch, const u8 *sensor_ctrl)
{
	const struct t41_vae_sensor_lim *lim = (const struct t41_vae_sensor_lim *)(const void *)(sensor_ctrl + ch * 108);
	struct t41_vae_bank *par = t41ae_bank(ch);
	struct t41_vae_state *st = t41ae_state(ch);
	struct t41_vae_cache *cache = t41ae_cache(ch);
	u32 user_min_it = par->user_min_short[0], user_min_again = par->user_min_short[1], user_min_dgain = par->user_min_short[3];
	u32 user_max_it = par->user_max_short[0], user_max_again = par->user_max_short[1], user_max_dgain = par->user_max_short[3];

	st->lim_min_short[0] = lim->min_it_short;
	st->lim_min_short[1] = 1024;
	st->lim_min_short[2] = 1024;
	st->lim_min_short[3] = 1024;
	st->lim_max_short[0] = lim->max_it_short;
	st->lim_max_short[1] = t41ae_math_exp2(lim->max_again_short, 16, 10);
	st->lim_max_short[2] = t41ae_math_exp2(lim->max_dgain_short, 16, 10);
	st->lim_max_short[3] = 32767;
	cache->min_it_short = st->lim_min_short[0];
	cache->min_again_short = st->lim_min_short[1];
	cache->min_sensor_dgain_short = st->lim_min_short[2];
	cache->min_dgain_short = st->lim_min_short[3];
	cache->max_it_short = st->lim_max_short[0];
	cache->max_again_short = st->lim_max_short[1];
	cache->max_sensor_dgain_short = st->lim_max_short[2];
	cache->max_dgain_short = st->lim_max_short[3];

	t41ae_limit(par->min_en_short[0] == 1, par->max_en_short[0] == 1, user_min_it, user_max_it, st->lim_min_short[0],
		    st->lim_max_short[0], &cache->min_it_short, &cache->max_it_short);
	par->user_min_short[0] = cache->min_it_short;
	par->user_max_short[0] = cache->max_it_short;
	if (par->short_ag_fixed == 1) {
		cache->min_again_short = cache->min_again;
		cache->max_again_short = cache->max_again;
		if (cache->max_again_short < cache->min_again_short)
			cache->min_again_short = cache->max_again_short;
	} else {
		t41ae_limit(par->min_en_short[1] == 1, par->max_en_short[1] == 1, user_min_again, user_max_again,
			    st->lim_min_short[1], st->lim_max_short[1], &cache->min_again_short, &cache->max_again_short);
	}
	par->user_min_short[1] = cache->min_again_short;
	par->user_max_short[1] = cache->max_again_short;
	t41ae_limit(par->min_en_short[3] == 1, par->max_en_short[3] == 1, user_min_dgain, user_max_dgain, st->lim_min_short[3],
		    st->lim_max_short[3], &cache->min_dgain_short, &cache->max_dgain_short);
	par->user_min_short[3] = cache->min_dgain_short;
	par->user_max_short[3] = cache->max_dgain_short;
}

static inline u32 t41ae_clamp_low_first(u32 x, u32 low, u32 high)
{
	return x < low ? low : high < x ? high : x;
}

/*
 * Vendor tisp_ae_par_calc: line time, and the exposure list of the cache: entry 0 is the lower limits, 1..15 are the
 * bank's list with the time (microseconds) turned into lines, at most what the lowest frame rate allows.  The
 * exposure value of each entry is taken before gains (and, with the list off, times) are held inside the limits.
 */
static void t41ae_par_calc(u32 ch)
{
	const struct t41_vae_bank *par = t41ae_bank(ch);
	struct t41_vae_state *st = t41ae_state(ch);
	struct t41_vae_cache *cache = t41ae_cache(ch);
	u32 pos = (u16)par->fix_pos, sh = pos & 31, second = 1000000U << sh;
	u32 min_it = cache->min_it, max_it, i, n;

	st->line_us = t41ae_fix_div_32(pos, second, (u32)t41ae_fix_mult2(pos, cache->cur_fps, (u32)st->frame_lines << sh));
	cache->list[0].it = cache->min_it;
	cache->list[0].again = cache->min_again;
	cache->list[0].dgain = cache->min_dgain;
	max_it = t41ae_fps_calc_max_exp(ch, t41ae_fps_value(pos, par->fps_min_code));
	for (i = 0; i < T41_AE_ZONES; i++) {
		u32 it = t41ae_fps_calc_max_exp(ch, t41ae_fix_div_32(pos, second, par->ev_list[i].it << sh));

		cache->list[i + 1].it = t41ae_clamp_low_first(it, min_it, max_it);
		cache->list[i + 1].again = par->ev_list[i].again;
		cache->list[i + 1].dgain = par->ev_list[i].dgain;
	}
	for (i = 0; i < 16; i++)
		cache->list_ev[i] = t41ae_fix_mult3_64(pos, (u64)cache->list[i].it << (pos & 63), cache->list[i].again,
						       cache->list[i].dgain);
	for (n = 0; n < 15 && cache->list_ev[n] != cache->list_ev[n + 1]; n++)
		;
	st->list_n = n;

	if (par->list_unlimited)
		return;
	for (i = 0; i < 16; i++) {
		struct t41_vae_list_entry *e = &cache->list[i];

		if (!par->ev_list_en)
			e->it = t41ae_clamp_low_first(e->it, cache->min_it, cache->max_it);
		e->again = t41ae_clamp_low_first(e->again, cache->min_again, cache->max_again);
		e->dgain = t41ae_clamp_low_first(e->dgain, cache->min_dgain, cache->max_dgain);
	}
}

/*
 * Vendor tisp_ae_par_update_trig, on retune: flags and the exposure the sensor has go from the state to the cache,
 * then limits, exposure list, deflicker table and the frame rate are worked out again.  The vendor hands
 * sensor_ctrl_main to the two limit functions by value; they only read it, so it is read in place here.
 */
static void t41ae_par_update_trig(u32 ch)
{
	const u32 *info = (const u32 *)(uintptr_t)ae_info[ch];
	const struct t41_vae_bank *par = (const struct t41_vae_bank *)(uintptr_t)info[0];
	const struct t41_vae_state *st = (const struct t41_vae_state *)(uintptr_t)info[1];
	struct t41_vae_cache *cache = t41ae_cache(ch);

	memcpy(cache->keep, st->keep_cfg, sizeof(cache->keep));
	memcpy(T41AE_LINE(u32, cache, expo), &st->real, sizeof(st->real));	/* expo and expo_short */
	t41ae_sensor_par_ctrls_update(ch & 255, sensor_ctrl_main_storage);
	if (info[3] == 1) {
		/* 256 bytes from the last word of list[15] on: the short exposure list */
		memcpy((u8 *)cache + offsetof(struct t41_vae_cache, list) + sizeof(cache->list) - 4, par->list_short,
		       sizeof(par->list_short));
		t41ae_short_sensor_par_ctrls_update(ch & 255, sensor_ctrl_main_storage);
	}
	t41ae_par_calc(ch);
	t41ae_clac_deflicker_cfg(ch);
	t41ae_set_sensor_fps(ch & 255);
}

/* the luma histogram as the tuning API reports it: tisp_ae_hist (work copy) and tisp_ae_hist_last, one per channel */
struct t41_vae_hist_api {
	u32 hist[256];
	u32 band[5];	/* share of the pixels (/ 65535) below thr[0], between the thresholds, from thr[3] on */
	u8 thr[4];
	u8 rsv[4];
};
_Static_assert(sizeof(struct t41_vae_hist_api) == 1052, "T41 AE histogram report");

/*
 * Vendor api_ae_long_process, every AE frame: the first 900 bytes of the AE state go to ae_api_tmp; the histogram
 * is summed into the five bands of the API's thresholds (as shares of 65535; band 0 takes the rounding rest, an
 * empty histogram is all band 0) and stored as the last one with the bins x 4; bin 0 of the stored copy is the
 * pixel count minus the other bins.  Beyond vendor (openimp #1502, user OK 2026-12-16): the thresholds are copied
 * with 8 bytes, what is left in the block (the vendor's 16 reached bins 0 and 1 of the next channel; past both
 * arrays for channel 1).  Vendor quirk, kept: the second copy of the histogram is taken outside the lock.
 */
static void t41ae_api_long_process(u32 ch)
{
	const struct t41_vae_state *st = t41ae_state(ch);
	struct t41_vae_hist_api *cur = (struct t41_vae_hist_api *)(void *)vae_tisp_ae_hist + ch;
	struct t41_vae_hist_api *last = (struct t41_vae_hist_api *)(void *)tisp_ae_hist_last + ch;
	unsigned long flags;
	u32 total, sum = 0, i, k;

	spin_lock_irqsave(&t41_ae_last_lock, flags);
	memcpy(ae_api_tmp_storage, st, 900);
	spin_unlock_irqrestore(&t41_ae_last_lock, flags);
	memcpy(cur->hist, st->hist, sizeof(cur->hist));
	spin_lock_irqsave(&t41_ae_last_lock, flags);
	memcpy((u8 *)cur + offsetof(struct t41_vae_hist_api, thr), (const u8 *)last + offsetof(struct t41_vae_hist_api, thr), 8);
	spin_unlock_irqrestore(&t41_ae_last_lock, flags);

	for (k = 0; k < 5; k++)
		cur->band[k] = 0;
	for (i = 0; i < cur->thr[0]; i++)
		cur->band[0] += st->hist[i];
	for (k = 1; k < 4; k++)
		for (i = cur->thr[k - 1]; i < cur->thr[k]; i++)
			cur->band[k] += st->hist[i];
	i = cur->thr[3];
	do {
		cur->band[4] += st->hist[i];
	} while (++i != 256);
	total = cur->band[0] + cur->band[1] + cur->band[2] + cur->band[3] + cur->band[4];
	if (!total) {
		cur->band[0] = 65535;
		for (k = 1; k < 5; k++)
			cur->band[k] = 0;
	} else {
		for (k = 1; k < 5; k++)
			cur->band[k] = (u32)t41ae_fix_div(0, t41ae_fix_mult2(0, cur->band[k], 65535), total);
		cur->band[0] = 65535 - cur->band[4] - (cur->band[1] + cur->band[2] + cur->band[3]);
	}

	spin_lock_irqsave(&t41_ae_last_lock, flags);
	memcpy(last->hist, cur->hist, sizeof(last->hist));
	for (i = 1; i < 256; i++) {
		last->hist[i] <<= 2;
		sum += last->hist[i];
	}
	last->hist[0] = (u32)st->stat_w * st->stat_h - sum;
	memcpy(last->band, cur->band, sizeof(last->band));
	spin_unlock_irqrestore(&t41_ae_last_lock, flags);
}

/*
 * Vendor tisp_ae_calc_process, the AE frame: a changed WDR mode restarts the start-value frames; with retune set the
 * sensor parameters are read again; metering and the exposure step; the exposure goes to the sensor and the ISP
 * (not with a custom AE library, which is woken instead and answers through tisp_ae_algo_handle).
 */
static void t41ae_calc_process(u32 ch)
{
	u32 *info = (u32 *)(uintptr_t)ae_info[ch];
	const struct t41_vae_bank *par = (const struct t41_vae_bank *)(uintptr_t)info[0];
	struct t41_vae_cache *cache = t41ae_cache(ch);
	u32 mode = *(const u32 *)(const void *)(tisp_par_info_storage + 120);

	if (info[3] != mode) {
		info[3] = mode;
		cache->start_frames = par->apply_delay + 1;
		if (mode == 1)
			cache->start_frames_short = par->apply_delay + 1;
	}
	if (cache->retune) {
		cache->retune_seen = 1;
		if (!vae_ta_custom_en[ch])
			t41ae_par_update_trig(ch);
	}
	t41ae_algorithm(ch & 255);
	if (!vae_ta_custom_en[ch]) {
		t41ae_long_ev_alloc(ch & 255);
		if (((const u32 *)(uintptr_t)ae_info[ch])[3] == 1)
			t41ae_short_ev_alloc(ch & 255);
	}
	if (cache->retune_seen == 1) {
		cache->retune = 0;
		cache->retune_seen = 0;
	}
	t41ae_api_long_process(ch);
	if (vae_ta_custom_en[ch] == 1)
		vae_x_private_complete((u32)(uintptr_t)ae_algo_comp_storage + (ch << 4), 0, 0, 0, 0);
}

/* vendor tisp_ae_algo_deinit_internal: the custom AE library of the channel is gone */
static void t41ae_algo_deinit_internal(u32 ch)
{
	if (vae_ta_custom_en[ch] == 1)
		vae_ta_custom_en[ch] = 0;
}

/* ---- exposure list (bank.ev_list_en == 1): the split follows the list, the frame rate follows the integration time ---- */

/* frame rates and integration time limits tisp_ae_ev_list_alloc_calc starts with */
struct t41ae_list_fps {
	u32 slow_max_it, base_max_it, base_fps;	/* state */
	u32 cur_fps, fps_min;			/* cache */
};

static void t41ae_list_set_fps(u32 ch, u32 fps)
{
	t41ae_bank(ch)->fps = fps;
	t41ae_set_sensor_fps(ch & 255);
}

/*
 * Frame rate for integration time it: longer than the lowest rate allows: the lowest rate; longer than the start
 * rate allows: the rate at which it is the longest time (when above the lowest); shorter: back to the start rate.
 */
static void t41ae_list_fps_for(u32 ch, const struct t41ae_list_fps *f, u32 it)
{
	u32 fps;

	if (f->slow_max_it < it) {
		if (f->cur_fps != f->fps_min)
			t41ae_list_set_fps(ch, f->fps_min);
	} else if (f->base_max_it < it) {
		fps = t41ae_max_exp_calc_fps(ch, it);
		if (f->fps_min < fps && f->cur_fps != fps)
			t41ae_list_set_fps(ch, fps);
	} else if (it < f->base_max_it && f->base_fps != f->cur_fps && f->cur_fps) {
		t41ae_list_set_fps(ch, f->base_fps);
	}
}

/* a scaled by r; below min_again the digital gain takes r instead (r in units of the lowest digital gain) */
static void t41ae_list_scale_gain(u32 pos, u32 r, u32 min_again, u32 min_dgain, u32 *again, u32 *dgain)
{
	u32 v = t41ae_fix_mult2_32(pos, *again, r);

	if (v < min_again) {
		v = t41ae_fix_mult2_32(pos, *dgain, t41ae_fix_div_32(pos, r, min_dgain));
		*dgain = min_dgain < v ? v : min_dgain;
		v = min_again;
	}
	*again = v;
}

/*
 * Vendor tisp_ae_ev_list_alloc_calc: split the exposure value ev into integration time (lines), analog gain and
 * ISP digital gain along the exposure list of the cache (entry 0 = the lower limits, list_ev[] = the exposure value
 * of each entry): inside a list segment first the time grows, then the analog gain, then the digital gain.  The
 * frame rate follows the integration time (longest time: state.slow_max_it at the lowest rate).  The keep flags fix
 * factors at the state's "real" exposure like in tisp_ae_ev_alloc_calc, with absolute gains.  Anti-flicker pulls
 * the time to a multiple of the flicker period and moves the difference to the gains.
 * Vendor quirks, kept:
 * - digital gain fixed alone (mode 4): the analog gain result is the digital gain (the vendor also divides once
 *   more there and drops the result; not done here);
 * - fixed modes compare the lowest-rate limit (lines) with a time that has fraction bits;
 * - time inside the segment: the analog gain of the entry is taken whenever it is not 0;
 * - the divisions of the list path keep 32 bits of a 64-bit quotient;
 * - list_n, the entry after the last one and the deflicker index are not range checked (plain pointers here).
 */
static void t41ae_ev_list_alloc_calc(u32 ch, u64 ev, u32 *out_it, u32 *out_again, u32 *out_dgain, u32 target)
{
	const u32 *info = (const u32 *)(uintptr_t)ae_info[ch];
	const struct t41_vae_bank *par = (const struct t41_vae_bank *)(uintptr_t)info[0];
	struct t41_vae_state *st = (struct t41_vae_state *)(uintptr_t)info[1];
	struct t41_vae_cache *cache = t41ae_cache(ch);
	const u64 *list_ev = T41AE_LINE(const u64, cache, list_ev);
	const struct t41_vae_list_entry *list = T41AE_LINE(const struct t41_vae_list_entry, cache, list);
	const u16 *period = (const u16 *)(const void *)((const u8 *)st + offsetof(struct t41_vae_state, deflick_it));
	u32 margin = *(const u32 *)(const void *)(sensor_ctrl_main_storage + ch * 108 + 52);
	const struct t41ae_list_fps f = {
		.slow_max_it = st->slow_max_it, .base_max_it = st->base_max_it, .base_fps = st->base_fps,
		.cur_fps = cache->cur_fps, .fps_min = cache->fps_min,
	};
	u32 list_n = st->list_n, pos = (u16)par->fix_pos, sh = pos & 31, one = 1U << sh;
	u32 min_it = cache->min_it, min_again = cache->min_again, min_dgain = cache->min_dgain;
	u32 max_again = cache->max_again, max_dgain = cache->max_dgain;
	u32 antiflicker = par->speed_sel, deflick_short = par->deflick_short, deflick_luma = par->deflick_luma;
	u32 min_gain = t41ae_fix_mult2_32(pos, min_again, min_dgain);
	u32 it_fx = f.slow_max_it << sh, min_it_fx;
	u32 dgain_span = t41ae_fix_div_32(pos, max_dgain, min_dgain);
	u32 mode = t41ae_split_mode(cache->keep[0], cache->keep[1], cache->keep[3], cache->keep_dgain_all);
	u32 again = 0, dgain = 0, idx, k, v, r;
	bool inside = false, scale = false;
	u64 q;

	/* the vendor also works out the analog gain span and never uses it: only its divide-by-zero note is left */
	if (unlikely(!min_again))
		vae_fault_note(0, 0x174e0);
	if (mode) {
		if (mode & 1) {
			v = st->real.it;
			t41ae_list_fps_for(ch, &f, v);
			if (f.slow_max_it < v)
				st->real.it = f.slow_max_it;
			if (mode == 7)
				it_fx = t41ae_fixed_keep(&st->real.it, min_it, f.slow_max_it) << sh;
			else
				it_fx = t41ae_fixed_from(cache->expo[0], min_it, f.slow_max_it, &st->real.it) << sh;
		}
		if (mode & 2)
			again = t41ae_fixed_keep(&st->real.again, min_again, max_again);
		if (mode == 7)
			dgain = t41ae_fixed_keep(&st->real.isp_dgain, min_dgain, max_dgain);
		else if (mode & 4)
			dgain = t41ae_fixed_from(cache->expo[3], min_dgain, max_dgain, &st->real.isp_dgain);
		min_it_fx = min_it << sh;

		switch (mode) {
		case 1:		/* time fixed */
			q = t41ae_fix_div(pos, ev, it_fx);
			again = min_again;
			dgain = min_dgain;
			if (!t41ae_upto(q, min_gain)) {
				if (t41ae_upto(q, max_again)) {
					again = (u32)t41ae_fix_div(pos, ev, it_fx);
				} else {
					again = max_again;
					dgain = max_dgain;
					if (t41ae_upto(q, t41ae_fix_mult2_32(pos, max_again, max_dgain)))
						dgain = (u32)t41ae_fix_div(pos, (u32)q, max_again);
				}
			}
			break;
		case 2:		/* analog gain fixed: the digital gain result is a multiple of the lowest one */
		case 4:		/* digital gain fixed */
			q = t41ae_fix_div(pos, ev, mode == 2 ? again : dgain);
			v = dgain_span;
			if (t41ae_upto(q, t41ae_fix_mult2_32(pos, min_gain, min_it_fx))) {
				it_fx = min_it_fx;
				v = one;
			} else if (t41ae_upto(q, it_fx)) {
				t41ae_list_fps_for(ch, &f, (u32)q);
				it_fx = t41ae_whole((u32)q, pos);
				if (mode == 2)
					v = (u32)t41ae_fix_div(pos, (u32)q, it_fx);
			} else if (mode == 2 && t41ae_upto(q, t41ae_fix_mult2_32(pos, it_fx, dgain_span))) {
				v = (u32)t41ae_fix_div(pos, (u32)q, it_fx);
			}
			if (mode == 2)
				dgain = v;
			else
				again = dgain;
			break;
		case 3:		/* time and analog gain fixed */
			q = t41ae_fix_div(pos, ev, t41ae_fix_mult2_32(pos, it_fx, again));
			dgain = t41ae_rest_gain(q, min_dgain, max_dgain);
			break;
		case 5:		/* time and digital gain fixed */
			q = t41ae_fix_div(pos, ev, t41ae_fix_mult2_32(pos, it_fx, dgain));
			again = t41ae_rest_gain(q, min_again, max_again);
			break;
		case 6:		/* both gains fixed */
			q = t41ae_fix_div(pos, ev, t41ae_fix_mult2_32(pos, again, dgain));
			if (t41ae_upto(q, t41ae_fix_mult2_32(pos, min_gain, min_it_fx))) {
				it_fx = min_it_fx;
			} else if (t41ae_upto(q, it_fx)) {
				t41ae_list_fps_for(ch, &f, (u32)q);
				it_fx = t41ae_whole((u32)q, pos);
			}
			break;
		default:	/* 7: all fixed */
			break;
		}
		*out_it = it_fx >> sh;
		*out_again = again;
		*out_dgain = dgain;
		return;
	}

	/* the last entry below ev; the search ends at an entry that repeats (end of the list) */
	idx = 0;
	for (k = 0; list_ev[k] < ev; k++) {
		idx = k;
		if (k == 15 || list_ev[k + 1] == list_ev[k])
			break;
	}
	if (ev < list_ev[0]) {
		it_fx = list[0].it << sh;		/* below the list */
		again = list[0].again;
		dgain = list[0].dgain;
	} else if (list_ev[list_n] < ev) {
		it_fx = list[list_n].it << sh;		/* above the list */
		again = list[list_n].again;
		dgain = list[list_n].dgain;
	} else {
		const struct t41_vae_list_entry *e = &list[idx];

		/* frame rate of the segment: the one its upper time needs */
		if (margin < e[0].it || margin < e[1].it) {
			t41ae_list_set_fps(ch, t41ae_max_exp_calc_fps(ch, e[1].it));
		} else if (e[0].it < margin && e[1].it < margin && f.base_max_it < margin) {
			v = t41ae_max_exp_calc_fps(ch, e[1].it);
			t41ae_list_set_fps(ch, f.base_fps < v ? f.base_fps : v);
		}
		v = (u32)t41ae_fix_div(pos, ev, t41ae_fix_mult2_32(pos, e[0].again, e[0].dgain));
		if (v < e[0].it << sh) {
			it_fx = e[0].it << sh;
		} else if (e[1].it << sh < v) {
			it_fx = e[1].it << sh;
		} else {
			it_fx = (v >> sh) << sh;
			inside = true;
		}
		v = (u32)t41ae_fix_div(pos, ev, t41ae_fix_mult2_32(pos, it_fx, e[0].dgain));
		if (inside ? e[0].again != 0 : v < e[0].again) {
			again = e[0].again;
			dgain = (u32)t41ae_fix_div(pos, ev, t41ae_fix_mult2_32(pos, it_fx, again));
		} else if (e[1].again < v) {
			again = e[1].again;
			dgain = (u32)t41ae_fix_div(pos, ev, t41ae_fix_mult2_32(pos, it_fx, again));
		} else {
			again = v;
			dgain = e[0].dgain;
		}
	}

	if (antiflicker == 1) {
		u32 first = (u32)period[0] << sh;

		r = 0;
		if (!(it_fx < first)) {
			/* the period count nearest above (20 lines margin), not beyond the next list entry */
			k = (t41ae_fix_div_32(pos, (20U << sh) + it_fx, first) >> sh) & 255;
			v = (u32)period[(s32)k - 1] << sh;
			if (!(v < list[idx + 1].it << sh))
				v = list[idx + 1].it << sh;
			r = t41ae_fix_div_32(pos, it_fx, v);
			it_fx = v;
			scale = true;
		} else if (deflick_short == 1) {	/* below one period: one period */
			r = t41ae_fix_div_32(pos, it_fx, first);
			it_fx = first;
			scale = true;
		} else if (deflick_short == 2) {	/* at least one period x deflick_luma / target luma */
			v = t41ae_fix_mult2_32(pos, first, t41ae_fix_div_32(pos, deflick_luma << sh, target << sh));
			if (!(v < first)) {
				it_fx = first;
			} else if (it_fx < v) {
				r = t41ae_fix_div_32(pos, it_fx, v);
				it_fx = v;
				scale = true;
			}
		}
		if (scale)
			t41ae_list_scale_gain(pos, r, min_again, min_dgain, &again, &dgain);
	}
	*out_it = it_fx >> sh;
	*out_again = again;
	*out_dgain = dgain;
}

/* ---- API entries outside the AE frame ---- */

/*
 * vendor tisp_ae_roi_point: metering rectangle (x0, y0) .. (x1, y1) of the BV mean.  A quarter of its area becomes
 * the divisor of that mean (tisp_ae_weight_mean), the corners go to the statistics block.  Returns 0, or -1 for
 * corners in the wrong order or an area of 2^22 pixels and more (the vendor prints the corners there).
 * The channel's cache pointer keeps its check: the ioctl path can come before the AE is set up (note, no store).
 */
static s32 t41ae_roi_point(u32 ch, u32 x0, u32 y0, u32 x1, u32 y1)
{
	u32 addr = ((u32 *)(void *)ae_cache)[ch];
	struct t41_vae_cache *cache = (struct t41_vae_cache *)(uintptr_t)addr;
	bool ok = vae_ok(addr, 3);
	u32 quarter;

	if (x1 < x0 || y1 < y0)
		return -1;
	quarter = (u32)((s32)((x1 - x0) * (y1 - y0)) >> 2);
	if (ok)
		cache->bv_div = quarter;
	else
		vae_fault_note(addr, 0x28a8c);
	if (quarter >= 0x100000)
		return -1;
	system_reg_write(0x19054, (x1 << 16) | x0);
	system_reg_write(0x19058, (y1 << 16) | y0);
	system_reg_write(0x19000, 1);
	if (ok)
		cache->bv_mix_en = cache->bv_mix_mode == 1;
	return 0;
}

/* what tisp_ae_algo_init hands the custom AE library (IMP_ISP_SetAeAlgoFunc): 136 bytes; words 0, 1, 27 belong to the caller */
struct t41_vae_algo_attr {
	u32 rsv_0[2];
	u32 zero;				/* 0x08 */
	u32 real[4];				/* 0x0c: exposure the sensor has: integration time, analog, sensor digital, ISP digital gain */
	u32 min[4];				/* 0x1c: limits asked for (bank.user_min ..) */
	u32 max[4];				/* 0x2c */
	u32 real_short[4];			/* 0x3c */
	u32 min_short[4];			/* 0x4c */
	u32 max_short[4];			/* 0x5c */
	u32 rsv_6c;
	struct {
		u32 one[3];			/* 0x70 */
		u16 zones;			/* 0x7c: 15 x 15 */
		u16 pad;			/* 0x7e: not set by the vendor (stack bytes); 0 here */
		u32 zero;			/* 0x80 */
		u8 hist_thr[4];			/* 0x84: histogram thresholds of the channel */
	} stat;
};
_Static_assert(sizeof(struct t41_vae_algo_attr) == 136 && offsetof(struct t41_vae_algo_attr, stat) == 112, "T41 custom AE attribute");

/*
 * vendor tisp_ae_algo_init: the custom AE library takes over (en == 1) or leaves the channel (anything else).
 * On takeover attr gets the current exposure, the limits and the statistics setup.
 */
static void t41ae_algo_init(u32 ch, u32 en, struct t41_vae_algo_attr *attr)
{
	const struct t41_vae_bank *par;
	const struct t41_vae_state *st;

	vae_ta_custom_en[ch] = en;
	if (en != 1)
		return;
	par = t41ae_bank(ch);
	st = t41ae_state(ch);
	attr->zero = 0;
	memcpy(attr->real, &st->real.it, sizeof(attr->real));
	memcpy(attr->real_short, &st->real.it_short, sizeof(attr->real_short));
	memcpy(attr->min, par->user_min, sizeof(attr->min));
	memcpy(attr->max, par->user_max, sizeof(attr->max));
	memcpy(attr->min_short, par->user_min_short, sizeof(attr->min_short));
	memcpy(attr->max_short, par->user_max_short, sizeof(attr->max_short));
	attr->stat.one[0] = 1;
	attr->stat.one[1] = 1;
	attr->stat.one[2] = 1;
	attr->stat.zones = 0x0f0f;
	attr->stat.pad = 0;
	attr->stat.zero = 0;
	memcpy(attr->stat.hist_thr, tisp_ae_hist_last + ch * 1052 + 1044, 4);
}

/* ---- colour LUT module (CLM): CSC parameters and the hue / saturation table by colour temperature ---- */

/* CLM block of a channel: clm_info[ch], only the fields used here */
struct t41_vae_clm {
	u32 par;		/* 0x000: tuning block, see struct t41_vae_clm_par */
	u8 rsv_4[0x14 - 0x4];
	s32 csc[6];		/* 0x014: CSC matrix part, x.8 units before rounding */
	u8 csc_flag;		/* 0x02c */
	u8 rsv_2d;
	u8 csc_en;		/* 0x02e: not 0 = bit 8 of the control word */
	u8 rsv_2f[0x3c - 0x2f];
	s32 offs0;		/* 0x03c: >> 6 */
	s32 scale;		/* 0x040: >> 8 */
	s32 offs1;		/* 0x044: >> 6 */
	s32 offs2;		/* 0x048: >> 6 */
	u32 rsv_4c;
	s32 offs3;		/* 0x050: >> 6 */
	u8 rsv_54[0x60 - 0x54];
	u32 ct;			/* 0x060: colour temperature of the table in use */
	s16 lut_s[1050];	/* 0x064: table in use, 16-bit part */
	u16 ct_step;		/* 0x898: smallest colour temperature change that rebuilds the table */
	s8 lut_h[1050];		/* 0x89a: table in use, 8-bit part */
	u8 zone;		/* 0xcb4: colour temperature range of the table in use, 0..4 */
};
T41AE_AT(t41_vae_clm, csc_en, 0x2e); T41AE_AT(t41_vae_clm, offs3, 0x50); T41AE_AT(t41_vae_clm, lut_s, 100);
T41AE_AT(t41_vae_clm, ct_step, 2200); T41AE_AT(t41_vae_clm, lut_h, 2202); T41AE_AT(t41_vae_clm, zone, 3252);

/* CLM tuning block: three tables (low, middle, high colour temperature) and the four temperatures between them */
struct t41_vae_clm_par {
	u16 reg_12004;		/* low 11 bits go to register 0x12004 */
	u16 ct[4];		/* below ct[0]: table 0; ct[1]..ct[2]: table 1; from ct[3]: table 2; between: interpolated */
	s16 lut_s[3][1050];	/* 0x000a */
	s8 lut_h[3][1050];	/* 0x18a6 */
} __packed;
T41AE_AT(t41_vae_clm_par, lut_s, 10); T41AE_AT(t41_vae_clm_par, lut_h, 6310);

static inline struct t41_vae_clm *t41ae_clm(u32 ch)
{
	return (struct t41_vae_clm *)(uintptr_t)((u32 *)(void *)&clm_info)[ch];
}

/* x rounded to shift fraction bits less; magnitude of the low word, sign taken from the 64-bit result */
static u32 t41ae_clm_mag(s32 x, u32 shift)
{
	s64 r = t41ae_round_int64(x, shift);
	u32 sign = (u32)((s32)(u32)((u64)r >> 32) >> 31);

	return ((u32)r ^ sign) - sign;
}

/* vendor tisp_clm_write_csc_para: CSC parameters of the channel into the CLM registers 0x12008..0x12018 */
static u32 t41ae_clm_write_csc_para(u32 ch)
{
	const struct t41_vae_clm *clm = t41ae_clm(ch);
	u32 offs0 = t41ae_clm_mag(clm->offs0, 6), offs1 = t41ae_clm_mag(clm->offs1, 6);
	u32 offs2 = t41ae_clm_mag(clm->offs2, 6), offs3 = t41ae_clm_mag(clm->offs3, 6);
	u32 scale = t41ae_clm_mag(clm->scale, 8);
	u32 m[6];
	u32 i;

	for (i = 0; i < 6; i++)
		m[i] = t41ae_clm_mag(clm->csc[i], 8);
	system_reg_write(0x12008, ((offs3 << 16) & 0x0fff0000) | (offs0 & 0xfff));
	system_reg_write(0x1200c, ((offs2 << 16) & 0x03ff0000) | (offs1 & 0x3ff));
	system_reg_write(0x12010, ((m[1] << 8) & 0xffff) | ((m[2] << 16) & 0xff0000) | (m[0] & 0xff));
	system_reg_write(0x12014, ((m[4] << 8) & 0xffff) | ((m[5] << 16) & 0xff0000) | (m[3] & 0xff));
	system_reg_write(0x12018, ((scale << 16) & 0x01ff0000) | ((u32)(clm->csc_en != 0) << 8) | clm->csc_flag);
	return (u32)system_reg_write(0x12000, 1);
}

/*
 * vendor tisp_clm_ct_interp: table for colour temperature ct into the channel's CLM block.
 * Returns 0 = table rebuilt (the caller writes it), 1 = nothing to do: same range and (range is a plain table
 * or ct moved by ct_step at most); force skips that test.  -1: ct outside the range picked (cannot happen).
 */
static s32 t41ae_clm_ct_interp(u32 ch, u32 ct, u32 force)
{
	struct t41_vae_clm *clm = t41ae_clm(ch);
	const struct t41_vae_clm_par *par = (const struct t41_vae_clm_par *)(uintptr_t)clm->par;
	u32 zone, moved, lo, hi, frac, i;

	if (ct <= par->ct[0])
		zone = 0;
	else if (ct < par->ct[1])
		zone = 1;
	else if (ct <= par->ct[2])
		zone = 2;
	else
		zone = ct < par->ct[3] ? 3 : 4;
	moved = clm->ct < ct ? ct - clm->ct : clm->ct - ct;
	if (!force) {
		if (clm->zone == zone && !(zone & 1))
			return 1;
		if ((s32)moved <= (s32)(u32)clm->ct_step)
			return 1;
	}
	clm->ct = ct;
	clm->zone = zone;
	if (!(zone & 1)) {
		memcpy(clm->lut_h, par->lut_h[zone / 2], sizeof(clm->lut_h));
		memcpy(clm->lut_s, par->lut_s[zone / 2], sizeof(clm->lut_s));
		return 0;
	}
	lo = par->ct[zone - 1];
	hi = par->ct[zone];
	if (ct <= lo || ct >= hi)
		return -1;
	frac = t41ae_udiv((ct - lo) << 12, hi - lo, 0x64b8c);
	for (i = 0; i < 1050; i++) {
		clm->lut_h[i] = (s8)t41ae_clm_itp((u32)(s32)par->lut_h[zone / 2][i], (u32)(s32)par->lut_h[zone / 2 + 1][i], frac);
		clm->lut_s[i] = (s16)t41ae_clm_itp((u32)(s32)par->lut_s[zone / 2][i], (u32)(s32)par->lut_s[zone / 2 + 1][i], frac);
	}
	return 0;
}

/*
 * vendor tisp_clm_write_lut: the table in use into the two LUT memories (0x500c0 / 0x500e0: 8-bit part,
 * 0x50100 / 0x50120: 16-bit part), five entries per pair of data words, each word to both copies.
 */
static void t41ae_clm_write_lut(u32 ch)
{
	const struct t41_vae_clm *clm = t41ae_clm(ch);
	const u8 *h = (const u8 *)clm->lut_h;
	const u16 *s = (const u16 *)clm->lut_s;
	u32 i, w;

	system_reg_write(0x500c0, 0x101);
	system_reg_write(0x500e0, 0x101);
	system_reg_write(0x50100, 0x101);
	system_reg_write(0x50120, 0x101);
	for (i = 0; i < 1050; i += 5, h += 5, s += 5) {
		w = (h[0] & 0x7f) | ((u32)h[4] << 28) | (((u32)h[1] << 7) & 0x3f80) | (((u32)h[2] << 14) & 0x1fc000) |
		    (((u32)h[3] << 21) & 0x0fe00000);
		system_reg_write(0x500c4, w);
		system_reg_write(0x500e4, w);
		w = (h[4] >> 4) & 7;
		system_reg_write(0x500c4, w);
		system_reg_write(0x500e4, w);
		w = (s[0] & 0x1ff) | ((u32)s[3] << 27) | (((u32)s[1] << 9) & 0x3fe00) | (((u32)s[2] << 18) & 0x07fc0000);
		system_reg_write(0x50104, w);
		system_reg_write(0x50124, w);
		w = ((s[3] >> 5) & 0xf) | (((u32)s[4] << 4) & 0x1ff0);
		system_reg_write(0x50104, w);
		system_reg_write(0x50124, w);
	}
	system_reg_write(0x500c0, 0xd10102);
	system_reg_write(0x500e0, 0xd10102);
	system_reg_write(0x50100, 0xd10102);
	system_reg_write(0x50120, 0xd10102);
	system_reg_write(0x12004, ((const struct t41_vae_clm_par *)(uintptr_t)clm->par)->reg_12004 & 0x7ff);
	system_reg_write(0x12000, 1);
}

/* ---- register-form entries (a0..a3, caller frame) for the callers that are not rewritten yet ---- */
#define T41AE_STACK_ARG(csp, n) vd_lw((csp) + 16U + 4U * (n), 0)	/* o32 stack argument n = 5th, 6th .. argument */

u64 noinline vae_fix_point_mult2_32(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_fix_mult2_32(x0, x1, x2);
}

u64 noinline vae_fix_point_mult3_32(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_fix_mult3_32(x0, x1, x2, x3);
}

u64 noinline vae_fix_point_div_32(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_fix_div_32(x0, x1, x2);
}

u64 noinline vae_fix_point_mult2(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_fix_mult2(x0, T41AE_U64(x2, x3), T41AE_U64(T41AE_STACK_ARG(csp, 0), T41AE_STACK_ARG(csp, 1)));
}

u64 noinline vae_fix_point_mult3(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_fix_mult3(x0, T41AE_U64(x2, x3), T41AE_U64(T41AE_STACK_ARG(csp, 0), T41AE_STACK_ARG(csp, 1)),
			       T41AE_U64(T41AE_STACK_ARG(csp, 2), T41AE_STACK_ARG(csp, 3)));
}

u64 noinline vae_fix_point_div(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_fix_div(x0, T41AE_U64(x2, x3), T41AE_U64(T41AE_STACK_ARG(csp, 0), T41AE_STACK_ARG(csp, 1)));
}

u64 noinline vae_fix_point_div_64(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_fix_div(x0, T41AE_U64(x2, x3), T41AE_U64(T41AE_STACK_ARG(csp, 0), T41AE_STACK_ARG(csp, 1)));
}

u64 noinline vae_tisp_round_int64(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return (u64)t41ae_round_int64((s64)T41AE_U64(x0, x1), x2);
}

u64 noinline vae_tisp_clm_itp(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return (u32)t41ae_clm_itp(x0, x1, x2);
}

u64 noinline vae_tisp_max(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return (u64)t41ae_max((s64)T41AE_U64(x0, x1), (s64)T41AE_U64(x2, x3));
}

u64 noinline vae_tisp_log2_int_to_fixed(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_log2_int_to_fixed(x0, (s32)x1, x2);
}

u64 noinline vae_tisp_log2_fixed_to_fixed(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_log2_fixed_to_fixed(x0, x1, x2);
}

u64 noinline vae_system_reg_set_ae_trig(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_reg_set_ae_trig();
}

u64 noinline vae_tisp_ae_weight_mean(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	*(u32 *)(uintptr_t)x1 = t41ae_weight_mean(x0, (u32 *)(uintptr_t)x2, x3, (u16)T41AE_STACK_ARG(csp, 0),
						  (u32 *)(uintptr_t)T41AE_STACK_ARG(csp, 1));
	return 0;
}

u64 noinline vae_tisp_ae_algorithm(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_algorithm(x0);
	return 0;
}

u64 noinline vae_fix_point_mult2_64(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_fix_mult2_64(x0, T41AE_U64(x2, x3), T41AE_U64(T41AE_STACK_ARG(csp, 0), T41AE_STACK_ARG(csp, 1)));
}

u64 noinline vae_fix_point_mult3_64(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_fix_mult3_64(x0, T41AE_U64(x2, x3), T41AE_U64(T41AE_STACK_ARG(csp, 0), T41AE_STACK_ARG(csp, 1)),
				  T41AE_U64(T41AE_STACK_ARG(csp, 2), T41AE_STACK_ARG(csp, 3)));
}

u64 noinline vae_tisp_ae_lib_div_64(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_lib_div_64(T41AE_U64(x0, x1), T41AE_U64(x2, x3));
}

u64 noinline vae_tisp_math_exp2(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_math_exp2(x0, x1, x2);
}

u64 noinline vae_tisp_log2_int_to_fixed_64(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_log2_int_to_fixed_64(T41AE_U64(x0, x1), (s32)x2, x3);
}

u64 noinline vae_tisp_log2_fixed_to_fixed_64(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_log2_fixed_to_fixed_64(T41AE_U64(x0, x1), x2, x3);
}

u64 noinline vae_tisp_ae_sort_H2L(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_sort_h2l((s32 *)(uintptr_t)x0, (s32 *)(uintptr_t)x1);
	return 0;
}

u64 noinline vae_tisp_ae_fliker_detect(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_fliker_detect(x0, (const void *)(uintptr_t)x1);
	return 0;
}

u64 noinline vae_tisp_ae_get_bv(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_get_bv(x0);
	return 0;
}

u64 noinline vae_tisp_ae_tune(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_tune(x0, x1, (const u32 *)(uintptr_t)x2, (const u32 *)(uintptr_t)x3);
}

u64 noinline vae_tisp_ae_lib_bilinear_intp(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 y0 = T41AE_STACK_ARG(csp, 2), y1 = T41AE_STACK_ARG(csp, 3);
	u32 y = t41ae_bilinear_intp(T41AE_U64(a0, a1), T41AE_U64(a2, a3),
				    T41AE_U64(T41AE_STACK_ARG(csp, 0), T41AE_STACK_ARG(csp, 1)), y0, y1);

	return T41AE_U64(y, y1 < y0 ? y0 - y : y - y0);	/* v1 = the quotient, as the vendor leaves it */
}

u64 noinline vae_tisp_ae_long_target(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_long_target(T41AE_U64(x0, x1), (const u64 *)(uintptr_t)x2, (const u16 *)(uintptr_t)x3,
				 T41AE_STACK_ARG(csp, 0) & 0xffff);
}

u64 noinline vae_tisp_ae_calc_convergence_speed(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_convergence_speed((const u32 *)(uintptr_t)x0, (u16 *)(uintptr_t)x1, (u16 *)(uintptr_t)x2, x3,
				T41AE_STACK_ARG(csp, 0) & 0xffff, T41AE_STACK_ARG(csp, 1));
	return 0;
}

u64 noinline vae_sensor_alloc_analog_gain(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_sensor_alloc_again(x0, (struct t41_vae_sensor_ctl *)(uintptr_t)x1);
}

u64 noinline vae_sensor_alloc_analog_gain_short(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_sensor_alloc_again_short(x0, (struct t41_vae_sensor_ctl *)(uintptr_t)x1);
}

u64 noinline vae_sensor_alloc_digital_gain(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_sensor_alloc_dgain(x0, (struct t41_vae_sensor_ctl *)(uintptr_t)x1);
}

u64 noinline vae_sensor_alloc_integration_time(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_sensor_alloc_it(x0, (struct t41_vae_sensor_ctl *)(uintptr_t)x1);
}

u64 noinline vae_sensor_alloc_integration_time_short(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_sensor_alloc_it_short(x0, (struct t41_vae_sensor_ctl *)(uintptr_t)x1);
}

u64 noinline vae_sensor_set_integration_time(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_sensor_set_it(x0, ((const struct t41_vae_sensor_time_ctl *)(uintptr_t)x1)->ctl.ch);
	return 0;
}

u64 noinline vae_sensor_set_integration_time_short(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_sensor_set_it_short(x0, ((const struct t41_vae_sensor_time_ctl *)(uintptr_t)x1)->ctl.ch);
	return 0;
}

u64 noinline vae_sensor_set_analog_gain(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_sensor_set_again(x0, ((const struct t41_vae_sensor_ctl *)(uintptr_t)x1)->ch);
	return 0;
}

u64 noinline vae_sensor_set_analog_gain_short(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_sensor_set_again_short(x0, ((const struct t41_vae_sensor_ctl *)(uintptr_t)x1)->ch);
	return 0;
}

u64 noinline vae_sensor_set_digital_gain(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_sensor_set_dgain(x0, ((const struct t41_vae_sensor_ctl *)(uintptr_t)x1)->ch);
	return 0;
}

/* the vendor's two are empty as well */
u64 noinline vae_sensor_start_changes(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return 0;
}

u64 noinline vae_sensor_end_changes(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return 0;
}

u64 noinline vae_tisp_ae_algo_handle(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_algo_handle(x0, (const struct t41_vae_custom_expo *)(uintptr_t)(x1 + 16));
	return 0;
}

u64 noinline vae_tisp_blc_ae_write_dgain(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_blc_write_dgain(x0, x1, x2, x3, T41AE_STACK_ARG(csp, 0));
	return 0;
}

u64 noinline vae_tisp_gib_ae_write_dgain(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_gib_write_dgain(x0, x1, x2, x3, T41AE_STACK_ARG(csp, 0));
	return 0;
}

/* sensor_ctrl_main by value from the third argument word on: its +332 / +372 are at csp + 340 / + 380 */
u64 noinline vae_tisp_set_sensor_analog_gain(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_set_sensor_again(x0, x1, vd_lw(csp + 340U, 0), vd_lw(csp + 380U, 0));
}

u64 noinline vae_tisp_set_sensor_short_analog_gain(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_set_sensor_again_short(x0, x1, vd_lw(csp + 344U, 0), vd_lw(csp + 384U, 0));
}

u64 noinline vae_tisp_set_ae_long_ag(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_set_long_ag(x0);
	return 0;
}

u64 noinline vae_tisp_set_ae_short_ag(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_set_short_ag(x0);
	return 0;
}

u64 noinline vae_tisp_ae_long_set_sensor_integration_time(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_long_set_sensor_it(x0);
	return 0;
}

u64 noinline vae_tisp_ae_short_set_sensor_integration_time(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_short_set_sensor_it(x0);
	return 0;
}

u64 noinline vae_tisp_ae_fps_calc_max_exp(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_fps_calc_max_exp(x0, x1);
}

u64 noinline vae_tisp_ae_max_exp_calc_fps(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_max_exp_calc_fps(x0, x1);
}

u64 noinline vae_tisp_set_ae_sensor_fps(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_set_sensor_fps(x0);
	return 0;
}

u64 noinline vae_tisp_ae_long_ev_alloc(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_long_ev_alloc(x0);
	return 0;
}

u64 noinline vae_tisp_ae_short_ev_alloc(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_short_ev_alloc(x0);
	return 0;
}

u64 noinline vae_tisp_ae_clac_deflicker_cfg(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_clac_deflicker_cfg(x0);
	return 0;
}

u64 noinline vae_tisp_ae_calc_process(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 custom;

	t41ae_calc_process(a0);
	custom = vae_ta_custom_en[a0];
	return T41AE_U64(0, custom == 1 ? 0 : custom);	/* v1 as the vendor leaves it */
}

u64 noinline vae_tisp_ae_algo_deinit_internal(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_algo_deinit_internal(x0);
	return 0;
}

/* the by-value sensor_ctrl_main argument: words 0..2 arrive in a1..a3 and are put back into the caller's frame */
u64 noinline vae_tisp_ae_sensor_par_ctrls_update(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 *home = (u32 *)(uintptr_t)csp;

	home[1] = a1;
	home[2] = a2;
	home[3] = a3;
	t41ae_sensor_par_ctrls_update(a0, (const u8 *)(uintptr_t)(csp + 4U));
	return T41AE_U64(0, (u32)(uintptr_t)t41ae_bank(a0));	/* v1 as the vendor leaves it */
}

u64 noinline vae_tisp_ae_short_sensor_par_ctrls_update(u32 a0, u32 a1, u32 a2, u32 a3, u32 csp)
{
	u32 *home = (u32 *)(uintptr_t)csp;

	home[1] = a1;
	home[2] = a2;
	home[3] = a3;
	t41ae_short_sensor_par_ctrls_update(a0, (const u8 *)(uintptr_t)(csp + 4U));
	return T41AE_U64(0, (u32)(uintptr_t)t41ae_bank(a0));	/* v1 as the vendor leaves it */
}

u64 noinline vae_tisp_ae_par_calc(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_par_calc(x0);
	return 0;
}

u64 noinline vae_tisp_ae_par_update_trig(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_par_update_trig(x0);
	return 0;
}

u64 noinline vae_tisp_ae_short_expt(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_short_expt(x0);
	return 0;
}

u64 noinline vae_tisp_ae_short_ev_alloc_calc(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_short_ev_alloc_calc(x0, T41AE_U64(x2, x3), (u32 *)(uintptr_t)T41AE_STACK_ARG(csp, 0),
				  (u32 *)(uintptr_t)T41AE_STACK_ARG(csp, 1), (u32 *)(uintptr_t)T41AE_STACK_ARG(csp, 2));
	return 0;
}

u64 noinline vae_tisp_ae_ev_alloc_calc(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_ev_alloc_calc(x0, T41AE_U64(x2, x3), (u32 *)(uintptr_t)T41AE_STACK_ARG(csp, 0), (u32 *)(uintptr_t)T41AE_STACK_ARG(csp, 1),
			    (u32 *)(uintptr_t)T41AE_STACK_ARG(csp, 2), T41AE_STACK_ARG(csp, 3));
	return 0;
}

u64 noinline vae_api_ae_long_process(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_api_long_process(x0);
	return 0;
}

u64 noinline vae_tisp_ae_roi_point(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return (u32)t41ae_roi_point(x0, x1, x2, x3, T41AE_STACK_ARG(csp, 0) & 0xffff);
}

u64 noinline vae_tisp_ae_algo_init(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_algo_init(x0, x1, (struct t41_vae_algo_attr *)(uintptr_t)x2);
	return 0;
}

u64 noinline vae_tisp_clm_write_csc_para(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return t41ae_clm_write_csc_para(x0);
}

u64 noinline vae_tisp_clm_ct_interp(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	return (u32)t41ae_clm_ct_interp(x0, x1, x2);
}

u64 noinline vae_tisp_clm_write_lut(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_clm_write_lut(x0);
	return 0;
}

u64 noinline vae_tisp_ae_ev_list_alloc_calc(u32 x0, u32 x1, u32 x2, u32 x3, u32 csp)
{
	t41ae_ev_list_alloc_calc(x0, T41AE_U64(x2, x3), (u32 *)(uintptr_t)T41AE_STACK_ARG(csp, 0), (u32 *)(uintptr_t)T41AE_STACK_ARG(csp, 1),
				 (u32 *)(uintptr_t)T41AE_STACK_ARG(csp, 2), T41AE_STACK_ARG(csp, 3));
	return 0;
}
