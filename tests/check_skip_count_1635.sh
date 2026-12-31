#!/bin/sh
# check_skip_count_1635.sh [--mutate]   (Lu-Fi/openimp #1635)
# A SKIPped target (t32_*_oracle without the reference C) must not be counted as passed by `make check`:
# summary "N passed, F failed, S skipped", passed: list without it, ORACLE-RES <name> skip.
# --mutate: the old counting (skips inside "passed") must be caught.
set -u
cd "$(dirname "$0")" || exit 1
# T32_ORACLE_REF is taken away here: with it (tools/oracle_env.sh) both oracles run and nothing is skipped (#2664)
run() {	# $1 = makefile; the 140 "unregistered" failures from TESTS= are expected and ignored
	env -u T32_ORACLE_REF make -f "$1" --no-print-directory check TESTS= CHECK_TESTS= CHECK_TARGETS="t32_ccm_oracle t32_top_oracle" 2>&1
}
verify() {
	o=$(run "$1")
	echo "$o" | grep -q '^==== check summary: 0 passed, [0-9]* failed, 2 skipped' || { echo "FAIL: skips counted as passed or no skipped count"; return 1; }
	echo "$o" | grep -q '^passed:[ ]*$' || { echo "FAIL: passed: list contains skipped targets"; return 1; }
	echo "$o" | grep -q '^ORACLE-RES t32_ccm_oracle skip$' || { echo "FAIL: no ORACLE-RES skip line"; return 1; }
	echo "$o" | grep -q '^!!!! 2 oracles SKIPPED' || { echo "FAIL: no SKIPPED block"; return 1; }
	return 0
}
if [ "${1:-}" = --mutate ]; then
	t=.mk1635.$$.mk
	sed 's/pass=\$\$ran; //' Makefile > "$t"; cmp -s Makefile "$t" && { echo "mutation did not apply"; rm -f "$t"; exit 1; }
	if verify "$t" >/dev/null 2>&1; then rm -f "$t"; echo "check_skip_count_1635: mutant (skips counted as passed) NOT detected"; exit 1; fi
	rm -f "$t"
	echo "check_skip_count_1635: mutant detected"
	exit 0
fi
[ -d t32_oracle/ref ] && { echo "check_skip_count_1635: reference C present, nothing to check (SKIP (reference C in tree))"; exit 0; }
verify Makefile || exit 1
echo "check_skip_count_1635: ok (skips are not counted as passed)"
