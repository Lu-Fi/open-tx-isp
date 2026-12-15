/* SPDX-License-Identifier: GPL-2.0 */
#ifndef TX_ISP_LIFT_XLATE_H
#define TX_ISP_LIFT_XLATE_H

/*
 * Compile-time stock-address translation for machine-lifted code
 * (openimp #1481 T23 AE, #1482 T21 ADR).
 *
 * The lifted functions name every vendor global by its stock address and
 * resolve it through lift_xlate() (binary search over lift_vamap[]) on every
 * access.  Almost all of these addresses are constants after GCC's constant
 * propagation (lui + addiu in the vendor code), so LIFT_XLATE() resolves them
 * at compile time: the unrolled scan over the static const table folds to
 * "our object + offset", exactly the result lift_xlate() returns.  Unmapped
 * constants and non-constant addresses still call lift_xlate() (same WARN /
 * fallback as before).
 *
 * Include after lift_vamap[] (ascending va) and lift_xlate().
 */
#define LIFT_VAMAP_N ((int)(sizeof(lift_vamap) / sizeof(lift_vamap[0])))

static __always_inline uint32_t lift_xlate_const(uint32_t va)
{
	int i;

#pragma GCC unroll 1024
	for (i = LIFT_VAMAP_N - 1; i >= 0; i--) {
		if (lift_vamap[i].va <= va) {
			if (va - lift_vamap[i].va <= lift_vamap[i].size)
				return (uint32_t)(lift_vamap[i].ours + (va - lift_vamap[i].va));
			if (i + 1 < LIFT_VAMAP_N && lift_vamap[i + 1].va - va <= 64)
				return (uint32_t)(lift_vamap[i + 1].ours -
						  (lift_vamap[i + 1].va - va));
			return lift_xlate(va);
		}
	}
	if (lift_vamap[0].va - va <= 64)
		return (uint32_t)(lift_vamap[0].ours - (lift_vamap[0].va - va));
	return lift_xlate(va);
}

#undef LIFT_XLATE
#define LIFT_XLATE(va) __extension__ ({					\
	uint32_t lift_xv_ = (uint32_t)(va);				\
	__builtin_constant_p(lift_xv_) ? lift_xlate_const(lift_xv_) :	\
					 lift_xlate(lift_xv_);		\
})

#endif /* TX_ISP_LIFT_XLATE_H */
