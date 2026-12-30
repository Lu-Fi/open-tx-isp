# hand spec (openimp #2623): stock tisp_msca_api_set_mirr_flip (tx-isp-t23.ko 0x1b22c): six flip bytes of the 0x90c scratch (+18 / +19,
# +626 / +627, +1234 / +1235) into 0xd050, then 0xd010 = 1.  dpc_s_con_par_array word 0 == 1 adds 0x11.
# First write of a session: nothing staged (openimp #1182).  0xd050 always answers with one of the bits 9..15 set, which the new
# word never has: the skip of an unchanged word (msca_flip_skip_noop, beyond stock) stays out of the comparison.
tisp_msca_api_set_mirr_flip tisp_msca_api_set_mirr_flip v0 u32 st:1236:16=0,0x10000,0x1000000,0x1010000,0x101ffff:624=0,0x10000,0x1000000,0x1010000,0x101ffff:1232=0,0x10000,0x1000000,0x1010000,0x101ffff
tisp_msca_api_set_mirr_flip tisp_msca_api_set_mirr_flip v0 u32 buf:1236
# RUN-OURS t23_msca_d050_base t23_crumb t23_crumb_set t23_msca_d050_write t23_crumb_mark
CALLS system_reg_write:2 system_reg_read:1=0x200,0x8007,0xffffffff,0xc0000311,0x3f3f0400
GLOBAL dpc_s_con_par_array dpc_s_con_par_array 20 w:0:0,1,2,1,0x101,0xffffffff
SETO t23_msca_d050_staged_valid 0
KEEPV1
