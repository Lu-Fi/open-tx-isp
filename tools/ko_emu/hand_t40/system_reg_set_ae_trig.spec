# hand spec (openimp #2505): vendor tisp system_reg_set_ae_trig (tx-isp-t40.ko b311092b, 0x237c0).  Same calls and return
# value; ours also prints the first eight triggers (printk, no vendor counterpart), so the generated spec has no callee map.
system_reg_set_ae_trig system_reg_set_ae_trig v0 r:0:4 r:0:3
system_reg_set_ae_trig system_reg_set_ae_trig v0 r:1:3 u32
system_reg_set_ae_trig system_reg_set_ae_trig v0 u32 u32
CALLS system_reg_write:2
