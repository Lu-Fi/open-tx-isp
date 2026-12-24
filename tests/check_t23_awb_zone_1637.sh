#!/bin/sh
# check_t23_awb_zone_1637.sh [--mutate]   (openimp #1637, #1911)
# T23 isp_tlib_api_s_awb_zone_weight: no table -1; else the 225 words go to the active bank (tparams + 0x14a34), to
# the day and night banks and through the AWB setter, result 0 - like stock tx-isp-t23.ko 0x66e54, except that a
# bank pointer that is still NULL is skipped (stock writes through it; docs/BEYOND_VENDOR.md).  That guard is why
# the automatic oracle reports a DEVIATION (stock faults, ours returns): tests/hand_oracle_allow.tsv names this guard.
# Source guard on driver/t23/tx_isp_t23_core.c, --mutate: every source mutant must fail.  Behaviour proof with valid
# banks: the two zb1637 specs of tests/t23_vfp_oracle (tools/ko_emu/t33_binoracle.py) when T23_VFP_KO and T23_VFP_OBJ
# (or the unit object T23_CORE_O) are set, else only the source guard (a SKIP is an error with T40_ORACLE_STRICT=1).  No temporary files.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T23_DIR:-$H/../driver/t23}/tx_isp_t23_core.c
n=check_t23_awb_zone_1637
[ -r "$f" ] || { echo "$n: $f not readable"; exit 1; }
src() {
	body=$(awk '/^static __attribute__\(\(noipa\)\) int32_t isp_tlib_api_s_awb_zone_weight\(uint32_t channel,$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "$n: function not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "$n: $what"; r=1; }
	done <<'LIST'
1@bank offset changed@    const uintptr_t bank_off = T23X_TP_AWB_ZONE_WEIGHT - T23X_TP_BANK_BASE;
1@no table must return -1@        return -1;
1@active bank copy changed@    memcpy(tparams + T23X_TP_AWB_ZONE_WEIGHT, src, sizeof(_awb_wght));
1@day bank guard is gone@    if (tparams_day)
1@day bank copy changed@        memcpy((void *)(tparams_day + bank_off), src, sizeof(_awb_wght));
1@night bank guard is gone@    if (tparams_night)
1@night bank copy changed@        memcpy((void *)(tparams_night + bank_off), src, sizeof(_awb_wght));
1@setter call changed@    tisp_api_awb_zone_weight_set(channel & 0xffU, src);
1@result is not 0@    return 0;
LIST
	return $r
}
src < "$f" || exit 1
echo "$n: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "$n: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "$n: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/    const uintptr_t bank_off = T23X_TP_AWB_ZONE_WEIGHT - T23X_TP_BANK_BASE;/    const uintptr_t bank_off = T23X_TP_AWB_ZONE_WEIGHT;/
s/    memcpy(tparams + T23X_TP_AWB_ZONE_WEIGHT, src, sizeof(_awb_wght));/    memcpy(tparams + T23X_TP_AWB_ZONE_WEIGHT, src, 4);/
s/^    if (tparams_day)$/    if (1)/
s/^    if (tparams_night)$/    if (1)/
s/        memcpy((void \*)(tparams_night + bank_off), src, sizeof(_awb_wght));/        memcpy((void *)(tparams_day + bank_off), src, sizeof(_awb_wght));/
s/    tisp_api_awb_zone_weight_set(channel \& 0xffU, src);/    tisp_api_awb_zone_weight_set(channel, src);/
MUT
	echo "$n: $k/$k source mutations killed"
fi
KO=${T23_VFP_KO:-}; OBJ=${T23_VFP_OBJ:-${T23_CORE_O:-$H/../driver/t23/tx-isp-t23.o}}
if [ ! -r "$KO" ] || [ ! -r "$OBJ" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$n: oracle SKIP (T23_VFP_KO / T23_VFP_OBJ / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
for s in "$H"/t23_vfp_oracle/zb1637_*.spec; do
	out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$KO" "$OBJ" "$s" --n 300 --faultequal --max-fault-pct 50 --max-insns 300000 2>&1) ||
		{ echo "$out" | grep -v '^ ' | head -5; echo "$n: oracle FAIL $(basename "$s")"; exit 1; }
done
echo "$n: oracle ok (stock == ours with both banks set, 2 specs)"
