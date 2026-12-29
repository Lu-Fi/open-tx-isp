#!/bin/sh
# check_t31_intp_pairs_1911.sh [--mutate]   (openimp #1911)
# The T31 gain interpolators (sharpen, SDNS, DPC, YDNS, RDNS, MDNS: 523 values) read the same list for the same value
# as the stock tx-isp-t31.ko: tools/ko_emu/intp_pairs_t31_1911.py.  Needs T31_OEM_KO and MIPS_OBJDUMP, else SKIP.
N=check_t31_intp_pairs_1911
cd "$(dirname "$0")" || exit 2
SRC=../driver/t31/tx_isp_tuning.c; PY=../tools/ko_emu/intp_pairs_t31_1911.py
if [ ! -r "${T31_OEM_KO:-}" ] || [ ! -x "${MIPS_OBJDUMP:-}" ]; then
	echo "$N: SKIP (T31_OEM_KO / MIPS_OBJDUMP missing)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
python3 "$PY" "$T31_OEM_KO" "$MIPS_OBJDUMP" "$SRC" || { echo "$N: FAIL"; exit 1; }
[ "$1" = --mutate ] || { echo "$N: ok"; exit 0; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; n=0
for m in 's/gain_lo, sdns_h_s_7_array_now)/gain_lo, sdns_h_s_8_array_now)/' \
	's/^    sdns_h_mv_3_array_now  *= sdns_h_mv_3_array;/    sdns_h_mv_3_array_now = sdns_h_mv_4_array;/' \
	's/INTP(mdns_y_sad_ave_slope_intp, .*/INTP(mdns_y_sad_ave_slope_intp, mdns_y_sad_dtb_thres_array);/' \
	'/INTP(mdns_c_sad_wei_adj_value1_intp,/d'; do
	sed "$m" "$SRC" > "$W/m.c"
	cmp -s "$SRC" "$W/m.c" && { echo "$N: mutation did not apply: $m"; exit 1; }
	python3 "$PY" "$T31_OEM_KO" "$MIPS_OBJDUMP" "$W/m.c" > "$W/log" && { echo "$N: mutant not caught: $m"; exit 1; }
	grep -q 'intp_pairs_t31_1911: .* differ' "$W/log" || { echo "$N: mutant stopped the check: $m"; exit 1; }
	n=$((n + 1))
done
echo "$N: $n mutants caught"
