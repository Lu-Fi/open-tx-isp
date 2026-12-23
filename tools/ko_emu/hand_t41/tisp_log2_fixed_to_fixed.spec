# hand state spec (openimp #539 t41 math): vendor 0x1828c = log2_int(value, out, 0) - (in << out); exported to the sensor modules
tisp_log2_fixed_to_fixed tisp_log2_fixed_to_fixed v0 u32 r:0:31 r:0:31
# RUN-VENDOR tisp_log2_int_to_fixed
# RUN-OURS tx_isp_log2_fixed_u32 tx_isp_log2_int_u32
