# hand spec (openimp #2505): vendor tisp_adr_param_array_get (tx-isp-t40.ko b311092b, 0x5c71c).  The generated spec passes
# random words as the two output pointers.  Sensor 0: the vendor block main_adr_paras is t40_adr->par (offset 0) of the C ADR
# (openimp #1422); the lock around the copy is ours only.  12 more bytes on every buffer show a copy past the 5108.
tisp_adr_param_array_get tisp_adr_param_array_get v0 u32 out:5120 out:4
tisp_adr_param_array_get tisp_adr_param_array_get v0 r:0:1 out:5120 out:4
GLOBAL main_adr_paras t40_adr 4 p:0:5120
GLOBAL sec_adr_paras sec_adr_paras 4 p:0:5120
