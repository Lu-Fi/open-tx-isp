#!/bin/sh
# check_t23_adr5_oracle_1681.sh [--mutate]   (Lu-Fi/openimp #1681 T23 ADR deep oracle, tiziano_adr_5x5_param)
# The tiziano_adr_5x5_param entry of tools/ko_emu/oracle_t23_adr_deep.py compared 1 of 40 states: with a real sensor
# mode the function walks the whole height_def x width_def centre block past the instruction cap, and the tool exited
# 0 because MIN_COMPARED defaulted to 0.  The entry now draws small height_def / width_def words (SIZEW), its prep
# init runs on mode / 32 (PREPDIV, the full-mode prep capped on random tparams) and the tool needs half of --n
# compared by default.  This check runs the entry (stock tx-isp-t23.ko vs this tree's object) and
# needs >= 90 % of the states compared, 0 mismatches and every vendor instruction of the function run.
# --mutate: the source guard must catch SIZEW / PREPDIV / the default MIN_COMPARED reverted; without both a capped run is blind
# and must exit 1 with no MIN_COMPARED set.
# Needs T23_OEM_KO + T23_CORE_O (or T23_KBUILD_CMD to build it) and python3 unicorn + pyelftools, else SKIP.
cd "$(dirname "$0")" || exit 2
O=../tools/ko_emu/oracle_t23_adr_deep.py; N=${ADR5_N:-20}
mut=0; [ "$1" = "--mutate" ] && mut=1
src() {
	grep -q '^SIZEW = {"tiziano_adr_5x5_param": (("data", 0x2f8a4, 65, 200), ("data", 0x2f8a8, 97, 300))}' "$1" &&
		grep -q 'MINC = int(os.environ.get("MIN_COMPARED", (a.n + 1) // 2))' "$1" && grep -q 'for r, va, m, m8 in SIZEW.get(a.func, ())' "$1" &&
		grep -q '^PREPDIV = {"tiziano_adr_5x5_param": 32}' "$1" && grep -q 'x // PREPDIV.get(a.func, 1) for x in MODES' "$1"
}
src $O || { echo "check_t23_adr5_oracle_1681: FAIL source guard (SIZEW / default MIN_COMPARED)"; exit 1; }
t=
if [ $mut = 1 ]; then
	t=$(mktemp --suffix=.py ../tools/ko_emu/.m1681.XXXXXX); n=0
	for s in 's/^SIZEW = {"tiziano_adr_5x5_param".*/SIZEW = {}/' 's/(a.n + 1) \/\/ 2))/0))/' 's/for r, va, m, m8 in SIZEW.get(a.func, ())/for r, va, m, m8 in ()/' \
		's/^PREPDIV = {"tiziano_adr_5x5_param": 32}/PREPDIV = {}/'; do
		n=$((n + 1)); sed "$s" $O > $t
		cmp -s $O $t && { echo "mutant $n did not apply"; rm -f $t; exit 1; }
		src $t && { echo "mutant $n survived: $s"; rm -f $t; exit 1; }
	done
	echo "source mutants: $n/$n killed"
fi
. ./oracle_local_defaults.sh
python3 -c "import unicorn, elftools" 2>/dev/null || { echo "check_t23_adr5_oracle_1681: SKIP (python3 unicorn/pyelftools)"; rm -f $t; exit 0; }
[ -r "${T23_OEM_KO:-}" ] || { echo "check_t23_adr5_oracle_1681: SKIP (T23_OEM_KO)"; rm -f $t; exit 0; }
d=$(mktemp -d "${TMPDIR:-/tmp}/t23a5.XXXXXX")
CO=${T23_CORE_O:-}
if [ -z "$CO" ]; then
	[ -r "${T23_KBUILD_CMD:-}" ] || { echo "check_t23_adr5_oracle_1681: SKIP (T23_CORE_O / T23_KBUILD_CMD)"; rmdir $d; rm -f $t; exit 0; }
	sh ./t23_core_o.sh $d/core.o || { rm -rf $d; rm -f $t; exit 1; }; CO=$d/core.o
fi
rc=0; need=$(( (N * 9 + 9) / 10 ))
MIN_COMPARED=$need python3 $O "$T23_OEM_KO" "$CO" tiziano_adr_5x5_param --n $N --show 2 > $d/run.log 2>&1 || rc=1
tail -1 $d/run.log | cut -c1-400
grep -q 'vendor insns run \([0-9]*\)/\1;' $d/run.log || { echo "check_t23_adr5_oracle_1681: not every vendor instruction ran"; rc=1; }
if [ $mut = 1 ]; then      # SIZEW gone: real modes run into a small cap, the default MIN_COMPARED must call it blind
	sed 's/^SIZEW = {"tiziano_adr_5x5_param".*/SIZEW = {}/; s/^PREPDIV = .*/PREPDIV = {}/' $O > $t
	VMAX=300000 OMAX=600000 python3 $t "$T23_OEM_KO" "$CO" tiziano_adr_5x5_param --n 4 --show 0 > $d/mut.log 2>&1 && { echo "run mutant (no SIZEW / PREPDIV) passed"; rc=1; }
	grep -q 'harness blind' $d/mut.log || { echo "run mutant: no 'harness blind' line"; rc=1; }
	rm -f $t
fi
rm -rf $d
[ $rc = 0 ] && echo "check_t23_adr5_oracle_1681: PASS" || echo "check_t23_adr5_oracle_1681: FAIL"
exit $rc
