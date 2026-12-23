# hand state spec (openimp #539 t41 math): vendor 0x180b0, 11-entry u8 table, Q16 fraction (callers pass the low 16 bits)
tisp_simple_intp_int8 tisp_simple_intp_int8 v0 r:0:12 r:0:0xffff buf:16
tisp_simple_intp_int8 tisp_simple_intp_int8 v0 u32 r:0:0xffff buf:16
# RUN-OURS tx_isp_lerp_u8 tx_isp_lerp_pair_u32
