#!/bin/sh
# openimp #1164 / #1133 / #1162: pin the T41 OIMP Plus hooks in the AWB runtime (frame through the
# switch wrapper, dn_vis after a successful frame on the sel-0 sums) and the default-0 switches (awb_dim: default 1 since 2026-12-08).
set -eu
cd "$(dirname "$0")/.."
f=driver/t41/tx_isp_t41_awb_runtime.inc
h=driver/t41/tx_isp_t41_awb_plus.h
fail=0
need() { grep -q -- "$2" "$1" || { echo "check_t41_oimp_plus: missing in $1: $2"; fail=1; }; }
need $f 'ret=t41_awb_frame_plus(&buffers'
need $f 'READ_ONCE(t41_awb_mix),READ_ONCE(t41_awb_sat_weight),READ_ONCE(t41_awb_dim)'
# awb_dim default 1 on T41 (user OK 2026-12-08, light-box 1208: 15 % grey dE00 2.87 vs vendor 6.39)
need $f 'static unsigned int t41_awb_dim __attribute__((section(".data"))) = 1;'
# #1273 awb_band_freeze: default 0 (vendor freeze), passed to the frame and down to the history step
need $f 'static unsigned int t41_awb_band_freeze __attribute__((section(".data"))) = 0;'
need $f 'READ_ONCE(t41_awb_band_freeze)) ? -ERANGE : 0);'
need $h 't41_awb_frame_band(b, red, blue, dma, bytes, rgb, words, count, t41_awb_plus_detect, &ctx, band);'
need $h 't41_awb_frame_band(b, red, blue, dma, bytes, rgb, words, count, t41_awb_frame_detect, b, band);'
need $f 'static unsigned int t41_awb_mix __attribute__((section(".data"))) = 0;'
need $f 'static unsigned int t41_awb_sat_weight __attribute__((section(".data"))) = 0;'
need $f 'if (!ret && unlikely(READ_ONCE(dn_vis)))'
need $f 's->candidate.s+0x1518'
need $f 'TX_ISP_DN_VIS_MODULE("T41")'
need $h 'if (!mix && !sat) return 0;'
# #1164 P5: every awb_mix value runs mode 2 on frame-local scratch; 3 / 4 stay retired (= 0)
need $h 'memset(x->b->s + T41_AWB_SCRATCH_START, 0, T41_AWB_SCRATCH_END - T41_AWB_SCRATCH_START);'
need $h 'save->clear = 1;'
need $h 'mix == 3 || mix == 4 ? 0 : mix'
# #1133 P4: modes 3 / 4 use the applied gains times the bin's R / B factors, 64-bit products
need $h 'gain\[f\] = g ? ((g << fraction) \* t41_tmo_le32(p + 0x30 + f \* 4)) >> 10'
[ "$(grep -c 't41_awb_frame(&buffers' $f || true)" = 0 ] || { echo "check_t41_oimp_plus: a direct t41_awb_frame call bypasses the switches"; fail=1; }
[ $fail = 0 ] && echo "check_t41_oimp_plus: PASS"
exit $fail
