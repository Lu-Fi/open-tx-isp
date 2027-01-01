#!/bin/sh
# openimp #2742: tests/macro_redef.sh (run on every source by build_local.sh) finds a macro with two values although the
# driver builds with -w, and the T32 colour space switch reaches the BCSH start (its default 0 was taken before).
cd "$(dirname "$0")" || exit 2
N=macro_redef
T=$(mktemp -d) || exit 2; trap 'rm -rf $T' EXIT
mkdir $T/driver
chk() { sh ./macro_redef.sh gcc -w -Werror "-DQ(s)=#s" $T/driver/a.c > $T/out 2>&1; }
printf '#ifndef A\n#define A 0\n#endif\nint f(void) { return A; }\n' > $T/driver/h.h
printf '#define A 1\n#include "h.h"\n' > $T/driver/a.c
chk || { echo "$N: FAIL, a value set before its default is refused"; cat $T/out; exit 1; }
printf '#include "h.h"\n#define A 1\n' > $T/driver/a.c
chk && { echo "$N: FAIL, a value set after its default is not noticed"; exit 1; }
grep -q "'A' redefined" $T/out || { echo "$N: FAIL, the name is missing"; cat $T/out; exit 1; }
printf '#define A 1\n#define A 1\n' > $T/driver/a.c
chk || { echo "$N: FAIL, the same value twice is refused"; exit 1; }
printf '#include "none.h"\n' > $T/driver/a.c
chk && { echo "$N: FAIL, a missing header passes"; exit 1; }
grep -q 'CHECK="sh $HERE/tests/macro_redef.sh' ../build_local.sh || { echo "$N: FAIL, build_local.sh does not run the check"; exit 1; }
awk '/^#define T32_CSC_BIN_MODE/ {d = NR} /^#include "tx_isp_t3[23]_bcsh.h"/ && !i {i = NR} END {exit !(d && i && d < i)}' \
	${T32_HW:-../driver/t32/tx_isp_t32_hw.c} || { echo "$N: FAIL, T32: csc_bin_mode does not reach the BCSH start"; exit 1; }
echo "$N: OK"
