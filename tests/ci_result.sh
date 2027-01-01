#!/bin/bash
# ci_result.sh <log of make check-par> <list>: result of the GitHub run (.github/workflows/tests.yml).
# <list> = tests that cannot run there because they need vendor files. Every skip is shown. Red: a failed test, or a
# skipped test that is not in the list.  "<test> red" in the list: this test is red, not skipped, without its files.
set -u; export LC_ALL=C
log=$1 list=$2 out=${GITHUB_STEP_SUMMARY:-/dev/null}
sum=$(grep '^==== check summary:' "$log") || { echo "::error::the run has no summary"; tail -n 40 "$log"; exit 1; }
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
for r in ran skip fail; do sed -n "s/^ORACLE-RES \(.*\) $r\$/\1/p" "$log" | sort -u > "$d/$r"; done
sed 's/ red$//' "$list" | sort -u > "$d/list"
sed -n 's/ red$//p' "$list" | sort -u > "$d/mayred"
comm -12 "$d/fail" "$d/mayred" > "$d/nofile"; comm -23 "$d/fail" "$d/mayred" > "$d/f"; mv "$d/f" "$d/fail"
sort -u -o "$d/skip" "$d/skip" "$d/nofile"
comm -23 "$d/skip" "$d/list" > "$d/new"
comm -12 "$d/ran" "$d/list" > "$d/stale"
show() { [ -s "$2" ] || return 0; echo; echo "$1: $(wc -l < "$2")"; echo; sed 's/^/    /' "$2"; }
{ echo "${sum#==== }"; show "Failed" "$d/fail"; show "Skipped, not in the list" "$d/new"
  show "Ran although listed (remove from the list)" "$d/stale"; show "Not run here, needs vendor files" "$d/skip"; } | tee -a "$out"
while read -r t; do echo "::group::$t"; awk -v t="=== $t" '$0==t||index($0,t":")==1{f=1;print;next} /^=== /{f=0} f' "$log" | tail -n 40; echo "::endgroup::"; done < <(cat "$d/fail" "$d/new")
echo; sed -n 's/^CHECK-DUR /seconds: /p' "$log" | head -n 15
n() { wc -l < "$d/$1"; }
state=success; [ ! -s "$d/fail" ] && [ ! -s "$d/new" ] || state=failure
printf 'state=%s\ntext=%d green, %d red, %d new skips, %d need vendor files\n' $state "$(n ran)" "$(n fail)" "$(n new)" "$(n skip)" >> "${GITHUB_OUTPUT:-/dev/null}"
[ $state = success ]
