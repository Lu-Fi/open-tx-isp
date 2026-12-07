#!/bin/sh
# openimp #1164 / #1133 / #1162: pin the T41 OIMP Plus hooks in the AWB runtime (frame through the
# switch wrapper, dn_vis after a successful frame on the sel-0 sums) and the default-0 switches.
set -eu
cd "$(dirname "$0")/.."
f=driver/t41/tx_isp_t41_awb_runtime.inc
h=driver/t41/tx_isp_t41_awb_plus.h
fail=0
need() { grep -q -- "$2" "$1" || { echo "check_t41_oimp_plus: missing in $1: $2"; fail=1; }; }
need $f 'ret=t41_awb_frame_plus(&buffers'
need $f 'READ_ONCE(t41_awb_mix),READ_ONCE(t41_awb_sat_weight)'
need $f 'static unsigned int t41_awb_mix __attribute__((section(".data"))) = 0;'
need $f 'static unsigned int t41_awb_sat_weight __attribute__((section(".data"))) = 0;'
need $f 'if (!ret && unlikely(READ_ONCE(dn_vis)))'
need $f 's->candidate.s+0x1518'
need $f 'TX_ISP_DN_VIS_MODULE("T41")'
need $h 'if (!mix && !sat) return 0;'
[ "$(grep -c 't41_awb_frame(&buffers' $f || true)" = 0 ] || { echo "check_t41_oimp_plus: a direct t41_awb_frame call bypasses the switches"; fail=1; }
[ $fail = 0 ] && echo "check_t41_oimp_plus: PASS"
exit $fail
