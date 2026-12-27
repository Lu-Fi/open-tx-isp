#!/bin/sh
# t40_recovered_o.sh [--noinline|--datasections] OUT.o: (SRC=<file> builds that copy, e.g. a mutant) build the oracle inputs from THIS tree's driver/t40/tx_isp_t40_recovered.c with
# the Kbuild flags of a thingino build: T40_RECOVERED_O (plain), or with --noinline T40_RECOVERED_NOINL_O (plus -fno-inline
# and no IPA return/argument propagation: every callee stays a real call with its own result, so the dispatcher oracles
# can trap it; TX_ISP_T40_CSC_LIFT keeps the lifted CSC / CCM path in for them).  Needs T40_KBUILD_CMD = the Kbuild command file
# driver/t40/.tx_isp_t40_recovered.o.cmd of any thingino T40 build (kernel tree + toolchain still present); the kernel
# tree is taken from T40_KDIR, else from the */build/linux-* path in that file.  openimp #539.
set -e
NOINL=
[ "$1" = --noinline ] && { NOINL="-DTX_ISP_T40_CSC_LIFT -fno-inline -fno-ipa-cp -fno-ipa-vrp -fno-ipa-bit-cp -fno-ipa-pure-const -fno-ipa-ra -fno-ipa-icf -fno-ipa-sra -fno-ipa-modref"; shift; }
# one section per object, no anchors: every relocation names its object (tests/t40_ram_2505.sh)
[ "$1" = --datasections ] && { NOINL="-DTX_ISP_T40_CSC_LIFT -fdata-sections -fno-section-anchors"; shift; }
OUT=${1:?OUT.o}
case "$OUT" in /*) ;; *) OUT=$(pwd)/$OUT ;; esac
H=$(cd "$(dirname "$0")" && pwd); REPO=$(cd "$H/.." && pwd)
CMD=${T40_KBUILD_CMD:?T40_KBUILD_CMD (driver/t40/.tx_isp_t40_recovered.o.cmd of a thingino T40 build)}
[ -r "$CMD" ] || { echo "t40_recovered_o: $CMD not readable" >&2; exit 2; }
FIRST=$(head -1 "$CMD")
OSRC=$(echo "$FIRST" | sed -n 's#^cmd_\(.*\)/driver/t40/tx_isp_t40_recovered\.o := .*#\1#p')   # build tree as recorded
[ -n "$OSRC" ] || { echo "t40_recovered_o: unexpected $CMD" >&2; exit 2; }
OROOT=$(dirname "$(dirname "$OSRC")")                       # <build dir> (…/<build dir>/build/open-tx-isp-*)
AROOT=$(cd "$(dirname "$CMD")/../../../.." && pwd)          # where that build dir lives now (relocated copies)
L=$(echo "$FIRST" | sed -e 's/^cmd_[^:]*:= //' -e 's# -Wp,-MD,[^ ]*##' -e 's# -c -o .*##' -e "s#$OSRC#$REPO#g" -e "s#$OROOT#$AROOT#g")
KDIR=${T40_KDIR:-$(echo "$L" | grep -o '/[^ ]*/build/linux-[^/ ]*' | head -1)}
[ -d "$KDIR" ] || { echo "t40_recovered_o: kernel tree $KDIR not found (set T40_KDIR)" >&2; exit 2; }
cd "$KDIR"
eval "$L $NOINL -w -iquote '$REPO/driver/t40' -c -o '$OUT' '${SRC:-$REPO/driver/t40/tx_isp_t40_recovered.c}'"
