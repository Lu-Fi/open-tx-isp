#!/bin/sh
# check_par_one.sh KIND NAME OUTDIR: run one check item for `make check-par`.
# KIND = test (built binary ./NAME) or target (make NAME). Writes OUTDIR/NAME.out,
# OUTDIR/NAME.res ("pass", "fail:<tag>") and OUTDIR/NAME.skip. Same text as `make check`.
kind=$1; t=$2; d=$3
o=$d/$t.out
: > "$o"
if [ "$kind" = test ]; then
	if ! make --no-print-directory -q "$t" 2>/dev/null; then
		{ echo "=== $t: BUILD FAILED"; make --no-print-directory "$t" 2>&1 | tail -n 20; } >> "$o"
		echo "fail:$t(build)" > "$d/$t.res"; exit 0
	fi
	echo "=== $t" >> "$o"
	to=; command -v timeout >/dev/null && to="timeout ${TEST_TIMEOUT:-600}"
	$to ./"$t" >> "$o" 2>&1; rc=$?
	if [ $rc -eq 0 ]; then echo pass > "$d/$t.res"
	else echo "=== $t: FAILED rc=$rc" >> "$o"; echo "fail:$t(rc=$rc)" > "$d/$t.res"; fi
else
	echo "=== $t" >> "$o"
	so=$d/$t.so
	if make --no-print-directory "$t" > "$so" 2>&1; then echo pass > "$d/$t.res"; cat "$so" >> "$o"
	else cat "$so" >> "$o"; echo "=== $t: FAILED" >> "$o"; echo "fail:$t" > "$d/$t.res"; fi
	if grep -q ': SKIP (' "$so"; then echo skip > "$d/$t.skip"; fi
	rm -f "$so"
fi
