#!/bin/sh
# check_kbuild_always_2032.sh [--mutate] [driver dir]   (Lu-Fi/openimp#2032)
# Build guards hung on "always += <file>" (export whitelist check, libgcc import check, #1166) never ran in kernel
# 5.x+ builds: that kbuild only reads always-y / always-m.  Every "always += X" of a driver Kbuild needs the twin
# "always-y += X" (and the other way round, for the 3.10 / 4.4 trees).
# --mutate: a Kbuild copy without one twin must fail.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver}
n=check_kbuild_always_2032
ls "$d"/*/Kbuild >/dev/null 2>&1 || { echo "usage: $0 [--mutate] [driver dir]" >&2; exit 2; }
if [ $mut = 1 ]; then
	k=0
	for m in 't31|/^always-y += tx-isp-t31.libgcc$/d' 't31|/^always-y += tx_isp_t31_exports.checked$/d' \
		't40|/^always-y += tx-isp-t40.libgcc$/d' 't31|/^always += tx-isp-t31.libgcc$/d'; do
		w=$(mktemp -d); mkdir -p "$w/t31" "$w/t40"; cp "$d/t31/Kbuild" "$w/t31/"; cp "$d/t40/Kbuild" "$w/t40/"
		sed -i "${m#*|}" "$w/${m%%|*}/Kbuild"
		cmp -s "$d/${m%%|*}/Kbuild" "$w/${m%%|*}/Kbuild" && { echo "$n: mutation did not apply: $m"; rm -rf "$w"; exit 1; }
		if sh "$0" "$w" >/dev/null 2>&1; then echo "$n: mutant not caught: $m"; rm -rf "$w"; exit 1; fi
		rm -rf "$w"; k=$((k + 1))
	done
	echo "$n: $k mutants caught"; exit 0
fi
fail=0; cnt=0
for f in "$d"/*/Kbuild; do
	for x in $(sed -n 's/^always\(-y\)\{0,1\} += //p' "$f" | sort -u); do
		cnt=$((cnt + 1))
		grep -qx "always += $x" "$f" || { echo "$n: $f: 'always-y += $x' without 'always += $x' (3.10 / 4.4 builds skip it)"; fail=1; }
		grep -qx "always-y += $x" "$f" || { echo "$n: $f: 'always += $x' without 'always-y += $x' (5.x+ builds skip it)"; fail=1; }
	done
done
[ $cnt -ge 3 ] || { echo "$n: only $cnt guard files found (t31 exports + libgcc, t40 libgcc expected)"; fail=1; }
[ $fail -eq 0 ] && echo "$n: OK ($cnt guard files)"
exit $fail
