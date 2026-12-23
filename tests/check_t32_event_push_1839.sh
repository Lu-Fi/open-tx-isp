#!/bin/sh
# openimp #1839: t32_event_push_1839.c must pass on driver/t32 and fail on a copy of tx_isp_t32_event.h without the
# NULL node test (vendor tisp_event_push 0x28e7c).
H=$(cd "$(dirname "$0")" && pwd)
D=$H/../driver/t32
W=$(mktemp -d) || exit 1
trap 'rm -rf -- "$W"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Werror -I"$D" -o "$W/t" "$H/t32_event_push_1839.c" || { echo "t32_event_push_1839: FAIL build"; exit 1; }
"$W/t" || exit 1
mkdir "$W/d" && cp "$D/tx_isp_t32_event.h" "$W/d/"
python3 - "$W/d/tx_isp_t32_event.h" <<'PY' || { echo "t32_event_push_1839: mutant text not found once"; exit 1; }
import sys
p = sys.argv[1]; t = open(p).read(); a = '\tif (!n) {\t/* channel never initialised'
if t.count(a) != 1: sys.exit(1)
open(p, 'w').write(t.replace(a, '\tif (0) {\t/* channel never initialised', 1))
PY
$CC -O1 -Wall -Werror -I"$W/d" -o "$W/m" "$H/t32_event_push_1839.c" || { echo "t32_event_push_1839: mutant does not build"; exit 1; }
# the mutant dereferences NULL: the test's SIGSEGV handler turns it into exit 1
if "$W/m" > /dev/null 2>&1; then echo "t32_event_push_1839: mutant NOT detected"; exit 1; fi
echo "t32_event_push_1839: 1 mutant detected, PASS"
