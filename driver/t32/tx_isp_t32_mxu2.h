/* SPDX-License-Identifier: GPL-2.0 */
/*
 * MXU2 (XBurst 128-bit SIMD) op layer of the T32 driver (openimp #1322).
 *
 * The vendor tx-isp-t32.ko runs its per-frame LCE work with MXU2 code between kernel_mxu_begin_partial(0) and
 * kernel_mxu_end() (tisp_lce_par, tisp_awb_long_alogrithm); the T32 3.10 kernel exports both
 * (arch/mips/xburst/common/mxu.c: preemption off, CU2 on, the current task's MXU2 registers saved / restored).
 * Our kernels use the vector registers only inside such a bracket (t32_mx_begin / t32_mx_end).
 *
 * The ops are inline asm on a MIPS kernel build (binutils >= 2.45 has the mnemonics, ".set mxu2"; T32_MX_USER_ASM
 * for a userspace bench on the device) and a lane model of the same instruction elsewhere, so the host tests run
 * the very same kernel code; the encodings are checked on the device by the per-stream selftest (vector kernel against
 * its scalar reference, scalar on mismatch).
 * Semantics as the XBurst MXU2 programming manual (section 3) and tests/t32_oracle/mxu2/t32_mxu2.h:
 *  ADDUU / SUBUU = unsigned saturating, CLTU / CEQ = all ones where true, BSELV d = r ? t : s (bitwise),
 *  SRLR(I) = logical right shift rounded by the last bit shifted out, SRAW / SRLW / SLLW = shifts by the element of t (count & 31),
 *  SUBUA = unsigned |s - t|, CLEU = all ones where s <= t (unsigned), MADD d = d + s * t (low 32 bits), SHUFV d[k] = sel bit 7 ? 0 :
 *  {t[0], s[0], t[1], s[1], ...}[sel & 31], MFCPU = the GPR in every element, REPI = element imm in every element.
 * Register numbers are compile-time constants (0..31); the compiler never uses the vector registers.
 */
#ifndef TX_ISP_T32_MXU2_H
#define TX_ISP_T32_MXU2_H

#if ((defined(__KERNEL__) && defined(CONFIG_MIPS)) || defined(T32_MX_USER_ASM)) && !defined(T32_MX_MODEL)

#define T32_MX_ASM 1
#define T32_MX_P ".set push\n\t.set mxu2\n\t"
#define T32_MX_Q "\n\t.set pop"
#define T32_MX3(op, d, s, t) __asm__ volatile(T32_MX_P op " $vr%0, $vr%1, $vr%2" T32_MX_Q :: "i"(d), "i"(s), "i"(t))
#define T32_MXI(op, d, s, i) __asm__ volatile(T32_MX_P op " $vr%0, $vr%1, %2" T32_MX_Q :: "i"(d), "i"(s), "i"(i))

#define VLD(d, p)	__asm__ volatile(T32_MX_P "lu1q $vr%0, 0(%1)" T32_MX_Q :: "i"(d), "r"(p) : "memory")
#define VST(s, p)	__asm__ volatile(T32_MX_P "su1q $vr%0, 0(%1)" T32_MX_Q :: "i"(s), "r"(p) : "memory")
#define VADDH(d, s, t)	T32_MX3("addh", d, s, t)
#define VADDW(d, s, t)	T32_MX3("addw", d, s, t)
#define VSUBH(d, s, t)	T32_MX3("subh", d, s, t)
#define VSUBW(d, s, t)	T32_MX3("subw", d, s, t)
#define VADDUUH(d, s, t) T32_MX3("adduuh", d, s, t)
#define VSUBUUH(d, s, t) T32_MX3("subuuh", d, s, t)
#define VMINUH(d, s, t)	T32_MX3("minuh", d, s, t)
#define VCLTUH(d, s, t)	T32_MX3("cltuh", d, s, t)
#define VCLTUW(d, s, t)	T32_MX3("cltuw", d, s, t)
#define VCLTSW(d, s, t)	T32_MX3("cltsw", d, s, t)
#define VCEQH(d, s, t)	T32_MX3("ceqh", d, s, t)
#define VMULW(d, s, t)	T32_MX3("mulw", d, s, t)
#define VSRLRW(d, s, t)	T32_MX3("srlrw", d, s, t)
#define VSRLW(d, s, t)	T32_MX3("srlw", d, s, t)
#define VSLLW(d, s, t)	T32_MX3("sllw", d, s, t)
#define VSRAW(d, s, t)	T32_MX3("sraw", d, s, t)
#define VSUBUAW(d, s, t) T32_MX3("subuaw", d, s, t)
#define VCLEUW(d, s, t)	T32_MX3("cleuw", d, s, t)
#define VMADDW(d, s, t)	T32_MX3("maddw", d, s, t)
#define VSRLIW(d, s, i)	T32_MXI("srliw", d, s, i)
#define VSRLRIW(d, s, i) T32_MXI("srlriw", d, s, i)
#define VSLLIW(d, s, i)	T32_MXI("slliw", d, s, i)
#define VANDV(d, s, t)	T32_MX3("andv", d, s, t)
#define VORV(d, s, t)	T32_MX3("orv", d, s, t)
#define VBSELV(d, s, t, r) __asm__ volatile(T32_MX_P "bselv $vr%0, $vr%1, $vr%2, $vr%3" T32_MX_Q \
						:: "i"(d), "i"(s), "i"(t), "i"(r))
