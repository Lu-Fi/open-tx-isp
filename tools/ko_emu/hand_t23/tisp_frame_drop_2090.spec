# tisp_set_frame_drop / tisp_get_frame_drop (t23, openimp #2090): stock 0x6769c / 0x67748, MSCA channel registers
# (channel + 0xd0) << 8 | 0x120 (length) / 0x124 (mask).  The lift of the setter wrote 0x480 / 0x490.  Record: enable
# +0, length byte +4 (>= 32 refused), mask +8.
tisp_set_frame_drop tisp_set_frame_drop v0 u32 r:0:2 st:12:0=0,1,7:4=0,1,31,32,255,0x11f
tisp_get_frame_drop tisp_get_frame_drop v0 u32 r:0:2 buf:12
CALLS system_reg_write:2 system_reg_read:1=0,1,0x1f,0x12345678 isp_printf:1
KEEPV1
