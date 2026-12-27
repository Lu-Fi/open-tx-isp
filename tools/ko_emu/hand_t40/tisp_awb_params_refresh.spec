# hand spec (openimp #2505): vendor tisp_awb_params_refresh (tx-isp-t40.ko b311092b, 0x2fcc8).  The generated spec has no outer
# blocks and random words as context pointers.  Context words used: +0 window block (counts at +2 / +6), +0xc4 sensor size,
# +0xd8 pair select, +0x194 refresh flag, +0x1d8 force flag; the tuning section and the outer block are 4752 bytes.
tisp_awb_params_refresh tisp_awb_params_refresh v0 nest:476:0x0=[st:98:0=0x00000000,0x00010000,0x000f0010,0x000f0002,0x001e0437,0x0007ffff:4=0x00000000,0x00010000,0x000f0004,0x000f0001,0x001e0780,0x0009ffff]:0xc4=[buf:4]:0xd8=[buf:1]:0x194=[st:4:0=0,1,0x5500,0x80]:0x1d8=[st:4:0=0,1,0x5500,0x80] r:0:2 buf:4752
tisp_awb_params_refresh tisp_awb_params_refresh v0 nest:476:0x0=[st:98:0=0x000f0000,0x00110002:4=0x000f0000,0x00140008]:0xc4=[st:4:0=0x04380780,0x02d00500,0x0a000b20]:0xd8=[buf:1]:0x194=[st:4:0=0]:0x1d8=[st:4:0=0,0,1] u32 buf:4752
GLOBAL stMainAwbOuter stMainAwbOuter 4 p:0:4752
GLOBAL stSecAwbOuter stSecAwbOuter 4 p:0:4752
