#!/bin/sh
# check_t31_defog_dn_keep_2679.sh [--mutate] [driver/t31]   (openimp #2679)
#
# Stock tiziano_defog_params_refresh (tx-isp-t31.ko 0x450a0) does not touch the air light and transmission of the 180
# defog blocks; 0xc8 / 0xe6 are only their load values (.data).  Ours reset them at every day / night switch.
# Oracle: tools/ko_emu/oracle_t31_defog_dn_keep.py (T31_OEM_KO, T31_TUNING_O; SKIP without them).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t31}/tx_isp_tuning.c; nm=check_t31_defog_dn_keep_2679
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
run() {
	for a in air_light_r:0xC8 air_light_g:0xC8 air_light_b:0xC8 transmit_t:0xE6; do
		grep -qF "static uint32_t defog_block_${a%:*}[TISP_DEFOG_BLOCK_COUNT] = { [0 ... TISP_DEFOG_BLOCK_COUNT - 1] = ${a#*:} };" "$1" ||
			{ echo "$nm: load value of defog_block_${a%:*} is not ${a#*:}"; return 1; }
	done
	b=$(awk '$0 == "static void tiziano_defog_params_refresh(void)" {p = 1} p {print} p && /^}/ {exit}' "$1")
	[ -n "$b" ] || { echo "$nm: tiziano_defog_params_refresh not found"; return 1; }
	! echo "$b" | grep -qE 'defog_block_(air_light|transmit)' ||
		{ echo "$nm: tiziano_defog_params_refresh writes the block values of the last picture"; return 1; }
}
if [ $mut = 1 ]; then
	W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; bad=0
	m() {
		perl -0pe "$2" "$f" >"$W/m.c"
		cmp -s "$f" "$W/m.c" && { echo "mutant $1: did not apply"; bad=1; return; }
		run "$W/m.c" >/dev/null && { echo "mutant $1: survived"; bad=1; }
	}
	m reset 's/(\n    tisp_defog_trsy_apply\(defog_strength_attr\);\n\})/\n    memset(defog_block_air_light_r, 0xC8, sizeof(defog_block_air_light_r));$1/'
	m load_value 's/= 0xE6 \};/= 0 };/'
	[ $bad = 0 ] && echo "$nm --mutate: 2/2 mutants fail"
	exit $bad
fi
run "$f" || exit 1
echo "$nm: source ok"
if [ -r "${T31_OEM_KO:-}" ] && [ -r "${T31_TUNING_O:-}" ] && python3 -c "import unicorn, elftools" 2>/dev/null; then
	python3 "$H/../tools/ko_emu/oracle_t31_defog_dn_keep.py" "$T31_OEM_KO" "$T31_TUNING_O" || exit 1
else
	echo "$nm: oracle SKIP (T31_OEM_KO / T31_TUNING_O / python3 unicorn+pyelftools missing)"
fi
