#!/bin/sh
# check_t21_start_values_2693.sh [--mutate] [driver/t21]   (openimp #2693, #2694)
#
# Words whose content right after the module load matters: first_frame = 1 (stock tx-isp-t21.ko .data 0x41d34, the first white
# balance run takes the measured gains) and flicker_hz = 50 (0x45100, an fps change recomputes the anti-flicker table before the
# first setting).
# Oracle: tools/ko_emu/oracle_start_values.py, all writable data of the stock module (T21_OEM_KO, T21_RECOVERED_O; T30 too with
# T30_OEM_KO, T30_OPEN_O; SKIP without).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t21}/tx_isp_t21_recovered.c; nm=check_t21_start_values_2693
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t21]" >&2; exit 2; }
run() {
	for w in 'static uintptr_t first_frame = 1;' 'static uintptr_t flicker_hz = 50;'; do
		grep -qF "$w" "$1" || { echo "$nm: differs from stock, expected: $w"; return 1; }
	done
}
if [ $mut = 1 ]; then
	W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; bad=0
	m() {
		perl -0pe "$2" "$f" >"$W/m.c"
		cmp -s "$f" "$W/m.c" && { echo "mutant $1: did not apply"; bad=1; return; }
		run "$W/m.c" >/dev/null && { echo "mutant $1: survived"; bad=1; }
	}
	m awb 's/uintptr_t first_frame = 1;/uintptr_t first_frame;/'
	m hz 's/uintptr_t flicker_hz = 50;/uintptr_t flicker_hz;/'
	[ $bad = 0 ] && echo "$nm --mutate: 2/2 mutants fail"
	exit $bad
fi
run "$f" || exit 1
echo "$nm: source ok"
if [ -r "${T21_OEM_KO:-}" ] && [ -r "${T21_RECOVERED_O:-}" ] && python3 -c "import elftools" 2>/dev/null; then
	# tparams: built-in bank, tx_isp_t21_builtin_bank.inc (#2536); stAFParam: read from the bank before the first use
	python3 "$H/../tools/ko_emu/oracle_start_values.py" "$T21_OEM_KO" "$T21_RECOVERED_O" "tparams,tparams_day,tparams_night,\
stAFParam_FIR0_Coring,stAFParam_FIR0_Ldg,stAFParam_FIR0_V,stAFParam_IIR0_Coring,stAFParam_IIR0_H,stAFParam_IIR0_Ldg,\
stAFParam_IIR1_Coring,stAFParam_IIR1_Ldg,stAFParam_ThresEnable" || exit 1
else
	echo "$nm: oracle SKIP (T21_OEM_KO / T21_RECOVERED_O / python3 pyelftools missing)"
fi
if [ -r "${T30_OEM_KO:-}" ] && [ -r "${T30_OPEN_O:-}" ] && python3 -c "import elftools" 2>/dev/null; then
	# ldc_params_version: written from the LDC file header before its use
	python3 "$H/../tools/ko_emu/oracle_start_values.py" "$T30_OEM_KO" "$T30_OPEN_O" ldc_params_version || exit 1
else
	echo "$nm: T30 oracle SKIP (T30_OEM_KO / T30_OPEN_O / python3 pyelftools missing)"
fi
