#!/bin/sh
# T31 self oracle (openimp #539): selfrun.sh <block>   e.g. selfrun.sh ae0tune
# A restructuring that is not bit-exact (a big function split into helpers) is proven against the tree before it:
# tests/t31_binoracle/<block>.c is built for mipsel twice, with the functions of EXTRACT taken from driver/t31 of
# SELF_BASE (git revision, the "old" object) and of the current tree ("new"); tools/ko_emu/t33_binoracle.py runs both
# in Unicorn on the generated inputs of FUNCS and compares return values, pointer buffers, CALLS and GLOBALs.
# COVER names functions of the old object whose branch coverage (both directions of every conditional branch) must
# reach COVER_MIN percent; then every mutation of MUTATIONS (applied to the new tree) must be detected.
# Needs T31_CC (else T33_CC, T40_CC: a mipsel-linux-gcc), python3 unicorn + pyelftools and a git checkout that has
# SELF_BASE; SKIP (exit 0) without them, an error with T40_ORACLE_STRICT=1.  No vendor module needed.
H=$(cd "$(dirname "$0")" && pwd); B=$1; R=$H/../..
CC=${T31_CC:-${T33_CC:-${T40_CC:-}}}
[ -n "$B" ] && [ -r "$H/$B.conf" ] || { echo "usage: selfrun.sh <block> (tests/t31_binoracle/<block>.conf)"; exit 2; }
. "$H/$B.conf"
if [ ! -x "$CC" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null || ! git -C "$R" cat-file -e "${SELF_BASE:-none}^{commit}" 2>/dev/null; then
	echo "t31_selforacle $B: SKIP (T31_CC / python3 unicorn+pyelftools / git revision ${SELF_BASE:-?} missing)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
python3 "$H/../t33_binoracle/proof_audit.py" --mutation-conf "$H/$B.conf" >&2 || { echo "t31_selforacle $B: FAIL mutation guard"; exit 1; }
W=${SELF_KEEP:-$(mktemp -d)}; [ -n "$SELF_KEEP" ] || trap 'rm -rf "$W"' EXIT
printf '%s\n' "$FUNCS" > "$W/spec"
PY="python3 $R/tools/ko_emu/t33_binoracle.py"
# tree DIR [REV]: driver/t31 + driver/include of REV (else the work tree) with kernel header shims and t31_extract.h
tree() {
	mkdir -p "$1"
	if [ -n "$2" ]; then git -C "$R" archive "$2" driver/t31 driver/include | tar -x -C "$1" || return 1
	else mkdir -p "$1/driver" && cp -r "$R/driver/t31" "$R/driver/include" "$1/driver/"; fi
	# driver/common (shared headers such as tx_isp_ae_speed.h, openimp #1104) from the work tree on both sides: an old
	# revision without it builds the same wrapper (guard after the #1104 hook broke this oracle, openimp #1126)
	[ -d "$1/driver/common" ] || cp -r "$R/driver/common" "$1/driver/" || return 1
	mkdir -p "$1/driver/t31/linux"
	printf '%s\n' '#include <stdint.h>' 'typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;' \
		'typedef int32_t s32; typedef int64_t s64;' > "$1/driver/t31/linux/types.h"
	printf '%s\n' 'static inline u64 div64_u64(u64 a, u64 b) { return a / b; }' > "$1/driver/t31/linux/math64.h"
}
ext() { python3 "$H/extract.py" "$1/driver/t31/${EXTRACT%% *}" "$1/driver/t31/t31_extract.h" ${EXTRACT#* }; }
build() { "$H/../t33_binoracle/build_emu.sh" "$CC" "$H/$SRC" "$2" "$1/driver/t31"; }
tree "$W/old" "$SELF_BASE" || { echo "t31_selforacle $B: FAIL tree old ($SELF_BASE)"; exit 1; }
# BASE_PATCH (openimp #1928): a change of the tested function made on purpose after SELF_BASE and proven against the
# VENDOR module by the make target BASE_PATCH_PROOF is applied to the old tree, so the block keeps proving the rest of
# the function unchanged.  The patch must apply exactly (no fuzz) and the proof target must exist in tests/Makefile.
if [ -n "${BASE_PATCH:-}" ]; then
	[ -n "${BASE_PATCH_PROOF:-}" ] && grep -q "^$BASE_PATCH_PROOF:" "$H/../Makefile" || { echo "t31_selforacle $B: FAIL BASE_PATCH needs BASE_PATCH_PROOF = a vendor-oracle make target"; exit 1; }
	# git apply takes no fuzz; the ceiling keeps it off any repository above $W, the checksum catches a silently skipped patch
	sum0=$(find "$W/old" -type f -exec cksum {} + | sort | cksum)
	GIT_CEILING_DIRECTORIES="$W" git -c apply.ignoreWhitespace=no -c apply.whitespace=nowarn -C "$W/old" apply -p1 - < "$H/$BASE_PATCH" &&
		[ "$(find "$W/old" -type f -exec cksum {} + | sort | cksum)" != "$sum0" ] || { echo "t31_selforacle $B: FAIL $BASE_PATCH does not apply to $SELF_BASE"; exit 1; }
fi
ext "$W/old" && build "$W/old" "$W/old.o" || { echo "t31_selforacle $B: FAIL build old ($SELF_BASE)"; exit 1; }
tree "$W/new" && ext "$W/new" && build "$W/new" "$W/new.o" || { echo "t31_selforacle $B: FAIL build new"; exit 1; }
# BUILD_ONLY=1 (openimp #1573, target t31_oracle_build_check): stop after both builds (catches wrappers rotted by driver edits)
[ -z "${BUILD_ONLY:-}" ] || { echo "t31_selforacle $B: build check OK"; exit 0; }
$PY "$W/old.o" "$W/new.o" "$W/spec" --n "${N:-2000}" ${COVER:+--cover "$COVER"} > "$W/out" 2>&1; rc=$?
cat "$W/out"; [ $rc = 0 ] || { echo "t31_selforacle $B: FAIL"; exit 1; }
if [ -n "$COVER" ]; then
	awk -v min="${COVER_MIN:-90}" '/^coverage /{ n++; p = $6; gsub(/[(]/, "", p); if (p + 0 < min) bad = bad " " $2 }
		END { if (n == 0) { print "no coverage line"; exit 1 } if (bad != "") { print "coverage below " min " %:" bad; exit 1 } }' "$W/out" ||
		{ echo "t31_selforacle $B: FAIL coverage (weak proof)"; exit 1; }
fi
NM=0; NF=0; i=0
printf '%s\n' "$MUTATIONS" | grep . > "$W/muts" || true
while IFS= read -r m; do
	i=$((i + 1)); rm -rf "$W/m"; tree "$W/m" || exit 1
	python3 - "$m" "$W/m/driver/t31" <<'PY' || { echo "t31_selforacle $B: mutation $i text not found: $m"; exit 1; }
import sys
f, a, b = sys.argv[1].split('|', 2); p = sys.argv[2] + '/' + f; t = open(p).read()
if a not in t: sys.exit(1)
open(p, 'w').write(t.replace(a, b, 1))
PY
	ext "$W/m" || { echo "t31_selforacle $B: mutation $i: extract failed: $m"; exit 1; }
	# openimp #1864: a mutation whose text matched outside the extracted functions tests nothing of this block
	if cmp -s "$W/m/driver/t31/t31_extract.h" "$W/new/driver/t31/t31_extract.h"; then
		echo "t31_selforacle $B: FAIL mutation $i does not change the extracted code (text matched elsewhere): $m"; exit 1
	fi
	build "$W/m" "$W/m.o" 2>/dev/null || { echo "t31_selforacle $B: mutation $i does not build: $m"; exit 1; }
	if $PY "$W/old.o" "$W/m.o" "$W/spec" --n "${MUT_N:-400}" > /dev/null; then echo "t31_selforacle $B: mutation $i NOT detected: $m"; NF=$((NF + 1)); else NM=$((NM + 1)); fi
done < "$W/muts"
echo "t31_selforacle $B: mutations $NM detected, $NF not detected"
[ $((NM + NF)) -gt 0 ] || { echo "t31_selforacle $B: FAIL 0 mutations ran"; exit 1; }
[ $NF = 0 ] || exit 1
echo "t31_selforacle $B: PASS"
