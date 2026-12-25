#!/bin/sh
# skip_detect_selftest.sh [SRCDIR]: `make check` and `make check-par` must count every skip
# form as SKIPPED (never as passed) for tests and targets, and a failing item stays failed
# even when it prints skip text (openimp #1831).  Runs the check rules of SRCDIR/Makefile
# (default: this dir) on a copy in a temp dir with synthetic items.  Prints no skip text
# itself, so it is not counted as skipped when it passes.
src=${1:-$(cd "$(dirname "$0")" && pwd)}
w=$(mktemp -d "${TMPDIR:-/tmp}/skipst.XXXXXX") || exit 1
trap 'rm -rf "$w"' EXIT
cp -p "$src/Makefile" "$src/check_par_one.sh" "$w/" || exit 1
[ -e "$src/skip_detect.sh" ] && cp -p "$src/skip_detect.sh" "$w/"
# check-par helper (#2349: the copy without it made every check-par item 'fail' before the plain-order fallback)
[ -e "$src/check_par_order.sh" ] && cp -p "$src/check_par_order.sh" "$w/"
# name -> printed line (S = the word written in capitals by the item itself)
S=SKIP
mk_test() { # name rc line
	touch -d 2000-01-01 "$w/$1.c"
	printf '#!/bin/sh\necho "%s"\nexit %s\n' "$3" "$2" > "$w/$1"; chmod +x "$w/$1"
}
mk_tg() { # name rc line
	printf '\n%s:\n\t@echo "%s"; exit %s\n' "$1" "$3" "$2" >> "$w/Makefile"
}
for k in test tg; do
	mk_$k sk_paren_$k 0 "case a: $S (no vendor ko)"
	mk_$k sk_colon_$k 0 "$S: no input"
	mk_$k sk_cmp_$k 0 "case b: comparison skipped (no ref)"
	mk_$k sk_orc_$k 0 "ORACLE-$S t40 no ko"
	mk_$k ok_$k 0 "3 cases ok, 0 ${S}PED, NO$S: n/a"
	mk_$k bad_$k 1 "$S (x) then a real failure"
done
T="sk_paren_test sk_colon_test sk_cmp_test sk_orc_test ok_test bad_test"
C="sk_paren_tg sk_colon_tg sk_cmp_tg sk_orc_tg ok_tg bad_tg"
want="2 passed, 2 failed, 8 skipped"
bad=0
for rule in check check-par; do
	env -u MAKEFLAGS -u MAKELEVEL make --no-print-directory -C "$w" "$rule" \
		TESTS="$T" CHECK_TARGETS="$C" TARGET_TESTS= SERIAL_TESTS= > "$w/$rule.log" 2>&1
	sum=$(grep '^==== check summary' "$w/$rule.log" | sed 's/^==== check summary: //; s/ (.*//')
	if [ "$sum" != "$want" ]; then echo "skip_detect_selftest: $rule summary '$sum', want '$want'"; bad=1; fi
	for n in $T $C; do
		case $n in sk_*) e=skip;; ok_*) e=ran;; *) e=fail;; esac
		got=$(grep "^ORACLE-RES $n " "$w/$rule.log" | awk '{print $3}' | tr '\n' ' ' | sed 's/ $//')
		if [ "$got" != "$e" ]; then echo "skip_detect_selftest: $rule $n is '$got', want '$e'"; bad=1; fi
	done
done
if [ $bad -ne 0 ]; then echo "skip_detect_selftest: FAILED"; exit 1; fi
echo "skip_detect_selftest: ok (check + check-par: $want)"
