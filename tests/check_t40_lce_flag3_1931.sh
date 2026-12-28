#!/bin/sh
# check_t40_lce_flag3_1931.sh [--mutate] [driver/t40]   (openimp #1931)
# T40 LCE: the frame after a day/night switch (refresh flag 3) runs on EMPTY statistics like stock (its statistics RAMs were
# just cleared), so the first centre jump lands on 15 (global and all 32 local). Host run of tx_isp_t40_lce.h in
# tests/t40/c_chains_host/lce.c against the literal OEM chain (the literal side gets zero statistics for that event):
# state, LUT and every register write equal, the work copy of the flag-3 frame is zero, centres 15 / 15 on a plain bank.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=$(cd "${1:-$H/../driver/t40}" && pwd); f=$d/tx_isp_t40_lce.h; n=check_t40_lce_flag3_1931
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
check() { XCFLAGS="-DLCE_H=\"$1\" -I$d" timeout 120 "$H/t40/c_chains_host/run.sh" lce fuzz:1 fuzz:2 > "$W/out" 2>&1; r=$?
	[ $r = 0 ] && grep -q " 0 differences" "$W/out" && grep -q "flag-3 frames: [1-9]" "$W/out" || { tail -4 "$W/out"; return 1; }; }
check "$f" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		sed "$m" "$f" > "$W/m.h"; cmp -s "$f" "$W/m.h" && { echo "$n: mutation did not apply: $m"; exit 1; }
		check "$W/m.h" > "$W/mo" 2>&1 && { echo "$n: mutant not caught: $m"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/if ((t40_lce_refresh & 0xff) == 3) {/if (0) {/
s/if ((t40_lce_refresh & 0xff) == 3) {/if ((t40_lce_refresh \& 0xff) == 4) {/
s/memset(c->work.sumy, 0, sizeof(c->work.sumy));/;/
s/memset(c->work.hist, 0, sizeof(c->work.hist));/memset(c->work.hist, 0, 8);/
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
