#!/bin/sh
# Kernel build checker (make C=1 CHECK=..., build_local.sh): a macro that gets a second value breaks the build.
# The drivers build with -w, which hides the warning of the compiler (openimp #2742).  Kernel headers are not judged.
CC=$1; shift
n=$#
while [ "$n" -gt 0 ]; do
	a=$1; shift; n=$((n - 1))
	case $a in -w | -Wp,-MD,* | -Wp,-MMD,* | -Werror*) ;; *) set -- "$@" "$a" ;; esac
done
e=$(mktemp) || exit 2; trap 'rm -f "$e"' EXIT
LC_ALL=C "$CC" -E -o /dev/null "$@" 2> "$e" || { grep -m3 'error:' "$e"; echo "macro_redef: no preprocessor run"; exit 1; }
awk '/warning: .*redefined/ { p = 1; f = $0; next }
	p && /note: this is the location of the previous definition/ { if (f ~ /driver\// && $0 ~ /driver\//) { print f; print "    first: " $1; bad = 1 } p = 0 }
	END { exit bad }' "$e" || { echo "macro_redef: one name, one value: rename or remove it (openimp #2742)"; exit 1; }
