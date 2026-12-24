#!/bin/sh
# t21_rev1224_obj.sh [--noinline] TREE OUT.o: object of TREE/driver/t21/tx_isp_t21_recovered.c with the Kbuild flags of
# a thingino T21 build (the oracle compile recipe T21_KCC / t21.cc next to T31_KCC, else T21_KBUILD_CMD = a
# driver/t21/.tx_isp_t21_recovered.o.cmd, default: the first one below /mnt/NVMe/git/thingino-out), for the built
# source mutants of check_t21_rev1224.sh / check_t21_rev1224b.sh / check_t21_rev1224c.sh.
# --noinline: every callee stays a call (the hand oracles trap them).  Exit 3 = no build recipe.
set -e
NOINL=
[ "$1" = --noinline ] && { NOINL="-fno-inline -fno-ipa-cp -fno-ipa-vrp -fno-ipa-bit-cp -fno-ipa-pure-const -fno-ipa-ra -fno-ipa-icf -fno-ipa-sra -fno-ipa-modref"; shift; }
REPO=$(cd "${1:?TREE}" && pwd); OUT=${2:?OUT.o}
case "$OUT" in /*) ;; *) OUT=$(pwd)/$OUT ;; esac
# first choice: the compile recipe of the binary oracles (T21_KCC, else t21.cc next to T31_KCC of tools/oracle_env.sh;
# defines KDIR, HOSTBIN and CC with @WT@ / @BASE@), as tests/t31_awb_fpga_oracle.sh uses it: present on every runner
KCC=${T21_KCC:-}; [ -n "$KCC" ] || { [ -n "${T31_KCC:-}" ] && KCC=$(dirname "$T31_KCC")/t21.cc; }
if [ -z "${T21_KBUILD_CMD:-}" ] && [ -r "$KCC" ]; then
	. "$KCC"
	CC=$(printf '%s' "$CC" | sed -e "s#@WT@#$REPO#g" -e "s#@BASE@#tx_isp_t21_recovered#g")
	cd "$KDIR"
	PATH=$HOSTBIN:$PATH eval "$CC $NOINL -w -c -o '$OUT' '$REPO/driver/t21/tx_isp_t21_recovered.c'"
	exit $?
fi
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
