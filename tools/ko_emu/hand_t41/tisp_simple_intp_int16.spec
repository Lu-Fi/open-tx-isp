# hand state spec (openimp #539 t41 math): vendor 0x18120, 11-entry u16 table, Q16 fraction (callers pass the low 16 bits)
tisp_simple_intp_int16 tisp_simple_intp_int16 v0 r:0:12 r:0:0xffff buf:32
tisp_simple_intp_int16 tisp_simple_intp_int16 v0 u32 r:0:0xffff buf:32
# RUN-OURS tx_isp_lerp_u16 tx_isp_lerp_pair_u32
