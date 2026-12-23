# hand state spec (openimp #539 t41 math): vendor 0x176dc, Q(point_pos) product of two u64. point_pos 0..32: above it the vendor's 64-bit partial
# products overflow (ours multiplies exactly), openimp #1846
fix_point_mult2 fix_point_mult2 v0v1 r:0:32 u64 u64
fix_point_mult2 fix_point_mult2 v0v1 r:0:32 u64:40 u64:40
# RUN-OURS tx_isp_fixmul_u64
