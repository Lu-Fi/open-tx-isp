# hand state spec (openimp #539 t41 math): vendor 0x184c4 = log2_int_64(value, out, 0) - (in << out)
tisp_log2_fixed_to_fixed_64 tisp_log2_fixed_to_fixed_64 v0 u64 r:0:31 r:0:31
# RUN-VENDOR tisp_log2_int_to_fixed_64
# RUN-OURS tx_isp_log2_fixed_u64 tx_isp_log2_int_u64
