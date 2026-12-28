# stock 0x54c44: five strength curves scaled from the active bank, then one refresh at the latched gain (openimp #2109)
tisp_dmsc_sharpness_set tisp_dmsc_sharpness_set v0 u32 u32
CALLS tisp_dmsc_all_reg_refresh:1
KEEPV1
GLOBAL .data+0x34930 regtrace_t23_dmsc_gain_old 4
GLOBAL .data+0x34934 regtrace_t23_source_dmsc_sharpness 1
GLOBAL dmsc_sp_d_w_sp_stren_array dmsc_sp_d_w_sp_stren_array 36
GLOBAL dmsc_sp_d_b_sp_stren_array dmsc_sp_d_b_sp_stren_array 36
GLOBAL dmsc_sp_ud_w_sp_stren_array dmsc_sp_ud_w_sp_stren_array 36
GLOBAL dmsc_sp_ud_b_sp_stren_array dmsc_sp_ud_b_sp_stren_array 36
GLOBAL dmsc_uu_stren_array dmsc_uu_stren_array 36
GLOBAL tparams+0x1c298 tparams+0x1c298 0x2098
