# T30 firmware API handlers against tx-isp-t30.ko (openimp #2068).  test_pattern 0x2074c: the pattern number (a1) is
# tested, not the context; register_value 0x2322c (size u16 +0x1504, source u16 +0x1506): 16- and 32-bit values; histogram_lum 0x213d8: interrupts enabled only
# when the lock is free; awb_range_low 0x21ccc: R/G and B/G gains interpolated between two table points.
test_pattern test_pattern v0 buf:64 r:0:6 r:0:2 out:4
register_value register_value v0 st:0x1600:0x1504=0x5d0008,0x5d0010,0x5d0020,0x5e0020,0x5b0010,0x5b0020,0x5b0018,0x100010 u32 r:0:2 out:4
histogram_lum histogram_lum v0 nest:0x800:4=[st:16:4=0,1] u32 r:0:2 out:4
awb_range_low awb_range_low v0 buf:0x1000 r:20:110 r:0:2 out:4
awb_range_low awb_range_low v0 buf:0x1000 r:0:3 r:0:0 out:4
CALLS APICAL_READ_32:1=0xffffffff,0,0x12345678 APICAL_WRITE_32:2 apical_sbus_write_u8:3 apical_sbus_write_u16:3 apical_sbus_write_u32:3 apical_sbus_read_u8:2=0x12 apical_sbus_read_u16:2=0x1234 apical_sbus_read_u32:2=0x12345678 system_hw_interrupts_disable:0 system_hw_interrupts_enable:0
GLOBAL apical_api_buffer_data_size apical_api_buffer_data_size 4
KEEPV1
MAP 0x00730000 0x40 0=0x731000 4=0x00080001 8=2 12=0x732000 16=0x00080001 20=2 24=0x733000 28=0x00080001 32=2
MAP 0x731000 0x10 0=0x820064 4=0xc800a5 8=0x10600e6 12=0x14d012c
MAP 0x732000 0x10 0=0x78005a,0x17c0190 4=0xbe0096,0x118012c 8=0xfa00d2,0xc800fa 12=0x1360118,0x640096
MAP 0x733000 0x10 0=0x1ae01f4,0x8c0078 4=0x12c017c,0xf000be 8=0xdc0104,0x14a012c 12=0x9600b4,0x1a40168
GLOBAL apicalCalibrations apicalCalibrations 0x454 w:940:0x730000 w:896:0x73000c w:912:0x730018