#define VSHUFV(d, s, t, r) __asm__ volatile(T32_MX_P "shufv $vr%0, $vr%1, $vr%2, $vr%3" T32_MX_Q \
						:: "i"(d), "i"(s), "i"(t), "i"(r))
#define VREPIH(d, s, i)	__asm__ volatile(T32_MX_P "repih $vr%0, $vr%1[%2]" T32_MX_Q :: "i"(d), "i"(s), "i"(i))
#define VMFH(d, g)	__asm__ volatile(T32_MX_P "mfcpuh $vr%0, %1" T32_MX_Q :: "i"(d), "r"(g))
#define VMFW(d, g)	__asm__ volatile(T32_MX_P "mfcpuw $vr%0, %1" T32_MX_Q :: "i"(d), "r"(g))
#define VMTUH(s, i) ({ u32 r_; __asm__ volatile(T32_MX_P "mtcpuuh %0, $vr%1[%2]" T32_MX_Q : "=r"(r_) : "i"(s), "i"(i)); r_; })
#define VMTUW(s, i) ({ u32 r_; __asm__ volatile(T32_MX_P "mtcpuuw %0, $vr%1[%2]" T32_MX_Q : "=r"(r_) : "i"(s), "i"(i)); r_; })

#else	/* lane model (host tests; T32_MX_MODEL forces it) */

#define T32_MX_ASM 0
union t32_mxv { u8 b[16]; u16 h[8]; u32 w[4]; };
static union t32_mxv t32_mxr[32];

static inline void t32_mx_h(int op, int d, int s, int t)
{
	union t32_mxv o, a = t32_mxr[s], b = t32_mxr[t];
	int i;

	for (i = 0; i < 8; i++) {
		u32 x = a.h[i], y = b.h[i], r = 0;

		switch (op) {
		case 0: r = x + y; break;
		case 1: r = x - y; break;
		case 2: r = x + y > 0xffff ? 0xffff : x + y; break;
		case 3: r = x > y ? x - y : 0; break;
		case 4: r = x < y ? x : y; break;
		case 5: r = x < y ? 0xffff : 0; break;
		case 6: r = x == y ? 0xffff : 0; break;
		}
		o.h[i] = (u16)r;
	}
	t32_mxr[d] = o;
}

static inline void t32_mx_w(int op, int d, int s, int t)
{
	union t32_mxv o, a = t32_mxr[s], b = t32_mxr[t];
	int i;

	for (i = 0; i < 4; i++) {
		u32 x = a.w[i], y = b.w[i], r = 0, sh = y & 31, o0 = t32_mxr[d].w[i];

		switch (op) {
		case 0: r = x + y; break;
		case 1: r = x - y; break;
		case 2: r = x < y ? ~0U : 0; break;
		case 3: r = (int)x < (int)y ? ~0U : 0; break;
		case 4: r = x * y; break;
		case 5: r = (x >> sh) + (sh ? (x >> (sh - 1)) & 1 : 0); break;
		case 6: r = x & y; break;
		case 7: r = x | y; break;
		case 8: r = (u32)((int)x >> sh); break;
		case 9: r = x > y ? x - y : y - x; break;
		case 10: r = x <= y ? ~0U : 0; break;
		case 11: r = o0 + x * y; break;
		case 12: r = x >> sh; break;
		case 13: r = x << sh; break;
		}
		o.w[i] = r;
	}
	t32_mxr[d] = o;
}

