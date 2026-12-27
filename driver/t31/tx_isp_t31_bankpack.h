/* SPDX-License-Identifier: GPL-2.0 */
/* Unpack one LZ4 block (tools/t31_builtin_bank.py) with bounds checks on both
 * sides; no dependency on the kernel's optional LZ4 code.  openimp #2014 */
#ifndef TX_ISP_T31_BANKPACK_H
#define TX_ISP_T31_BANKPACK_H

/* 0 = exactly size bytes written */
static int t31_bank_unpack(const u8 *in, u32 len, void *dst, u32 size)
{
	const u8 *end = in + len;
	u8 *out = dst;
	u32 o = 0, off, n, t, b;

	while (in < end) {
		t = *in++;
		n = t >> 4;
		if (n == 15)
			do {
				if (in >= end)
					return -1;
				b = *in++;
				n += b;
			} while (b == 255);
		if (n > (u32)(end - in) || n > size - o)
			return -1;
		memcpy(out + o, in, n);
		in += n;
		o += n;
		if (in == end)
			break;
		if (end - in < 2)
			return -1;
		off = in[0] | in[1] << 8;
		in += 2;
		n = t & 15;
		if (n == 15)
			do {
				if (in >= end)
					return -1;
				b = *in++;
				n += b;
			} while (b == 255);
		n += 4;
		if (!off || off > o || n > size - o)
			return -1;
		for (; n; n--, o++)
			out[o] = out[o - off];
	}
	return o == size ? 0 : -1;
}

#endif /* TX_ISP_T31_BANKPACK_H */
