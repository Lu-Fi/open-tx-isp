/* SPDX-License-Identifier: GPL-2.0 */
#ifndef T32O_CSCAPI_H
#define T32O_CSCAPI_H
/*
 * The CSC API image of a case (openimp #1810, #1805).  tisp_csc_api_get of the production module
 * (tx-isp-t32.ko 71bfc866: 0x8ad54, 0x54 bytes, lw a1,8(v1); li a2,92; memcpy) copies the 92-byte API
 * image and nothing else (REFFIX fix_csc_api_get.sh).  tisp_csc_init fills that image from its .data
 * default (mode 0) whatever mode byte the bin section holds; only tisp_csc_api_set changes it
 * (0x8ac98; it and tisp_csc_sync_api_para / tisp_csc_para_refresh_by_mode are instruction-equal to
 * the reference build 2e2e06bc but for the data offsets).  So a case names the API mode:
 *   -1      no tisp_csc_api_set since tisp_csc_init: the default image
 *   0 .. 5  the vendor's tisp_csc_api_set ran with an image of that mode word (other bytes random)
 */
#define T32O_CSC_API_BYTES	92U
#define T32O_CSC_API_NONE	(-1)

extern u64 tisp_csc_api_set(u32 a0, u32 a1, u32 a2, u32 a3);

/* the colour space mode our side is called with */
static inline unsigned int t32o_csc_api_mode(int api)
{
	return api < 0 ? T32_CSC_API_DEFAULT_MODE : (unsigned int)api;
}

/* -1 in one case of seven, else 0 .. 5 */
static inline int t32o_csc_api_pick(u32 r)
{
	return (int)(r % 7) - 1;
}

/* vendor side, after tisp_csc_init(ch) and before the write log is cleared */
static inline void t32o_csc_api_apply(u32 ch, int api, u32 seed)
{
	u8 *img;
	unsigned int i;

	if (api < 0)
		return;
	img = t32o_alloc(T32O_CSC_API_BYTES + 4);
	for (i = 0; i < T32O_CSC_API_BYTES; i++) {
		seed = seed * 1664525u + 1013904223u;
		img[i] = (u8)(seed >> 24);
	}
	img[0] = (u8)api;
	img[1] = img[2] = img[3] = 0;
	t32o_call((t32o_fn)(void (*)(void))tisp_csc_api_set, ch, T32O_PTR(img), 0, 0, 0);
}

#endif /* T32O_CSCAPI_H */
