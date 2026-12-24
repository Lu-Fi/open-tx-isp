#!/bin/sh
# openimp #1836: concurrent t32_mxu2 runs in one tree must not share build outputs (was: ETXTBSY rc 126, flaky red).
# Runs the unit part of tests/t32_oracle/mxu2/run.sh 6 times at once (vendor part off) and needs rc 0 from every run.
cd "$(dirname "$0")" || exit 2
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT; i=0
while [ $i -lt 6 ]; do ( env -u T32_VENDOR_KO T40_ORACLE_STRICT=0 sh ./t32_oracle/mxu2/run.sh > "$d/$i.log" 2>&1; echo $? > "$d/$i.rc" ) & i=$((i+1)); done; wait
bad=$(grep -lv '^0$' "$d"/*.rc 2>/dev/null | wc -l)
[ "$bad" = 0 ] && { echo "t32_mxu2_par_1836: ok (6 concurrent runs, rc 0)"; exit 0; }
echo "t32_mxu2_par_1836: FAIL ($bad of 6 concurrent runs red)"; cat "$d"/*.log | grep -iE 'busy|error' | head -3; exit 1
