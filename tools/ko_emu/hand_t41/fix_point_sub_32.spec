# hand state spec (openimp #539 t41 math): vendor 0x17d28: left - right, isp_printf(2, ..) when left < right (level recorded)
fix_point_sub_32 fix_point_sub_32 v0 u32 u32 u32
fix_point_sub_32 fix_point_sub_32 v0 u32 r:0:3 r:0:3
CALLS isp_printf:1
# RUN-OURS tx_isp_fixsub_u32
