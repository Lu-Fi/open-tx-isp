# hand state spec (openimp #539 t41 math): vendor 0x17b0c (own copy of the mult2 body); point_pos 1..32: at 0 the vendor copy returns 4ab (as mult2_32 in #1721, openimp #1846), above 32 as fix_point_mult2
fix_point_mult2_64 fix_point_mult2_64 v0v1 r:1:32 u64 u64
fix_point_mult2_64 fix_point_mult2_64 v0v1 r:1:32 u64:40 u64:40
# RUN-OURS fix_point_mult2 tx_isp_fixmul_u64
