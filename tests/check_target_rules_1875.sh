#!/bin/sh
# check_target_rules_1875.sh [Makefile]: every name in CHECK_TARGETS has a rule
# (openimp #1875: a name in CHECK_TARGETS without a rule stops `make check`).  Names with no explicit rule are asked from make itself (pattern rules).
# A copy of the Makefile with a rule-less name must fail: that is the selftest leg at the end.
here=$(cd "$(dirname "$0")" && pwd)
mf=${1:-$here/Makefile}
LC_ALL=C; export LC_ALL
bad=0
missing() { # Makefile -> names of CHECK_TARGETS without a rule
	d=$(dirname "$1")
	make -C "$d" -f "$1" -pqr 2>/dev/null > "$tmp/db" </dev/null
	sed -n 's/^CHECK_TARGETS := //p' "$tmp/db" | tr ' ' '\n' | grep . | sort -u > "$tmp/names"
	grep -E '^[A-Za-z0-9_.+-]+:' "$tmp/db" | sed 's/:.*//' | sort -u > "$tmp/rules"
	comm -23 "$tmp/names" "$tmp/rules" | while read -r n; do
		make -C "$d" -f "$1" -n "$n" 2>&1 </dev/null | grep -q 'No rule to make target' && echo "$n"
	done
}
tmp=$(mktemp -d "${TMPDIR:-/tmp}/tgtr.XXXXXX") || exit 1
trap 'rm -rf "$tmp"' EXIT
m=$(missing "$mf")
if [ -n "$m" ]; then echo "check_target_rules_1875: CHECK_TARGETS names without a rule:"; echo "$m" | head; bad=1; fi
[ -s "$tmp/names" ] || { echo "check_target_rules_1875: found no CHECK_TARGETS in $mf"; bad=1; }
if [ "$#" = 0 ]; then
	cp "$mf" "$tmp/Makefile"; printf '\nCHECK_TARGETS += selftest_name_without_rule\n' >> "$tmp/Makefile"
	mm=$(missing "$tmp/Makefile")
	[ "$mm" = selftest_name_without_rule ] || { echo "check_target_rules_1875: selftest: a rule-less name was not found ('$mm')"; bad=1; }
fi
[ "$bad" = 0 ] && echo "check_target_rules_1875: ok ($(wc -l < "$tmp/names") CHECK_TARGETS names, all have a rule)"
exit "$bad"
