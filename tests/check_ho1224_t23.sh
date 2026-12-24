#!/bin/sh
# check_ho1224_t23.sh [--mutate]   (Lu-Fi/openimp#1820, hand oracle 2026-12-24)
# T23 tiziano_bcsh_hue_intp (driver/t23/tx_isp_t23_core.c): our own helper for the stock hue step inside
# tiziano_bcsh_Tccm_RGBYUV (tx-isp-t23.ko 0x25090..0x252f4); the automatic oracle has no vendor function for it
# (UNGEN) and its caller spec kept the hue fixed, so none of the helper's mutants died.  Here the stock
# tiziano_bcsh_Tccm_RGBYUV and ours (T23_CORE_O) run in Unicorn with every hue 0..255:
# tools/ko_emu/oracle_ho1224_t23.py.  --mutate: the unchanged tree must pass first; then every mutation of the
# helper is BUILT (tests/t23_core_o.sh) and must make the oracle report mismatches.
# Inputs: T23_OEM_KO, T23_CORE_O, T23_KBUILD_CMD (--mutate), python3 with unicorn + pyelftools; without them SKIP.
N=check_ho1224_t23
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); PY=$R/tools/ko_emu/oracle_ho1224_t23.py
KO=${T23_OEM_KO:-}; F=$R/driver/t23/tx_isp_t23_core.c
if [ ! -r "$KO" ] || [ ! -r "${T23_KBUILD_CMD:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T23_OEM_KO / T23_KBUILD_CMD / python3 unicorn+pyelftools missing)"
	[ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
echo "$N: vendor ko md5 $(md5sum "$KO" | cut -c1-8)"
# always our own object of THIS tree (a cached T23_CORE_O may be older than the source)
( cd "$H" && sh ./t23_core_o.sh "$W/core.o" ) > "$W/b.log" 2>&1 || { tail -5 "$W/b.log"; echo "$N: build failed"; exit 1; }
python3 "$PY" hue "$KO" "$W/core.o" --n ${N_HUE:-4000} > "$W/o.log" 2>&1 || { tail -12 "$W/o.log"; echo "$N: FAILED (differs from the vendor)"; exit 1; }
tail -1 "$W/o.log"
grep -q 'tiziano_bcsh_hue_intp: 0 mismatches in [1-9]' "$W/o.log" || { echo "$N: FAILED (oracle did not run)"; exit 1; }
echo "$N: ok (1 function equal to the vendor)"
[ $mut = 1 ] || exit 0
k=0; n=0; bad=0; j=0; J=${HO_JOBS:-4}
S='/^static uint32_t tiziano_bcsh_hue_intp/,/^}/'
mutant1() {	# mutant <label> <sed script>
	sed "$2" "$F" > "$M/tx_isp_t23_core.c"
	if cmp -s "$M/tx_isp_t23_core.c" "$F"; then echo "$N: mutation $1 did not change the source"; return; fi
	( cd "$H" && sh ./t23_core_o.sh "$M/m.o" "$M/tx_isp_t23_core.c" ) > "$M/mb.log" 2>&1 || { echo "$N: mutation $1 does not build"; tail -3 "$M/mb.log"; return; }
	python3 "$PY" hue "$KO" "$M/m.o" --n 600 > "$M/m.log" 2>&1; rc=$?
	if [ $rc = 1 ] && grep -qE 'tiziano_bcsh_hue_intp: [1-9][0-9]* mismatches in ' "$M/m.log"; then
		echo "$N: mutation $1 killed ($(tail -1 "$M/m.log" | sed 's/^oracle_ho1224_t23 //'))"
	else
		echo "$N: mutation $1 survived or broke the oracle (rc $rc)"; tail -3 "$M/m.log"
	fi
}
mutant() {	# one mutant as a background job, at most $J at a time (each has its own tree copy and object)
	n=$((n + 1)); M=$W/j$n; mkdir -p "$M"
	( mutant1 "$@" ) > "$W/r.$n" 2>&1 &
	j=$((j + 1)); [ $j -lt $J ] || { wait; j=0; }
}
mutant dist_side "${S}s/uint32_t dist = hue >= idx\[k\] ? hue - idx\[k\] : idx\[k\] - hue;/uint32_t dist = hue < idx[k] ? hue - idx[k] : idx[k] - hue;/"
mutant span_node "${S}s/uint32_t span = idx\[k + 1\] >= idx\[k\] ? idx\[k + 1\] - idx\[k\] :/uint32_t span = idx[k + 1] >= idx[k] ? idx[k + 1] - idx[k] + 1 :/"
mutant falling_step "${S}s/\t\treturn v\[k\] - dist \* (v\[k\] - v\[k + 1\]) \/ span;/\t\treturn v[k] + dist * (v[k] - v[k + 1]) \/ span;/"
mutant rising_step "${S}s/\treturn v\[k\] + dist \* (v\[k + 1\] - v\[k\]) \/ span;/\treturn v[k] - dist * (v[k + 1] - v[k]) \/ span;/"
mutant next_node "${S}s/\tif (v\[k + 1\] < v\[k\])/\tif (v[k + 2] < v[k])/"
mutant div_order "${S}s/\treturn v\[k\] + dist \* (v\[k + 1\] - v\[k\]) \/ span;/\treturn v[k] + dist * ((v[k + 1] - v[k]) \/ span);/"
wait
i=0; while [ $i -lt $n ]; do i=$((i + 1)); cat "$W/r.$i"; if grep -q "^$N: mutation [a-z0-9_]* killed (" "$W/r.$i"; then k=$((k + 1)); else bad=1; fi; ! grep -q "is not seen through the forwarder" "$W/r.$i" || bad=1; done
[ $bad = 0 ] && [ $k = $n ] && [ $k -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$k source mutations killed"
