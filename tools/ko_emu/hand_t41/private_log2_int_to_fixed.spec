# private_log2_int_to_fixed (t41, openimp #1943): private_leading_one_position runs on both sides (the generated spec trapped
# it: position always 0), precision / shift stay in the ranges the callers use (loop count <= 31, shift <= 15).
private_log2_int_to_fixed private_log2_int_to_fixed v0 u32 r:0:31 r:0:15
private_log2_int_to_fixed private_log2_int_to_fixed v0 r:0:0x1ffff r:0:16 r:0:15
private_log2_int_to_fixed private_log2_int_to_fixed v0 r:0x7fff:0x8001 r:0:16 r:0:15
# RUN-OURS private_leading_one_position
