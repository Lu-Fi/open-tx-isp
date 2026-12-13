/* SPDX-License-Identifier: GPL-2.0 */
#ifndef TX_ISP_LIFT_DIV_H
#define TX_ISP_LIFT_DIV_H

/*
 * MIPS HI/LO results for machine-lifted code (openimp #1407).  The lift left
 * div/divu + mflo/mfhi, madd, seh/seb, negu, lwl/lwr as asm comments; these macros give the
 * value the vendor instruction sequence leaves in the destination register:
 *   LIFT_DIV_LO/HI(a, b)   div  a,b: LO = (s32)a / (s32)b, HI = (s32)a % (s32)b
 *   LIFT_DIVU_LO/HI(a, b)  divu a,b: unsigned quotient / remainder
 *   LIFT_MADD_LO(lo, a, b) madd a,b; mflo: low word of HI:LO + (s32)a * (s32)b
 *   LIFT_SEH/SEB(a)        sign-extended halfword / byte
 *   LIFT_ULW(p)            lwl 3(p) + lwr 0(p): unaligned 32-bit load
 *   LIFT_SET(r, v)         r = v in the register variable's own type
 * The kernel and the vendor ko are built with -mno-check-zero-division (no teq
 * trap in the vendor ko), so a zero divisor gives the same undefined result
 * without a trap on both sides.
 */
#define LIFT_DIV_LO(a, b)  ((uint32_t)((int32_t)(uintptr_t)(a) / (int32_t)(uintptr_t)(b)))
#define LIFT_DIV_HI(a, b)  ((uint32_t)((int32_t)(uintptr_t)(a) % (int32_t)(uintptr_t)(b)))
#define LIFT_DIVU_LO(a, b) ((uint32_t)(uintptr_t)(a) / (uint32_t)(uintptr_t)(b))
#define LIFT_DIVU_HI(a, b) ((uint32_t)(uintptr_t)(a) % (uint32_t)(uintptr_t)(b))
#define LIFT_MADD_LO(lo, a, b) ((uint32_t)(lo) + (uint32_t)(uintptr_t)(a) * (uint32_t)(uintptr_t)(b))
#define LIFT_SEH(a) ((uint32_t)(int32_t)(int16_t)(uintptr_t)(a))
#define LIFT_SEB(a) ((uint32_t)(int32_t)(int8_t)(uintptr_t)(a))
#define LIFT_ULW(p) __extension__ ({ uint32_t lift_u_; __builtin_memcpy(&lift_u_, (const void *)(uintptr_t)(p), 4); lift_u_; })
#define LIFT_SET(r, v) ((r) = (__typeof__(r))(uintptr_t)(v))

#endif /* TX_ISP_LIFT_DIV_H */
