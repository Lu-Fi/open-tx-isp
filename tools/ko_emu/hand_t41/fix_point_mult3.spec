# hand state spec (openimp #539 t41 math): vendor 0x1788c = mult2(mult2(a, b), c); the inner mult2 runs on both sides; point_pos as fix_point_mult2
fix_point_mult3 fix_point_mult3 v0v1 r:0:32 u64 u64 u64
fix_point_mult3 fix_point_mult3 v0v1 r:0:32 u64:40 u64:40 u64:40
# RUN-VENDOR fix_point_mult2
# RUN-OURS fix_point_mult2 tx_isp_fixmul_u64
