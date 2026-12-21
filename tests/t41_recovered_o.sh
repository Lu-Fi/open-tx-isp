#!/bin/sh
# t41_recovered_o.sh [--noinline] OUT.o: build the oracle inputs from THIS tree's driver/t41/tx_isp_t41_recovered.c with
# the Kbuild flags of a thingino build: T41_RECOVERED_O (plain), or with --noinline T41_RECOVERED_NOINL_O (plus -fno-inline
# and no IPA return/argument propagation: every callee stays a real call with its own result, so the dispatcher oracles
# can trap it).  Needs T41_KBUILD_CMD = the Kbuild command file
# driver/t41/.tx_isp_t41_recovered.o.cmd of any thingino T41 build (kernel tree + toolchain still present); the kernel
# tree is taken from T41_KDIR, else from the */build/linux-* path in that file.  openimp #1654.
set -e
NOINL=
[ "$1" = --noinline ] && { NOINL="-fno-inline -fno-ipa-cp -fno-ipa-vrp -fno-ipa-bit-cp -fno-ipa-pure-const -fno-ipa-ra -fno-ipa-icf -fno-ipa-sra -fno-ipa-modref"; shift; }
OUT=${1:?OUT.o}
case "$OUT" in /*) ;; *) OUT=$(pwd)/$OUT ;; esac
H=$(cd "$(dirname "$0")" && pwd); REPO=$(cd "$H/.." && pwd)
CMD=${T41_KBUILD_CMD:?T41_KBUILD_CMD (driver/t41/.tx_isp_t41_recovered.o.cmd of a thingino T41 build)}
[ -r "$CMD" ] || { echo "t41_recovered_o: $CMD not readable" >&2; exit 2; }
FIRST=$(head -1 "$CMD")
OSRC=$(echo "$FIRST" | sed -n 's#^cmd_\(.*\)/driver/t41/tx_isp_t41_recovered\.o := .*#\1#p')   # build tree as recorded
[ -n "$OSRC" ] || { echo "t41_recovered_o: unexpected $CMD" >&2; exit 2; }
OROOT=$(dirname "$(dirname "$OSRC")")                       # <build dir> (…/<build dir>/build/open-tx-isp-*)
AROOT=$(cd "$(dirname "$CMD")/../../../.." && pwd)          # where that build dir lives now (relocated copies)
L=$(echo "$FIRST" | sed -e 's/^cmd_[^:]*:= //' -e 's# -Wp,-MD,[^ ]*##' -e 's# -c -o .*##' -e "s#$OSRC#$REPO#g" -e "s#$OROOT#$AROOT#g")
KDIR=${T41_KDIR:-$(echo "$L" | grep -o '/[^ ]*/build/linux-[^/ ]*' | head -1)}
[ -d "$KDIR" ] || { echo "t41_recovered_o: kernel tree $KDIR not found (set T41_KDIR)" >&2; exit 2; }
cd "$KDIR"
eval "$L $NOINL -w -c -o '$OUT' '$REPO/driver/t41/tx_isp_t41_recovered.c'"
