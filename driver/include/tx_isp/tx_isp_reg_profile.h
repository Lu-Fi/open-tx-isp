#ifndef TX_ISP_REG_PROFILE_H
#define TX_ISP_REG_PROFILE_H

#ifdef __KERNEL__
#include <linux/types.h>
#else
#include <stdint.h>
typedef uint32_t u32;
#endif

/*
 * Replace the low 32 register-mask bits with their corresponding parameter
 * flags.  Values are deliberately not coerced to boolean: recovered tuning
 * banks occasionally rely on the original shift-and-merge semantics.
 */
u32 tx_isp_reg_flags_merge(u32 value, const u32 *flags,
			   unsigned int count);

#endif /* TX_ISP_REG_PROFILE_H */
