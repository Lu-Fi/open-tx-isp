#!/bin/sh
# check_t31_tool_wdr_lists_2726.sh [--mutate] [driver/t31]   (openimp #2726, #2727)
#
# #2726: tisp_ccm_param_array_get id 0xa9 copied from an array whose block had ended (stack contents).
# #2727: tisp_adr_wdr_en ran the DRC strength step at the neutral strength; stock 0x4e098 only refreshes and programs.
# Oracle: tools/ko_emu/oracle_t31_tool_wdr_lists.py (T31_OEM_KO, T31_TUNING_O; SKIP without them).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t31}/tx_isp_tuning.c; nm=check_t31_tool_wdr_lists_2726
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
fn() { sed -n "/^int $2(.*)\$/,/^}/p" "$1"; }
run() {
	fn "$1" tisp_ccm_param_array_get | sed '/switch (/,$d' | grep -q 'uint32_t blob\[5\];' ||
		{ echo "$nm: the buffer of CCM id 0xa9 does not live until the copy"; return 1; }
	fn "$1" tisp_adr_wdr_en | grep -q 'tiziano_adr_params_refresh();' || { echo "$nm: tisp_adr_wdr_en not found"; return 1; }
	! fn "$1" tisp_adr_wdr_en | grep -q 'tisp_s_adr_str_internal' || { echo "$nm: strength step in tisp_adr_wdr_en"; return 1; }
}
if [ $mut = 1 ]; then
	W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; bad=0
	m() {
		perl -0pe "$2" "$f" >"$W/m.c"
		cmp -s "$f" "$W/m.c" && { echo "mutant $1: did not apply"; bad=1; return; }
		run "$W/m.c" >/dev/null && { echo "mutant $1: survived"; bad=1; }
	}
	m block_array 's/    uint32_t blob\[5\]; .*\n//; s/case 0xa9: tisp_ccm_dp_blob_get\(blob\); src = blob; len = sizeof\(blob\); break;/case 0xa9: { uint32_t blob[5]; tisp_ccm_dp_blob_get(blob); src = blob; len = 20; break; }/'
	m strength 's/(tiziano_adr_params_refresh\(\);\n)    tiziano_adr_params_init\(\);\n    return 0;/$1    tiziano_adr_params_init();\n    return tisp_s_adr_str_internal(adr_ratio);/'
	[ $bad = 0 ] && echo "$nm --mutate: 2/2 mutants fail"
	exit $bad
fi
run "$f" || exit 1
echo "$nm: source ok"
if [ -r "${T31_OEM_KO:-}" ] && [ -r "${T31_TUNING_O:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then
	python3 "$H/../tools/ko_emu/oracle_t31_tool_wdr_lists.py" "$T31_OEM_KO" "$T31_TUNING_O" || exit 1
else
	echo "$nm: oracle SKIP (T31_OEM_KO / T31_TUNING_O / python3 unicorn + pyelftools missing)"
fi
