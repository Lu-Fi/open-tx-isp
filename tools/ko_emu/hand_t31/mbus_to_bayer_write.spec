# mbus_to_bayer_write (t31, openimp #1943): the argument is a sensor mbus code; a random u32 almost never lands in the handled
# window 0x3001..0x3014 (stock jump table 0x696e8), so the window bounds and the CFA index of each code went unchecked.
mbus_to_bayer_write mbus_to_bayer_write v0 r:0x2ffe:0x3017
mbus_to_bayer_write mbus_to_bayer_write v0 u32
# RUN-OURS tisp_cfa_base_from_mbus
NOP isp_printf
CALLS system_reg_write:2
