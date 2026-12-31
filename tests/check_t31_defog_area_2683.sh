#!/bin/sh
# check_t31_defog_area_2683.sh [--mutate] [driver/t31]   (openimp #2683)
#
# The T31 defog soft process takes four reciprocals: normal block, narrow column, low row, corner (stock .data 0x2a0d4).
# Ours handed the second and the third over in the wrong order.
# Oracle: tools/ko_emu/oracle_t31_defog_area.py (T31_OEM_KO, T31_TUNING_O; SKIP without them).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t31}/tx_isp_tuning.c; nm=check_t31_defog_area_2683
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
run() {
	got=$(awk '/uint32_t area_div\[4\] = \{/ {p = 1; next} p && /\};/ {exit} p' "$1" | tr -d ' \n')
	want=defog_block_area_div,defog_block_area_div_edge_w,defog_block_area_div_edge_h,defog_block_area_div_corner,
	[ "$got" = "$want" ] || { echo "$nm: order of the block reciprocals is not normal, narrow column, low row, corner: $got"; return 1; }
	# 1920x1080: the narrow column has the larger reciprocal of the two
	tr -d ' \n' <"$1" | grep -qF 'defog_block_area_div_edge_w=0x5ac11e;defog_block_area_div_edge_h=0x5abd19;' ||
		{ echo "$nm: 1920x1080 reciprocals differ from stock"; return 1; }
}
if [ $mut = 1 ]; then
	W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; bad=0
	m() {
		perl -0pe "$2" "$f" >"$W/m.c"
		cmp -s "$f" "$W/m.c" && { echo "mutant $1: did not apply"; bad=1; return; }
		run "$W/m.c" >/dev/null && { echo "mutant $1: survived"; bad=1; }
	}
	m swapped 's/defog_block_area_div_edge_w,(\s+)defog_block_area_div_edge_h,/defog_block_area_div_edge_h,$1defog_block_area_div_edge_w,/'
	m table 's/edge_w = 0x5ac11e;(\s+defog_block)/edge_w = 0x5abd19;$1/'
	[ $bad = 0 ] && echo "$nm --mutate: 2/2 mutants fail"
	exit $bad
fi
run "$f" || exit 1
echo "$nm: source ok"
if [ -r "${T31_OEM_KO:-}" ] && [ -r "${T31_TUNING_O:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then
	python3 "$H/../tools/ko_emu/oracle_t31_defog_area.py" "$T31_OEM_KO" "$T31_TUNING_O" || exit 1
else
	echo "$nm: oracle SKIP (T31_OEM_KO / T31_TUNING_O / python3 unicorn+pyelftools missing)"
fi
