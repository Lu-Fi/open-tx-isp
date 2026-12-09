/* SPDX-License-Identifier: GPL-2.0 */
#ifndef TX_ISP_LIFT_HINT_H
#define TX_ISP_LIFT_HINT_H

/*
 * Branch-weight hints for de-lifted code (no runtime effect).
 * GCC predicts every C `goto` as not taken (predict.def PRED_GOTO, 66 %).  The
 * machine-lifted bodies were goto chains, so their objects carry that weight on
 * every former goto edge; a plain structured rewrite moves blocks (other layout,
 * other registers).  The rewrite keeps the weight where the goto stood:
 *   LIFT_LIKELY(c)   - value of c; the false edge is the former goto (not taken)
 *   LIFT_UNLIKELY(c) - value of c; the true edge is the former goto (not taken)
 *   LIFT_HINT()      - the path reaching this point is the former goto
 * Source block order still matters (equal weights are laid out in source order),
 * so only forward skips are rewritten; out-of-line OEM blocks stay where they are.
 */
#define LIFT_HINT() do { __label__ lift_hint_; goto lift_hint_; lift_hint_:; } while (0)
#define LIFT_LIKELY(c) __extension__ ({ int lift_c_ = !!(c); if (!lift_c_) LIFT_HINT(); lift_c_; })
#define LIFT_UNLIKELY(c) __extension__ ({ int lift_c_ = !!(c); if (lift_c_) LIFT_HINT(); lift_c_; })

#endif /* TX_ISP_LIFT_HINT_H */
