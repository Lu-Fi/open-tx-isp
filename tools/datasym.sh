#!/bin/sh
# datasym.sh <old.o> <new.o> <source file>...   (openimp #1865)
# Add-on to the proof of a dead-code removal.  The pinned compare (-fno-toplevel-reorder) keeps every static, so it
# does not see a variable that the normal object drops together with its last reader, and the live stores with it.
# Lists the data symbols that are gone from the new object but still named in the sources.  Build both objects with the
# normal Kbuild flags.  Exit 1 = look at the list, 2 = setup.
o=$1; n=$2; [ -s "$o" ] && [ -s "$n" ] && [ $# -ge 3 ] || { echo "usage: $0 old.o new.o source..." >&2; exit 2; }
shift 2
T=$(mktemp -d) || exit 2; trap 'rm -rf "$T"' EXIT
sym() { ${NM:-nm} "$1" | awk '$2 ~ /^[bBdD]$/ {print $3}' | grep -vE '\.[0-9]+$|^\$|^LC[0-9]' | sort -u; }
sym "$o" > "$T/o"; sym "$n" > "$T/n"; [ -s "$T/o" ] || { echo "datasym: no data symbols in $o" >&2; exit 2; }
rc=0
for v in $(comm -23 "$T/o" "$T/n"); do
	c=$(cat "$@" | sed 's#/\*.*\*/##' | grep -cw -- "$v")
	[ "$c" -gt 1 ] && { echo "datasym: $v is gone from the object, still named in $c source lines"; rc=1; }
done
[ $rc = 0 ] && echo "datasym: ok"
exit $rc
