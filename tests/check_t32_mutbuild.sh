#!/bin/sh
# check_t32_mutbuild.sh [-j N] [tests dir] [driver/t32] [oracle ...]   (Lu-Fi/openimp#1910)
# Every sed mutation of the T32 oracle confs (t32_oracle/*.conf with HDR=) that applies to its header must
# still compile.  check_t32_mutstale.sh only sees a mutation that no longer applies; a mutation whose
# replacement names a renamed variable applies and then does not build (t32_awbu / t32_awbe after the fp ->
# fp_bits rename), which run.sh reports only in reference mode, and the reference C is not in next.
# This check needs no reference C: it compiles the oracle source against the mutated header with
# -fsyntax-only (declarations and types; warnings that need the optimiser are left to run.sh).
# Without oracle names all confs are checked (about 10 000 compiles: a target of its own, not make check).
# t32_aeb_oracle.c includes reference C (ref/fn_*.c, upstream PR #15, not in next; run.sh SKIPs without it).
# Without t32_oracle/ref such a source is compiled without its ref/ include lines (openimp #2411): the rest of the
# oracle, which calls the env stubs, still compiles against every mutated header; with ref/ the full source is used.
J=4
[ "$1" = -j ] && { J=$2; shift 2; }
t=${1:-$(dirname "$0")}
d=${2:-$t/../driver/t32}
[ $# -ge 2 ] && shift 2 || shift $#
H=$t/t32_oracle
[ -d "$H" ] && [ -d "$d" ] || { echo "usage: $0 [-j N] [tests dir] [driver/t32] [oracle ...]" >&2; exit 2; }
CC=${HOSTCC:-cc}
if [ "$1" = --one ]; then	# worker: --one <oracle> <index>
	o=$2; i=$3
	HDR=; MUTATIONS=; . "$H/$o.conf" 2>/dev/null
	m=$(echo "$MUTATIONS" | grep . | sed -n "${i}p")
	w=$T32MB_TMP/$o.$i; mkdir -p "$w"
	src=$H/$o.c; [ -f "$T32MB_TMP/src/$o.c" ] && src=$T32MB_TMP/src/$o.c
	if sed "$m" "$d/$HDR" > "$w/$HDR" 2>/dev/null && ! cmp -s "$w/$HDR" "$d/$HDR"; then	# not applying: mutstale's finding
		$CC -fsyntax-only -Wall -Wextra -Werror -Wno-unused-function -iquote "$H" -I"$w" -I"$d" -I"$H" "$src" 2>/dev/null ||
			echo "NOBUILD $o.conf #$i: $m" >> "$T32MB_TMP/bad.$o.$i"
		echo x > "$T32MB_TMP/n.$o.$i"
	fi
	rm -rf "$w"
	exit 0
fi
T32MB_TMP=$(mktemp -d) || exit 2
export T32MB_TMP
trap 'rm -rf "$T32MB_TMP"' EXIT
[ $# -gt 0 ] && list=$* || list=$(cd "$H" && ls *.conf | sed 's/\.conf$//')
for o in $list; do
	[ -f "$H/$o.conf" ] && [ -f "$H/$o.c" ] || { echo "MISSING $o: no conf / source in $H" >> "$T32MB_TMP/bad.0"; continue; }
	hdr=$(HDR=; MUTATIONS=; . "$H/$o.conf" 2>/dev/null; echo "$HDR")
	[ -n "$hdr" ] && [ -f "$d/$hdr" ] || continue
	src=$H/$o.c
	if [ ! -d "$H/ref" ] && grep -q '^[[:space:]]*#[[:space:]]*include[[:space:]]*"ref/' "$src"; then
		mkdir -p "$T32MB_TMP/src"
		sed '/^[[:space:]]*#[[:space:]]*include[[:space:]]*"ref\//d' "$src" > "$T32MB_TMP/src/$o.c"
		src=$T32MB_TMP/src/$o.c
	fi
	# the unmutated oracle must compile here, else nothing is proven for this conf
	if ! $CC -fsyntax-only -Wall -Wextra -Werror -Wno-unused-function -iquote "$H" -I"$d" -I"$H" "$src" 2>/dev/null; then
		echo "BASE $o: the oracle source does not compile against driver/t32 without a mutation" >> "$T32MB_TMP/bad.0"
		continue
	fi
	k=$(HDR=; MUTATIONS=; . "$H/$o.conf" 2>/dev/null; echo "$MUTATIONS" | grep -c .)
	i=1; while [ "$i" -le "$k" ]; do echo "$o $i"; i=$((i + 1)); done
done | nice -n 19 xargs -P "$J" -L 1 sh "$0" "$t" "$d" --one
n=$(ls "$T32MB_TMP" | grep -c '^n\.')
if ls "$T32MB_TMP"/bad.* > /dev/null 2>&1; then
	cat "$T32MB_TMP"/bad.*
	echo "t32_mutbuild_check: FAIL ($(cat "$T32MB_TMP"/bad.* | wc -l) of $n applying mutations do not build)"
	exit 1
fi
[ "$n" -gt 0 ] || { echo "t32_mutbuild_check: FAIL (no applying mutation found)"; exit 1; }
echo "t32_mutbuild_check: PASS ($n applying mutations build)"
