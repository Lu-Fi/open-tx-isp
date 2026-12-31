/* SPDX-License-Identifier: GPL-2.0 */
#ifndef TX_ISP_T32_AESTART_H
#define TX_ISP_T32_AESTART_H

/*
 * openimp #2591 / #2593: the first AE runs of a kept exposure (../common/tx_isp_ae_start.h), long AE of the first sensor.
 * R + 624 = longest integration time, X = EV in Q sh.
 */
#define TX_ISP_AES_NIGHT	4U	/* .136 in the cellar: 6 x the longest integration time, light on: 4 white pictures */
#define TX_ISP_AES_CLIMB	1
#include "../common/tx_isp_ae_start.h"
#include "tx_isp_t32_stats.h"
#include "tx_isp_t32_aekeep.h"

#define T32_AES_CLIP	160U	/* mean (8 bit) of a clipped picture */
/* the short start: this part of the longest integration time (.122, cellar light: the whole one was 3.7 x too long) */
#ifdef TX_ISP_T33
#define T32_AES_SHORT	2U
#else
#define T32_AES_SHORT	1U
#endif
static struct tx_isp_ae_start t32_aes;
static unsigned int t32_aes_wait;	/* runs until a new exposure shows in the statistics */

static inline int t32_ae_start(u32 ch, const u8 *R, u32 sh, t32_u64 X, u32 mean, u32 target, u32 *num, u32 *den)
{
	if (ch)
		return TX_ISP_AES_LAW;
	if (t32_aes.probe) {	/* the first statistics of a short start: num / den = the exposure for this scene */
		*den = t32_aes.probe;
		*num = tx_isp_ae_start_judge(&t32_aes, mean, target, T32_AES_CLIP, t32_aes_wait);
		return TX_ISP_AES_SCALE;
	}
	return tx_isp_ae_start_step(&t32_aes, mean, target, T32_AES_CLIP, X >= (t32_u64)t32_ld32(R, 624) << (sh & 31),
				    t32_aes_wait, num, den);
}
#define T32_AE_START t32_ae_start
#define T32_AE_START_ON(ch) (!(ch) && t32_aes.armed)

/*
 * The sensor just got its mode table and streams, the ISP does not run yet: the sensor word (lines | again << 16) this
 * stream starts with, 0 = none.  expo = the last word, max_it = the longest integration time, again = the sensor's word
 * for gain 1.  After a night exposure and more
 * than 5 s without a stream (now, hz) the kept state becomes the short start, the first AE run decides.
 * The stream-on init takes the state (t32_ae_keep_take); it disarms this if the IQ bin is another one.
 */
static inline u32 t32_ae_start_expo(struct t32_ae_keep *k, u32 width, u32 height, u32 fps, u32 max_it, u32 expo,
				    u32 again, u32 wait, unsigned long now, u32 hz)
{
	t32_u64 ev;
	u32 i, lines = max_it / T32_AES_SHORT;

	t32_aes.armed = 0;
	tx_isp_ae_start_on(&t32_aes, now, hz);
	if (!k->valid || !expo || k->key[0] != width || k->key[1] != height || k->key[2] != fps)
		return 0;
	t32_ae_keep_fit(k, max_it);
	t32_aes_wait = wait;
	tx_isp_ae_start_arm(&t32_aes, wait);
	ev = t32_ld64(k->R, 0) >> 10;
	if (ev >> 32 || !tx_isp_ae_start_probe(&t32_aes, lines, 1, (u32)ev))
		return t32_ae_keep_expo(expo, max_it);
	for (i = 0; i < 10; i++)	/* long EV, then integration time, total / digital / analog gain of the last runs */
		t32_wr64(k->R, 8 * i, (t32_u64)t32_aes.probe << 10);
	for (i = 208; i < 368; i += 4)
		t32_wr32(k->R, i, 1 << 10);
	t32_wr32(k->R, 576, lines);
	t32_wr32(k->R, 580, 1 << 10);
	t32_wr32(k->R, 588, 1 << 10);
	return lines | again << 16;
}

/*
 * The word reaches the sensor while it takes the first picture of its mode table: the ISP starts one picture later (us).
 * fps: pictures << 16 | seconds.
 */
static inline u32 t32_ae_start_frame_us(u32 fps)
{
	u32 us = fps >> 16 ? 1000000U / (fps >> 16) * (fps & 0xffff) : 0;

	return us > 200000 ? 200000 : us;
}

#endif /* TX_ISP_T32_AESTART_H */
