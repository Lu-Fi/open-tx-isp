#!/bin/sh
# t23_core_o.sh OUT.o [SRC.c]: build T23_CORE_O (driver/t23/tx_isp_t23_core.c of THIS tree) with the Kbuild flags of a thingino
# T23 build.  Needs T23_KBUILD_CMD = driver/t23/.tx_isp_t23_core.o.cmd of that build (kernel tree + toolchain still
# present); the kernel tree is taken from T23_KDIR, else from the */build/linux-* path in that file.  openimp #1564
# (same scheme as t40_recovered_o.sh).  SRC.c = a mutated copy (its quote includes resolve in driver/t23).
# T23_CORE_O_CFLAGS: extra compiler flags (e.g. -fno-inline for oracles that trap static helpers).
set -e
OUT=${1:?OUT.o}
case "$OUT" in /*) ;; *) OUT=$(pwd)/$OUT ;; esac
SRC=${2:-}; [ -z "$SRC" ] || case "$SRC" in /*) ;; *) SRC=$(pwd)/$SRC ;; esac
H=$(cd "$(dirname "$0")" && pwd); REPO=$(cd "$H/.." && pwd)
CMD=${T23_KBUILD_CMD:?T23_KBUILD_CMD (driver/t23/.tx_isp_t23_core.o.cmd of a thingino T23 build)}
[ -r "$CMD" ] || { echo "t23_core_o: $CMD not readable" >&2; exit 2; }
FIRST=$(head -1 "$CMD")
OSRC=$(echo "$FIRST" | sed -n 's#^cmd_\(.*\)/driver/t23/tx_isp_t23_core\.o := .*#\1#p')   # build tree as recorded
[ -n "$OSRC" ] || { echo "t23_core_o: unexpected $CMD" >&2; exit 2; }
OROOT=$(dirname "$(dirname "$OSRC")")                       # <build dir> (.../<build dir>/build/open-tx-isp-*)
AROOT=$(cd "$(dirname "$CMD")/../../../.." && pwd)          # where that build dir lives now (relocated copies)
L=$(echo "$FIRST" | sed -e 's/^cmd_[^:]*:= //' -e 's# -Wp,-MD,[^ ]*##' -e 's# -c -o .*##' -e "s#$OSRC#$REPO#g" -e "s#$OROOT#$AROOT#g")
KDIR=${T23_KDIR:-$(echo "$L" | grep -o '/[^ ]*/build/linux-[^/ ]*' | head -1)}
[ -d "$KDIR" ] || { echo "t23_core_o: kernel tree $KDIR not found (set T23_KDIR)" >&2; exit 2; }
cd "$KDIR"
eval "$L -w ${T23_CORE_O_CFLAGS:-} -iquote '$REPO/driver/t23' -c -o '$OUT' '${SRC:-$REPO/driver/t23/tx_isp_t23_core.c}'"
