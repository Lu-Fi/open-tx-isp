#!/bin/sh
# check_par_one.sh KIND NAME OUTDIR: run one check item for `make check-par`.
# KIND = test (built binary ./NAME) or target (make NAME). Writes OUTDIR/NAME.out,
# OUTDIR/NAME.res ("pass", "fail:<tag>"), OUTDIR/NAME.skip and OUTDIR/NAME.dur (seconds). Same text as `make check`.
kind=$1; t=$2; d=$3
# shellcheck disable=SC2034 # t0 is read in the EXIT trap
t0=$(date +%s)
trap 'echo $(( $(date +%s) - t0 )) > "$d/$t.dur"' EXIT
o=$d/$t.out
: > "$o"
if [ "$kind" = test ]; then
	if ! make --no-print-directory -q "$t" 2>/dev/null; then
		{ echo "=== $t: BUILD FAILED"; make --no-print-directory "$t" 2>&1 | tail -n 20; } >> "$o"
		echo "fail:$t(build)" > "$d/$t.res"; exit 0
	fi
	echo "=== $t" >> "$o"
	to=; command -v timeout >/dev/null && to="timeout ${TEST_TIMEOUT:-600}"
	so=$d/$t.so
	$to ./"$t" > "$so" 2>&1; rc=$?
	cat "$so" >> "$o"
	if [ $rc -eq 0 ]; then
		echo pass > "$d/$t.res"
		if sh ./skip_detect.sh "$so"; then echo skip > "$d/$t.skip"; fi
	else echo "=== $t: FAILED rc=$rc" >> "$o"; echo "fail:$t(rc=$rc)" > "$d/$t.res"; fi
	rm -f "$so"
else
	echo "=== $t" >> "$o"
	so=$d/$t.so
	if make --no-print-directory "$t" > "$so" 2>&1; then
		echo pass > "$d/$t.res"; cat "$so" >> "$o"
		if sh ./skip_detect.sh "$so"; then echo skip > "$d/$t.skip"; fi
	else cat "$so" >> "$o"; echo "=== $t: FAILED" >> "$o"; echo "fail:$t" > "$d/$t.res"; fi
	rm -f "$so"
fi
