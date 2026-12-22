/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Shared helpers of the T32 tisp init blocks (S4 step 5): the write record,
 * little endian readers and the vendor's table interpolation.
 *
 * The vendor addresses the IQ bin sections as tparams + offset; with the
 * bin's section table (tx_isp_t32_iq.h) the offset of section k is 8 plus the
 * sum of the lengths of the sections before it, each rounded up to 4.  The
 * blocks here take the section by index.
 */
#ifndef TX_ISP_T32_TP_H
#define TX_ISP_T32_TP_H

#include "tx_isp_t32_front.h"

#ifndef __KERNEL__
#ifndef T32_HOST_S16
#define T32_HOST_S16
typedef int16_t s16;
#endif
#ifndef T32_HOST_S8
#define T32_HOST_S8
typedef int8_t s8;
#endif
#endif

#ifdef __KERNEL__
#include <linux/math64.h>
#define t32_tp_div64(a, b)	div64_u64((a), (b))
#else
#define t32_tp_div64(a, b)	((a) / (b))
#endif

/*
 * Division by a run-time invariant divisor (openimp #1322): n / d for every u32 n, d != 0, as one multiply-high,
 * an add and two shifts (Granlund / Montgomery, "Division by invariant integers using multiplication", fig. 4.1).
 * For the per-bin divisions by one per-tile divisor of the LCE / AWB ports: the MIPS divu costs ~35 cycles, the
 * multiply ~4.  Bit-exact for all n (tests/t32_fdiv_host.c checks it against the plain division).
 */
struct t32_fdiv {
	u32 m;
	u8 sh1, sh2;
};

static inline struct t32_fdiv t32_fdiv_init(u32 d)
{
	struct t32_fdiv f;
	u32 l = 0;

	while (l < 32 && (1ULL << l) < d)
		l++;
	f.m = (u32)t32_tp_div64((1ULL << 32) * ((1ULL << l) - d), (unsigned long long)d) + 1;
	f.sh1 = l ? 1 : 0;
	f.sh2 = l ? (u8)(l - 1) : 0;
	return f;
}

static inline u32 t32_fdiv_q(u32 n, const struct t32_fdiv *f)
{
	u32 t = (u32)(((unsigned long long)f->m * n) >> 32);

	return (t + ((n - t) >> f->sh1)) >> f->sh2;
}

#ifndef T32_FWR
#define T32_FWR(w, n, r, v) do { (w)[(n)].reg = (r); (w)[(n)].val = (v); (n)++; } while (0)
#endif

static inline u32 t32_tp_le16(const u8 *p)
{
	return p[0] | (u32)p[1] << 8;
}

static inline u32 t32_tp_le24(const u8 *p)
{
	return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16;
}

/* tisp_simple_intp_uint8: t[i] towards t[i + 1] by frac / 65536, rounded; t[10] from i >= 10 */
static inline u8 t32_tp_intp_u8(u32 i, u32 frac, const u8 *t)
{
	u32 a, b, d, v;

	if (i >= 10)
		return t[10];
	a = t[i];
	b = t[i + 1];
	if (a == b)
		return (u8)a;
	d = (a < b ? b - a : a - b) * frac;
	v = (d >> 16) + ((d >> 15) & 1);
	return (u8)(a < b ? a + v : a - v);
}

/* tisp_simple_intp_uint16: the same for 11 point tables of u16 */
static inline u16 t32_tp_intp_u16(u32 i, u32 frac, const u8 *t)
{
	u32 a, b, d, v;

	if (i >= 10)
		return (u16)t32_tp_le16(t + 20);
	a = t32_tp_le16(t + 2 * i);
	b = t32_tp_le16(t + 2 * i + 2);
	if (a == b)
		return (u16)a;
	d = (a < b ? b - a : a - b) * frac;
	v = (d >> 16) + ((d >> 15) & 1);
	return (u16)(a < b ? a + v : a - v);
}

static inline void t32_tp_put16(u8 *p, u32 v)
{
	p[0] = v & 0xff;
	p[1] = (v >> 8) & 0xff;
}

static inline void t32_tp_put32(u8 *p, u32 v)
{
	t32_tp_put16(p, v);
	t32_tp_put16(p + 2, v >> 16);
}

/*
 * Register words that are plain bit fields of an IQ section (sec) and of an interpolated value block (val) are
 * listed as tables in the vendor's write order: T32_TP_R(reg) starts a word, T32_TP_V(off, bits, shift) puts the
 * low `bits` of the little-endian value element at byte `off` to bit `shift`, T32_TP_S() the same from the
 * section, T32_TP_K(value, shift) a constant; T32_TP_END closes a run of words.  The words between two runs are
 * computed by the block's own code.
 */
struct t32_tp_field {
	u16 off;	/* byte offset, T32_TP_F_SEC set = in the section; register / 4 (T32_TP_R); value (T32_TP_K) */
	u8 bits;	/* field width; 0 = a T32_TP_R or T32_TP_END row; T32_TP_F_CONST = a constant */
	u8 shift;	/* position in the register word */
};

#define T32_TP_F_SEC	0x8000
#define T32_TP_F_CONST	0x80

#define T32_TP_R(reg)			{ (reg) >> 2, 0, 0 }
#define T32_TP_V(off, bits, shift)	{ (off), (bits), (shift) }
#define T32_TP_S(off, bits, shift)	{ T32_TP_F_SEC | (off), (bits), (shift) }
#define T32_TP_K(value, shift)		{ (value), T32_TP_F_CONST, (shift) }
#define T32_TP_END			{ 0, 0, 0 }

/* one field of a word: up to 32 bits of a little-endian element */
static inline u32 t32_tp_field_get(const struct t32_tp_field *f, const u8 *sec, const u8 *val)
{
	const u8 *p = (f->off & T32_TP_F_SEC ? sec : val) + (f->off & ~T32_TP_F_SEC);
	u32 x;

	if (f->bits & T32_TP_F_CONST)
		return (u32)f->off << f->shift;
	x = p[0];
	if (f->bits > 8)
		x += (u32)p[1] << 8;
	if (f->bits > 16)
		x += (u32)p[2] << 16;
	if (f->bits > 24)
		x += (u32)p[3] << 24;
	if (f->bits < 32)
		x &= (1U << f->bits) - 1;
	return x << f->shift;
}

/* write the words of one table run; returns the start of the next run */
static inline const struct t32_tp_field *t32_tp_put_fields(const struct t32_tp_field *f, const u8 *sec,
							   const u8 *val, struct t32_front_write *w,
							   unsigned int *np)
{
	unsigned int n = *np;

	while (f->off) {
		u32 reg = (u32)f->off << 2, word = 0;

		for (f++; f->bits; f++)
			word |= t32_tp_field_get(f, sec, val);
		T32_FWR(w, n, reg, word);
	}
	*np = n;
	return f + 1;
}

#endif /* TX_ISP_T32_TP_H */
