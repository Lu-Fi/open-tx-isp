/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T32 IQ bin sections, as the vendor's tisp_bin_data_parse reads them.
 *
 * The bin carries a table of 28 entries of { u16 enable, u16 length } at
 * offset 0x14, the project name at 0x98 and from 0xa0 on the sections packed
 * back to back in table order.  The vendor copies each enabled section into
 * its parameter struct (tparamsP) at a fixed offset (0, 104, 3392, 10132,
 * ...), so the distance between a section in the bin and in tparamsP is not
 * constant: that is why the AE block is at tparamsP + 0x68 in the code but at
 * bin + 0x104, while the LSC block happens to sit at bin + 0x98 + 0x68c4.
 * Sections used here: 1 AE (3288 bytes), 2 AWB (6740), 7 LSC (120).
 *
 * Checked against the vendor flow (Matt Davis' recovered C, PR #15) by
 * tests/t32_oracle (t32_iq_oracle): section and payload positions equal what
 * the vendor's tisp_bin_data_parse copies, on generated bins and all 67 T32 bins.
 */
#ifndef TX_ISP_T32_IQ_H
#define TX_ISP_T32_IQ_H

#ifndef __KERNEL__
#ifndef T32_HOST_U8
#define T32_HOST_U8
typedef uint8_t u8;
typedef uint16_t u16;
#endif
#endif

#define T32_IQ_TABLE		0x14U
#define T32_IQ_SECTIONS		28
#define T32_IQ_DATA		0xa0U

#define T32_IQ_SEC_AE		1
#define T32_IQ_SEC_AWB		2
#define T32_IQ_SEC_LSC		7

/* the section byte that counts the payload records behind sections 7, 12, 13, 19, 20 (T33: other places) */
#ifdef TX_ISP_T33
enum { T32_IQ_N_LSC = 0x94, T32_IQ_N_CCM = 0x75e, T32_IQ_N_GAMMA = 0x46, T32_IQ_N_BCSH = 0x4bf, T32_IQ_N_CLM = 0x3b };
#else
enum { T32_IQ_N_LSC_A = 0x74, T32_IQ_N_LSC = 0x75, T32_IQ_N_CCM = 0x364, T32_IQ_N_GAMMA = 0x5a, T32_IQ_N_BCSH = 0x4af, T32_IQ_N_CLM = 0x23 };
#endif

/*
 * Look-up table payloads: after sections 7 (LSC), 12, 13 (gamma), 19 and 20
 * the vendor's parse copies further bytes out of the stream that the table
 * lengths do not count; their sizes come from a byte inside the section
 * just copied (tisp_bin_data_parse).  Sizes are 16 bit, as the vendor's
 * stLutInfo fields.  Returns the payload bytes behind section idx at sec.
 */
static inline u32 t32_iq_payload(const u8 *sec, u32 avail, unsigned int idx)
{
#ifdef TX_ISP_T33
	/*
	 * T33 (PRJ008, tisp_bin_data_parse of the T33 module): the same
	 * payloads with the size bytes elsewhere in their sections; LSC has
	 * one table, gamma always 0x10a bytes per curve.  With these the
	 * walk of the cv2005 PRJ008 bins lands on a section id (0x01350181
	 * style) at every one of the 28 sections.
	 */
	switch (idx) {
	case 7:
		return avail > T32_IQ_N_LSC ? (sec[T32_IQ_N_LSC] * 0x3602U) & 0xffff : 0;
	case 12:
		return avail > T32_IQ_N_CCM ? (sec[T32_IQ_N_CCM] * 0x28U) & 0xffff : 0;
	case 13:
		return avail > T32_IQ_N_GAMMA ? (0x10aU * sec[T32_IQ_N_GAMMA]) & 0xffff : 0;
	case 19:
		return avail > T32_IQ_N_BCSH ? (sec[T32_IQ_N_BCSH] * 0x28U) & 0xffff : 0;
	case 20:
		return avail > T32_IQ_N_CLM ? ((sec[T32_IQ_N_CLM] * 0x836U) & 0xffff) + ((sec[T32_IQ_N_CLM] * 0x41aU) & 0xffff) : 0;
	}
	return 0;
#else
	u32 gamma;

	switch (idx) {
	case 7:
		return avail > T32_IQ_N_LSC ? ((sec[T32_IQ_N_LSC_A] * 0xd88U) & 0xffff) + ((sec[T32_IQ_N_LSC] * 0x3602U) & 0xffff) : 0;
	case 12:
		return avail > T32_IQ_N_CCM ? (sec[T32_IQ_N_CCM] * 0x28U) & 0xffff : 0;
	case 13:
		if (avail <= T32_IQ_N_GAMMA)
			return 0;
		gamma = (sec[0] | sec[1] << 8 | (u32)sec[2] << 16 | (u32)sec[3] << 24) == 0x134ff91 ? 0x10a : 0x102;
		return (gamma * sec[T32_IQ_N_GAMMA]) & 0xffff;
	case 19:
		return avail > T32_IQ_N_BCSH ? (sec[T32_IQ_N_BCSH] * 0x28U) & 0xffff : 0;
	case 20:
		return avail > T32_IQ_N_CLM ? ((sec[T32_IQ_N_CLM] * 0x836U) & 0xffff) + ((sec[T32_IQ_N_CLM] * 0x41aU) & 0xffff) : 0;
	}
	return 0;
#endif
}

/*
 * A block's section is usable when it is at least the size the T32 code
 * reads.  T33: only when it has exactly the T32 size; the PRJ008 sections
 * of other sizes have other layouts, and the T32 code must not read them
 * (T33 plan step 4, section sizes in the T33 plan).
 */
#ifdef TX_ISP_T33
#define T32_IQ_SEC_OK(len, need)	((len) == (need))
#else
#define T32_IQ_SEC_OK(len, need)	((len) >= (need))
#endif

/* tisp_bin_data_parse's walk: a section is present when its enable is 1, and
 * only present sections occupy the stream, followed by the payloads above.
 * Offset of section idx in the bin (len: its length), 0 when absent or
 * outside the bin. */
static inline u32 t32_iq_section(const u8 *bin, u32 bytes, unsigned int idx, u32 *len)
{
	u32 off = T32_IQ_DATA, l = 0;
	unsigned int i, en = 0;

	if (!bin || bytes < T32_IQ_DATA || idx >= T32_IQ_SECTIONS)
		return 0;
	for (i = 0; i <= idx; i++) {
		const u8 *e = bin + T32_IQ_TABLE + 4 * i;

		en = (e[0] | e[1] << 8) == 1;
		l = e[2] | e[3] << 8;
		if (i < idx && en) {
			if (off + l > bytes)
				return 0;
			off += l + t32_iq_payload(bin + off, bytes - off, i);
		}
	}
	if (!en || off + l > bytes)
		return 0;
	if (len)
		*len = l;
	return off;
}

#endif /* TX_ISP_T32_IQ_H */
