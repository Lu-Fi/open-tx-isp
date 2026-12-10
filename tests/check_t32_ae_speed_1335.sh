#!/bin/sh
# check_t32_ae_speed_1335.sh [driver/t32] [--mutate]   (Lu-Fi/openimp#1335)
# oimp_ae_plus ae_speed on T32 / T33: the word offsets of tx_isp_t32_aespeed.h are the ones t32_ae_tune / t33_ae_tune
# read, the hook runs before both tune calls, both AE units include it, and the default is 0 (vendor).
d=${1:-$(dirname "$0")/../driver/t32}
if [ "$2" = --mutate ] || [ "$1" = --mutate ]; then
	[ "$1" = --mutate ] && d=$(dirname "$0")/../driver/t32
	self=$0; n=0; bad=0; export T33C=$d/../t33/tx_isp_t33_aec.c
	for m in 's/T + 2852, T + 2860/T + 2854, T + 2860/' 's/T + 1644, T + 1648/T + 1648, T + 1644/' 's/static int t32_ae_speed_mode T32AES;/static int t32_ae_speed_mode T32AES = 1;/' 's/T\[1736\]/T[1738]/'; do
		t=$(mktemp -d); cp -r "$d"/. "$t"/ 2>/dev/null; sed -i "$m" "$t/tx_isp_t32_aespeed.h"
		n=$((n + 1)); sh "$self" "$t" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation $n not caught"; bad=1; }; rm -rf "$t"
	done
	t=$(mktemp -d); cp -r "$d"/. "$t"/; sed -i '/T32_AE_SPEED_UPDATE(ch, a->b.T);/d' "$t/tx_isp_t33_aealg.h"
	sh "$self" "$t" >/dev/null 2>&1; [ $? -eq 1 ] || { echo "mutation hook-t33 not caught"; bad=1; }; rm -rf "$t"
	[ $bad -eq 0 ] && echo "check_t32_ae_speed_1335: mutations caught"
	exit $bad
fi
t33c=${T33C:-$d/../t33/tx_isp_t33_aec.c}
h=$d/tx_isp_t32_aespeed.h; fu=$d/tx_isp_t32_aefu.h; ch=$d/tx_isp_t32_aechain.h; a3=$d/tx_isp_t33_aealg.h
fail=0
no() { echo "check_t32_ae_speed_1335: $1"; fail=1; }
for f in "$h" "$fu" "$ch" "$a3" "$d/tx_isp_t32_ae.c" "$t33c"; do [ -f "$f" ] || { echo "missing $f" >&2; exit 2; }; done
grep -q 'static int t32_ae_speed_mode T32AES;' "$h" || no "default is not 0 (vendor)"
grep -q 'T + 2852, T + 2860, T + 2856, T + 1644, T + 1648, NULL' "$h" || no "word table"
grep -q 'T\[1736\] | (T\[1737\] << 8)' "$h" || no "Q word"
# the offsets must be the ones the ported tune reads
for o in 2852 2854 2856 2858 2860; do grep -q "st16(T, $o)" "$fu" || no "t32_ae_tune does not read T+$o"; grep -q "st16(T, $o)" "$a3" || no "t33_ae_tune does not read T+$o"; done
for f in "$fu" "$a3"; do grep -q 'k256 == 1 ? 1644 : 1648' "$f" || no "boost words 1644/1648 not read in $f"; grep -q 'st16(T, 1736)' "$f" || no "Q word 1736 not read in $f"; done
grep -q 'T32_AE_SPEED_UPDATE(ch, a->b.T);' "$ch" || no "T32 hook missing"
grep -q 'T32_AE_SPEED_UPDATE(ch, a->b.T);' "$a3" || no "T33 hook missing"
grep -q 'tx_isp_t32_aespeed.h' "$d/tx_isp_t32_ae.c" || no "T32 unit does not include the plumbing"
grep -q 'tx_isp_t32_aespeed.h' "$t33c" || no "T33 unit does not include the plumbing"
[ $fail -eq 0 ] && echo "check_t32_ae_speed_1335: ok"
exit $fail
