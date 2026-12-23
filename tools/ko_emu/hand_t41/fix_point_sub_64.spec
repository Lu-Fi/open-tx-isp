# hand state spec (openimp #539 t41 math): 64-bit left - right, isp_printf(2, ..) when left < right (level recorded)
fix_point_sub_64 fix_point_sub_64 v0v1 u32 u64 u64
fix_point_sub_64 fix_point_sub_64 v0v1 u32 u64:2 u64:2
CALLS isp_printf:1
# RUN-OURS tx_isp_fixsub_u64
