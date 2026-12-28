# hand spec (openimp #2133): stock tisp_gib_a_gian_update (e48557c2 0x36558): interpolation result 1 (gain unchanged) returns 1
# and writes nothing, 0 runs self gain and register write (selector 3) and returns 0.  The generated spec never sees result 1
# with the trapped callee.  Our extra result -1 (no parameter blocks) cannot come from stock (docs/BEYOND_VENDOR.md).
tisp_gib_a_gian_update tisp_gib_a_gian_update v0 r:0:1 u32
CALLS tisp_gib_interp_by_gain:3=0,1 tisp_gib_blc_value_to_self_gain:1 tisp_gib_write_reg:2
