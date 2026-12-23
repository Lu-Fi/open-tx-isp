# hand state spec (openimp #539 t41 math): vendor 0x174e0, n / d in Q(point_pos): point_pos 0..31 (the vendor loops point_pos times),
# d != 0 (vendor divu by zero is undefined, ours returns 0)
fix_point_div_32 fix_point_div_32 v0 r:0:31 u32 r:1:0xffffffff
fix_point_div_32 fix_point_div_32 v0 r:0:31 r:0:0xffff r:1:0xffff
# RUN-OURS tx_isp_fixdiv_oem_u32
