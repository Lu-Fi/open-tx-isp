#!/bin/sh
# check_t31_wdr_params_2004.sh [--mutate] [driver/t31]   (Lu-Fi/openimp#2004)
# The WDR parameter list (driver/t31/tx_isp_t31_wdr_params.inc, bank offsets) must equal the 51 copies of the stock
# tiziano_wdr_params_refresh (tests/t31_wdr_params_vendor.txt: dst symbol, tparams offset, size; bank = tparams +
# 0x111c0).  Was: param_wdr_tool_control_array at 0x034f0 instead of 0x134f0.  With T31_OEM_KO set the pinned list
# is first compared with the ko itself (t31_ko_memcpy_list.py).
# --mutate: changed offsets / swapped rows must fail.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t31}
here=$(cd "$(dirname "$0")" && pwd)
n=check_t31_wdr_params_2004
f=$d/tx_isp_t31_wdr_params.inc; v=$here/t31_wdr_params_vendor.txt
[ -f "$f" ] && [ -f "$v" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
if [ $mut = 1 ]; then
	k=0
	for m in 's/param_wdr_tool_control_array, 0x134f0/param_wdr_tool_control_array, 0x034f0/' \
		's/param_wdr_priv_array, 0x134b0/param_wdr_priv_array, 0x134b4/' \
		's/param_wdr_para_array, 0x12904/param_wdr_para_array, 0x12900/' \
		's/wdr_ev_list, 0x13348/wdr_ev_list, 0x1336c/;s/wdr_weight_b_in_list, 0x1336c/wdr_weight_b_in_list, 0x13348/' \
		'/param_wdr_dbg_out_array/d'; do
		w=$(mktemp -d)
		sed "$m" "$f" > "$w/tx_isp_t31_wdr_params.inc"
		cmp -s "$f" "$w/tx_isp_t31_wdr_params.inc" && { echo "$n: mutation did not apply: $m"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "$n: mutant not caught: $m"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done
	echo "$n: $k mutants caught"; exit 0
fi
w=$(mktemp -d) || exit 2
trap 'rm -rf "$w"' EXIT
ko=
grep -v '^#' "$v" > "$w/v"
if [ -n "$T31_OEM_KO" ] && [ -s "$T31_OEM_KO" ]; then
	python3 "$here/t31_ko_memcpy_list.py" "$T31_OEM_KO" tiziano_wdr_params_refresh | cmp -s - "$w/v" ||
		{ echo "$n: tests/t31_wdr_params_vendor.txt differs from $T31_OEM_KO"; exit 1; }
	ko=" (pinned list equals the ko)"
fi
# ours: "name bankoff size" in list order (id 0x3ff + row); stock: sorted by bank offset (= tparams offset - 0x111c0)
sed -n 's/^[[:space:]]*WDR_PARAM(\([A-Za-z0-9_]*\), 0x\([0-9a-f]*\)), \/\* 0x[0-9a-f]*, \([0-9]*\) bytes \*\/$/\1 \2 \3/p' "$f" |
	while read -r a b c; do printf '%s %05x %s\n' "$a" $((0x$b)) "$c"; done > "$w/o"
while read -r a b c; do printf '%s %05x %s\n' "$a" $((0x$b - 0x111c0)) "$c"; done < "$w/v" | sort -k2,2 > "$w/s"
fail=0
[ "$(grep -c 'WDR_PARAM(' "$f")" = "$(wc -l < "$w/o")" ] || { echo "$n: a WDR_PARAM row has no '/* id, N bytes */' comment"; fail=1; }
awk -v n="$n" 'NR==FNR { vn[FNR] = $1; vo[FNR] = $2; vs[FNR] = $3; rows = FNR; next }
	{ if ($2 != vo[FNR] || $3 != vs[FNR] || (vn[FNR] != "-" && vn[FNR] != $1)) {
		printf "%s: row %d: ours %s 0x%s %s, stock %s 0x%s %s\n", n, FNR, $1, $2, $3, vn[FNR], vo[FNR], vs[FNR]; bad = 1 } }
	END { if (FNR != rows) { printf "%s: %d rows, stock %d\n", n, FNR, rows; bad = 1 } exit bad }' "$w/s" "$w/o" || fail=1
[ $fail -eq 0 ] && echo "$n: OK$ko"
exit $fail
