# hand spec (openimp #2029, #539): GB black level per gain (vendor tx-isp-t31.ko 0x226cc).  The automatic spec records the calls of
# tisp_simple_intp with the address of each list; that address differs between the two modules, so every case deviates.  Here
# the interpolation runs on both sides and the register words show which list lands on which channel.
#  gain: 13.16 table position below entry 8 (nine entries); system_reg_read(8): the 20 Bayer codes of the vendor jump table
#  (.rodata + 0x1170), two of them with upper bits set.
tisp_gb_blc_again_interp tisp_gb_blc_again_interp v0 r:0:0x7ffff r:0:2
NOP isp_printf
CALLS system_reg_read:1=0,1,2,3,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,0x2a,0xffffffe3 system_reg_write:2
KEEPV1
GLOBAL tisp_gb_blc_min tisp_gb_blc_min 36
GLOBAL tisp_gb_blc_ag tisp_gb_blc_ag 8
GLOBAL tisp_gb_blc_min_en tisp_gb_blc_min_en 8
GLOBAL tisp_gb_blc_ir tisp_gb_blc_offset+0x0 36
GLOBAL tisp_gb_blc_b tisp_gb_blc_offset+0x24 36
GLOBAL tisp_gb_blc_gb tisp_gb_blc_offset+0x48 36
GLOBAL tisp_gb_blc_gr tisp_gb_blc_offset+0x6c 36
GLOBAL tisp_gb_blc_r tisp_gb_blc_offset+0x90 36
