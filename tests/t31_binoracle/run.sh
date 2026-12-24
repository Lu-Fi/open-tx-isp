#!/bin/sh
# T31 binary oracle runner (openimp #533; harness of tests/t33_binoracle): run.sh <block>   e.g. run.sh leaf
# Builds tests/t31_binoracle/<block>.c (our driver C with the vendor calling convention) for mipsel, runs it and the
# vendor tx-isp-t31.ko functions of <block>.conf (FUNCS) in Unicorn (tools/ko_emu/t33_binoracle.py) and compares
# return values, pointer buffers and listed globals; then every one-token mutation of MUTATIONS must be detected.
# Needs T31_OEM_KO (vendor module, local only), T31_CC (else T33_CC, T40_CC: a mipsel-linux-gcc) and python3 unicorn +
# pyelftools; SKIP (exit 0) without them, an error with T40_ORACLE_STRICT=1.  N = cases per function (default 2000).
H=$(cd "$(dirname "$0")" && pwd); B=$1
KO=${T31_OEM_KO:-}; CC=${T31_CC:-${T33_CC:-${T40_CC:-}}}
[ -n "$B" ] && [ -r "$H/$B.conf" ] || { echo "usage: run.sh <block> (tests/t31_binoracle/<block>.conf)"; exit 2; }
# BUILD_ONLY=1 (openimp #1573, target t31_oracle_build_check): only build the block against the current driver/t31 and
# check that every MUTATIONS text is still there (no vendor module, no Unicorn): catches oracles rotted by driver edits.
if [ -n "${BUILD_ONLY:-}" ]; then KO=${KO:-none}; [ -x "$CC" ] || { echo "t31_binoracle $B: SKIP build check (no T31_CC)"; exit 0; }
elif [ ! -r "$KO" ] || [ ! -x "$CC" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t31_binoracle $B: SKIP (T31_OEM_KO / T31_CC / python3 unicorn+pyelftools missing)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
python3 "$H/../t33_binoracle/proof_audit.py" --mutation-conf "$H/$B.conf" >&2 || { echo "t31_binoracle $B: FAIL mutation guard (0 mutations or a stray quote in MUTATIONS)"; exit 1; }
. "$H/$B.conf"
# openimp #1573: NAME@addr pins a vendor local to one ko build (adralgo ev_now@1db1c matched only 86b9235f, not the stock
# b5ba5fa8 of oracle_env.sh); address duplicate locals as UNIQUE_SYM+OFF instead
if printf '%s\n' "$FUNCS" | grep -qE '^GLOBAL [A-Za-z_0-9]+@[0-9a-fx]+ '; then
	echo "t31_binoracle $B: FAIL GLOBAL NAME@addr is vendor-build specific, use UNIQUE_SYM+OFF (openimp #1573)"; exit 1
fi
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
printf '%s\n' "$FUNCS" > "$W/spec"
PY="python3 $H/../../tools/ko_emu/t33_binoracle.py"
# EXTRACT='file.c FUNC ..' (optional): the static FUNCs of driver/t31/file.c are copied into t31_extract.h of the build
# directory (tests/t31_binoracle/extract.py), so code that lives in a .c is tested; MUTATIONS may then name file.c
ext() { [ -z "${EXTRACT:-}" ] || python3 "$H/extract.py" "$1/${EXTRACT%% *}" "$1/t31_extract.h" ${EXTRACT#* }; }
DIR=$H/../../driver/t31
if [ -n "${EXTRACT:-}" ]; then
	DIR=$W/x; mkdir -p "$DIR"; cp "$H"/../../driver/t31/*.h "$H/../../driver/t31/${EXTRACT%% *}" "$DIR/"; ext "$DIR" || exit 1
fi
"$H/../t33_binoracle/build_emu.sh" "$CC" "$H/$SRC" "$W/ok.o" "$DIR" || { echo "t31_binoracle $B: FAIL build"; exit 1; }
if [ -n "${BUILD_ONLY:-}" ]; then
	printf '%s\n' "$MUTATIONS" | grep . | python3 -c '
import sys
d = sys.argv[1]; bad = 0
for m in sys.stdin.read().splitlines():
    f, a, _b = m.split("|", 2); f = f.split("#")[0]
    if a not in open(d + "/" + f).read(): print("mutation text not found: " + m); bad = 1
sys.exit(bad)' "$DIR" || { echo "t31_binoracle $B: FAIL build check (mutation text)"; exit 1; }
	echo "t31_binoracle $B: build check OK"; exit 0
fi
$PY "$KO" "$W/ok.o" "$W/spec" --n "${N:-2000}" || { echo "t31_binoracle $B: FAIL"; exit 1; }
NM=0; NF=0; i=0
printf '%s\n' "$MUTATIONS" | grep . > "$W/muts" || true
while IFS= read -r m; do
	i=$((i + 1)); rm -rf "$W/d"; mkdir -p "$W/d"; cp "$H"/../../driver/t31/*.h "$W/d/"
	[ -z "${EXTRACT:-}" ] || cp "$H/../../driver/t31/${EXTRACT%% *}" "$W/d/"
	python3 - "$m" "$W/d" <<'PY' || { echo "t31_binoracle $B: mutation $i text not found: $m"; exit 1; }
import sys
f, a, b = sys.argv[1].split('|', 2); n = 1
if '#' in f: f, n = f.split('#'); n = int(n)          # file.c#N: the N-th occurrence (the text also occurs in other functions)
p = sys.argv[2] + '/' + f; t = open(p).read()
i = -1
for _ in range(n):
    i = t.find(a, i + 1)
    if i < 0: sys.exit(1)
open(p, 'w').write(t[:i] + b + t[i + len(a):])
PY
	ext "$W/d" || exit 1
	# openimp #1864: a mutation whose text matched outside the extracted functions tests nothing of this block
	mf=${m%%|*}; mf=${mf%%#*}   # only mutations of the EXTRACT file itself (a .h mutation is compiled directly)
	if [ -n "${EXTRACT:-}" ] && [ "$mf" = "${EXTRACT%% *}" ] && cmp -s "$W/d/t31_extract.h" "$DIR/t31_extract.h"; then
		echo "t31_binoracle $B: FAIL mutation $i does not change the extracted code (text matched elsewhere in ${EXTRACT%% *}; use file.c#N): $m"; exit 1
	fi
	"$H/../t33_binoracle/build_emu.sh" "$CC" "$H/$SRC" "$W/m.o" "$W/d" 2>/dev/null || { echo "t31_binoracle $B: mutation $i does not build: $m"; exit 1; }
	if $PY "$KO" "$W/m.o" "$W/spec" --n "${MUT_N:-400}" > /dev/null; then echo "t31_binoracle $B: mutation $i NOT detected: $m"; NF=$((NF + 1)); else NM=$((NM + 1)); fi
done < "$W/muts"
echo "t31_binoracle $B: mutations $NM detected, $NF not detected"
echo "t31_binoracle $B: $NM/$((NM + NF)) mutations killed"   # the form tests/hand_oracle_allow.tsv guards are read by
[ $((NM + NF)) -gt 0 ] || { echo "t31_binoracle $B: FAIL 0 mutations ran (a block with no mutation proves nothing; check MUTATIONS quoting, openimp #99)"; exit 1; }
[ $NF = 0 ] || exit 1
echo "t31_binoracle $B: PASS"
