#!/bin/sh
# tests/t33_binoracle/cov.sh <block> [N]: the block's oracle run with the vendor branch coverage per function
# (t33_binoracle.py --cov; run.sh proves equality + mutants, this shows which vendor branch directions the states reach).
# Needs T33_OEM_KO and T33_CC like run.sh (T32 blocks: T33_OEM_KO = the vendor tx-isp-t32.ko).
H=$(cd "$(dirname "$0")" && pwd); B=$1; KO=${T33_OEM_KO:-}; CC=${T33_CC:-${T40_CC:-}}
[ -n "$B" ] && [ -r "$H/$B.conf" ] && [ -r "$KO" ] && [ -x "$CC" ] || { echo "usage: T33_OEM_KO=.. T33_CC=.. cov.sh <block> [N]"; exit 2; }
. "$H/$B.conf"
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
printf '%s\n' "$FUNCS" > "$W/spec"
"$H/build_emu.sh" "$CC" "$H/$SRC" "$W/ok.o" || exit 1
python3 "$H/../../tools/ko_emu/t33_binoracle.py" "$KO" "$W/ok.o" "$W/spec" --n "${2:-300}" --cov
