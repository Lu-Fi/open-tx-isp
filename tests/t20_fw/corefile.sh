#!/bin/sh
# corefile.sh [driver/t20 dir] [output]: the theme files of the T10/T20 ISP core of the SDK (list: driver/t20/core/core.c)
# joined into one C file, for tests that read or cut out a function by its name.  Prints the path of the file.
set -e
h=$(cd "$(dirname "$0")" && pwd)
d=${1:-$h/../../driver/t20}
o=${2:-$h/build/corefile.c}
mkdir -p "$(dirname "$o")"
t=$o.$$
trap 'rm -f "$t"' EXIT
if [ -f "$d/core/core.c" ]; then
	sed 's/^T20_CORE_FN /extern /' "$d/core/int.h" > "$t"
	for f in $(sed -n 's/^#include "\(.*\.c\)"$/\1/p' "$d/core/core.c"); do
		grep -v '^#include "int.h"$' "$d/core/$f" | sed 's/^T20_CORE_FN /static /' >> "$t"
	done
else # a tree from before the split
	cat "$d/sdk/source/apical-isp/tx-isp-core.c" "$d/sdk/source/apical-isp/tx-isp-core-tuning.c" > "$t"
fi
cmp -s "$t" "$o" || mv "$t" "$o"
echo "$o"
