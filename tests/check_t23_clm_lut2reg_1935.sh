#!/bin/sh
# check_t23_clm_lut2reg_1935.sh [--mutate]   (Lu-Fi/openimp#1935)
# T23 clm_lut2reg (driver/t23/tx_isp_t23_core.c) against the stock function (tx-isp-t23.ko 0x3af7c) in Unicorn, no
# stub: tools/ko_emu/oracle_clm_1935_t23.py.  The lift had kept the stock BYTE offsets -2 / -4 (after the pointer
# moved on by 10 bytes) as int16_t indices, so entry 4 of every saturation group was never programmed; the old
# oracle row stubbed the function (tests/t23_oracle_1397.spec CALLS clm_lut2reg:0).
# --mutate: the unchanged tree must pass first; then every mutation is BUILT (tests/t23_core_o.sh) and must make
# the oracle report mismatches.  The first two mutants are the old defect.
# Inputs: T23_OEM_KO, T23_KBUILD_CMD, python3 with unicorn + pyelftools; without them SKIP.
N=check_t23_clm_lut2reg_1935
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); PY=$R/tools/ko_emu/oracle_clm_1935_t23.py
KO=${T23_OEM_KO:-}; F=$R/driver/t23/tx_isp_t23_core.c
# source guard (runs without the vendor module): the second saturation word reads entries 4 and 3 of the group
B=$(awk '/^int32_t clm_lut2reg\(/,/^}/' "$F")
echo "$B" | grep -qF 'uint32_t sv4 = (uint16_t)s_lut[-1] & 0x1ff;' && echo "$B" | grep -qF 'uint32_t s3_high = ((uint16_t)s_lut[-2] & 0x1e0) >> 5;' ||
	{ echo "$N: FAILED (clm_lut2reg: second saturation word is not built from entries 4 and 3)"; exit 1; }
if [ ! -r "$KO" ] || [ ! -r "${T23_KBUILD_CMD:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$N: SKIP (T23_OEM_KO / T23_KBUILD_CMD / python3 unicorn+pyelftools missing; source guard ok)"
	[ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0
fi
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
echo "$N: vendor ko md5 $(md5sum "$KO" | cut -c1-8)"
# always our own object of THIS tree (a cached T23_CORE_O may be older than the source)
( cd "$H" && sh ./t23_core_o.sh "$W/core.o" ) > "$W/b.log" 2>&1 || { tail -5 "$W/b.log"; echo "$N: build failed"; exit 1; }
python3 "$PY" "$KO" "$W/core.o" --n ${N_CLM:-300} > "$W/o.log" 2>&1 || { tail -12 "$W/o.log"; echo "$N: FAILED (differs from the vendor)"; exit 1; }
tail -1 "$W/o.log"
grep -q 'clm_lut2reg: 0 mismatches in [1-9]' "$W/o.log" || { echo "$N: FAILED (oracle did not run)"; exit 1; }
echo "$N: ok (clm_lut2reg equal to the vendor)"
[ $mut = 1 ] || exit 0
k=0; n=0; bad=0; j=0; J=${HO_JOBS:-4}
S='/^int32_t clm_lut2reg(/,/^}/'
mutant1() {	# mutant <label> <sed script>
	sed "$2" "$F" > "$M/tx_isp_t23_core.c"
	if cmp -s "$M/tx_isp_t23_core.c" "$F"; then echo "$N: mutation $1 did not change the source"; return; fi
	( cd "$H" && sh ./t23_core_o.sh "$M/m.o" "$M/tx_isp_t23_core.c" ) > "$M/mb.log" 2>&1 || { echo "$N: mutation $1 does not build"; tail -3 "$M/mb.log"; return; }
	python3 "$PY" "$KO" "$M/m.o" --n 40 > "$M/m.log" 2>&1; rc=$?
	if [ $rc = 1 ] && grep -qE 'clm_lut2reg: [1-9][0-9]* mismatches in ' "$M/m.log"; then
		echo "$N: mutation $1 killed ($(tail -1 "$M/m.log" | sed 's/^oracle_clm_1935_t23 //'))"
	else
		echo "$N: mutation $1 survived or broke the oracle (rc $rc)"; tail -3 "$M/m.log"
	fi
}
mutant() {	# one mutant as a background job, at most $J at a time (each has its own tree copy and object)
	n=$((n + 1)); M=$W/j$n; mkdir -p "$M"
	( mutant1 "$@" ) > "$W/r.$n" 2>&1 &
	j=$((j + 1)); [ $j -lt $J ] || { wait; j=0; }
}
mutant old_sv4_index "${S}s/uint32_t sv4 = (uint16_t)s_lut\[-1\] & 0x1ff;/uint32_t sv4 = (uint16_t)s_lut[-2] \& 0x1ff;/"
mutant old_s3_index "${S}s/uint32_t s3_high = ((uint16_t)s_lut\[-2\] & 0x1e0) >> 5;/uint32_t s3_high = ((uint16_t)s_lut[-4] \& 0x1e0) >> 5;/"
mutant s3_index_next "${S}s/uint32_t s3_high = ((uint16_t)s_lut\[-2\] & 0x1e0) >> 5;/uint32_t s3_high = ((uint16_t)s_lut[-3] \& 0x1e0) >> 5;/"
mutant s3_mask "${S}s/uint32_t s3_high = ((uint16_t)s_lut\[-2\] & 0x1e0) >> 5;/uint32_t s3_high = ((uint16_t)s_lut[-2] \& 0xfe0) >> 5;/"
mutant s3_shift "${S}s/uint32_t s3_high = ((uint16_t)s_lut\[-2\] & 0x1e0) >> 5;/uint32_t s3_high = ((uint16_t)s_lut[-2] \& 0x1e0) >> 4;/"
mutant sv4_shift "${S}s/s_reg\[-1\] = (sv4 << 4) | s3_high;/s_reg[-1] = (sv4 << 5) | s3_high;/"
mutant sv4_mask "${S}s/uint32_t sv4 = (uint16_t)s_lut\[-1\] & 0x1ff;/uint32_t sv4 = (uint16_t)s_lut[-1] \& 0xff;/"
mutant word0_s3 "${S}s/uint32_t s3_hi = (uint16_t)s_lut\[3\] << 0x1b;/uint32_t s3_hi = (uint16_t)s_lut[4] << 0x1b;/"
mutant word0_s1 "${S}s/uint32_t sv1 = (uint16_t)s_lut\[1\] & 0x1ff;/uint32_t sv1 = (uint16_t)s_lut[2] \& 0x1ff;/"
mutant h_word1 "${S}s/result = (h_cursor\[-1\] & 0x70) >> 4;/result = (h_cursor[-2] \& 0x70) >> 4;/"
mutant h_word0_h1 "${S}s/uint32_t h1 = h_cursor\[-4\] & 0x7f;/uint32_t h1 = h_cursor[-3] \& 0x7f;/"
mutant block_step "${S}s/block_offset = (int32_t)((uintptr_t)block_offset + 0x38);/block_offset = (int32_t)((uintptr_t)block_offset + 0x30);/"
wait
i=0; while [ $i -lt $n ]; do i=$((i + 1)); cat "$W/r.$i"; if grep -q "^$N: mutation [a-z0-9_]* killed (" "$W/r.$i"; then k=$((k + 1)); else bad=1; fi; done
[ $bad = 0 ] && [ $k = $n ] && [ $k -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$k source mutations killed"
