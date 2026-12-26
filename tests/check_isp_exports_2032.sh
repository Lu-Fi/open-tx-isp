#!/bin/sh
# check_isp_exports.sh reads the export list of both module formats (openimp #2032): names in __ksymtab_strings
# (3.10 / 4.4 kernels) and the local symbols __export_symbol_<name> of section .export_symbol (6.5 and later).
# Per format: a complete object passes, an object without one imported name fails and names it.  No arguments.
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
cc=${CC:-cc}
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
printf 'tXX\tfoo_one\ta.ko\ntXX\tfoo_two\tb.ko\ntYY\tother\tc.ko\n' | tr '\t' ' ' >"$t/imports"

obj() { # obj FORMAT NAME...
	fmt=$1
	shift
	if [ "$fmt" = old ]; then
		echo '.section __ksymtab_strings,"a"'
		for s; do echo ".asciz \"$s\""; done
	else
		echo '.section .export_symbol,"a"'
		for s; do printf '__export_symbol_%s:\n.asciz ""\n.balign 8\n' "$s"; done
	fi >"$t/m.s"
	"$cc" -c -o "$t/m.o" "$t/m.s"
}
run() { sh "$here/check_isp_exports.sh" tXX "$t/m.o" readelf "$t/imports" >"$t/out" 2>&1; }

for f in old new; do
	obj $f foo_one foo_two extra
	run || {
		echo "FAIL: $f format: complete export list refused"
		cat "$t/out"
		exit 1
	}
	obj $f foo_one foo_two_long extra
	if run; then
		echo "FAIL: $f format: missing foo_two not found"
		exit 1
	fi
	grep -q '^  foo_two (b.ko)$' "$t/out" || {
		echo "FAIL: $f format: foo_two not named"
		cat "$t/out"
		exit 1
	}
	if grep -q 'foo_one (' "$t/out"; then
		echo "FAIL: $f format: foo_one named as missing"
		exit 1
	fi
done
echo "check_isp_exports_2032: old and new export format read, missing name found in both"
