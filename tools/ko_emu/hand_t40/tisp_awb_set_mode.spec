# hand spec (openimp #2570): vendor tisp_awb_set_mode (tx-isp-t40.ko b311092b, 0x33a3c) against ours with the AWB state pointers of the
# translated chain: the mode and update flag are BYTES at odd addresses and the gain pair a u16 pair on a 2-byte boundary (the state is
# not word aligned), the reference gains (modes 2..8) a u32 pair.  Modes 0..9 (the 10+ error path only logs, the logging helpers differ), channel 0 only.
tisp_awb_set_mode tisp_awb_set_mode v0 r:0:0 st:12:0=0,1,2,3,4,5,6,7,8,9:4=0,1,0x100,0x180,0x3fff:8=0,1,0x100,0x120,0x3fff
MAP 0x300000 0x1000 0x100=0x100,0x200,0x1b0 0x104=0x100,0x180,0x2a0
GLOBAL pstMainAwbOri pstMainAwbOri 512 w:36:0x80300100 w:472:0x80300033 w:480:0x80300021 w:488:0x80300042
GLOBAL tisp_wb_attr_main tisp_wb_attr_main 28
