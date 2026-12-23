# hand state spec (openimp #539): vendor ISPAWBInterpolation1 (tx-isp-t40.ko b311092b, 0x18a90) vs driver/t40/tx_isp_t40_awb_ctd.inc.
# (precision, fraction, v, x0, x1, y0, y1): lines 1 / 2 table-sized knots with x1 above / below x0 (rising and falling
# y), line 3 any words with a small fraction.  x0 == x1 is left out: the span is the divisor of fix_point_div_32 and the
# vendor's divu by zero is undefined (ours returns 0; same rule as tools/ko_emu/hand_t41/fix_point_div_32.spec).
ISPAWBInterpolation1 ISPAWBInterpolation1 v0 r:8:16 r:0:10 r:0:0x400000 r:0:2047 r:2048:4095 r:0:4095 r:0:4095
ISPAWBInterpolation1 ISPAWBInterpolation1 v0 r:8:16 r:0:10 r:0:0x400000 r:2048:4095 r:0:2047 r:0:4095 r:0:4095
ISPAWBInterpolation1 ISPAWBInterpolation1 v0 r:1:31 r:0:8 u32 r:0x10000:0x7fffffff r:-0x7fffffff:-0x10000 u32 u32
VEC ISPAWBInterpolation1 10 8 0x8000 100 200 300 500
VEC ISPAWBInterpolation1 10 8 0x8000 100 200 500 300
VEC ISPAWBInterpolation1 10 8 0x6400 100 200 500 500
VEC ISPAWBInterpolation1 16 0 150 100 200 0 4095
VEC ISPAWBInterpolation1 12 4 0x7d0 100 200 4095 0
