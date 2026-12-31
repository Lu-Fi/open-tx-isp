#!/bin/sh
# check_t23_restart_night_flags_2686.sh [--mutate] [driver/t23]   (openimp #2686)
#
# A stream restart keeps the night / custom bank, so register 0xc must come from that bank and not from the day flags of
# the bin file.  Stock tisp_day_or_night_s_ctrl (tx-isp-t23.ko 0x64c48): flags of the copied bank & 0xb577fffd | 0x34000009.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t23}/tx_isp_t23_core.c; nm=check_t23_restart_night_flags_2686
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t23]" >&2; exit 2; }
run() {
	b=$(awk '$0 == "static int regtrace_t23_source_core_bypass_value(uint32_t *value)" {p = 1} p {print} p && /^}/ {exit}' "$1" |
		awk '/private_filp_open/ {exit} {print}' | tr -s ' \n' ' ')
	[ -n "$b" ] || { echo "$nm: regtrace_t23_source_core_bypass_value not found"; return 1; }
	for w in 'if (regtrace_t23_source_active_bank && regtrace_t23_source_active_bank != (const unsigned char *)tparams_day) {' \
		'memcpy(params, regtrace_t23_source_active_bank, sizeof(params));' \
		'*value = (mask & 0xb577fffdU) | 0x34000009U; return 0;'; do
		echo "$b" | grep -qF "$w" || { echo "$nm: the running bank's flags are not used before the bin file: $w"; return 1; }
	done
}
if [ $mut = 1 ]; then
	W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; bad=0
	m() {
		perl -0pe "$2" "$f" >"$W/m.c"
		cmp -s "$f" "$W/m.c" && { echo "mutant $1: did not apply"; bad=1; return; }
		run "$W/m.c" >/dev/null && { echo "mutant $1: survived"; bad=1; }
	}
	m day_only 's/regtrace_t23_source_active_bank != \(const unsigned char \*\)tparams_day\) \{\n        memcpy/0) {\n        memcpy/'
	m mask 's/(\*value = \(mask & 0xb577fffdU\) \| )0x34000009U/${1}0x34000001U/'
	[ $bad = 0 ] && echo "$nm --mutate: 2/2 mutants fail"
	exit $bad
fi
run "$f" || exit 1
echo "$nm: source ok"
