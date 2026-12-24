#!/bin/sh
# check_t32_skip_marker_1937.sh [tests dir]   (Lu-Fi/openimp#1937)
# A T32 reference oracle that ends with rc 2 under T40_ORACLE_STRICT=1 because an input is missing must print a
# line with "SKIP": the sweep runners (check-oracles shard.sh, p52_exec.sh) tell a skip from a failure by that
# marker.  t32_tmoblk_oracle printed "no IQ bins ..." without it and was counted as FAIL (reval1224).
# Checked per source that reads T40_ORACLE_STRICT: every exit with 2 that depends
# on the strict flag has a printf with SKIP in the 4 lines before it.
t=${1:-$(dirname "$0")}
H=${T32SM_DIR:-$t/t32_oracle}
[ -d "$H" ] || { echo "usage: $0 [tests dir]" >&2; exit 2; }
out=$(python3 - "$H" <<'PY'
import glob, re, sys
n = bad = 0
for p in sorted(glob.glob(sys.argv[1] + "/*.c")):
    L = open(p, errors="replace").read().split("\n")
    if "T40_ORACLE_STRICT" not in "\n".join(L):
        continue
    for i, l in enumerate(L):
        # a strict exit: "return strict ? 2 : 0;", "return 2;" or "exit(2);"
        if not re.search(r"\b(return\s+(strict\s*\?\s*2\s*:\s*0|2)|exit\s*\(\s*2\s*\))\s*;", l):
            continue
        txt = "\n".join(L[max(0, i - 4):i + 1])
        if not re.search(r"strict|T40_ORACLE_STRICT", txt):
            continue    # an error exit (pool exhausted ...), not a missing-input exit
        n += 1
        if "printf" not in txt or "SKIP" not in txt:
            bad += 1
            print("NOMARKER %s:%d: strict exit 2 without a SKIP line" % (p.split("/")[-1], i + 1))
print("N %d %d" % (n, bad))
PY
) || exit 2
echo "$out" | grep '^NOMARKER' && bad=1
n=$(echo "$out" | sed -n 's/^N \([0-9]*\) .*/\1/p')
[ "${n:-0}" -ge "${T32SM_MIN:-40}" ] || { echo "t32_skip_marker_check: FAIL only ${n:-0} strict exits found (pattern rot?)"; exit 1; }
[ -z "$bad" ] || { echo "t32_skip_marker_check: FAIL"; exit 1; }
[ -n "$T32SM_NOSELF" ] && { echo "t32_skip_marker_check: PASS ($n strict exits print SKIP)"; exit 0; }
# negative cases: the old tmoblk text and a marker-less variant of another oracle must be found
d=$(mktemp -d) || exit 2
trap 'rm -rf "$d"' EXIT
k=0
for m in 's/IQ-bin part: SKIP (no IQ bins/no IQ bins (/' 's/SKIP/skipped/'; do
	rm -f "$d"/*.c; cp "$H"/t32_tmoblk_oracle.c "$H"/t32_ae_oracle.c "$d"/
	sed -i "$m" "$d"/t32_tmoblk_oracle.c "$d"/t32_ae_oracle.c
	if T32SM_DIR=$d T32SM_MIN=1 T32SM_NOSELF=1 sh "$0" "$t" >/dev/null 2>&1; then echo "t32_skip_marker_check: mutant survived: $m"; exit 1; fi
	k=$((k + 1))
done
cp "$H"/t32_tmoblk_oracle.c "$H"/t32_ae_oracle.c "$d"/
T32SM_DIR=$d T32SM_MIN=1 T32SM_NOSELF=1 sh "$0" "$t" >/dev/null 2>&1 || { echo "t32_skip_marker_check: FAIL the unmutated copies are refused"; exit 1; }
echo "t32_skip_marker_check: PASS ($n strict exits print SKIP, $k/$k mutants found)"
