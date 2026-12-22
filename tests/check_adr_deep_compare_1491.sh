#!/bin/sh
# check_adr_deep_compare_1491.sh [--mutate]   (Lu-Fi/openimp #1491 T21/T23 ADR deep oracles compare for real)
# tools/ko_emu/oracle_t21_adr_deep.py and oracle_t23_adr_deep.py passed tiziano_adr_algorithm with 0 mismatches while
# comparing 1 of 16 (T21) / 0 of 16 (T23) states: the harness never ran tisp_init's tiziano_gamma_init, so
# tiziano_gamma_lut stayed at its .bss zero, the prep wrote a flat adr gamma curve and every state landed in the
# not-compared "oob" / "clamp" domain; random curve knots (--perturb / --redraw) did the same.  Both oracles now copy
# the gamma LUT from tparams like the vendor (T21 0x16630, T23 0x1ba8c), keep the curve tables, and exit 1 when fewer
# than half of --n states reach the comparison (T21 like T23 since #1681).
# This check: source guard (+ --mutate: each mutant must fail it), then per SoC (stock ko vs this tree's object, real
# tuning bin) >= half of the states compared with 0 mismatches, and the old harness (NO_GLUT=1) must exit 1 "blind".
# Needs T21_OEM_KO + T21_RECOVERED_O + T21_ADR_BIN (or T21_IQ_BIN) / T23_OEM_KO + T23_CORE_O (or T23_KBUILD_CMD) +
# T23_ADR_BIN and python3 unicorn + pyelftools, else that SoC SKIPs.
cd "$(dirname "$0")" || exit 2
O21=../tools/ko_emu/oracle_t21_adr_deep.py; O23=../tools/ko_emu/oracle_t23_adr_deep.py
N21=${ADR1491_N21:-24}; N23=${ADR1491_N23:-24}
src() {
	grep -q 'MINC = int(os.environ.get("MIN_COMPARED", (a.n + 1) // 2))' "$1" && grep -q '    cv\["compared"\] = cv.get("compared", 0) + 1' "$1" &&
		grep -q 'e.write(e.symaddr\["tiziano_gamma_lut"\]' "$1" && grep -q 'nx() % a.perturb or KEEPT(TPB + i)' "$1" &&
		grep -q 'o\[0\] not in CURVES and nx() % a.redraw == 0' "$1" && grep -q '^CURVET = \[(o // 4, o // 4 + 129) for o in (0x8c18, 0x14774, 0x14978)\]' "$1" &&
		grep -q 'MINC = int(os.environ.get("MIN_COMPARED", (a.n + 1) // 2))' "$2" && [ "$(grep -c 'glut(e)$' "$2")" = 2 ] &&
		grep -q '^GLUTS = (("tiziano_gamma_lut", 0x15998), ("tiziano_gamma_lut_wdr", 0x15a9a))' "$2" &&
		grep -q 'nx() % a.perturb or i in KTP' "$2" && grep -q 'or (r == "data" and i in KD)' "$2" &&
		grep -q 'for o in (0x275d8, 0x276da) if TPS\[0\]' "$2" && grep -q '^REDRAWDEF = {"tiziano_adr_algorithm": "64"}' "$2" &&
		grep -q '^PERTURBDEF = {"tiziano_adr_algorithm": 32}' "$2"
}
src $O21 $O23 || { echo "check_adr_deep_compare_1491: FAIL source guard"; exit 1; }
if [ "${1:-}" = "--mutate" ]; then
	t=$(mktemp -d); n=0
	for m in '21:s/(a.n + 1) \/\/ 2))/0))/' '21:s/^    cv\["compared"\] = .*//' '21:s/e.write(e.symaddr\["tiziano_gamma_lut"\]/e.write(e.symaddr["tiziano_gamma_lut_x"]/' \
		'21:s/ or KEEPT(TPB + i)//' '21:s/o\[0\] not in CURVES and //' '21:s/0x8c18, 0x14774, 0x14978/0x8c18/' \
		'23:s/(a.n + 1) \/\/ 2))/0))/' '23:s/; glut(e)$//' '23:s/ or i in KTP//' '23:s/ or (r == "data" and i in KD)//' \
		'23:s/^REDRAWDEF = .*/REDRAWDEF = {}/' '23:s/^PERTURBDEF = .*/PERTURBDEF = {}/'; do
		n=$((n + 1)); cp $O21 $t/o21.py; cp $O23 $t/o23.py; f=$t/o${m%%:*}.py; sed -i "${m#*:}" $f
		cmp -s $f ../tools/ko_emu/oracle_t${m%%:*}_adr_deep.py && { echo "mutant $n did not apply: $m"; rm -rf $t; exit 1; }
		src $t/o21.py $t/o23.py && { echo "mutant $n survived: $m"; rm -rf $t; exit 1; }
	done
	rm -rf $t; echo "source mutants: $n/$n killed"
fi
. ./oracle_local_defaults.sh
python3 -c "import unicorn, elftools" 2>/dev/null || { echo "check_adr_deep_compare_1491: SKIP (python3 unicorn/pyelftools)"; exit 0; }
rc=0; d=$(mktemp -d "${TMPDIR:-/tmp}/adr1491.XXXXXX")
# run SOC ORACLE KO OBJ BIN N: real run passes with >= half compared + 0 mismatches, NO_GLUT=1 run exits 1 "blind"
run() {
	python3 $2 "$3" "$4" tiziano_adr_algorithm --n $6 --seed 1491 --bin "$5" --show 2 > $d/$1.log 2>&1 || { echo "$1: FAIL"; rc=1; }
	grep -E '^case|^oracle|blind' $d/$1.log | sed 's/; stops.*//' | cut -c1-260
	grep -q ', 0 mismatches;' $d/$1.log || { echo "$1: mismatches"; rc=1; }
	NO_GLUT=1 python3 $2 "$3" "$4" tiziano_adr_algorithm --n $6 --seed 1491 --bin "$5" --show 0 > $d/$1m.log 2>&1 &&
		{ echo "$1: run mutant NO_GLUT=1 passed"; rc=1; }
	grep -q 'harness blind' $d/$1m.log && echo "$1: run mutant NO_GLUT=1 blind (exit 1)" || { echo "$1: run mutant: no 'harness blind'"; rc=1; }
}
B21=${T21_ADR_BIN:-${T21_IQ_BIN:-}}
if [ -r "${T21_OEM_KO:-}" ] && [ -r "${T21_RECOVERED_O:-}" ] && [ -r "$B21" ]; then
	run t21 $O21 "$T21_OEM_KO" "$T21_RECOVERED_O" "$B21" $N21
else echo "check_adr_deep_compare_1491: T21 SKIP (T21_OEM_KO / T21_RECOVERED_O / T21_ADR_BIN)"; fi
CO=${T23_CORE_O:-}
if [ -z "$CO" ] && [ -r "${T23_KBUILD_CMD:-}" ]; then sh ./t23_core_o.sh $d/core.o && CO=$d/core.o; fi
if [ -r "${T23_OEM_KO:-}" ] && [ -r "$CO" ] && [ -r "${T23_ADR_BIN:-}" ]; then
	run t23 $O23 "$T23_OEM_KO" "$CO" "$T23_ADR_BIN" $N23
else echo "check_adr_deep_compare_1491: T23 SKIP (T23_OEM_KO / T23_CORE_O / T23_ADR_BIN)"; fi
rm -rf $d
[ $rc = 0 ] && echo "check_adr_deep_compare_1491: ok" || echo "check_adr_deep_compare_1491: FAIL"
exit $rc
