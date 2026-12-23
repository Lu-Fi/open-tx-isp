# hand state spec (openimp #539 t41 math): vendor 0x17568, 2^(value / 2^in) in Q(out) from the Q30 table. Domain = results that fit:
# (value >> in) <= 30 - out; three lines cover in >= 16 (callers: 16), 6..15 and the vendor's in < 6 branch (0x175a0)
tisp_math_exp2 tisp_math_exp2 v0 r:0:0x14ffff r:16:16 r:0:10
tisp_math_exp2 tisp_math_exp2 v0 r:0:0x53f r:6:15 r:0:10
tisp_math_exp2 tisp_math_exp2 v0 r:0:20 r:0:5 r:0:10
# RUN-OURS tx_isp_exp2_u32 tx_isp_exp2_args_valid_u32
