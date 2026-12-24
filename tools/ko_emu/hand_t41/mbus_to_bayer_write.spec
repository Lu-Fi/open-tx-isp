# mbus_to_bayer_write (t41, openimp #1943): the argument is a sensor mbus code; a random u32 almost never lands in the handled
# window 0x5200..0x5213.  The read of register 0x88 returns changing words (the low 5 bits are replaced) and the level of
# the "unsupported format" message is recorded.
mbus_to_bayer_write mbus_to_bayer_write v0 r:0x51fd:0x5216
mbus_to_bayer_write mbus_to_bayer_write v0 u32
CALLS system_reg_read:1=0,0xffffffff,0x1f,0x12345678,0xffffffe0 system_reg_write:2 isp_printf:1
KEEPV1
