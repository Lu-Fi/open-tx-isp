#!/bin/sh
# check_t30_ioctl_1423.sh [--mutate] [driver/t30]   (openimp #1423)
#
# The OEM T30 tx_isp_unlocked_ioctl (vendor 0x19f28) knows 13 commands.  Our
# tx_isp_t30_sensor_ioctl / tx_isp_t30_video_ioctl serve all of them first, so
# the machine-lifted dispatch tail (whose sensor-event calls were lift stubs)
# was unreachable and was removed; unknown commands return 0 like the OEM
# default (0x1a5f8, s8 = 0).  This guard keeps that true:
#  - every OEM command appears in one of the two readable handlers,
#  - tx_isp_unlocked_ioctl stays short and calls no tx_isp_release_device stub.
# --mutate: a dropped handler case or a revived stub call must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
D=${1:-../driver/t30}; F=$D/tx_isp_t30_recovered.c
CMDS="0x8038564f 0xc0385650 0x805056c1 0x805056c2 0xc050561a 0x40045626 0xc0045627 0x800456d0 0x800456d1 0x800456d2 0x800456d3 0x80045612 0x80045613"
body() { awk -v n="$2" '$0 ~ "^static long " n "\\(" && $0 !~ /;$/ {p=1} p {print} p && /^}/ {exit}' "$1"; }
check() { f=$1; rc=0
  h=$(body "$f" tx_isp_t30_sensor_ioctl; body "$f" tx_isp_t30_video_ioctl)
  for c in $CMDS; do echo "$h" | grep -Eq "(case|cmd ==) $c\b" || { echo "missing OEM ioctl $c in the readable handlers"; rc=1; }; done
  u=$(body "$f" tx_isp_unlocked_ioctl)
  [ -n "$u" ] || { echo "tx_isp_unlocked_ioctl not found"; rc=1; }
  [ "$(echo "$u" | wc -l)" -le 30 ] || { echo "tx_isp_unlocked_ioctl grew (lifted tail back?)"; rc=1; }
  echo "$u" | grep -q "tx_isp_release_device" && { echo "tx_isp_unlocked_ioctl calls the lift stub"; rc=1; }
  return $rc; }
check "$F" || exit 1
if [ $mut = 1 ]; then t=$(mktemp); trap 'rm -f $t' EXIT
  sed 's/case 0x800456d2:/case 0x800456ff:/' "$F" > $t; check $t >/dev/null && { echo "mutant 1 (dropped case) survived"; exit 1; }
  sed '/^static long tx_isp_unlocked_ioctl(struct file \*file/,/^}/ s/^\treturn 0;$/\treturn ((long (*)(void))tx_isp_release_device)();/' "$F" > $t
  check $t >/dev/null && { echo "mutant 2 (stub call) survived"; exit 1; }
fi
echo "t30_ioctl_1423: ok"
