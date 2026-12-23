/* SPDX-License-Identifier: GPL-2.0 */
/*
 * T33 (PRJ008) BCSH (brightness / contrast / saturation / hue), module
 * list 18, IQ bin section 19 (0x4c4 bytes, version 0x01350181) and its
 * payload (sec[0x4bf] knots of 10 s32: colour temperature, 3x3 matrix):
 * tisp_bcsh_init -> get_new_para, interp_by_ev, interp_by_ct,
 * calc_para_refresh(0), tisp_params_transform and the slot stores.
 *
 * The math is the T32 block's (tx_isp_t32_bcsh.h); the T33 deltas:
 *  - section: T32 offsets below 0x8c unchanged, from 0x8c on +0x10 (a u16
 *    per-knot CT hysteresis inserted at 0x8c; 0xac the CT threshold);
 *  - interp_by_ct: matrix mode sec[0x4a2] (0 identity, 1 knots with the
 *    per-knot hysteresis, 2 sec+0x68);
 *  - get_new_para: a section with sec[0x118] <= sec[0x116] gets 0 / 1 and
 *    no table; a pair with hi <= lo takes sec[0x116] / sec[0x118];
 *  - the EV interpolation in general (the init EV is the tisp init EV,
 *    shifted >> 10 twice as the vendor does);
 *  - registers: tisp_params_transform permutes the state into a u16 block
 *    (bcshInfo, 0xb2 bytes) and tisp_bcsh_init stores it into the layout
 *    of tisp_rcfg_bcsh_reg_init (0xf098 / 0xf040 / 0xf058 / 0xf064 ports).
 * The state is a byte copy of the vendor's bcsh_para (0x290 bytes): cp at
 * 0x30, ap (user + csc set) at 0x1cc, the get_new_para table at 0x25c.
 * QEMU trace of the vendor module (openimp #388): list 18 word-equal.
 */
#ifndef TX_ISP_T33_BCSH_H
#define TX_ISP_T33_BCSH_H

#include "tx_isp_t33_blk.h"
#include "tx_isp_t32_bcsh.h"

#define T33_MOD_BCSH		18
#define T33_SEC_BCSH		19
#define T33_BCSH_SEC_BYTES	0x4c4U
#define T33_BCSH_ID		0x01350181U
#define T33_BCSH_ST_BYTES	0x290U
#define T33_BCSH_INFO_BYTES	0xb2U
#define T33_BCSH_SEC_MODE	0x4a2	/* interp_by_ct mode: 0 identity, 1 knots, 2 matrix */
#define T33_BCSH_SEC_KNOTS	0x4bf	/* number of CT knots in the payload */
#define T33_BCSH_INIT_W18	100U	/* stIspInitPar +0x3d8 (fstframe_defaultp word 16) */

#ifdef __KERNEL__
#define T33_BCSH_FN	static noinline_for_stack __maybe_unused int
#else
#define T33_BCSH_FN	static inline int
#endif

static const struct t33_tcmd t33_bcsh_tmpl[] = {
	{ 0x0f07c, 7, 0 }, { 0x0f0cc, 13, 0 }, { 0x0f040, 6, 1 }, { 0x0f058, 3, 1 }, { 0x0f064, 5, 1 },
	{ 0x0f098, 13, 1 },
};

/* tisp_params_transform: { info byte offset, byte, from section, source offset } */
struct t33_bcsh_tf {
	u8 dst;
	u8 byte;
	u8 sec;
	u16 src;
};

static const struct t33_bcsh_tf t33_bcsh_tf[] = {
	{ 0x2c, 0, 0, 0x030 }, { 0x3a, 0, 0, 0x032 }, { 0x0e, 0, 0, 0x056 }, { 0x5c, 0, 0, 0x058 },
	{ 0x1e, 0, 0, 0x0ae }, { 0x96, 0, 0, 0x0b0 }, { 0x2e, 0, 0, 0x0b2 }, { 0x64, 0, 0, 0x0b4 },
	{ 0x2a, 0, 0, 0x0b6 }, { 0xa8, 0, 0, 0x0b8 }, { 0x14, 0, 0, 0x0ba }, { 0x7c, 0, 0, 0x0bc },
	{ 0x7e, 0, 0, 0x0be }, { 0x54, 0, 0, 0x0c0 }, { 0x04, 0, 0, 0x0c2 }, { 0x06, 0, 0, 0x0c4 },
	{ 0x0c, 0, 0, 0x0c6 }, { 0x9c, 0, 0, 0x0c8 }, { 0x22, 0, 0, 0x0ca }, { 0x58, 0, 0, 0x0cc },
	{ 0xa2, 0, 0, 0x0ce }, { 0x12, 0, 0, 0x0d0 }, { 0x42, 0, 0, 0x05e }, { 0xa0, 0, 0, 0x060 },
	{ 0x38, 0, 0, 0x06e }, { 0x8e, 0, 0, 0x06c }, { 0x46, 0, 0, 0x072 }, { 0x8c, 0, 0, 0x070 },
	{ 0x26, 0, 0, 0x038 }, { 0x4e, 0, 0, 0x03a }, { 0x9e, 0, 0, 0x03c }, { 0x52, 0, 0, 0x03e },
	{ 0x48, 0, 0, 0x040 }, { 0xac, 1, 1, 0x475 }, { 0x00, 0, 0, 0x042 }, { 0x20, 0, 0, 0x044 },
	{ 0x90, 0, 0, 0x046 }, { 0x50, 0, 0, 0x048 }, { 0x08, 0, 0, 0x04a }, { 0xaf, 1, 0, 0x0e2 },
	{ 0xae, 1, 0, 0x0e3 }, { 0x72, 0, 0, 0x0e4 }, { 0x28, 0, 0, 0x14a }, { 0x16, 0, 0, 0x144 },
	{ 0x3c, 0, 0, 0x14c }, { 0xa4, 0, 0, 0x146 }, { 0x36, 0, 0, 0x14e }, { 0x40, 0, 0, 0x148 },
	{ 0x74, 0, 0, 0x156 }, { 0x0a, 0, 0, 0x150 }, { 0x66, 0, 0, 0x158 }, { 0x84, 0, 0, 0x152 },
	{ 0x60, 0, 0, 0x15a }, { 0x1c, 0, 0, 0x154 }, { 0x4a, 0, 0, 0x138 }, { 0x32, 0, 0, 0x13e },
	{ 0x44, 0, 0, 0x13a }, { 0x6a, 0, 0, 0x140 }, { 0x1a, 0, 0, 0x13c }, { 0x94, 0, 0, 0x142 },
	{ 0x7a, 0, 0, 0x10c }, { 0x82, 0, 0, 0x110 }, { 0x18, 0, 0, 0x114 }, { 0x30, 0, 0, 0x118 },
	{ 0x4c, 0, 0, 0x11c }, { 0x62, 0, 0, 0x120 }, { 0x80, 0, 0, 0x124 }, { 0x24, 0, 0, 0x128 },
	{ 0x5a, 0, 0, 0x12c }, { 0xad, 1, 1, 0x46a }, { 0x56, 0, 0, 0x034 }, { 0xaa, 1, 1, 0x46b },
	{ 0x68, 0, 0, 0x036 }, { 0x3e, 0, 1, 0x0de }, { 0x02, 0, 1, 0x0e0 }, { 0xb1, 1, 0, 0x054 },
	{ 0xa6, 0, 0, 0x05a }, { 0xab, 1, 0, 0x078 }, { 0x92, 0, 0, 0x0d2 }, { 0x86, 0, 0, 0x0d4 },
	{ 0x98, 0, 0, 0x0d6 }, { 0x76, 0, 0, 0x0d8 }, { 0x10, 0, 0, 0x0da }, { 0x78, 0, 0, 0x0dc },
	{ 0x9a, 0, 0, 0x0de }, { 0x88, 0, 0, 0x0e0 }, { 0xb0, 1, 0, 0x05c }, { 0x34, 0, 0, 0x074 },
	{ 0x8a, 0, 0, 0x076 }, { 0x5e, 0, 0, 0x04c }, { 0x6e, 0, 0, 0x04e }, { 0x70, 0, 0, 0x050 },
	{ 0x6c, 0, 0, 0x052 },
};

