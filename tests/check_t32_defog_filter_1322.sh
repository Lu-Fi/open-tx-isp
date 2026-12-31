#!/bin/sh
# check_t32_defog_filter_1322.sh [driver]   (Lu-Fi/openimp#1322)
# The T32 / T33 defog 3 x 3 / 5 x 5 grid filter (t32_defog_img_filter, driver/t32/tx_isp_t32_defog.h) clamps its
# window to the grid once per cell like the vendor tisp_defog_img_filter25 (T33 0x68f78: clamp 0x68ff4-0x69020,
# unchecked 10 instruction tap loop 0x69054-0x69078) instead of checking every tap (+59k instructions per T33 frame,
# 1.32 x the vendor's defog soft path).  Checks: (1) host build against the plain per-tap reference
# (tests/t33_defogcost/filter_host.c, 4000 cases incl. edge kernels), (2) source: no bounds test inside the tap loop.
# Without an argument it also checks itself: every mutation of a copy of the header must be reported.
# The vendor instruction / output proof is tests/t33_defogcost_host.sh (needs the vendor modules).
d=${1:-$(dirname "$0")/../driver}
h=$(cd "$(dirname "$0")" && pwd)
[ -f "$d/t32/tx_isp_t32_defog.h" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
CC=${HOSTCC:-cc}
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
run() {		# run <driver dir>: prints the findings, returns their number
	D=$1; n=0
	if ! $CC -O2 -Wall -I"$D/t32" "$h/t33_defogcost/filter_host.c" -o "$T/f" 2> "$T/cc.log"; then
		cat "$T/cc.log"; echo "check_t32_defog_filter: host build failed"; return 1
	fi
	"$T/f" > "$T/f.log" || { cat "$T/f.log"; n=$((n + 1)); }
	awk '/^static inline void t32_defog_img_filter\(/ {p=1} p {print} p && /^}/ {exit}' "$D/t32/tx_isp_t32_defog.h" > "$T/body"
	grep -q 'for (dc = dc0; dc <= dc1; dc++)' "$T/body" || { echo "check_t32_defog_filter: tap loop not over the clamped window"; n=$((n + 1)); }
	if awk '/for \(dr = dr0;/ {p=1} p' "$T/body" | grep -q 'continue\|> 9\|> 17\|< 0'; then
		echo "check_t32_defog_filter: bounds test inside the tap loop (vendor clamps once per cell)"; n=$((n + 1))
	fi
	return $n
}
run "$d"; fail=$?
if [ -z "$1" ] && [ $fail = 0 ]; then
	m=0; miss=0
	while IFS='|' read -r from to; do
		[ -n "$from" ] || continue
		m=$((m + 1)); rm -rf "$T/d"; mkdir -p "$T/d/t32"; cp "$d"/t32/*.h "$T/d/t32/"
		python3 - "$from" "$to" "$T/d/t32/tx_isp_t32_defog.h" <<'PY' || { echo "check_t32_defog_filter: mutation $m did not apply: $from"; miss=$((miss + 1)); continue; }
import sys
a, b, p = sys.argv[1:4]; t = open(p).read()
if a not in t: sys.exit(1)
open(p, "w").write(t.replace(a, b, 1))
PY
		run "$T/d" > /dev/null && { echo "check_t32_defog_filter: mutation $m NOT detected: $from => $to"; miss=$((miss + 1)); }
	done <<'MUT'
dr1 = r + rad > 9 ? 9 - r : rad|dr1 = r + rad > 9 ? 8 - r : rad
dr0 = r < rad ? -r : -rad|dr0 = r < rad ? 1 - r : -rad
dc1 = c + rad > 17 ? 17 - c : rad|dc1 = c + rad > 16 ? 16 - c : rad
dc0 = c < rad ? -c : -rad|dc0 = c < rad ? -c : 1 - rad
sum += (u32)p[dc] * w[dc];|{ if (c + dc > 17) continue; sum += (u32)p[dc] * w[dc]; }
for (dr = dr0; dr <= dr1; dr++, p += 18, w += kw)|for (dr = dr0; dr <= dr1; dr++, p += 18, w += kw) if (r + dr < 0) continue; else
for (dc = dc0; dc <= dc1; dc++)|for (dc = -rad; dc <= rad; dc++)
if (c <= rad|if (c < rad
w += kw)|w += kw - 1)
MUT
	echo "check_t32_defog_filter: $m mutations, $miss not detected"
	[ $miss = 0 ] || fail=1
fi
[ $fail = 0 ] && echo "check_t32_defog_filter: ok" || echo "check_t32_defog_filter: FAIL"
[ $fail = 0 ]
