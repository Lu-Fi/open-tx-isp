#!/bin/sh
# openimp #2746: T10/T20 capture goes on while the application keeps one buffer of three or more (beyond vendor: the
# stock order refills the bank just completed, the empty one never gets a buffer and the ring stops in front of it).
# --mutate: with the stock order the model must stop.
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/sdk/source/apical-isp/tx-isp-core.c
N=check_t20_bank_hole_2746
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "$N: FAIL (no C compiler: the check cannot run)"; exit 1; }
w=$(mktemp -d)
trap 'rm -rf "$w"' EXIT
awk '/^#define ISP_CHAN_DMA_/{print} /^static (inline )?(int|void) (isp_configure_base_addr|isp_enable_channel|isp_core_update_addr)\(|^static inline (int|void) (isp_enable_channel|isp_core_update_addr)\(/{f=1} f{print} /^}/{f=0}' "$SRC" >"$w/fn.c"
run() { $CC -O1 -w -DFN_FILE="\"$1\"" -o "$w/t" "$d/t20_bank_hole_2746_host.c" 2>"$w/cc.err" && "$w/t"; }
run "$w/fn.c" || {
	head -5 "$w/cc.err"
	echo "$N: FAIL"
	exit 1
}
if [ "$1" = "--mutate" ]; then
	sed 's/chan->last_done == current_bank + 1/0/' "$w/fn.c" >"$w/m.c"
	cmp -s "$w/fn.c" "$w/m.c" && {
		echo "$N: mutant not applied"
		exit 1
	}
	if run "$w/m.c" >"$w/m.log" 2>&1; then
		echo "$N: FAIL (the stock order passes)"
		exit 1
	fi
	grep -q 'capture stops over a held buffer' "$w/m.log" || {
		cat "$w/m.log"
		echo "$N: FAIL (the mutant died for another reason)"
		exit 1
	}
	cat "$w/m.log"
	echo "$N: 1 mutant dies"
fi
echo "$N: PASS"
