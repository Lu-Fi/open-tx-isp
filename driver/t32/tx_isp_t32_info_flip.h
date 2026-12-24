/* SPDX-License-Identifier: GPL-2.0 */
/*
 * "ISP FLIP MODE" text of the ISP info page (openimp #1909).
 *
 * The vendor isp_info_base (tx-isp-t33.ko 0xfbb6c, tx-isp-t32.ko alike) prints the mirror / flip of an
 * MSCA output, not the sensor flip: tisp_g_hv_flip(ch, buf) (0xf8a74 -> tisp_msca_t33_api_get_mirr_flip
 * 0xd38b0: buf[0] bits 2..7 = bits 0..5 of the output's word at +80), then
 *   (buf[0] & 0x14) == 0x14 -> "mirror and flip" (0xfbd34..0xfbd3c)
 *   buf[0] & 0x04           -> "mirror"          (0xfbd44)
 *   buf[0] & 0x10           -> "flip"            (0xfbd50)
 *   else                    -> "nomal"
 * A sensor mirror / flip (hvflip sensor mode) leaves that word alone, so the vendor page says "nomal".
 */
#ifndef TX_ISP_T32_INFO_FLIP_H
#define TX_ISP_T32_INFO_FLIP_H

static inline const char *t32_info_flip_text(unsigned char b)
{
	if ((b & 0x14) == 0x14)
		return "mirror and flip";
	if (b & 0x04)
		return "mirror";
	if (b & 0x10)
		return "flip";
	return "nomal";
}

#endif
