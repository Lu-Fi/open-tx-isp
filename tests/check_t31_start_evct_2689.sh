#!/bin/sh
# check_t31_start_evct_2689.sh [--mutate] [driver/t31]   (openimp #2689)
#
# EV 400 and colour temperature 6000 are the start values of CCM and BCSH (.data of the stock tx-isp-t31.ko md5 86b9235f,
# 0x27790 / 0x27794 and 0x27950 / 0x27954); tiziano_bcsh_update takes no other value in their place.
# Oracle: tools/ko_emu/oracle_t31_start_evct.py (T31_OEM_KO, T31_TUNING_O; SKIP without them).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t31}/tx_isp_tuning.c; nm=check_t31_start_evct_2689
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t31]" >&2; exit 2; }
run() {
	for w in 'static uint32_t bcsh_ev_current = 400 << 10;' 'static uint32_t bcsh_ct_current = 6000;' \
		'uint32_t data_9a454 = 400 << 10;' 'uint32_t data_9a450 = 6000;'; do
		grep -qF "$w" "$1" || { echo "$nm: start value differs from stock: $w"; return 1; }
	done
	! grep -qE 'bcsh_(ev|ct)_current = tuning->' "$1" || { echo "$nm: tiziano_bcsh_update replaces the EV / CT"; return 1; }
}
if [ $mut = 1 ]; then
	W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; bad=0
	m() {
		perl -0pe "$2" "$f" >"$W/m.c"
		cmp -s "$f" "$W/m.c" && { echo "mutant $1: did not apply"; bad=1; return; }
		run "$W/m.c" >/dev/null && { echo "mutant $1: survived"; bad=1; }
	}
	m bcsh_zero 's/bcsh_ev_current = 400 << 10;/bcsh_ev_current;/'
	m ccm_ct 's/data_9a450 = 6000;/data_9a450 = 0x2700;/'
	[ $bad = 0 ] && echo "$nm --mutate: 2/2 mutants fail"
	exit $bad
fi
run "$f" || exit 1
echo "$nm: source ok"
if [ -r "${T31_OEM_KO:-}" ] && [ -r "${T31_TUNING_O:-}" ] && python3 -c "import elftools" 2>/dev/null; then
	python3 "$H/../tools/ko_emu/oracle_t31_start_evct.py" "$T31_OEM_KO" "$T31_TUNING_O" || exit 1
else
	echo "$nm: oracle SKIP (T31_OEM_KO / T31_TUNING_O / python3 pyelftools missing)"
fi
