/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T32 / T33 ISP core side of the frame channel format events (openimp #2173), the part of
 * ispcore_pad_event_handle (tx-isp-t32.ko 0xc8670, tx-isp-t33.ko the same code) that the frame
 * channel's GET_FORMAT / SET_FORMAT reach.  The core keeps one 116-byte format per channel (the
 * vendor frame channel struct fc + 0, written at the end of set format):
 *  0x3000001 get: the stored format, image size (+24) 0; with the sensor bypass of input 0 on
 *            (fc + 136 -> + 1148 == 1) only width / height / image size, crop (+52) and scaler
 *            (+72) enable bytes 0, the rest as the caller passed it.
 *  0x3000002 set: the pixel format (+12) looked up in isp_output_fmt (8 x 44 B, bpp at +36):
 *            bytes per line (+20) = width * bpp >> 3, image size (+24) = height * that; not found:
 *            both unchanged (the vendor prints "unfound the pixelformat").  Then stored.
 * Beyond vendor (docs/BEYOND_VENDOR.md): the vendor also writes the kernel address of the table
 * entry to +32, which goes back to user space; we leave +32 as the caller passed it.
 */
#ifndef TX_ISP_T32_FSFMT_H
#define TX_ISP_T32_FSFMT_H

#define T32_FSFMT_BYTES		116U
#define T32_FSFMT_W		4U
#define T32_FSFMT_H		8U
#define T32_FSFMT_PIX		12U
#define T32_FSFMT_BPL		20U
#define T32_FSFMT_SIZE		24U
#define T32_FSFMT_CROP_EN	52U
#define T32_FSFMT_SCALER_EN	72U
#define T32_FSFMT_NPIX		8U

/* isp_output_fmt bits per pixel by pixel format 0..7 (T32 ko .data 0xaac0, T33 ko .data 0x9218: equal) */
static const u8 t32_fsfmt_bpp[T32_FSFMT_NPIX] = { 12, 12, 16, 16, 16, 16, 8, 16 };

static inline u32 t32_fsfmt_rd(const u8 *p, u32 off)
{
	u32 v;

	memcpy(&v, p + off, 4);
	return v;
}

static inline void t32_fsfmt_wr(u8 *p, u32 off, u32 v)
{
	memcpy(p + off, &v, 4);
}

/* event 0x3000001 into data (116 B); store = the channel's format, bypass = input 0 sensor bypass flag */
static inline void t32_fsfmt_get(const u8 *store, u32 bypass, u8 *data)
{
	if (bypass == 1) {
		t32_fsfmt_wr(data, T32_FSFMT_W, t32_fsfmt_rd(store, T32_FSFMT_W));
		t32_fsfmt_wr(data, T32_FSFMT_H, t32_fsfmt_rd(store, T32_FSFMT_H));
		data[T32_FSFMT_CROP_EN] = 0;
		data[T32_FSFMT_SCALER_EN] = 0;
		t32_fsfmt_wr(data, T32_FSFMT_SIZE, t32_fsfmt_rd(store, T32_FSFMT_SIZE));
	} else {
		memcpy(data, store, T32_FSFMT_BYTES);
		t32_fsfmt_wr(data, T32_FSFMT_SIZE, 0);
	}
}

/* event 0x3000002: line / image size into data, then data stored; 0 = pixel format found, -1 = not found */
static inline int t32_fsfmt_set(u8 *store, u8 *data)
{
	u32 pix = t32_fsfmt_rd(data, T32_FSFMT_PIX), bpl;
	int r = -1;

	if (pix < T32_FSFMT_NPIX) {
		bpl = (t32_fsfmt_rd(data, T32_FSFMT_W) * t32_fsfmt_bpp[pix]) >> 3;
		t32_fsfmt_wr(data, T32_FSFMT_BPL, bpl);
		t32_fsfmt_wr(data, T32_FSFMT_SIZE, t32_fsfmt_rd(data, T32_FSFMT_H) * bpl);
		r = 0;
	}
	memcpy(store, data, T32_FSFMT_BYTES);
	return r;
}

#endif
