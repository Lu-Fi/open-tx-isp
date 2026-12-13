tisp_dpc_s_par_cfg tisp_dpc_s_par_cfg v0
tisp_dpc_d_m1_par_cfg tisp_dpc_d_m1_par_cfg v0
tisp_y_sp_uu_w_b_wei_cfg tisp_y_sp_uu_w_b_wei_cfg v0
tiziano_set_parameter_clm tiziano_set_parameter_clm v0
tisp_lsc_lut_valid_judge tisp_lsc_lut_valid_judge v0 r:0:4000 r:0:4000 r:14:82 r:14:82 r:0:40
tiziano_bcsh_Toffset_RGBYUV tiziano_bcsh_Toffset_RGBYUV v0 out:12 s32s:9:-70000:70000 s32s:3:-100000000:100000000
tisp_s_wb_mode tisp_s_wb_mode v0 r:0:11 u32 u32
tisp_channel_main_stop tisp_channel_main_stop v0 r:0:2
CALLS system_reg_write:2 system_reg_read:1=0,16,0xffffffff fix_point_mult2_32:3=5,-3,100000,0x7fffffff clm_lut2reg:0 system_reg_write_clm:3
GLOBAL dpc_s_con_par_array dpc_s_con_par_array 20
GLOBAL dpc_d_m1_dthres_wdr_array dpc_d_m1_dthres_wdr_array 36
GLOBAL dpc_d_m3_dthres_wdr_array dpc_d_m3_dthres_wdr_array 36
GLOBAL dpc_d_m1_con_par_array dpc_d_m1_con_par_array 12
GLOBAL dpc_d_m1_dthres_intp dpc_d_m1_dthres_intp 4
GLOBAL dpc_d_m1_fthres_intp dpc_d_m1_fthres_intp 4
GLOBAL y_sp_uu_np_array y_sp_uu_np_array 64
GLOBAL y_sp_w_wei_np_array y_sp_w_wei_np_array 64
GLOBAL y_sp_b_wei_np_array y_sp_b_wei_np_array 64
GLOBAL tiziano_clm_h_reg tiziano_clm_h_reg 1680
GLOBAL tiziano_clm_s_reg tiziano_clm_s_reg 1680
GLOBAL tiziano_clm_lut_shift tiziano_clm_lut_shift 4
GLOBAL tisp_wb_attr tisp_wb_attr 28
GLOBAL awb_moa awb_moa 4
GLOBAL mscaler mscaler 2316
NOP isp_printf
KEEPV1
