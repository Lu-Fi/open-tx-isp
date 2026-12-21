#!/bin/sh
# openimp #1264: T41 vic_mdma_enable must not add the vic pointer to a uintptr_t* (scaled by 4 -> oops in isp-w02 snapraw with a pool).
# usage: check_t41_vicmdma_1264.sh [--mutate] <driver/t41 dir>
MUT=0; [ "$1" = --mutate ] && { MUT=1; shift; }
D=${1:-../driver/t41}; F=$D/tx_isp_t41_recovered.c
chk() {
  if grep -q 't0 = t2 + a0;' "$1"; then echo "t41_vicmdma_1264: FAIL (pointer-scaled t2 + a0)"; return 1; fi
  # readable since openimp #1658: the input slot is a byte offset from the VIC object
  grep -q 'uintptr_t slot = vic + index \* 96;' "$1" || { echo "t41_vicmdma_1264: FAIL (byte-offset slot line missing)"; return 1; }
  echo "t41_vicmdma_1264: ok"
}
chk "$F" || exit 1
if [ $MUT = 1 ]; then
  T=$(mktemp); sed 's/uintptr_t slot = vic + index \* 96;/t0 = t2 + a0;/' "$F" > "$T"
  if chk "$T" >/dev/null; then echo "t41_vicmdma_1264: mutation NOT caught"; rm -f "$T"; exit 1; fi
  rm -f "$T"; echo "t41_vicmdma_1264: mutation caught"
fi
