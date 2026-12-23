#!/bin/sh
# check_blockcache_noskip_1838.sh [--mutate]   (Lu-Fi/openimp #1838)
# oracle_blockcache_check.py printed "ok: a SKIP (rc 0, no PASS) is not cached" on a full pass, so every gate that
# looks for "SKIP (" counted the passing unit as skipped.  Its output must say PASS and contain no skip form.
# --mutate: the old text must be caught.
cd "$(dirname "$0")" || exit 2
FORMS='(^|[^A-Za-z0-9_])SKIP( \(|:)|comparison skipped|^ORACLE-SKIP '
chk() {	# $1 = script
	o=$(python3 "$1" 2>&1); r=$?
	[ $r = 0 ] && echo "$o" | tail -1 | grep -q 'oracle_blockcache_check: PASS' || { echo "rc $r, no PASS"; return 1; }
	! echo "$o" | grep -qE "$FORMS" || { echo "skip text in a passing run: $(echo "$o" | grep -E "$FORMS" | head -1)"; return 1; }
}
o=$(chk ./oracle_blockcache_check.py) || { echo "check_blockcache_noskip_1838: FAIL: $o"; exit 1; }
if [ "$1" = "--mutate" ]; then
	c=.mut1838.$$.py
	sed "s/check('a skipped run (rc 0, no PASS) is not cached'/check('a SKIP (rc 0, no PASS) is not cached'/" oracle_blockcache_check.py > "$c"
	cmp -s oracle_blockcache_check.py "$c" && { rm -f "$c"; echo "check_blockcache_noskip_1838: FAIL mutant did not apply"; exit 1; }
	if chk "./$c" > /dev/null 2>&1; then rm -f "$c"; echo "check_blockcache_noskip_1838: FAIL mutant (old text) survived"; exit 1; fi
	rm -f "$c"; echo "check_blockcache_noskip_1838: mutant killed"
fi
echo "check_blockcache_noskip_1838: ok"
