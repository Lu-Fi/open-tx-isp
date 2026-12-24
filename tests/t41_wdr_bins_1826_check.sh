#!/bin/sh
# t41_wdr_bins_1826_check.sh (openimp #1826): oracle_t41_wdr_fusion_1407 without SDK tuning bins = missing input
# (rc 75 -> wrapper SKIP marker, strict = red), never a coverage FAIL. Runs before any ko is read: no vendor input needed.
H=$(cd "$(dirname "$0")" && pwd); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; f=0
python3 "$H/../tools/ko_emu/oracle_t41_wdr_fusion_1407.py" /nonexistent.ko /nonexistent.o --bins "$T" > "$T/o" 2>&1; rc=$?
[ $rc = 75 ] && grep -q 'SKIP (T41_BINS missing' "$T/o" || { echo "t41_wdr_bins_1826_check: FAIL no-bins rc $rc: $(head -c 200 "$T/o")"; f=1; }
grep -q 'sys.exit(1 if bad or miss else 0)' "$H/../tools/ko_emu/oracle_t41_wdr_fusion_1407.py" || { echo "t41_wdr_bins_1826_check: FAIL real-mismatch exit path changed"; f=1; }
grep -q 'if \[ $rc = 75 \]' "$H/t41_wdr_fusion_1407_oracle.sh" || { echo "t41_wdr_bins_1826_check: FAIL wrapper does not map rc 75"; f=1; }
[ $f = 0 ] && echo "t41_wdr_bins_1826_check: ok"; exit $f
