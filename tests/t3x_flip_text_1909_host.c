/*
 * Host check (openimp #1909): the "ISP FLIP MODE" text of the T32 / T33 ISP info page.
 * 1) t32_info_flip_text against the vendor isp_info_base branch chain (tx-isp-t33.ko 0xfbd30..0xfbd60),
 *    written out instruction by instruction, for every byte;
 * 2) with the real getter (t33_msca_get_mirr_flip = tisp_msca_t33_api_get_mirr_flip 0xd38b0): only the
 *    MSCA word of the picked output decides, bit 0 mirror and bit 2 flip.
 */
#include <stdio.h>
#include <string.h>
#include "tx_isp_t33_msca_api4.h"
#include "tx_isp_t32_info_flip.h"

/* fbd30 lbu v0,16(sp); li a0,20; andi a1,v0,0x14; beq a1,a0 -> LC116; andi a0,v0,0x4; bnez -> LC117;
 * andi v0,v0,0x10; beqz -> LC119; else LC118 (.rodata.str1.4: "mirror and flip", "mirror", "flip", "nomal") */
static const char *vendor_text(unsigned char v0)
{
	unsigned a1 = v0 & 0x14, a0 = 20;

	if (a1 == a0)
		return "mirror and flip";
	a0 = v0 & 0x4;
	if (a0)
		return "mirror";
	if (!(v0 & 0x10))
		return "nomal";
	return "flip";
}

int main(void)
{
	static unsigned char attr[3 * 1984];
	static const struct { unsigned sel, word; const char *want; } t[] = {
		{ 0, 0x00, "nomal" }, { 0, 0x01, "mirror" }, { 0, 0x04, "flip" }, { 0, 0x05, "mirror and flip" },
		{ 0, 0x02, "nomal" }, { 0, 0x08, "nomal" }, { 0, 0x3a, "nomal" }, { 0, 0x3f, "mirror and flip" },
		{ 1, 0x01, "mirror" }, { 2, 0x04, "flip" }, { 2, 0xffffffc0u, "nomal" },
	};
	unsigned i, bad = 0;

	for (i = 0; i < 256; i++)
		if (strcmp(t32_info_flip_text((unsigned char)i), vendor_text((unsigned char)i))) {
			printf("byte 0x%02x: %s != vendor %s\n", i, t32_info_flip_text((unsigned char)i),
			       vendor_text((unsigned char)i));
			bad++;
		}
	for (i = 0; i < sizeof(t) / sizeof(t[0]); i++) {
		unsigned char b = (unsigned char)t[i].sel, *w = attr + t[i].sel * 1984 + 80;

		memset(attr, 0, sizeof(attr));
		w[0] = (unsigned char)t[i].word; w[1] = (unsigned char)(t[i].word >> 8);
		w[2] = (unsigned char)(t[i].word >> 16); w[3] = (unsigned char)(t[i].word >> 24);
		t33_msca_get_mirr_flip(attr, &b);
		if ((b & 3) != t[i].sel || strcmp(t32_info_flip_text(b), t[i].want)) {
			printf("case %u (output %u word 0x%x): byte 0x%02x %s, want %s\n", i, t[i].sel, t[i].word, b,
			       t32_info_flip_text(b), t[i].want);
			bad++;
		}
	}
	printf("t3x_flip_text_1909: %s (256 bytes, %u getter cases)\n", bad ? "FAIL" : "ok",
	       (unsigned)(sizeof(t) / sizeof(t[0])));
	return bad != 0;
}
