/* SPDX-License-Identifier: GPL-2.0 */
/* T31 tuning bin header as the stock tiziano_load_parameters (0x158bc) checks it:
 * "2.10", "header0", size word +0x10, checksum word +0x14 over the data at +0x18.
 * openimp #2013 */
#ifndef TX_ISP_T31_BINHDR_H
#define TX_ISP_T31_BINHDR_H

/* 0 = good, else the reason */
static inline const char *t31_tuning_bin_bad(const void *file, u32 file_size)
{
	static const u32 tab[8] = {
		0x00000000, 0x77073096, 0xee0e612c, 0x990951ba,
		0x076dc419, 0x706af48f, 0xe963a535, 0x9e6495a3,
	};
	const u8 *b = file;
	const u32 *w = file;
	u32 i, n, c = 0;

	if (file_size < 0x18)
		return "short file";
	if (strncmp((const char *)b, "2.10", 8))
		return "version of the bin does not match the driver (2.10)";
	if (strncmp((const char *)b + 8, "header0", 8))
		return "header flag";
	n = w[4] >> 2;
	if (n > (file_size - 0x18) >> 2)
		return "size word beyond the file";
	for (i = 0; i < n; i++) {
		c ^= w[6 + i];
		c ^= tab[c & 7];
	}
	return c == w[5] ? 0 : "checksum";
}

#endif /* TX_ISP_T31_BINHDR_H */
