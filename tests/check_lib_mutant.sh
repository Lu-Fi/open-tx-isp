#!/bin/sh
# check_lib_mutant.sh [--mutate]   (Lu-Fi/openimp stale-mutant audit 2026-12-18)
# lib_mutant.sh: a sed mutant that changes nothing (stale pattern, or a \n pattern on a line editor) must be rc 2.
. "$(dirname "$0")/lib_mutant.sh"
T=$(mktemp -d); trap 'rm -rf $T' EXIT; bad=0
printf 'a = 1;\n\tif (x)\n\t\ty = 0;\n' > $T/s.c
mut_sed 's/a = 1;/a = 2;/' $T/s.c $T/d.c || { echo "real mutant refused"; bad=1; }
grep -q 'a = 2;' $T/d.c || { echo "real mutant not applied"; bad=1; }
mut_sed 's/b = 1;/b = 2;/' $T/s.c $T/d.c 2>/dev/null; [ $? = 2 ] || { echo "stale mutant (renamed) not refused"; bad=1; }
mut_sed 's/	if (x)\n\t\ty = 0;//' $T/s.c $T/d.c 2>/dev/null; [ $? = 2 ] || { echo "stale mutant (\\n on sed) not refused"; bad=1; }
cp $T/s.c $T/i.c; mut_sed_i 's/a = 1;/a = 3;/' $T/i.c || { echo "real -i mutant refused"; bad=1; }
cp $T/s.c $T/i.c; mut_sed_i 's/zz/yy/' $T/i.c 2>/dev/null; [ $? = 2 ] || { echo "stale -i mutant not refused"; bad=1; }
[ -e $T/i.c.mutorig ] && { echo "backup left behind"; bad=1; }
[ $bad = 0 ] && echo "check_lib_mutant: ok"; exit $bad
