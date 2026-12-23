/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 binary oracle, block "afattr": tisp_af_api_get_attr / tisp_af_api_set_attr with the vendor calling
 * convention (spec: afattr.conf).  The vendor keeps the last set attribute in af_par_attr[ch] (24 bytes),
 * the section pointer at af_info[ch] + 1256 and the parameter block at + 1028.
 */
#include <stdint.h>
#include <string.h>
#include "tx_isp_t33_af.h"

extern int tisp_af_par_init(u32 ch);
extern int tisp_af_t33_all_reg_write(u32 ch, u8 *par);

u8 *af_info[4];
u8 af_par_attr[2 * T33_AF_ATTR_BYTES];

int bo_tisp_af_api_get_attr(u32 ch, u8 *out)
{
	const u8 *s;

	memcpy(&s, af_info[ch] + 1256, sizeof(s));
	t33_af_attr_read(s, af_par_attr + T33_AF_ATTR_BYTES * ch, out);
	return 0;
}

int bo_tisp_af_api_set_attr(u32 ch, const u8 *attr)
{
	u8 *s;

	memcpy(af_par_attr + T33_AF_ATTR_BYTES * ch, attr, T33_AF_ATTR_BYTES);
	memcpy(&s, af_info[ch] + 1256, sizeof(s));
	t33_af_attr_patch(s, attr);
	tisp_af_par_init(ch);
	tisp_af_t33_all_reg_write(ch, af_info[ch] + 1028);
	return 0;
}
