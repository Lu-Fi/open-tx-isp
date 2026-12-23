# hand state spec (openimp #539): vendor Tiziano_Awb_Ct_Detect_GrayWorld_mode (tx-isp-t40.ko b311092b, 0x18fcc) vs driver/t40/tx_isp_t40_awb_ctd.inc.
# out block: +0x14 zone counts (u16 rows at +2, cols at +6), +0x18 / +0x1c the 15 ascending R / B knots, +0x20 mired
# table 15 x 15, +0x24 spatial weights (u8), +0x2c result word, +0x30 distance LUT (u16 x 514, 0..5), +0x34 the u16
# pair precision / fraction, +0x38 mode words (u16 x 3), +0x78 scratch weights.  ratios: two halves of 225 R + 225 B
# words; gains 2 words; flags[0] == 1 runs the estimate.
# Line 1 wide ratios (in / out of the knot window), line 2 ratios near one value (distance LUT rows), line 3 the same
# with an all-zero LUT (the failed refinement keeps the first mean).  mode is 0 / 1 (the only values the caller passes).
Tiziano_Awb_Ct_Detect_GrayWorld_mode Tiziano_Awb_Ct_Detect_GrayWorld_mode none s32s:900:0:0x100000 u32 nest:0x80:0x14=[st:8:0=0x000f0000,0x000f0000,0x00050000,0x00010000,0:4=0x000f0000,0x000f0000,0x00030000,0x00010000]:0x18=[kn:15:4095]:0x1c=[kn:15:4095]:0x20=[s32s:225:0:2000]:0x24=[buf:0xf0]:0x2c=[out:8]:0x30=[s16s:514:0:5]:0x34=[st:8:0=0x0008000a,0x0008000a,0x000a000c,0x0004000a]:0x38=[st:8:0=0x00010001,0x00010001,0x00000001,0x00010000,0:4=1,1,0]:0x78=[out:0x390] out:8 st:8:0=1,1,1,1,0 r:0:1
Tiziano_Awb_Ct_Detect_GrayWorld_mode Tiziano_Awb_Ct_Detect_GrayWorld_mode none s32s:900:0x10000:0x11400 u32 nest:0x80:0x14=[st:8:0=0x000f0000,0x00050000:4=0x000f0000,0x00030000]:0x18=[kn:15:4095]:0x1c=[kn:15:4095]:0x20=[s32s:225:0:2000]:0x24=[buf:0xf0]:0x2c=[out:8]:0x30=[s16s:514:0:5]:0x34=[st:8:0=0x0008000a,0x0008000a,0x000a000c,0x0004000a]:0x38=[st:8:0=0x00010001,0x00010001,0x00000001,0x00010000,0:4=1,1,0]:0x78=[out:0x390] out:8 st:8:0=1,1,1,1,0 r:0:1
Tiziano_Awb_Ct_Detect_GrayWorld_mode Tiziano_Awb_Ct_Detect_GrayWorld_mode none s32s:900:0x10000:0x11400 u32 nest:0x80:0x14=[st:8:0=0x000f0000,0x00050000:4=0x000f0000,0x00030000]:0x18=[kn:15:4095]:0x1c=[kn:15:4095]:0x20=[s32s:225:0:2000]:0x24=[buf:0xf0]:0x2c=[out:8]:0x30=[out:0x404]:0x34=[st:8:0=0x0008000a,0x0008000a,0x000a000c,0x0004000a]:0x38=[st:8:0=0x00010001,0x00010001,0x00000001,0x00010000,0:4=1,1,0]:0x78=[out:0x390] out:8 st:8:0=1,1,1,1,0 r:0:1
VEC Tiziano_Awb_Ct_Detect_GrayWorld_mode 0 0
VEC Tiziano_Awb_Ct_Detect_GrayWorld_mode 0 1
