# hand state spec (openimp #539 t41 math): vendor 0x18048, 11-entry u32 table, Q16 fraction; ascending entries below 2^15 (the vendor compares signed and shifts the 32-bit product arithmetically, openimp #1777)
tisp_simple_intp tisp_simple_intp v0 r:0:12 r:0:0xffff kn:16:0x7fff
# RUN-OURS tx_isp_lerp_u32 tx_isp_lerp_pair_u32
