#!/bin/sh
# T40 tisp_wdr_interplate (driver/t40/tx_isp_t40_recovered.c) against the vendor tx-isp-t40.ko instructions in Unicorn
# (openimp #1043): identical result for every input with x1 != x0, y0 for x1 == x0, one-token mutants detected.
# Needs T40_OEM_KO, T40_CC and python3 unicorn + pyelftools, else SKIP (like the other T40 oracles).
HERE=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -x "${T40_CC:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
  echo "t40_wdr_interplate_oracle: SKIP (T40_OEM_KO / T40_CC / python3 unicorn+pyelftools missing)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0; fi
python3 "$HERE/t40_wdr/wdr_interplate_oracle.py" "$T40_OEM_KO" "$T40_CC" "$HERE/../driver/t40/tx_isp_t40_recovered.c" --n "${N:-20000}" --mutants
