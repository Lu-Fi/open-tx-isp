#!/bin/sh
# t41_ev13_1432.sh [--mutate]: host guard for driver/t41/tx_isp_t41_tmo_tr.h (openimp #1432): the T41 TMO EV
# interpolation and the WDR curve adjust against frozen vendor results (t41_ev13_1432/expected.txt,
# tools/gen_t41_ev13_1432.py), plus a source guard: event 13 is not in the default suppression mask, the WDR IRQ
# queues event 13 without the old deghost-enable gate.
# --mutate: nine source mutants of the header must each fail.
set -e
H=$(cd "$(dirname "$0")" && pwd)
R=$H/../driver/t41/tx_isp_t41_recovered.c
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
grep -q '^#define T41_SAFE_TUNING_MASK_DEFAULT	(BIT(12) | BIT(15) | BIT(16) | BIT(17) | BIT(18))$' "$R" ||
	{ echo "t41_ev13_1432: default suppression mask changed"; exit 1; }
grep -q '(t41_safe_tuning_mask & BIT(event))' "$R" || { echo "t41_ev13_1432: tisp_event_set_cb ignores the mask"; exit 1; }
sed -n '/^int32_t tisp_wdr_interrupt_static(uint32_t channel)$/,/^}/p' "$R" > "$T/irq.c"
grep -q 'tisp_event_push(0, (uintptr_t)&event);' "$T/irq.c" && ! grep -q 'deghost_en\|runtime\[1031\]' "$T/irq.c" ||
	{ echo "t41_ev13_1432: tisp_wdr_interrupt_static gate"; exit 1; }
$CC -O1 -Wall -Wextra -Werror -o "$T/host" "$H/t41_ev13_1432/host.c"
"$T/host" "$H/t41_ev13_1432/expected.txt"
[ "${1:-}" = --mutate ] || exit 0
mkdir -p "$T/m/tests/x" "$T/m/driver/t41"
cp "$H/t41_ev13_1432/host.c" "$T/m/tests/x/host.c"
n=0
while IFS='|' read -r name expr; do
	[ -n "$name" ] || continue
	sed "$expr" "$H/../driver/t41/tx_isp_t41_tmo_tr.h" > "$T/m/driver/t41/tx_isp_t41_tmo_tr.h"
	if cmp -s "$T/m/driver/t41/tx_isp_t41_tmo_tr.h" "$H/../driver/t41/tx_isp_t41_tmo_tr.h"; then
		echo "t41_ev13_1432: mutant $name did not apply"; exit 1
	fi
	$CC -O1 -w -o "$T/mut" "$T/m/tests/x/host.c"
	if "$T/mut" "$H/t41_ev13_1432/expected.txt" > /dev/null; then
		echo "t41_ev13_1432: mutant $name survived"; exit 1
	fi
	n=$((n + 1))
done <<'M'
curve_order|s/{ 4950, 5416, 1416, 1818/{ 5416, 4950, 1416, 1818/
seg_lower|s/ev >= k0 \&\& ev < k1/ev > k0 \&\& ev < k1/
det_round|s/t\[i\] \* (int)w + 128) \/ 256);/t[i] * (int)w + 127) \/ 256);/
mode1_y9|s/v = wt\[9\];/v = wt[8];/
tr_gain|s/g = 2500;/g = 2400;/
tr_sra|s/((int)(ratio \* 140) >> 8) + 2000/((ratio * 140) >> 8) + 2001/
tr_sat|s/out\[t\] = 0x1fff;/out[t] = 0x1ffe;/
tr_ramp|s/k = n < 6 ? 1 : 10;/k = n < 6 ? 1 : 9;/
tr_flag|s/\*(u8 \*)\&timeratio_curve_adjust_flag = 1;/;/
M
echo "t41_ev13_1432: $n mutants killed"
