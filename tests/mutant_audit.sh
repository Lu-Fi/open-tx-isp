#!/bin/bash
# mutant_audit.sh [jobs]   (stale-mutant audit, Lu-Fi/openimp 2026-12-18) - not part of make check.
# Runs every `--mutate` recipe line of tests/Makefile with PATH shims (mutant_audit/{sed,python3,gcc}) that log
# a sed / sed -i / str.replace that changes nothing (stale mutant = identical copy) and a gcc that fails (mutant that
# only dies by a compile error). Triage the log: stale sed/replace lines are bugs, gcc-fail lines need a look.
# Output: $OUT (default /tmp/mutant_audit.XXXX): log.txt (findings), rc.txt (rc per recipe line).
cd "$(dirname "$0")" || exit 1
export OUT=${OUT:-$(mktemp -d /tmp/mutant_audit.XXXX)}; : > $OUT/log.txt; : > $OUT/rc.txt
export SHIM=$PWD/mutant_audit
make -n -k check 2>/dev/null | grep -e '--mutate' > $OUT/cmds.txt
one() { export PATH=$SHIM:$PATH MUT_LOG=$OUT/log.txt MUT_TAG="$1"
	timeout 900 bash -c "$1" > /dev/null 2>&1; echo "rc=$? :: $1" >> $OUT/rc.txt; }
export -f one
tr '\n' '\0' < $OUT/cmds.txt | xargs -0 -P "${1:-4}" -I{} bash -c 'one "$1"' _ '{}'
echo "mutant_audit: $(grep -c '^rc=0' $OUT/rc.txt)/$(wc -l < $OUT/cmds.txt) recipe lines rc=0 (see $OUT/rc.txt), $(wc -l < $OUT/log.txt) finding(s) in $OUT/log.txt"
cat $OUT/log.txt
