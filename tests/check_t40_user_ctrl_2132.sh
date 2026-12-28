#!/bin/sh
# check_t40_user_ctrl_2132.sh [--mutate]   (openimp #2132, #1758, #2133)
# The five picture controls keep the user byte in the attribute block like stock tisp_set_* (e48557c2 0x7223c ..), hue 0 is
# one degree like stock tisp_bcsh_s_hue (0x6af78).  Source guard + mutants, then the hand specs tools/ko_emu/hand_t40 of the
# controls, the WDR block setter and the GIB gain update: stock module against our object on valid blocks.
# The oracle needs T40_OEM_KO and T40_RECOVERED_NOINL_O (python3 unicorn + pyelftools), else SKIP.
N=check_t40_user_ctrl_2132; mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
SPECS="tisp_set_saturation tisp_set_brightness tisp_set_contrast tisp_set_bcsh_hue tisp_set_sharpness tisp_wdr_param_array_set_intel tisp_gib_a_gian_update"
no() { echo "$N: FAIL: $1"; return 1; }
fn() { awk -v h="$2" 'index($0, h) == 1 && !/;[ \t]*$/ { p = 1 } p { print } p && /^}/ { exit }' "$1" | sed 's:/\*[^*]*\*/::g' | tr -s ' \t\n' ' '; }
src() {
	for c in saturation:0 contrast:3 sharpness:6 brightness:9 bcsh_hue:12; do
		fn "$1" "int32_t tisp_set_${c%:*}(uint32_t channel, uint32_t value)" | grep -q "t40_tattr_ctrl(channel, ${c#*:}U, value); return ret;" ||
			no "tisp_set_${c%:*} does not keep the byte at attribute offset ${c#*:}" || return 1
	done
	fn "$1" 'static void t40_tattr_ctrl(' | grep -q 'if (t && channel < 3U) t\[off + channel\] = (uint8_t)value;' || no "t40_tattr_ctrl store" || return 1
	fn "$1" 'static int regtrace_isp_m0_apply_hue(' | grep -q '((int32_t)hue \* 120 - 1) / 256 + 1' || no "hue 0 is not one degree (stock 0x6afa4 ..)" || return 1
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	T=$(mktemp); trap 'rm -f "$T"' EXIT; k=0
	while read -r e; do
		sed "$e" "$f" > "$T"
		cmp -s "$f" "$T" && { echo "$N: mutant did not apply: $e"; exit 1; }
		src "$T" > /dev/null && { echo "$N: mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/t40_tattr_ctrl(channel, 0U, value);/;/
s/t40_tattr_ctrl(channel, 3U, value);/t40_tattr_ctrl(channel, 6U, value);/
s/t40_tattr_ctrl(channel, 12U, value);/t40_tattr_ctrl(0U, 12U, value);/
s/^        t\[off + channel\] = (uint8_t)value;/        t[off] = (uint8_t)value;/
s/((int32_t)hue \* 120 - 1) \/ 256 + 1/((uint32_t)hue * 120U + 255U) >> 8/
M
	echo "$N: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: source ok, oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
for s in $SPECS; do
	out=$("$PY" "$H/../tools/ko_emu/t33_binoracle.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" "$H/../tools/ko_emu/hand_t40/$s.spec" --n "${ORACLE_N:-300}" 2>&1) &&
		echo "$out" | grep -q "^$s: [1-9][0-9]* cases, 0 mismatches" || { echo "$out" | tail -4 | cut -c1-300; echo "$N: $s: oracle FAIL"; exit 1; }
done
echo "$N: oracle ok (stock == ours, $(echo $SPECS | wc -w) functions)"
