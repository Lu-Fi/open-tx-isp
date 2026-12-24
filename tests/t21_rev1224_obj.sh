#!/bin/sh
# t21_rev1224_obj.sh [--noinline] TREE OUT.o: object of TREE/driver/t21/tx_isp_t21_recovered.c with the Kbuild flags of
# a thingino T21 build (T21_KBUILD_CMD = its driver/t21/.tx_isp_t21_recovered.o.cmd, default: the first one below
# /mnt/NVMe/git/thingino-out), for the built source mutants of check_t21_rev1224.sh / check_t21_rev1224b.sh.
# --noinline: every callee stays a call (the hand oracles trap them).  Exit 3 = no build recipe.
set -e
NOINL=
[ "$1" = --noinline ] && { NOINL="-fno-inline -fno-ipa-cp -fno-ipa-vrp -fno-ipa-bit-cp -fno-ipa-pure-const -fno-ipa-ra -fno-ipa-icf -fno-ipa-sra -fno-ipa-modref"; shift; }
REPO=$(cd "${1:?TREE}" && pwd); OUT=${2:?OUT.o}
case "$OUT" in /*) ;; *) OUT=$(pwd)/$OUT ;; esac
CMD=${T21_KBUILD_CMD:-$(ls /mnt/NVMe/git/thingino-out/*/build/open-tx-isp-*/driver/t21/.tx_isp_t21_recovered.o.cmd 2>/dev/null | head -1)}
[ -r "$CMD" ] || { echo "t21_rev1224_obj: no Kbuild command file (T21_KBUILD_CMD)" >&2; exit 3; }
FIRST=$(head -1 "$CMD")
OSRC=$(echo "$FIRST" | sed -n 's#^cmd_\(.*\)/driver/t21/tx_isp_t21_recovered\.o := .*#\1#p')
[ -n "$OSRC" ] || { echo "t21_rev1224_obj: unexpected $CMD" >&2; exit 3; }
OROOT=$(dirname "$(dirname "$OSRC")"); AROOT=$(cd "$(dirname "$CMD")/../../../.." && pwd)
L=$(echo "$FIRST" | sed -e 's/^cmd_[^:]*:= //' -e 's# -Wp,-MD,[^ ]*##' -e 's# -c -o .*##' -e "s#$OSRC#$REPO#g" -e "s#$OROOT#$AROOT#g")
KDIR=${T21_KDIR:-$(echo "$L" | grep -o '/[^ ]*/build/linux-[^/ ]*' | head -1)}
[ -d "$KDIR" ] || { echo "t21_rev1224_obj: kernel tree $KDIR not found (T21_KDIR)" >&2; exit 3; }
cd "$KDIR"
eval "$L $NOINL -w -c -o '$OUT' '$REPO/driver/t21/tx_isp_t21_recovered.c'"
