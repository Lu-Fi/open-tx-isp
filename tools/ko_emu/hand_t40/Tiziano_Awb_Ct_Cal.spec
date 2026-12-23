# hand state spec (openimp #539): vendor Tiziano_Awb_Ct_Cal (tx-isp-t40.ko b311092b, 0x18c94) vs driver/t40/tx_isp_t40_awb_ctd.inc.
# out block: +0x18 / +0x1c the 15 ascending R / B knots (repeats = zero-width bins), +0x20 mired table 15 x 15,
# +0x2c result word, +0x34 the u16 pair precision / fraction.  r / b: Q(fraction) means below, inside and above the
# knot window; the six vendor branch directions that never run (+0xb4 T, +0xd0 F, +0xf8 T, +0x114 F, +0x1e8 F, +0x318 F)
# need a clamped value outside its own clamp range: unreachable for any table.  (line 1: fraction 8 or 10; line 2: any word; line 3: an all-zero mired table = the 5000 K exit).
Tiziano_Awb_Ct_Cal Tiziano_Awb_Ct_Cal none nest:0x80:0x18=[kn:15:4095]:0x1c=[kn:15:4095]:0x20=[s32s:225:0:2000]:0x2c=[out:8]:0x34=[st:8:0=0x0008000a,0x0008000a,0x0008000c,0x00080010] r:0:0x110000 r:0:0x110000
Tiziano_Awb_Ct_Cal Tiziano_Awb_Ct_Cal none nest:0x80:0x18=[kn:15:4095]:0x1c=[kn:15:4095]:0x20=[s32s:225:0:100000]:0x2c=[out:8]:0x34=[st:8:0=0x0008000a,0x000a000a,0x000a000c,0x0004000a,0x0001000a] u32 u32
Tiziano_Awb_Ct_Cal Tiziano_Awb_Ct_Cal none nest:0x80:0x18=[kn:15:4095]:0x1c=[kn:15:4095]:0x20=[out:0x390]:0x2c=[out:8]:0x34=[st:8:0=0x0008000a] r:0:0x110000 r:0:0x110000
