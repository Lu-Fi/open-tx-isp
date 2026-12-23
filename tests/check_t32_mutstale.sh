#!/bin/sh
# check_t32_mutstale.sh [tests dir] [driver/t32]   (Lu-Fi/openimp#1804)
# Every sed mutation line of the T32 oracle confs (t32_oracle/*.conf, t33_binoracle/*.conf) must still
# change its header in driver/t32.  The oracles themselves SKIP on next (the reference C is not in the
# tree), so a rename or rewrite of the driver text used to leave mutation lines that no longer apply
# unnoticed (104 lines in 27 confs, regression of #704); run.sh only reports them in reference mode.
# This check needs no reference C, so it runs in make check on next and in the merge queue.
t=${1:-$(dirname "$0")}
d=${2:-$t/../driver/t32}
[ -d "$t/t32_oracle" ] && [ -d "$d" ] || { echo "usage: $0 [tests dir] [driver/t32]" >&2; exit 2; }
tmp=$(mktemp) || exit 2
trap 'rm -f "$tmp" "$tmp.n" "$tmp.m"' EXIT
n=0
for c in "$t"/t32_oracle/*.conf "$t"/t33_binoracle/*.conf; do
	[ -f "$c" ] || continue
	hdr=$(HDR=; MUTATIONS=; . "$c" 2>/dev/null; echo "$HDR")
	if [ -z "$hdr" ]; then
		# t33_binoracle "file|from|to" lines (run.sh + mutsplit.py): "from" must occur in driver/t32/<file>
		# (openimp #1872: t32-lcetcs lines 4-9 went stale unnoticed, this loop used to skip such confs)
		(MUTATIONS=; . "$c" 2>/dev/null; printf '%s\n' "$MUTATIONS") | grep . | python3 -c '
import sys
sys.path.insert(0, sys.argv[1])
import mutsplit
for i, m in enumerate(sys.stdin.read().splitlines(), 1):
    open(sys.argv[3] + ".n", "a").write("x\n")
    try:
        f, a, b = mutsplit.split(m)
    except ValueError:
        print("BAD %s #%d: split error: %s" % (sys.argv[4], i, m)); continue
    try:
        t = open(sys.argv[2] + "/" + f).read()
    except OSError:
        print("MISSING %s #%d: %s not in driver/t32" % (sys.argv[4], i, f)); continue
    if a not in t:
        print("STALE %s #%d: %s" % (sys.argv[4], i, m))
' "$t/t33_binoracle" "$d" "$tmp" "$(basename "$c")" >> "$tmp"
		continue
	fi
	if [ ! -f "$d/$hdr" ]; then
		echo "MISSING $(basename "$c"): header $hdr not in $d" >> "$tmp"
		continue
	fi
	(HDR=; MUTATIONS=; . "$c" 2>/dev/null; i=0
	 echo "$MUTATIONS" | grep . | while IFS= read -r m; do
		i=$((i + 1)); echo x >> "$tmp.n"
		if ! sed "$m" "$d/$hdr" > "$tmp.m" 2>/dev/null; then
			echo "BAD $(basename "$c") #$i: sed error: $m" >> "$tmp"
		elif cmp -s "$tmp.m" "$d/$hdr"; then
			echo "STALE $(basename "$c") #$i: $m" >> "$tmp"
		fi
	 done)
done
[ -f "$tmp.n" ] && n=$(wc -l < "$tmp.n")
if [ -s "$tmp" ]; then
	cat "$tmp"
	echo "t32_mutstale_check: FAIL ($(wc -l < "$tmp") of $n mutation lines do not apply to driver/t32)"
	exit 1
fi
[ "$n" -gt 0 ] || { echo "t32_mutstale_check: FAIL (no mutation lines found)"; exit 1; }
echo "t32_mutstale_check: PASS ($n mutation lines apply)"
