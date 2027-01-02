#!/bin/sh
# onefile.sh [driver/t20 dir] [output]: the units of the T10/T20 Apical firmware (list: fw_all.c) joined into one C file, for
# tests that read or cut out a function by its name.  Prints the path of the file (default: build/onefile.c, replaced in one step).
set -e
h=$(cd "$(dirname "$0")" && pwd)
d=${1:-$h/../../driver/t20}
o=${2:-$h/build/onefile.c}
mkdir -p "$(dirname "$o")"
t=$o.$$
trap 'rm -f "$t"' EXIT
l=$(sed -n 's|^#include "../../driver/t20/\(.*\)"$|\1|p' "$h/fw_all.c")
if [ -f "$d/tx_isp_t20_int.h" ]; then
	# the header of each topic in its place
	awk -v d="$d" '/^#include "tx_isp_t20_[a-z]+\.h"$/ { f = $2; gsub(/"/, "", f)
		if (f !~ /_(int|kernel|fsm)\.h$/) { while ((getline l < (d "/" f)) > 0) print l; next } } { print }' "$d/tx_isp_t20_int.h" |
		sed 's/^T20_FW_FN /extern /' > "$t"
	for f in $l; do grep -v '^#include "tx_isp_t20_int.h"$' "$d/$f" | sed 's/^T20_FW_FN /static /' >> "$t"; done
else
	cat "$d/tx_isp_t20_firmware.c" > "$t" # a tree from before the split
fi
cmp -s "$t" "$o" || mv "$t" "$o"
echo "$o"