/* bcsh_ap: the vendor's defaults of the user / csc set (tisp_csc_get overwrites 0x2c..0x86) */
static const u8 t33_bcsh_ap_def[0x90] = {
	0x80, 0x80, 0x80, 0x80, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x8b, 0x4c, 0x00, 0x00, 0x46, 0x96, 0x00, 0x00, 0x2f, 0x1d, 0x00, 0x00,
	0xce, 0xd4, 0xff, 0xff, 0x32, 0xab, 0xff, 0xff, 0x00, 0x80, 0x00, 0x00,
	0x00, 0x80, 0x00, 0x00, 0xd1, 0x94, 0xff, 0xff, 0x2f, 0xeb, 0xff, 0xff,
	0x00, 0x80, 0x00, 0xff, 0x00, 0xff, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
	0x00, 0x00, 0x00, 0x00, 0xe9, 0x66, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00,
	0xe7, 0xa7, 0xff, 0xff, 0x2e, 0x49, 0xff, 0xff, 0x00, 0x00, 0x01, 0x00,
	0xa2, 0xc5, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x00, 0xff,
	0x00, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

/* BCSH section / state fields used by the EV (BV) interpolation; a table has 12 knots (u16 unless noted) */
enum {
	T33_BCSH_SEC_EV_KNOTS = 0x04,	/* section: 12 u32 EV thresholds, rising */
	T33_BCSH_SEC_BV_KNOTS = 0x34,	/* section: 12 u32 BV thresholds, falling */
	T33_BCSH_SEC_BV_MODE = 0x4c0,	/* section: keep / interpolate BV, not EV */
	T33_BCSH_SEC_HYSTERESIS = 0x64,	/* section: skip threshold of the kept value */
	T33_BCSH_ST_EV_LO = 8,		/* state: kept EV, low word */
	T33_BCSH_ST_EV_HI = 0xc,	/* state: kept EV, high word */
	T33_BCSH_ST_BV_LO = 0x10,	/* state: kept BV, low word */
	T33_BCSH_ST_BV_HI = 0x14,	/* state: kept BV, high word */
	T33_BCSH_ST_EV_COUNT = 0x28,	/* state: u8 count of EV updates */
	T33_BCSH_ST_CP = 0x30,		/* state: parameter set cp */
	T33_BCSH_ST_AP = 0x1cc,		/* state: user / csc set ap: u8 brightness, contrast, saturation, hue */
	T33_BCSH_ST_CT_TAB = 0x25c,	/* state: the get_new_para table (12 lo, 12 hi) */

	/* three-way controls: 0 off / neutral, 1 by EV from the tables, 2 the fixed values */
	T33_BCSH_SEC_PAIR13 = 0x46c,	/* cp words 0x13, 0x14: tables 0xe6 / 0xfe, fixed 0xe2 / 0xe4 */
	T33_BCSH_SEC_PAIR13_TAB = 0xe6,
	T33_BCSH_SEC_PAIR13_FIX = 0xe2,
	T33_BCSH_SEC_SAT = 0x46d,	/* cp words 0x17 .. 0x1c: CT table + tables 0x122 .., fixed 0x116 .. */
	T33_BCSH_SEC_SAT_TAB = 0x122,
	T33_BCSH_SEC_SAT_FIX = 0x116,	/* its first two words: the CT pair get_new_para falls back to */
	T33_BCSH_SEC_CURVE = 0x272,	/* four U10 curve tables (cp words 0x25, 0x26, 0x2e, 0x2f) with 7 U16 tables between */
	T33_BCSH_SEC_SAT_STRENGTH = 0x46e,	/* u8 */
	T33_BCSH_SEC_CONTRAST = 0x476,	/* u8 table 0x47c (12), fixed 0x47b */
	T33_BCSH_SEC_CONTRAST_TAB = 0x47c,
	T33_BCSH_SEC_CONTRAST_FIX = 0x47b,
	T33_BCSH_SEC_BRIGHT = 0x4ad,	/* u8 table 0x4b3 (12), fixed 0x4b2 */
	T33_BCSH_SEC_BRIGHT_TAB = 0x4b3,
	T33_BCSH_SEC_BRIGHT_FIX = 0x4b2,
	T33_BCSH_SEC_PAIR0_ON = 0x46a,	/* 1: cp words 0, 1 by EV from the tables 0xae / 0xc6 */
	T33_BCSH_SEC_PAIR0_TAB = 0xae,
	/* who sets a control: the bin when the byte is 1, or 0 with the next byte not 2; else the API value */
	T33_BCSH_SEC_SAT_SRC = 0x471,
	T33_BCSH_SEC_CONTRAST_SRC = 0x477,
	T33_BCSH_SEC_BRIGHT_SRC = 0x4ae,
	T33_BCSH_SEC_B2_TAB = 0x48a,	/* u8 tables (12) of cp bytes 0xb2, 0xb3 */
	T33_BCSH_SEC_B3_TAB = 0x496,

	T33_BCSH_CP_PAIR13_ON = 0x24,	/* cp bytes */
	T33_BCSH_CP_SAT_ON = 0x2c,
	T33_BCSH_CP_SAT_STRENGTH = 0x3a,
	T33_BCSH_CP_CONTRAST_ON = 0x48,
	T33_BCSH_CP_CONTRAST = 0x49,
	T33_BCSH_CP_B2 = 0xb2,
	T33_BCSH_CP_B3 = 0xb3,
	T33_BCSH_CP_BRIGHT = 0x100,

	/* colour matrix by colour temperature (tisp_bcsh_interp_by_ct) */
	T33_BCSH_SEC_MATRIX = 0x68,	/* section: the fixed matrix (mode 2), 9 s32 */
	T33_BCSH_SEC_CT_HYST = 0x8c,	/* section: u16 hysteresis per knot */
	T33_BCSH_SEC_CT_THRESH = 0xac,	/* section: u16, smaller CT steps keep the matrix */
	T33_BCSH_SEC_MATRIX_SRC = 0x4a3,	/* section: who sets the matrix (the API one unless 1, or 0 with the next byte <= 1) */
	T33_BCSH_SEC_MATRIX_TO_API = 0x4a6,	/* section: 1 copies the matrix into the API one */
	T33_BCSH_ST_CT = 0x20,		/* state: colour temperature of the kept matrix */
	T33_BCSH_ST_CT_SEG = 0x24,	/* state: its segment (2k on knot k, 2k + 1 between k and k + 1) */
	T33_BCSH_ST_MATRIX = 0xe8,	/* state: the matrix (cp + T33_BCSH_CP_MATRIX) */
	T33_BCSH_ST_MATRIX_OUT = 0x15c,	/* state: the copy handed out */
	T33_BCSH_ST_API_MATRIX_ON = 0x1d0,
	T33_BCSH_ST_API_MATRIX = 0x1d4,
	T33_BCSH_MATRIX_BYTES = 0x24,

	/* hue: on / off, the fixed value, who sets it */
	T33_BCSH_SEC_HUE = 0x4a7,
	T33_BCSH_SEC_HUE_SRC = 0x4a8,
	T33_BCSH_SEC_HUE_FIX = 0x4ac,
	T33_BCSH_CP_HUE = 0xb6,
	T33_BCSH_CP_MATRIX = 0xb8,	/* cp: 9 s32 */
	T33_BCSH_CP_HUE_MATRIX = 0xdc,	/* cp: 9 s32, the matrix turned by the hue */
	T33_BCSH_AP_CSC = 0x2c,		/* ap: the set tisp_csc_get fills (mode word, two matrices, ranges) */
	T33_BCSH_CSC_BYTES = 0x5c,
	T33_BCSH_AP_CSC_M1 = 0x30,	/* ap: the two colour space matrices, 9 s32 each */
	T33_BCSH_AP_CSC_M2 = 0x5c,

	/* calc_para_refresh */
	T33_BCSH_ST_API_OFFSET_ON = 0x2b,	/* state: 1 = the API RGB offset (3 u16) wins */
	T33_BCSH_ST_API_OFFSET = 0x254,
	T33_BCSH_AP_Y_OFFSET = 0x54,	/* ap: u8 luma offset, then luma min / max and chroma min / max */
	T33_BCSH_AP_Y_MIN = 0x56,
	T33_BCSH_AP_Y_MAX = 0x57,
	T33_BCSH_AP_C_MIN = 0x58,
	T33_BCSH_AP_C_MAX = 0x59,
	T33_BCSH_SEC_SAT_BY_BRIGHT = 0x46f,	/* section: saturation follows a brightness / contrast below 0x80 */
	T33_BCSH_SEC_SAT_BY_CONTRAST = 0x470,
	T33_BCSH_SEC_SLOPE3_LO = 0xde,	/* section: u16 pair, its slope goes to cp word 3 */
	T33_BCSH_SEC_SLOPE3_HI = 0xe0,
};

/* tisp_bcsh_get_new_para into the table t (12 lo, 12 hi u16) */
static inline void t33_bcsh_new_para(u8 *sec, u8 *t)
{
	u32 a = t32_tp_le16(sec + T33_BCSH_SEC_SAT_FIX), b = t32_tp_le16(sec + T33_BCSH_SEC_SAT_FIX + 2), lo, hi, k;

	if (b <= a) {
		t32_bcsh_p16(sec, 0x116, 0);
		t32_bcsh_p16(sec, 0x118, 1);
		return;
	}
	for (k = 0; k < 12; k++) {
		const u8 *p = sec + T33_BCSH_SEC_CURVE + 2 * k;

		lo = ((t32_tp_le16(p + 0x18) & 0x7fff) >> 10) * 0x20 + ((t32_tp_le16(p) & 0x7fff) >> 10);
		hi = ((t32_tp_le16(p + 0xf0) & 0x7fff) >> 10) * 0x20 + ((t32_tp_le16(p + 0xd8) & 0x7fff) >> 10);
		if (hi <= lo) {
			lo = a;
			hi = b;
		}
		t32_bcsh_p16(t, 2 * k, lo);
		t32_bcsh_p16(t, 2 * k + 0x18, hi);
	}
}

enum { T33_BEV_U16, T33_BEV_U10, T33_BEV_S16 };

/* the tables every update interpolates: { cp word, entry type, section offset } */
static const struct {
	u8 word, type;
	u16 tab;
} t33_bcsh_ev_words[] = {
	{ 0x81, T33_BEV_S16, 0x422 }, { 0x82, T33_BEV_S16, 0x43a }, { 0x83, T33_BEV_S16, 0x452 }, { 0x25, T33_BEV_U10, 0x272 },
	{ 0x26, T33_BEV_U10, 0x28a }, { 0x27, T33_BEV_U16, 0x2a2 }, { 0x28, T33_BEV_U16, 0x2ba }, { 0x29, T33_BEV_U16, 0x2d2 },
	{ 0x2a, T33_BEV_U16, 0x2ea }, { 0x2b, T33_BEV_U16, 0x302 }, { 0x2c, T33_BEV_U16, 0x31a }, { 0x2d, T33_BEV_U16, 0x332 },
	{ 0x2e, T33_BEV_U10, 0x34a }, { 0x2f, T33_BEV_U10, 0x362 }, { 0x30, T33_BEV_U16, 0x37a }, { 0x31, T33_BEV_U16, 0x392 },
	{ 0x32, T33_BEV_U16, 0x3aa }, { 0x33, T33_BEV_U16, 0x3c2 }, { 0x34, T33_BEV_U16, 0x3da }, { 0x35, T33_BEV_U16, 0x3f2 },
	{ 0x36, T33_BEV_U16, 0x40a }, { 0x04, T33_BEV_U16, 0x182 }, { 0x05, T33_BEV_U16, 0x19a }, { 0x06, T33_BEV_U16, 0x1b2 },
	{ 0x07, T33_BEV_U16, 0x1ca }, { 0x08, T33_BEV_U16, 0x1e2 }, { 0x09, T33_BEV_U16, 0x1fa }, { 0x0a, T33_BEV_U16, 0x212 },
	{ 0x0b, T33_BEV_U16, 0x22a }, { 0x0c, T33_BEV_U16, 0x242 }, { 0x0d, T33_BEV_U16, 0x25a },
};

/* the knot pair around the EV (BV) and the Q12 position between them */
struct t33_bcsh_seg {
	u32 lo, hi, f;
};

static inline void t33_bcsh_ev_seg(const u8 *sec, unsigned long long ev, struct t33_bcsh_seg *g)
{
	int bv = sec[T33_BCSH_SEC_BV_MODE] != 0, d;
	const u8 *knots = sec + (bv ? T33_BCSH_SEC_BV_KNOTS : T33_BCSH_SEC_EV_KNOTS);
	u32 x = bv ? (u32)ev : (u32)(ev >> 10), k, t = 0, prev, n;

	g->lo = g->hi = 11;	/* past the last knot */
	g->f = 0;
	for (k = 0; k < 12; k++) {
		t = t33_le32(knots + 4 * k);
		if (bv ? t < x : x < t)
			break;
	}
	if (k == 12)
		return;
	if (!k) {
		g->lo = g->hi = 0;
		return;
	}
	prev = t33_le32(knots + 4 * (k - 1));
	g->lo = k - 1;
	g->hi = k;
	d = bv ? (int)(prev - t) : (int)(t - prev);
	if (d <= 0)
		return;
	/* vendor: the distance sign-extended (s32) before the Q12 scale (only reachable with d > 0, n < 2^31) */
	n = bv ? prev - x : x - prev;
	g->f = (u32)t32_tp_div64((unsigned long long)((long long)(int)n * 0x1000 + (d >> 1)), (unsigned long long)d);
}

/* one table (12 entries of type) at the segment */
static inline int t33_bcsh_ev_tab(const struct t33_bcsh_seg *g, const u8 *tab, int type)
{
	int a, b;

	if (type == T33_BEV_S16) {
		a = t32_bcsh_s16(tab, 2 * g->lo);
		b = t32_bcsh_s16(tab, 2 * g->hi);
	} else {
		a = t32_tp_le16(tab + 2 * g->lo);
		b = t32_tp_le16(tab + 2 * g->hi);
		if (type == T33_BEV_U10) {
			a &= 0x3ff;
			b &= 0x3ff;
		}
	}
	return t33_sub_interp(g->f, a, b);
}

static inline u8 t33_bcsh_ev_byte(const struct t33_bcsh_seg *g, const u8 *tab)
{
	return (u8)t33_sub_interp(g->f, tab[g->lo], tab[g->hi]);
}

static inline int t33_bcsh_from_bin(const u8 *sec, u32 src)
{
	return sec[src] == 1 || (sec[src] == 0 && sec[src + 1] != 2);
}

/* tisp_bcsh_interp_by_ev (forced), ev = the state's EV (init EV >> 10) */
static inline void t33_bcsh_ev(u8 *st, const u8 *sec, unsigned long long ev)
{
	u8 *cp = st + T33_BCSH_ST_CP;
	const u8 *ap = st + T33_BCSH_ST_AP, *ct_tab = st + T33_BCSH_ST_CT_TAB;
	struct t33_bcsh_seg g;
	u32 k;

	t33_bcsh_ev_seg(sec, ev, &g);
	for (k = 0; k < ARRAY_SIZE(t33_bcsh_ev_words); k++)
		t32_bcsh_p16(cp, 2 * t33_bcsh_ev_words[k].word,
			     t33_bcsh_ev_tab(&g, sec + t33_bcsh_ev_words[k].tab, t33_bcsh_ev_words[k].type));
	cp[T33_BCSH_CP_B2] = t33_bcsh_ev_byte(&g, sec + T33_BCSH_SEC_B2_TAB);
	cp[T33_BCSH_CP_B3] = t33_bcsh_ev_byte(&g, sec + T33_BCSH_SEC_B3_TAB);
	if (sec[T33_BCSH_SEC_PAIR0_ON] == 1)
		for (k = 0; k < 2; k++)
			t32_bcsh_p16(cp, 2 * k, t33_bcsh_ev_tab(&g, sec + T33_BCSH_SEC_PAIR0_TAB + 24 * k, T33_BEV_U16));

	switch (sec[T33_BCSH_SEC_PAIR13]) {
	case 0:
		cp[T33_BCSH_CP_PAIR13_ON] = 0;
		break;
	case 1:
		cp[T33_BCSH_CP_PAIR13_ON] = 1;
		for (k = 0; k < 2; k++)
			t32_bcsh_p16(cp, 2 * (0x13 + k),
				     t33_bcsh_ev_tab(&g, sec + T33_BCSH_SEC_PAIR13_TAB + 24 * k, T33_BEV_U16));
		break;
	case 2:
		cp[T33_BCSH_CP_PAIR13_ON] = 1;
		for (k = 0; k < 2; k++)
			t32_bcsh_p16(cp, 2 * (0x13 + k), t32_tp_le16(sec + T33_BCSH_SEC_PAIR13_FIX + 2 * k));
		break;
	}

	switch (sec[T33_BCSH_SEC_SAT]) {
	case 0:
		for (k = 0; k < 4; k++)
			t32_bcsh_p16(cp, 2 * (0x19 + k), 0x400);
		break;
	case 1:
		for (k = 0; k < 2; k++)
			t32_bcsh_p16(cp, 2 * (0x17 + k), t33_bcsh_ev_tab(&g, ct_tab + 24 * k, T33_BEV_U16));
		for (k = 0; k < 4; k++)
			t32_bcsh_p16(cp, 2 * (0x19 + k),
				     t33_bcsh_ev_tab(&g, sec + T33_BCSH_SEC_SAT_TAB + 24 * k, T33_BEV_U16));
		break;
	case 2:
		for (k = 0; k < 6; k++)
			t32_bcsh_p16(cp, 2 * (0x17 + k), t32_tp_le16(sec + T33_BCSH_SEC_SAT_FIX + 2 * k));
		break;
	}
	if (t33_bcsh_from_bin(sec, T33_BCSH_SEC_SAT_SRC)) {
		if (sec[T33_BCSH_SEC_SAT] <= 2)
			cp[T33_BCSH_CP_SAT_ON] = sec[T33_BCSH_SEC_SAT] ? 1 : 0;
		cp[T33_BCSH_CP_SAT_STRENGTH] = sec[T33_BCSH_SEC_SAT_STRENGTH];
	} else {
		cp[T33_BCSH_CP_SAT_ON] = 1;
		cp[T33_BCSH_CP_SAT_STRENGTH] = ap[2];
	}

	if (!t33_bcsh_from_bin(sec, T33_BCSH_SEC_CONTRAST_SRC)) {
		cp[T33_BCSH_CP_CONTRAST_ON] = 1;
		cp[T33_BCSH_CP_CONTRAST] = ap[1];
	} else if (sec[T33_BCSH_SEC_CONTRAST] == 0) {
		cp[T33_BCSH_CP_CONTRAST_ON] = 0;
		cp[T33_BCSH_CP_CONTRAST] = 0x80;
	} else if (sec[T33_BCSH_SEC_CONTRAST] == 1) {
		cp[T33_BCSH_CP_CONTRAST_ON] = 1;
		cp[T33_BCSH_CP_CONTRAST] = t33_bcsh_ev_byte(&g, sec + T33_BCSH_SEC_CONTRAST_TAB);
	} else if (sec[T33_BCSH_SEC_CONTRAST] == 2) {
		cp[T33_BCSH_CP_CONTRAST_ON] = 1;
		cp[T33_BCSH_CP_CONTRAST] = sec[T33_BCSH_SEC_CONTRAST_FIX];
	}

	if (!t33_bcsh_from_bin(sec, T33_BCSH_SEC_BRIGHT_SRC))
		cp[T33_BCSH_CP_BRIGHT] = ap[0];
	else if (sec[T33_BCSH_SEC_BRIGHT] == 0)
		cp[T33_BCSH_CP_BRIGHT] = 0x80;
	else if (sec[T33_BCSH_SEC_BRIGHT] == 1)
		cp[T33_BCSH_CP_BRIGHT] = t33_bcsh_ev_byte(&g, sec + T33_BCSH_SEC_BRIGHT_TAB);
	else if (sec[T33_BCSH_SEC_BRIGHT] == 2)
		cp[T33_BCSH_CP_BRIGHT] = sec[T33_BCSH_SEC_BRIGHT_FIX];
}

/*
 * tisp_bcsh_interp_by_ct (forced) into cp + 0xb8 (st + 0xe8); lut: the knots (payload, 10 s32 each).
 * The API matrix (st + 0x1d4, st + 0x1d0 on) wins unless sec[0x4a3] == 1 or (0x4a3, 0x4a4) = (0, <= 1); the
 * CT segment (2k on knot k, 2k + 1 between k and k + 1, with the hysteresis sec + 0x8c) is kept in st + 0x24.
 * Mode sec[0x4a2]: 0 unit matrix, 1 the knots, 2 the matrix at sec + 0x68, else the old one; then into
 * st + 0x15c and, with sec[0x4a6] == 1, into st + 0x1d4.
 */
static inline int t33_bcsh_ct_interp(u8 *st, const u8 *sec, const u8 *lut, int ct, int force)
{
	u8 *dst = st + T33_BCSH_ST_MATRIX;
	int n = sec[T33_BCSH_SEC_KNOTS], i, j, k, seg = 0, m, d;
	const u8 *src = NULL;

#define KCT(i)	t33_s32(lut + 40 * (i))
#define HY(i)	((int)t32_tp_le16(sec + T33_BCSH_SEC_CT_HYST + 2 * (i)))
	if (sec[T33_BCSH_SEC_MATRIX_SRC] != 1 &&
	    (sec[T33_BCSH_SEC_MATRIX_SRC] != 0 || sec[T33_BCSH_SEC_MATRIX_SRC + 1] > 1) && st[T33_BCSH_ST_API_MATRIX_ON]) {
		if (!force)
			return 1;
		memcpy(dst, st + T33_BCSH_ST_API_MATRIX, T33_BCSH_MATRIX_BYTES);
		memcpy(st + T33_BCSH_ST_MATRIX_OUT, dst, T33_BCSH_MATRIX_BYTES);
		return 0;
	}
	if (HY(0) + KCT(0) < ct) {
		if (KCT(n - 1) - HY(n - 1) <= ct) {
			seg = (n - 1) * 2;
		} else {
			seg = n;
			for (i = 1; i < n; i++) {
				if (ct < KCT(i) - HY(i)) {
					if (HY(i - 1) + KCT(i - 1) < ct) {
						seg = (i - 1) * 2 + 1;
						break;
					}
				} else if (ct <= KCT(i) + HY(i)) {
					seg = i * 2;
					break;
				}
			}
		}
	}
	/* not forced (tisp_bcsh_ct_update): keep the old words in an even segment or within the hysteresis sec + T33_BCSH_SEC_CT_THRESH */
	if (!force) {
		if ((u32)seg == t33_le32(st + T33_BCSH_ST_CT_SEG) && !(seg & 1))
			return 1;
		d = ct - (int)t33_le32(st + T33_BCSH_ST_CT);
		if ((d < 0 ? -d : d) <= (int)t32_tp_le16(sec + T33_BCSH_SEC_CT_THRESH))
			return 1;
	}
	t32_bcsh_p32(st, T33_BCSH_ST_CT, (u32)ct);
	t32_bcsh_p32(st, T33_BCSH_ST_CT_SEG, (u32)seg);
	switch (sec[T33_BCSH_SEC_MODE]) {
	case 0:
		memset(dst, 0, T33_BCSH_MATRIX_BYTES);
		t32_bcsh_p32(dst, 0, 0x400);
		t32_bcsh_p32(dst, 0x10, 0x400);
		t32_bcsh_p32(dst, 0x20, 0x400);
		break;
	case 1:
		if (n == 1 || ct <= KCT(0)) {
			src = lut + 4;
		} else if (ct >= KCT(n - 1)) {
			src = lut + 40 * (n - 1) + 4;
		} else {
			for (i = 1; i < n; i++) {
				if (ct > KCT(i))
					continue;
				j = i - 1;
				if (ct <= KCT(j) + HY(j)) {
					src = lut + 40 * j + 4;
				} else if (ct < KCT(i) - HY(i)) {
					int d = KCT(i) - KCT(j) - HY(i) - HY(j), nn = ct - KCT(j) - HY(j);

					for (k = 0; k < 9; k++) {
						int v = (d - nn) * t33_s32(lut + 40 * j + 4 + 4 * k) +
							nn * t33_s32(lut + 40 * i + 4 + 4 * k);
						int r = v < 1 ? -(d >> 1) : d >> 1;

						m = (v + r) / d;
						t32_bcsh_p32(dst, 4 * k, (u32)(m < -0x2000 ? -0x2000 : m > 0x1fff ? 0x1fff : m));
					}
				} else {
					src = lut + 40 * i + 4;
				}
				break;
			}
		}
		break;
	case 2:
		src = sec + T33_BCSH_SEC_MATRIX;
		break;
	}
#undef KCT
#undef HY
	if (src)
		memcpy(dst, src, T33_BCSH_MATRIX_BYTES);
	memcpy(st + T33_BCSH_ST_MATRIX_OUT, dst, T33_BCSH_MATRIX_BYTES);
	if (sec[T33_BCSH_SEC_MATRIX_TO_API] == 1)
		memcpy(st + T33_BCSH_ST_API_MATRIX, dst, T33_BCSH_MATRIX_BYTES);
	return 0;
}

static inline void t33_bcsh_ct(u8 *st, const u8 *sec, const u8 *lut, int ct)
{
	t33_bcsh_ct_interp(st, sec, lut, ct, 1);
}

/* tisp_bcsh_calc_para_refresh(2): the hue part only (hue byte cp + 0xb6, tisp_bcsh_adjust_hue into cp + 0xdc) */
static inline void t33_bcsh_hue(u8 *st, const u8 *sec)
{
	u8 *cp = st + T33_BCSH_ST_CP, *ap = st + T33_BCSH_ST_AP;
	int m1[9], m2[9], mat[9], hm[9], i;
	u32 hue;

	if (t33_bcsh_from_bin(sec, T33_BCSH_SEC_HUE_SRC))
		hue = sec[T33_BCSH_SEC_HUE] ? sec[T33_BCSH_SEC_HUE_FIX] : 0x80;
	else
		hue = ap[3];
	cp[T33_BCSH_CP_HUE] = (u8)hue;
	for (i = 0; i < 9; i++) {
		m1[i] = t32_bcsh_s32(ap, T33_BCSH_AP_CSC_M1 + 4 * i);
		m2[i] = t32_bcsh_s32(ap, T33_BCSH_AP_CSC_M2 + 4 * i);
		mat[i] = t32_bcsh_s32(cp, T33_BCSH_CP_MATRIX + 4 * i);
	}
	t32_bcsh_hue(hue, mat, m1, m2, hm);
	for (i = 0; i < 9; i++)
		t32_bcsh_p32(cp, T33_BCSH_CP_HUE_MATRIX + 4 * i, (u32)hm[i]);
}

/*
 * tisp_bcsh_calc_para_refresh(mode) runs three parts: the brightness / contrast / saturation part (mode 0, 1),
 * the hue part (mode 0, 2: t33_bcsh_hue) and the tail (mode 0, 3: the sec + 0xde slope and the RGB offsets).
 * init, switch_para and the API setters use mode 0, tisp_bcsh_ev_update mode 1, tisp_bcsh_ct_update mode 2.
 */
/* the brightness / contrast / saturation part (modes 0 and 1) */
static inline void t33_bcsh_calc_bcs(u8 *st, const u8 *sec)
{
	u8 *cp = st + T33_BCSH_ST_CP, *ap = st + T33_BCSH_ST_AP;
	int m[9], in[3], o[3], d, v, p, i;
	u32 x[9], y[9], ox[9], oy[9], u7;

	if (st[T33_BCSH_ST_API_OFFSET_ON] == 1)	/* the API RGB offset (tisp_bcsh_api_set_offset_rgb) wins */
		for (i = 0; i < 3; i++)
			t32_bcsh_p16(cp, 2 * (0x81 + i), t32_tp_le16(st + T33_BCSH_ST_API_OFFSET + 2 * i));
	for (i = 0; i < 9; i++)
		m[i] = t32_bcsh_s32(ap, T33_BCSH_AP_CSC_M1 + 4 * i);
	for (i = 0; i < 3; i++)
		in[i] = t32_bcsh_s16(cp, 2 * (0x81 + i));
	for (i = 0; i < 3; i++)
		o[i] = (int)t32_bcsh_rnd((long long)in[0] * m[3 * i] + (long long)in[1] * m[3 * i + 1] +
					 (long long)in[2] * m[3 * i + 2], 16);
	t32_bcsh_p16(cp, 2 * 0x87, o[0] + ap[T33_BCSH_AP_Y_OFFSET] * 4 + ((int)cp[T33_BCSH_CP_BRIGHT] - 0x80) * 8);
	t32_bcsh_p16(cp, 2 * 0x88, o[1]);
	t32_bcsh_p16(cp, 2 * 0x89, o[2]);
	d = (int)t32_tp_le16(cp + 2 * 0x14) - (int)t32_tp_le16(cp + 2 * 0x13);
	t32_bcsh_p16(cp, 2 * 0x15, t32_bcsh_clip(d > 0 ? ((d >> 1) + 0x1000) / d : 0, 0, 0x3ff));
	p = sec[T33_BCSH_SEC_CONTRAST] ? 0x2e : 0x25;
	for (i = 0; i < 9; i++) {
		x[i] = t32_tp_le16(cp + 2 * (0x25 + i));
		y[i] = t32_tp_le16(cp + 2 * (p + i));
		ox[i] = oy[i] = 0;
	}
	t32_bcsh_contrast(cp[T33_BCSH_CP_CONTRAST], x, y, ox, oy);
	for (i = 0; i < 9; i++) {
		t32_bcsh_p16(cp, 2 * (0x3f + i), ox[i]);
		t32_bcsh_p16(cp, 2 * (0x48 + i), oy[i]);
	}
	for (p = 0x40; p < 0x48; p++) {
		d = (int)t32_tp_le16(cp + 2 * p) - (int)t32_tp_le16(cp + 2 * (p - 1));
		v = 0;
		if (d > 0)
			v = (((int)t32_tp_le16(cp + 2 * (p + 9)) - (int)t32_tp_le16(cp + 2 * (p + 8))) * 0x400 +
			     (d >> 1)) / d;
		t32_bcsh_p16(cp, 2 * (p + 0x11), t32_bcsh_clip(v, 0, 0x7fff));
	}
	u7 = cp[T33_BCSH_CP_SAT_STRENGTH];
	if (sec[T33_BCSH_SEC_SAT_BY_CONTRAST] && cp[T33_BCSH_CP_CONTRAST] < 0x80)
		u7 = (u8)t32_bcsh_rnd(u7 * cp[T33_BCSH_CP_CONTRAST], 7);
	if (sec[T33_BCSH_SEC_SAT_BY_BRIGHT] && cp[T33_BCSH_CP_BRIGHT] < 0x80)
		u7 = (u8)t32_bcsh_rnd(u7 * cp[T33_BCSH_CP_BRIGHT], 7);
	t32_bcsh_p16(cp, 2 * 0x1e, t32_bcsh_rnd(t32_tp_le16(cp + 2 * 0x19) * u7, 7));
	t32_bcsh_p16(cp, 2 * 0x1f, t32_bcsh_rnd(t32_tp_le16(cp + 2 * 0x1a) * u7, 7));
	t32_bcsh_p16(cp, 2 * 0x20, t32_bcsh_rnd(t32_tp_le16(cp + 2 * 0x1b) * u7, 7));
	u7 = (u16)t32_bcsh_rnd(t32_tp_le16(cp + 2 * 0x1c) * u7, 7);
	t32_bcsh_p16(cp, 2 * 0x21, u7);
	d = (int)t32_tp_le16(cp + 2 * 0x18) - (int)t32_tp_le16(cp + 2 * 0x17);
	if (d < 1) {
		t32_bcsh_p16(cp, 2 * 0x22, 0);
		t32_bcsh_p16(cp, 2 * 0x23, 0);
	} else {
		int d1 = (int)t32_tp_le16(cp + 2 * 0x1f) - (int)t32_tp_le16(cp + 2 * 0x1e);
		int d2 = (int)u7 - (int)t32_tp_le16(cp + 2 * 0x20);

		t32_bcsh_p16(cp, 2 * 0x22, ((d1 < 0 ? -d1 : d1) + (d >> 1)) / d);
		t32_bcsh_p16(cp, 2 * 0x23, ((d2 < 0 ? -d2 : d2) + (d >> 1)) / d);
	}
	v = cp[T33_BCSH_CP_B3];
	t32_bcsh_p16(cp, 2 * 0x5a, t32_bcsh_clip(v ? ((v >> 1) + 0x400) / v : 0, 0, 0x3ff));
	d = (int)t32_tp_le16(cp + 2) - (int)t32_tp_le16(cp);
	t32_bcsh_p16(cp, 4, t32_bcsh_clip(d > 0 ? ((d >> 1) + 0x1000) / d : 0, 0, 0x3ff));
	for (p = 5; p < 9; p++) {
		d = (int)t32_tp_le16(cp + 2 * p) - (int)t32_tp_le16(cp + 2 * (p - 1));
		v = 0;
		if (d > 0) {
			v = (int)t32_tp_le16(cp + 2 * (p + 5)) - (int)t32_tp_le16(cp + 2 * (p + 4));
			v = ((v < 0 ? -v : v) * 0x400 + (d >> 1)) / d;
		}
		t32_bcsh_p16(cp, 2 * (p + 9), t32_bcsh_clip(v, 0, 0x7fff));
	}
}

/* the tail (modes 0 and 3) */
static inline void t33_bcsh_calc_tail(u8 *st, const u8 *sec)
{
	u8 *cp = st + T33_BCSH_ST_CP, *ap = st + T33_BCSH_ST_AP;
	int d, v;

	d = (int)t32_tp_le16(sec + T33_BCSH_SEC_SLOPE3_HI) - (int)t32_tp_le16(sec + T33_BCSH_SEC_SLOPE3_LO);
	t32_bcsh_p16(cp, 6, t32_bcsh_clip(d > 0 ? ((d >> 1) + 0x1000) / d : 0, 0, 0x3ff));
	/* RGB offsets */
	t32_bcsh_p16(cp, 2 * 0x8a, (u32)ap[T33_BCSH_AP_Y_MIN] << 2);
	t32_bcsh_p16(cp, 2 * 0x8b, 0);
	v = ap[T33_BCSH_AP_Y_MAX] == 0xff ? 0x3ff : 0x3ac;
	t32_bcsh_p16(cp, 2 * 0x8d, v);
	t32_bcsh_p16(cp, 2 * 0x8c, (u32)ap[T33_BCSH_AP_Y_MIN] << 2);
	t32_bcsh_p16(cp, 2 * 0x8f, v);
	t32_bcsh_p16(cp, 2 * 0x8e, ((int)ap[T33_BCSH_AP_Y_MAX] - (int)ap[T33_BCSH_AP_Y_MIN]) * 4);
	t32_bcsh_p16(cp, 2 * 0x90, (u32)ap[T33_BCSH_AP_C_MIN] << 2);
	t32_bcsh_p16(cp, 2 * 0x91, 0);
	v = ap[T33_BCSH_AP_C_MAX] == 0xff ? 0x3ff : 0x3c0;
	t32_bcsh_p16(cp, 2 * 0x93, v);
	t32_bcsh_p16(cp, 2 * 0x92, (u32)ap[T33_BCSH_AP_C_MIN] << 2);
	t32_bcsh_p16(cp, 2 * 0x95, v);
	t32_bcsh_p16(cp, 2 * 0x94, ((int)ap[T33_BCSH_AP_C_MAX] - (int)ap[T33_BCSH_AP_C_MIN]) * 4);
	t32_bcsh_p16(cp, 2 * 0x84, 0);
	t32_bcsh_p16(cp, 2 * 0x85, 0);
	t32_bcsh_p16(cp, 2 * 0x86, 0);
}

/* tisp_bcsh_calc_para_refresh(0) */
static inline void t33_bcsh_calc(u8 *st, const u8 *sec)
{
	t33_bcsh_calc_bcs(st, sec);
	t33_bcsh_hue(st, sec);
	t33_bcsh_calc_tail(st, sec);
}

/* tisp_params_transform: the state (and section) permuted into the u16 block bcshInfo (in, 0xb2 bytes) */
static inline void t33_bcsh_transform(const u8 *st, const u8 *sec, u8 *in)
{
	unsigned int k;

	memset(in, 0, T33_BCSH_INFO_BYTES);
	for (k = 0; k < ARRAY_SIZE(t33_bcsh_tf); k++) {
		const u8 *s = (t33_bcsh_tf[k].sec ? sec : st) + t33_bcsh_tf[k].src;

		in[t33_bcsh_tf[k].dst] = s[0];
		if (!t33_bcsh_tf[k].byte)
			in[t33_bcsh_tf[k].dst + 1] = s[1];
	}
}

/* tisp_params_transform + the slot stores of tisp_bcsh_init */
static inline void t33_bcsh_store(const u8 *st, const u8 *sec, u32 *l)
{
	u8 in[T33_BCSH_INFO_BYTES];

	t33_bcsh_transform(st, sec, in);
#define H(i)	((u32)t32_tp_le16(in + 2 * (i)))
#define B(o)	((u32)in[o])
#define HH(a, b, m)	((H(a) & (m)) << 16 | (H(b) & (m)))
	T33_SW(l, 2, HH(0x1d, 0x16, 0x3ff));
	T33_SW(l, 6, HH(0x2e, 7, 0x3ff));
	T33_SW(l, 0x28, HH(0x4b, 0xf, 0x3ff));
	T33_SW(l, 0x29, HH(0x32, 0x17, 0x3ff));
	T33_SW(l, 0x2a, HH(0x54, 0x15, 0x3ff));
	T33_SW(l, 0x2b, HH(0x3e, 10, 0x3ff));
	T33_SW(l, 0x2c, HH(9, 0x3f, 0x3ff));
	T33_SW(l, 0x2d, HH(2, 0x2a, 0x3ff));
	T33_SW(l, 0x2e, HH(6, 3, 0x3ff));
	T33_SW(l, 0x2f, HH(0x11, 0x4e, 0x3ff));
	T33_SW(l, 0x30, HH(0x51, 0x2c, 0x3ff));
	T33_SW(l, 10, HH(0x50, 0x21, 0x3ff));
	T33_SW(l, 0xb, HH(0x47, 0x1c, 0x1fff));
	T33_SW(l, 0xc, HH(0x46, 0x23, 0x1fff));
	T33_SW(l, 0xd, HH(0x27, 0x13, 0x3ff));
	T33_SW(l, 0xe, HH(0x29, 0x4f, 0x3ff));
	T33_SW(l, 0x10, HH(0x10, 0, 0x3ff));
	T33_SW(l, 0x11, HH(0x28, 0x48, 0x3ff));
	T33_SW(l, 0x12, H(4) & 0x3ff);
	T33_SW(l, 0x17, HH(0xb, 0x14, 0x3ff));
	T33_SW(l, 0x18, HH(0x52, 0x1e, 0x3ff));
	T33_SW(l, 0x19, HH(0x20, 0x1b, 0x3ff));
	T33_SW(l, 0x1a, HH(5, 0x3a, 0x3ff));
	T33_SW(l, 0x1b, HH(0x42, 0x33, 0x3ff));
	T33_SW(l, 0x1c, HH(0xe, 0x30, 0x3ff));
	T33_SW(l, 0x1e, HH(0x19, 0x25, 0x7ff));
	T33_SW(l, 0x1f, HH(0x35, 0x22, 0x7ff));
	T33_SW(l, 0x20, HH(0x4a, 0xd, 0x7ff));
	T33_SW(l, 0x22, HH(0x41, 0x3d, 0x3fff));
	T33_SW(l, 0x23, HH(0x18, 0xc, 0x3fff));
	T33_SW(l, 0x24, HH(0x31, 0x26, 0x3fff));
	T33_SW(l, 0x25, HH(0x12, 0x40, 0x3fff));
	T33_SW(l, 0x26, H(0x2d) & 0x3fff);
	T33_SW(l, 1, (H(0x2b) & 0x3ff) << 16 | (B(0xad) & 1));
	T33_SW(l, 3, (H(0x34) & 0x3ff) << 16 | (B(0xaa) & 1));
	T33_SW(l, 4, HH(1, 0x1f, 0x3ff));
	T33_SW(l, 5, (H(0x53) & 0x3ff) << 16 | (B(0xb1) & 1));
	T33_SW(l, 7, (B(0xab) & 1) << 16);
	T33_SW(l, 0x31, HH(0x43, 0x49, 0x7fff));
	T33_SW(l, 0x32, HH(0x3b, 0x4c, 0x7fff));
	T33_SW(l, 0x33, HH(0x3c, 8, 0x7fff));
	T33_SW(l, 0x34, HH(0x44, 0x4d, 0x7fff));
	T33_SW(l, 9, (H(0x1a) & 0x1fff) << 3 | (H(0x45) & 0x1fff) << 16 | (B(0xb0) & 1));
	T33_SW(l, 0xf, (B(0xac) & 1) << 16 | (H(0x24) & 0x3ff));
	T33_SW(l, 0x13, H(0x37) << 16 | H(0x2f));
	T33_SW(l, 0x14, H(0x36) << 16 | H(0x38));
	T33_SW(l, 0x15, (B(0xae) & 0x3f) << 4 | (H(0x39) & 0x3ff) << 16 | (B(0xaf) & 3));
#undef H
#undef B
#undef HH
}

/*
 * Block init into list l (capacity cap words): sec a writable copy of
 * section 19 (the block clears ten flags and may fix 0x116/0x118 in it),
 * lut / lutbytes its payload, csc_get the vendor's tisp_csc_get (into the
 * ap's csc set at +0x2c), st
 * T33_BCSH_ST_BYTES of block state, ct / ev the tisp init colour
 * temperature and EV.  Returns the list length, -1 on a refused section.
 */
T33_BCSH_FN t33_bcsh_init(u8 *sec, const u8 *lut, u32 lutbytes, int (*csc_get)(u32 ch, u8 *out), int ct,
				unsigned long long ev, u8 *st, u32 *l, u32 cap)
{
	static const u16 clear[] = { 0x4ae, 0x4af, 0x477, 0x478, 0x471, 0x472, 0x4a8, 0x4a9, 0x4a3, 0x4a4 };
	u8 *ap = st + T33_BCSH_ST_AP, cg[T33_BCSH_CSC_BYTES];
	unsigned int k;
	int len;

	if (t33_le32(sec) != T33_BCSH_ID || sec[T33_BCSH_SEC_MODE] > 2)
		return -1;
	/* tisp_csc_get into the ap's csc set: bytes it does not write keep the bcsh_ap defaults */
	memcpy(cg, t33_bcsh_ap_def + T33_BCSH_AP_CSC, sizeof(cg));
	if (csc_get(0, cg))
		return -1;
	if (sec[T33_BCSH_SEC_MODE] == 1 && (!sec[T33_BCSH_SEC_KNOTS] || lutbytes < sec[T33_BCSH_SEC_KNOTS] * 40U))
		return -1;
	len = t33_rcfg_tmpl_init(l, cap, t33_bcsh_tmpl, ARRAY_SIZE(t33_bcsh_tmpl));
	if (len <= 0)
		return len;
	memset(st, 0, T33_BCSH_ST_BYTES);
	/* bcsh_ap defaults (user settings 128), tisp_csc_get into ap + 0x2c; bcsh_cp / sp are 0 */
	memcpy(ap, t33_bcsh_ap_def, sizeof(t33_bcsh_ap_def));
	memcpy(ap + T33_BCSH_AP_CSC, cg, sizeof(cg));
	for (k = 0; k < ARRAY_SIZE(clear); k++)
		sec[clear[k]] = 0;
	ev >>= 10;
	t32_bcsh_p32(st, T33_BCSH_ST_EV_LO, (u32)ev);
	t32_bcsh_p32(st, T33_BCSH_ST_EV_HI, (u32)(ev >> 32));
	/* stIspInitPar +0x3d8 / +0x3dc (first-frame defaults without RISC-V: 100, 0) */
	t32_bcsh_p32(st, 0x18, T33_BCSH_INIT_W18);
	t32_bcsh_p32(st, T33_BCSH_ST_CT_SEG, 0xff);
	t33_bcsh_new_para(sec, st + T33_BCSH_ST_CT_TAB);
	t33_bcsh_ev(st, sec, ev);
	t33_bcsh_ct(st, sec, lut, ct);
	t33_bcsh_calc(st, sec);
	t33_bcsh_store(st, sec, l);
	return len;
}

/*
 * tisp_bcsh_switch_para (day / night bin switch, openimp #507): sec is the
 * new section 19 (the vendor points bcsh_para at the new tparamsP section:
 * the flags tisp_bcsh_init clears stay as the bin has them), then
 * tisp_bcsh_get_new_para into st + T33_BCSH_ST_CT_TAB, interp_by_ev (forced) at the EV
 * kept in st + 8 / + 0xc, interp_by_ct (forced) at the CT kept in st + 0x20
 * and calc_para_refresh(0); the block state is kept.
 *
 * The vendor switch writes NO list word and leaves tispBcshRefresh alone
 * (no tisp_params_transform, no tisp_reg_write_t33): list 18 keeps the
 * words of the last writer.  The writers are tisp_bcsh_init, the API
 * setters, tisp_bcsh_ev_update and tisp_bcsh_ct_update (each: the whole
 * list from the whole state when the list DMA is idle, else
 * tispBcshRefresh = 2 and tisp_bcsh_irq_frame_down writes the same words
 * at the next frame done).  So the new section reaches the list with the
 * next EV update that passes the hysteresis or the next CT update that
 * gives a new matrix; while the new bin's top bypass word has the BCSH bit
 * 0x4000 set (PRJ008 night: 0x00e4c098) neither runs and the list stays at
 * the old bin's words (block bcshlist; QEMU night list 18 = the day list).
 */
static inline void t33_bcsh_switch_state(u8 *sec, const u8 *lut, u8 *st)
{
	unsigned long long ev = (unsigned long long)t33_le32(st + T33_BCSH_ST_EV_HI) << 32 | t33_le32(st + T33_BCSH_ST_EV_LO);

	t33_bcsh_new_para(sec, st + T33_BCSH_ST_CT_TAB);
	t33_bcsh_ev(st, sec, ev);
	/* interp_by_ev keeps the words it ran at: EV mode st + 8 / + 0xc, BV mode st + 0x10 / + 0x14 */
	t32_bcsh_p32(st, sec[T33_BCSH_SEC_BV_MODE] ? T33_BCSH_ST_BV_LO : T33_BCSH_ST_EV_LO, (u32)ev);
	t32_bcsh_p32(st, sec[T33_BCSH_SEC_BV_MODE] ? T33_BCSH_ST_BV_HI : T33_BCSH_ST_EV_HI, (u32)(ev >> 32));
	t33_bcsh_ct(st, sec, lut, (int)t33_le32(st + T33_BCSH_ST_CT));
	t33_bcsh_calc(st, sec);
}

/* the switch as the list sees it: the state only, l untouched; returns 0 (no word rebuilt, nothing to commit) */
static inline int t33_bcsh_switch_para(u8 *sec, const u8 *lut, u8 *st, u32 *l)
{
	(void)l;
	t33_bcsh_switch_state(sec, lut, st);
	return 0;
}

/*
 * tisp_bcsh_ct_update (AWB event 11 through tisp_ct_update, when the top
 * bypass bit 0x4000 is clear): tisp_bcsh_interp_by_ct (not forced) at ct,
 * the frame counter st + 0x29, then on a new matrix
 * tisp_bcsh_calc_para_refresh(2) (the hue part), params_transform and the
 * slot stores into l.  Returns 1 when the words were rebuilt.
 */
static inline int t33_bcsh_ct_update(u8 *st, const u8 *sec, const u8 *lut, int ct, u32 *l)
{
	int r = t33_bcsh_ct_interp(st, sec, lut, ct, 0);

	st[0x29] = st[0x29] == 0xff ? 0 : st[0x29] + 1;
	if (r)
		return 0;
	t33_bcsh_hue(st, sec);
	t33_bcsh_store(st, sec, l);
	return 1;
}

/*
 * tisp_bcsh_ev_update (AE event 6 through tisp_long_ev_update, when the
 * top bypass bit 0x4000 is clear): lo / hi the EV (clipped to
 * 0x100_00000000), bvl / bvh the event's brightness words, used instead of
 * the EV in BV mode (sec[0x4c0]).  tisp_bcsh_interp_by_ev (not forced)
 * skips while the value moved by at most the hysteresis sec + 0x64 since
 * the one kept (EV: st + 8 / + 0xc, a signed 64-bit compare; BV: st + 0x10
 * / + 0x14 against the low word); the frame counter st + 0x28 counts every
 * call.  On a new value: tisp_bcsh_calc_para_refresh(1) (not the hue part,
 * not the tail), params_transform and the slot stores into l.  Returns 1
 * when the words were rebuilt.
 */
static inline int t33_bcsh_ev_update(u8 *st, const u8 *sec, u32 lo, u32 hi, u32 bvl, u32 bvh, u32 *l)
{
	long long n, o;
	unsigned long long d;
	u32 x;

	if (hi > 0x100 || (hi == 0x100 && lo)) {
		lo = 0;
		hi = 0x100;
	}
	if (sec[T33_BCSH_SEC_BV_MODE]) {
		lo = bvl;
		hi = bvh;
		n = (long long)(unsigned long long)lo;
		o = (long long)((unsigned long long)t33_le32(st + T33_BCSH_ST_BV_HI) << 32 | t33_le32(st + T33_BCSH_ST_BV_LO));
	} else {
		n = (long long)((unsigned long long)hi << 32 | lo);
		o = (long long)((unsigned long long)t33_le32(st + T33_BCSH_ST_EV_HI) << 32 | t33_le32(st + T33_BCSH_ST_EV_LO));
	}
	d = n < o ? (unsigned long long)o - (unsigned long long)n : (unsigned long long)n - (unsigned long long)o;
	if (sec[T33_BCSH_SEC_BV_MODE])
		x = (u32)(d >> 32) ? 0xffffffffU : (u32)d;
	else
		x = (int)(u32)(d >> 32) < 1 ? (u32)d : 0xffffffffU;
	st[T33_BCSH_ST_EV_COUNT] = st[T33_BCSH_ST_EV_COUNT] == 0xff ? 0 : st[T33_BCSH_ST_EV_COUNT] + 1;
	if (x <= t33_le32(sec + T33_BCSH_SEC_HYSTERESIS))
		return 0;
	t33_bcsh_ev(st, sec, sec[T33_BCSH_SEC_BV_MODE] ? (unsigned long long)lo : (unsigned long long)hi << 32 | lo);
	t32_bcsh_p32(st, sec[T33_BCSH_SEC_BV_MODE] ? T33_BCSH_ST_BV_LO : T33_BCSH_ST_EV_LO, lo);
	t32_bcsh_p32(st, sec[T33_BCSH_SEC_BV_MODE] ? T33_BCSH_ST_BV_HI : T33_BCSH_ST_EV_HI, hi);
	t33_bcsh_calc_bcs(st, sec);	/* mode 1 */
	t33_bcsh_store(st, sec, l);
	return 1;
}

#endif /* TX_ISP_T33_BCSH_H */
