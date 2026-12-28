/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #2533 (beyond vendor): a stream start goes on from the exposure of the last stream (T32, T33).
 *
 * Stock: the first tisp_ae_tune takes the start EV of the tuning block (T + 368; T32: from the bin, T33:
 * tisp_ae_set_start_param from fstframe_defaultp, 16 lines at 1x), while the picture it sees was made with the sensor's
 * mode table: the picture goes black, then overshoots.
 */
#ifndef TX_ISP_T32_AEKEEP_H
#define TX_ISP_T32_AEKEEP_H

#include "tx_isp_t32_stats.h"

#define T32_AEK_START_EV	368	/* T: u64, EV >> 10 */
#define T32_AEK_BYTES		608	/* R: exposure history, current long / short exposure (the limits follow) */

struct t32_ae_keep {
	u32 key[5];	/* picture size, frame rate, start EV of the section */
	u8 R[T32_AEK_BYTES];
	bool valid;
};

/* the AE state block R at the end of a stream */
static inline void t32_ae_keep_save(struct t32_ae_keep *k, const u8 *R)
{
	if (!(t32_ld64(R, 0) >> 10))
		return;
	memcpy(k->R, R, sizeof(k->R));
	k->valid = true;
}

/* a new stream: true = same picture and bin as the last one, which left an exposure */
static inline bool t32_ae_keep_take(struct t32_ae_keep *k, u32 width, u32 height, u32 fps, const u8 *sec, bool on)
{
	u32 key[5] = { width, height, fps, t32_ld32(sec, T32_AEK_START_EV), t32_ld32(sec, T32_AEK_START_EV + 4) };
	bool same = on && k->valid && !memcmp(key, k->key, sizeof(key));

	memcpy(k->key, key, sizeof(key));
	k->valid = false;
	return same;
}

/*
 * openimp #2582: the last session may have run at a lower rate (SetSensorFPS) and end with more lines than the frame of
 * this one has.  Lines and EV go down together: the AE takes them for the exposure of the first picture.
 */
static inline void t32_ae_keep_fit(struct t32_ae_keep *k, u32 max_it)
{
	u32 it = t32_ld32(k->R, 576);

	if (!max_it || it <= max_it)
		return;
	t32_wr64(k->R, 0, div_u64(t32_ld64(k->R, 0), it) * max_it);
	t32_wr32(k->R, 576, max_it);
}

/* the sensor word (lines | again << 16) of the last session, with the same limit */
static inline u32 t32_ae_keep_expo(u32 expo, u32 max_it)
{
	return max_it && (expo & 0xffff) > max_it ? (expo & 0xffff0000U) | max_it : expo;
}

/* T32: the state block and the tuning copy before t32_ae_ctx_init */
static inline void t32_ae_keep_load(const struct t32_ae_keep *k, u8 *R, u8 *T)
{
	memcpy(R, k->R, sizeof(k->R));
	t32_wr64(T, T32_AEK_START_EV, t32_ld64(k->R, 0) >> 10);
}

/* T33: the start block of tisp_ae_set_start_param (EV +920, again / dgain / integration time +932 ..) */
static inline void t33_ae_keep_load(const struct t32_ae_keep *k, u8 *a)
{
	t32_wr64(a, 920, t32_ld64(k->R, 0));
	t32_wr32(a, 932, t32_ld32(k->R, 580));
	t32_wr32(a, 936, t32_ld32(k->R, 588));
	t32_wr32(a, 940, t32_ld32(k->R, 576));
}

#endif /* TX_ISP_T32_AEKEEP_H */
