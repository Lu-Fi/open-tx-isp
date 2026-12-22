#!/bin/sh
# t31_vic_o.sh [--noinline] OUT.o [SRC.c]: build the oracle inputs from THIS tree's driver/t31/tx_isp_vic.c with
# the Kbuild flags of a thingino build: T31_VIC_O (plain), or with --noinline T31_VIC_NOINL_O (plus -fno-inline
# and no IPA return/argument propagation: every callee stays a real call with its own result, so the dispatcher oracles
# can trap it).  Needs T31_KBUILD_CMD = the Kbuild command file
# driver/t31/.tx_isp_vic.o.cmd of any thingino T31 build (kernel tree + toolchain still present); the kernel
# tree is taken from T31_KDIR, else from the */build/linux-* path in that file.  openimp #539, #1717 (copy of t40_recovered_o.sh).
set -e
NOINL=
[ "$1" = --noinline ] && { NOINL="-fno-inline -fno-ipa-cp -fno-ipa-vrp -fno-ipa-bit-cp -fno-ipa-pure-const -fno-ipa-ra -fno-ipa-icf -fno-ipa-sra -fno-ipa-modref"; shift; }
OUT=${1:?OUT.o}
SRC=${2:-}                                                    # optional mutant source (default: this tree)
case "$OUT" in /*) ;; *) OUT=$(pwd)/$OUT ;; esac
H=$(cd "$(dirname "$0")" && pwd); REPO=$(cd "$H/.." && pwd)
CMD=${T31_KBUILD_CMD:?T31_KBUILD_CMD (driver/t31/.tx_isp_vic.o.cmd of a thingino T31 build)}
[ -r "$CMD" ] || { echo "t31_vic_o: $CMD not readable" >&2; exit 2; }
FIRST=$(head -1 "$CMD")
OSRC=$(echo "$FIRST" | sed -n 's#^cmd_\(.*\)/driver/t31/tx_isp_vic\.o := .*#\1#p')   # build tree as recorded
[ -n "$OSRC" ] || { echo "t31_vic_o: unexpected $CMD" >&2; exit 2; }
OROOT=$(dirname "$(dirname "$OSRC")")                       # <build dir> (…/<build dir>/build/open-tx-isp-*)
AROOT=$(cd "$(dirname "$CMD")/../../../.." && pwd)          # where that build dir lives now (relocated copies)
L=$(echo "$FIRST" | sed -e 's/^cmd_[^:]*:= //' -e 's# -Wp,-MD,[^ ]*##' -e 's# -c -o .*##' -e "s#$OSRC#$REPO#g" -e "s#$OROOT#$AROOT#g")
KDIR=${T31_KDIR:-$(echo "$L" | grep -o '/[^ ]*/build/linux-[^/ ]*' | head -1)}
[ -d "$KDIR" ] || { echo "t31_vic_o: kernel tree $KDIR not found (set T31_KDIR)" >&2; exit 2; }
cd "$KDIR"
eval "$L $NOINL -w -iquote '$REPO/driver/t31' -c -o '$OUT' '${SRC:-$REPO/driver/t31/tx_isp_vic.c}'"
