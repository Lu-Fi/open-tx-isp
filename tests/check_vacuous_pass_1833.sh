#!/bin/sh
# check_vacuous_pass_1833.sh [--mutate]   (Lu-Fi/openimp #1833) nothing compared is not a pass:
#  1. tools/ko_emu/t33_binoracle.py: 0 cases -> rc 2 "FAIL, no case ran"; with --max-fault-pct P a function whose cases
#     fault equally on both sides in more than P % -> rc 2 (only the prefix was compared); a normal spec stays rc 0.
#  2. the 8 --faultequal hand guards pass --max-fault-pct 50.
#  3. tests/t30_optdiff_summary.py lists emulator-crash / no-valid-seed functions and fails on one that is not in the
#     uncompared baseline.
# --mutate: each of the three checks broken in a copy must fail.  No vendor input (tiny object of ko_emu_ctxreset_1825.py).
cd "$(dirname "$0")" || exit 2
python3 -c "import unicorn, elftools" 2>/dev/null || { echo "check_vacuous_pass_1833: SKIP (python3 unicorn/pyelftools)"; exit 0; }
D=$(mktemp -d "${TMPDIR:-/tmp}/vac1833.XXXXXX"); trap 'rm -rf "$D"' EXIT
python3 ./ko_emu_ctxreset_1825.py --elf "$D/b.o" break || { echo "check_vacuous_pass_1833: FAIL object"; exit 1; }
: > "$D/empty.spec"; echo "f_fault f_fault v0 u32" > "$D/fault.spec"; echo "f_ref f_ref v0 u32" > "$D/ref.spec"
printf 'fA%46s ok=8 fault=0\nfB%46s ok=0 fault=8\nfC CRASH(emulator)\nfD%46s ok=0 fault=8\nfE CRASH(emulator)\nfE%46s ok=3 fault=5\n' '' '' '' '' > "$D/run.all"
: > "$D/base.txt"; printf 'fB\nfC\nfD\n' > "$D/nocmp.txt"
# $1 = dir with tools/ko_emu/t33_binoracle.py and tests/; prints the first failed step, rc 1
run() {
	B=$1/tools/ko_emu/t33_binoracle.py; T=$1/tests
	o=$(python3 "$B" "$D/b.o" "$D/b.o" "$D/empty.spec" --n 20 --faultequal 2>&1); r=$?
	[ $r = 2 ] && echo "$o" | tail -1 | grep -q 'FAIL, no case ran' || { echo "empty spec: rc $r"; return 1; }
	o=$(python3 "$B" "$D/b.o" "$D/b.o" "$D/fault.spec" --n 20 --faultequal --max-fault-pct 50 2>&1); r=$?
	[ $r = 2 ] && echo "$o" | tail -1 | grep -q 'FAIL, equal faults over 50 % of the cases (prefix only): f_fault 20/20' || { echo "all-fault spec: rc $r"; return 1; }
	o=$(python3 "$B" "$D/b.o" "$D/b.o" "$D/fault.spec" --n 20 --faultequal 2>&1); r=$?
	[ $r = 0 ] || { echo "all-fault spec without the limit: rc $r (old callers must keep rc 0)"; return 1; }
	o=$(python3 "$B" "$D/b.o" "$D/b.o" "$D/ref.spec" --n 20 --faultequal --max-fault-pct 50 2>&1); r=$?
	[ $r = 0 ] && echo "$o" | tail -1 | grep -q ' 0 mismatches$' || { echo "ref spec: rc $r"; return 1; }
	for g in check_bigI_t21_1213.sh check_bigI_t23_1213.sh check_bigI_t30_1213.sh check_t30_ctrl_1214.sh \
		check_t41_suspend_all_1213.sh check_t41_msca_irsca_1214.sh t23_vfp_oracle.sh t23_zrt_oracle.sh; do
		gn=$(grep -c -- '--faultequal' "$T/$g"); gm=$(grep -c -- '--faultequal --max-fault-pct 50' "$T/$g")
		[ "$gn" -ge 1 ] && [ "$gn" = "$gm" ] || { echo "$g: --faultequal without --max-fault-pct 50"; return 1; }
	done
	o=$(python3 "$T/t30_optdiff_summary.py" "$D/run.all" "$D/base.txt" "$D/none.txt" 2>&1); r=$?
	[ $r = 1 ] && echo "$o" | grep -q '^t30_optdiff: 5 functions, 2 compared (>= 1 valid seed), 1 emulator crash, 2 no valid seed;' &&
		echo "$o" | grep -q '^not compared (emulator crash): fC$' && echo "$o" | grep -q '^not compared (no valid seed): fB fD$' &&
		[ "$(echo "$o" | grep -c '^NEW-UNCOMPARED ')" = 3 ] || { echo "optdiff summary without baseline: rc $r"; return 1; }
	python3 "$T/t30_optdiff_summary.py" "$D/run.all" "$D/base.txt" "$D/nocmp.txt" > /dev/null 2>&1 || { echo "optdiff summary with baseline: not rc 0"; return 1; }
	return 0
}
o=$(run ..) || { echo "check_vacuous_pass_1833: FAIL: $o"; exit 1; }
if [ "$1" = "--mutate" ]; then
	n=0; k=0
	for m in 'tools/ko_emu/t33_binoracle.py|s/^    if total == 0: .*$/    if False:/' \
		'tools/ko_emu/t33_binoracle.py|s/: overfault.append(/: (/' \
		'tests/check_t30_ctrl_1214.sh|s/ --max-fault-pct 50//' \
		'tests/t30_optdiff_summary.py|s/sys.exit(1 if new or newnc else 0)/sys.exit(1 if new else 0)/' \
		'tests/t30_optdiff_summary.py|s/^        if cur and "CRASH(emulator)" in l: crash.add(cur)$/        pass/'; do
		f=${m%%|*}; s=${m#*|}; n=$((n + 1)); rm -rf "$D/t"; mkdir -p "$D/t/tools/ko_emu" "$D/t/tests"
		cp ../tools/ko_emu/*.py "$D/t/tools/ko_emu/"; cp t30_optdiff_summary.py check_bigI_t2[13]_1213.sh check_bigI_t30_1213.sh \
			check_t30_ctrl_1214.sh check_t41_suspend_all_1213.sh check_t41_msca_irsca_1214.sh t23_vfp_oracle.sh t23_zrt_oracle.sh "$D/t/tests/"
		sed "$s" "../$f" > "$D/t/$f"
		cmp -s "../$f" "$D/t/$f" && { echo "check_vacuous_pass_1833: FAIL mutant $n: sed did not apply to $f"; exit 1; }
		if run "$D/t" > /dev/null; then echo "mutant $n ($f): SURVIVED"; else k=$((k + 1)); fi
	done
	echo "check_vacuous_pass_1833: mutants $k/$n killed"
	[ $k = $n ] || { echo "check_vacuous_pass_1833: FAIL"; exit 1; }
fi
echo "check_vacuous_pass_1833: ok"
