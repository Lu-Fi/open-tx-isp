# hand spec (openimp #2570): vendor tisp_g_awb_attr (tx-isp-t40.ko b311092b, 0x84d9c, with tisp_awb_get_attr 0x341c8) against our GetAwbAttr
# with the translated AWB chain live.  Context words used: +20 convergence state (current gains +0x10 / +0x14), +28 live CT pointer, +480 mode
# byte (modes 0..10 and above, 9 reads back as 0), +488 the u16 manual gain pair.  tisp_g_awb_attr then
# overwrites words 3, 5..15 and 16 from the tuning attribute cache tisp_tattr (+0x5c4 frozen, +0x5f8 start flag, +0xc00 custom block).
# The buffer starts zeroed: stock leaves words 1 / 2 untouched for mode 9.  Sensor 1 (pstSecAwbOri) is not covered: ours answers from
# the main context only (no second AWB context), so 3 of 4 branch directions run.
tisp_g_awb_attr tisp_g_awb_attr v0 r:0:0 out:76
SETO t40_vawb_live 1
MAP 0x200000 0x2000 0x5c4=0,1,2 0x5f8=0,1 0xc00=0x1,0x7 0xc04=0x80 0xc10=0x55aa 0xc28=0x3
GLOBAL tisp_tattr tisp_tattr 4 w:0:0x80200000
MAP 0x100000 0x1000 0x10=0x100,0x1b0,0x3ff,0x420 0x14=0x100,0x2a0,0x9e8,0x1 0x40=2000,5000,6500,0 0x60=0,1,2,3,4,5,6,7,8,9,10,200 0x80=0x01000100,0x00ff0180,0x0,0x02a0022f
GLOBAL pstMainAwbOri pstMainAwbOri 512 w:20:0x80100000 w:28:0x80100040 w:480:0x80100060 w:488:0x80100080
