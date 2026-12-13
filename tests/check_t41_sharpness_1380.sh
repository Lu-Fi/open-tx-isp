#!/bin/sh
# check_t41_sharpness_1380.sh [--mutate] [driver/t41]   (Lu-Fi/openimp#1380)
# T41 IMP_ISP_Tuning_SetSharpness like the vendor (tx-isp-t41.ko 0x6c568): tisp_set_sharpness stores the attribute
# byte and calls tisp_ysp_sharpness_set (0x5c088: YSP strength bytes scaled from the saved calibration, 128 = as
# calibrated, then tisp_ysp_all_reg_refresh); the lift drove the DMSC detail curves.  Source check + mutations;
# binary oracles of both functions against the vendor module when T41_OEM_KO and the built object are given.
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
body() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	b=$(body "$1" "int32_t tisp_set_sharpness(uint32_t channel, uint32_t value)")
	[ -n "$b" ] || { echo "check_t41_sharpness_1380: function not found"; return 1; }
	echo "$b" | grep -q 'tisp_dmsc_sharpness_set' && { echo "check_t41_sharpness_1380: sharpness drives DMSC again"; return 1; }
	echo "$b" | grep -q '        attrs\[channel + 6U\] = value;' &&
		echo "$b" | grep -q '    ret = tisp_ysp_sharpness_set(channel, value);' &&
		echo "$b" | grep -q '    mutex_lock(&t41_tmo_map_lock);' ||
		{ echo "check_t41_sharpness_1380: SetSharpness path not vendor-equal"; return 1; }
	y=$(body "$1" "int32_t tisp_ysp_sharpness_set(uint32_t chn, uint32_t strength)")
	echo "$y" | grep -q 't41_ysp_strength((uint8_t \*)(uintptr_t)ysp_paramsP,' &&
		echo "$y" | grep -q 'return t41_ysp_refresh_checked(chn,' ||
		{ echo "check_t41_sharpness_1380: tisp_ysp_sharpness_set no longer scales from the calibration"; return 1; }
	return 0
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d) || exit 2
	for m in 's/    ret = tisp_ysp_sharpness_set(channel, value);/    ret = tisp_dmsc_sharpness_set(channel, value);/' \
		's/^    mutex_lock(&t41_tmo_map_lock);\n    ret = tisp_ysp/X/;s/^    mutex_lock(&t41_tmo_map_lock);$/    \/\/ no lock/' \
		's/        attrs\[channel + 6U\] = value;/        attrs[channel + 5U] = value;/' \
		's/    if (t41_ysp_strength((uint8_t \*)(uintptr_t)ysp_paramsP,/    if (t41_ysp_strength((uint8_t *)(uintptr_t)info[0],/'; do
		sed "$m" "$f" > "$tmp/tx_isp_t41_recovered.c"
		cmp -s "$f" "$tmp/tx_isp_t41_recovered.c" && { echo "check_t41_sharpness_1380: mutation did not apply: $m"; rm -rf "$tmp"; exit 1; }
		if check "$tmp/tx_isp_t41_recovered.c" >/dev/null; then echo "check_t41_sharpness_1380: mutation not detected: $m"; rm -rf "$tmp"; exit 1; fi
	done
	rm -rf "$tmp"
fi
o=${T41_RECOVERED_O:-$d/tx_isp_t41_recovered.o}
if [ -n "$T41_OEM_KO" ] && [ -f "$T41_OEM_KO" ] && [ -f "$o" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	for sp in tisp_set_sharpness tisp_ysp_sharpness_set; do
		python3 "$(dirname "$0")/../tools/ko_emu/t33_binoracle.py" "$T41_OEM_KO" "$o" "$(dirname "$0")/t41/oracle_specs_1380/$sp.spec" --n 1000 | tail -1 | grep -q ', 0 mismatches' || { echo "check_t41_sharpness_1380: oracle mismatch $sp"; exit 1; }
	done
	echo "check_t41_sharpness_1380: ok (source + mutations + oracles)"
else
	echo "check_t41_sharpness_1380: ok (source; oracle SKIP: set T41_OEM_KO and build driver/t41)"
fi
