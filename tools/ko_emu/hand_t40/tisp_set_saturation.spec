# hand spec (openimp #2132): stock tisp_set_saturation (e48557c2) with its real callees (tisp_bcsh_saturation ->
# tisp_bcsh_ev_update, TransitParam, ev_set_parameter -> system_reg_write) on a valid BCSH context.  The generated spec has NULL
# context pointers.  pstMainBcshOri = the 72 pointers stock tisp_bcsh_main_init writes; the outer block (heap in stock, 0x574
# bytes) lies in mscaler_s0, which this path never touches.  Compared: inner and outer block, attribute block (stock keeps the
# user byte there), every register write.  Ours: t40_bcsh = inner 460, outer 0x574, half 0, MJPEG range, ready 1 (last word;
# mscaler_s1 is only its partner).  Input 1 is not supported (docs/BEYOND_VENDOR.md), so the channel is 0; void in stock.
tisp_set_saturation tisp_set_saturation none r:0:0 r:0:255
CALLS system_reg_write:2
NOP isp_printf
VPTR pstMainBcshOri 0=mscaler_s0+0 4=mscaler_s0+4 8=mscaler_s0+0xc 12=mscaler_s0+0x14 16=mscaler_s0+0x48c 20=mscaler_s0+0x4b0 24=stMainBcshInterOri+0 28=stMainBcshInterOri+4 32=stMainBcshInterOri+0x28 36=stMainBcshInterOri+0x4c 40=stMainBcshInterOri+0x70 44=stMainBcshInterOri+0x94 48=stMainBcshInterOri+0x98 52=stMainBcshInterOri+0x9c 56=stMainBcshInterOri+0xa0 60=stMainBcshInterOri+0xa4 64=stMainBcshInterOri+0xa8 68=stMainBcshInterOri+0xac 72=stMainBcshInterOri+0xbc 76=stMainBcshInterOri+0xc4 80=stMainBcshInterOri+0xd0 84=stMainBcshInterOri+0xdc 88=stMainBcshInterOri+0xe8 92=stMainBcshInterOri+0x10c 96=stMainBcshInterOri+0x110 100=stMainBcshInterOri+0x120 104=stMainBcshInterOri+0x121 108=stMainBcshInterOri+0x122 112=stMainBcshInterOri+0x124 116=stMainBcshInterOri+0x128 120=stMainBcshInterOri+0x130 124=stMainBcshInterOri+0x138 128=stMainBcshInterOri+0x140 132=stMainBcshInterOri+0x164 136=stMainBcshInterOri+0x188 140=stMainBcshInterOri+0x1ac 144=stMainBcshInterOri+0x1ad 148=stMainBcshInterOri+0x1ae 152=stMainBcshInterOri+0x1b0 156=stMainBcshInterOri+0x1b4 160=stMainBcshInterOri+0x1b8 164=stMainBcshInterOri+0x1bc 168=stMainBcshInterOri+0x1be 172=stMainBcshInterOri+0x1c0 176=stMainBcshInterOri+0x1c2 180=stMainBcshInterOri+0x1c4 184=stMainBcshInterOri+0x1c8 188=stMainBcshInterOri+0x1c9 192=stMainBcshInterOri+0x1ca 196=mscaler_s0+0x1c 200=mscaler_s0+0x40 204=mscaler_s0+0x64 208=mscaler_s0+0x88 212=mscaler_s0+0x8e 216=mscaler_s0+0x94 220=mscaler_s0+0x9a 224=mscaler_s0+0xac 228=mscaler_s0+0xc0 232=mscaler_s0+0xcc 236=mscaler_s0+0xf0 240=mscaler_s0+0x114 244=mscaler_s0+0x138 248=mscaler_s0+0x15c 252=mscaler_s0+0x180 256=mscaler_s0+0x194 260=mscaler_s0+0x1b8 264=mscaler_s0+0x1dc 268=mscaler_s0+0x200 272=mscaler_s0+0x224 276=mscaler_s0+0x248 280=mscaler_s0+0x4d4 284=mscaler_s0+0x4fc
GLOBAL tisp_tattr tisp_tattr 4 p:0:64
GLOBAL stMainBcshInterOri t40_bcsh 460 w:0x1b0:0,99,100,250,400,1000,1001,2047,2048,5000,65535,70000,200000
GLOBAL mscaler_s0 t40_bcsh+460 0x574 w:0xcc:0,100 w:0xd0:100,250 w:0xd4:400 w:0xd8:1000,1001 w:0xdc:2048 w:0xe0:4000,5000 w:0xe4:9000 w:0xe8:65535 w:0xec:70000,100000
GLOBAL mscaler_s1 t40_bcsh+1856 4 w:0:0
GLOBAL mscaler_s1+8 t40_bcsh+1864 4 w:0:0x0001ffff
GLOBAL s_bcsh_mjpeg_mode t40_bcsh+1860 2
GLOBAL s_bcsh_mjpeg_y_range_low t40_bcsh+1862 2