static inline void t32_mx_wi(int op, int d, int s, int imm)
{
	union t32_mxv o, a = t32_mxr[s];
	int i;
	u32 sh = (u32)imm & 31;

	for (i = 0; i < 4; i++) {
		u32 x = a.w[i];

		o.w[i] = op == 0 ? x >> sh : op == 1 ? (x >> sh) + (sh ? (x >> (sh - 1)) & 1 : 0) : x << sh;
	}
	t32_mxr[d] = o;
}

static inline void t32_mx_shuf(int d, int s, int t, int r)
{
	union t32_mxv o, sel = t32_mxr[r];
	u8 op[32];
	int i;

	for (i = 0; i < 16; i++) {
		op[2 * i] = t32_mxr[t].b[i];
		op[2 * i + 1] = t32_mxr[s].b[i];
	}
	for (i = 0; i < 16; i++)
		o.b[i] = (sel.b[i] & 0x80) ? 0 : op[sel.b[i] & 31];
	t32_mxr[d] = o;
}

static inline void t32_mx_bsel(int d, int s, int t, int r)
{
	union t32_mxv o;
	int i;

	for (i = 0; i < 4; i++)
		o.w[i] = (t32_mxr[r].w[i] & t32_mxr[t].w[i]) | (~t32_mxr[r].w[i] & t32_mxr[s].w[i]);
	t32_mxr[d] = o;
}

#define VLD(d, p)	memcpy(t32_mxr[d].b, (p), 16)
#define VST(s, p)	memcpy((p), t32_mxr[s].b, 16)
#define VADDH(d, s, t)	t32_mx_h(0, d, s, t)
#define VSUBH(d, s, t)	t32_mx_h(1, d, s, t)
#define VADDUUH(d, s, t) t32_mx_h(2, d, s, t)
#define VSUBUUH(d, s, t) t32_mx_h(3, d, s, t)
#define VMINUH(d, s, t)	t32_mx_h(4, d, s, t)
#define VCLTUH(d, s, t)	t32_mx_h(5, d, s, t)
#define VCEQH(d, s, t)	t32_mx_h(6, d, s, t)
#define VADDW(d, s, t)	t32_mx_w(0, d, s, t)
#define VSUBW(d, s, t)	t32_mx_w(1, d, s, t)
#define VCLTUW(d, s, t)	t32_mx_w(2, d, s, t)
#define VCLTSW(d, s, t)	t32_mx_w(3, d, s, t)
#define VMULW(d, s, t)	t32_mx_w(4, d, s, t)
#define VSRLRW(d, s, t)	t32_mx_w(5, d, s, t)
#define VANDV(d, s, t)	t32_mx_w(6, d, s, t)
#define VORV(d, s, t)	t32_mx_w(7, d, s, t)
#define VSRAW(d, s, t)	t32_mx_w(8, d, s, t)
#define VSUBUAW(d, s, t) t32_mx_w(9, d, s, t)
#define VCLEUW(d, s, t)	t32_mx_w(10, d, s, t)
#define VMADDW(d, s, t)	t32_mx_w(11, d, s, t)
#define VSRLW(d, s, t)	t32_mx_w(12, d, s, t)
#define VSLLW(d, s, t)	t32_mx_w(13, d, s, t)
#define VSRLIW(d, s, i)	t32_mx_wi(0, d, s, i)
#define VSRLRIW(d, s, i) t32_mx_wi(1, d, s, i)
#define VSLLIW(d, s, i)	t32_mx_wi(2, d, s, i)
#define VBSELV(d, s, t, r) t32_mx_bsel(d, s, t, r)
#define VSHUFV(d, s, t, r) t32_mx_shuf(d, s, t, r)
#define VREPIH(d, s, i)	do { union t32_mxv o_; int k_; for (k_ = 0; k_ < 8; k_++) o_.h[k_] = t32_mxr[s].h[(i) & 7]; \
				     t32_mxr[d] = o_; } while (0)
#define VMFH(d, g)	do { int k_; u32 g_ = (g); for (k_ = 0; k_ < 8; k_++) t32_mxr[d].h[k_] = (u16)g_; } while (0)
#define VMFW(d, g)	do { int k_; u32 g_ = (g); for (k_ = 0; k_ < 4; k_++) t32_mxr[d].w[k_] = g_; } while (0)
#define VMTUH(s, i)	((u32)t32_mxr[s].h[(i) & 7])
#define VMTUW(s, i)	(t32_mxr[s].w[(i) & 3])

#endif

#endif /* TX_ISP_T32_MXU2_H */
