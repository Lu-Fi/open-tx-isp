/* generated from vendor tx-isp-t23.ko (pike ISVP SDK) by symbolic walk of the disassembly; see t23_lift_1315_host.sh */
static const struct vm_row vm_tisp_awb_param_array_get[] = {
    {"copy", "_awb_parameter", 0, 180},
    {"copy", "_pixel_cnt_th", 180, 4},
    {"copy", "_awb_lowlight_rg_th", 184, 8},
    {"copy", "_AwbPointPos", 192, 8},
    {"copy", "_awb_cof", 200, 8},
    {"copy", "_awb_mf_para", 208, 24},
    {"copy", "_awb_mode", 232, 12},
    {"copy", "_awb_ct", 244, 4},
    {"copy", "_awb_ct_last", 248, 4},
    {"copy", "_wb_static", 252, 8},
    {"copy", "_light_src", 260, 80},
    {"copy", "_light_src_num", 340, 4},
    {"copy", "_rg_pos", 344, 60},
    {"copy", "_bg_pos", 404, 60},
    {"copy", "_awb_ct_th_ot_luxhigh", 464, 16},
    {"copy", "_awb_ct_th_ot_luxlow", 480, 16},
    {"copy", "_awb_ct_th_in", 496, 16},
    {"copy", "_awb_ct_para_ot", 512, 8},
    {"copy", "_awb_ct_para_in", 520, 8},
    {"copy", "_awb_dis_tw", 528, 12},
    {"copy", "_rgbg_weight", 540, 900},
    {"copy", "_color_temp_mesh", 1440, 900},
    {"copy", "_awb_wght", 2340, 900},
    {"copy", "_rgbg_weight_ot", 3240, 900},
    {"copy", "_ls_w_lut", 4140, 2056},
    {"copy", "awb_cluster_api_status", 6196, 8},
    {"copy", "awb_cluster_api_para", 6204, 40},
    {"copy", "awb_trend_api_status", 6244, 8},
    {"copy", "awb_trend_api_para", 6252, 28},
};
#define VM_tisp_awb_param_array_get_FINAL 6280
static const struct vm_row vm_tisp_bcsh_param_array_get[] = {
    {"copy", "tisp_BCSH_au32CCMMatrix_d2", 0, 36},
    {"copy", "tisp_BCSH_au32CCMMatrix_d", 36, 36},
    {"copy", "tisp_BCSH_au32CCMMatrix_t", 72, 36},
    {"copy", "tisp_BCSH_au32CCMMatrix_a", 108, 36},
    {"copy", "bcsh_ccm_en", 144, 4},
    {"copy", "bcsh_ct_list", 148, 16},
    {"copy", "tisp_BCSH_au32HDP", 164, 12},
    {"copy", "tisp_BCSH_au32HBP", 176, 12},
    {"copy", "tisp_BCSH_au32HLSP", 188, 12},
    {"copy", "tisp_BCSH_au32Sthres", 200, 12},
    {"copy", "tisp_BCSH_au32EvList", 212, 36},
    {"copy", "tisp_BCSH_au32SminListS", 248, 36},
    {"copy", "tisp_BCSH_au32SmaxListS", 284, 36},
    {"copy", "tisp_BCSH_au32SminListM", 320, 36},
    {"copy", "tisp_BCSH_au32SmaxListM", 356, 36},
    {"copy", "tisp_BCSH_au32C", 392, 20},
    {"copy", "tisp_BCSH_au32Cxl", 412, 36},
    {"copy", "tisp_BCSH_au32Cxh", 448, 36},
    {"copy", "tisp_BCSH_au32Cyl", 484, 36},
    {"copy", "tisp_BCSH_au32Cyh", 520, 36},
    {"copy", "tisp_BCSH_u32B", 556, 4},
    {"copy", "tisp_BCSH_au32OffsetRGB", 560, 12},
    {"copy", "tisp_BCSH_au32OffsetYUVy", 572, 8},
    {"copy", "tisp_BCSH_au32clip0", 580, 16},
    {"copy", "tisp_BCSH_au32clip1", 596, 16},
    {"copy", "tisp_BCSH_au32CCMMatrix_d_wdr", 612, 36},
    {"copy", "tisp_BCSH_au32CCMMatrix_t_wdr", 648, 36},
    {"copy", "tisp_BCSH_au32CCMMatrix_a_wdr", 684, 36},
    {"copy", "tisp_BCSH_au32HDP_wdr", 720, 12},
    {"copy", "tisp_BCSH_au32HBP_wdr", 732, 12},
    {"copy", "tisp_BCSH_au32HLSP_wdr", 744, 12},
    {"copy", "tisp_BCSH_au32Sthres_wdr", 756, 12},
    {"copy", "tisp_BCSH_au32EvList_wdr", 768, 36},
    {"copy", "tisp_BCSH_au32SminListS_wdr", 804, 36},
    {"copy", "tisp_BCSH_au32SmaxListS_wdr", 840, 36},
    {"copy", "tisp_BCSH_au32SminListM_wdr", 876, 36},
    {"copy", "tisp_BCSH_au32SmaxListM_wdr", 912, 36},
    {"copy", "tisp_BCSH_au32OffsetRGB_wdr", 948, 12},
    {"copy", "MMatrix", 960, 36},
    {"copy", "MinvMatrix", 996, 36},
    {"copy", "tisp_BCSH_au32clip2", 1032, 16},
};
#define VM_tisp_bcsh_param_array_get_FINAL 1048
static const struct vm_row vm_tisp_ccm_param_array_get[] = {
    {"copy", "tiziano_ccm_dp_cfg", 0, 20},
    {"copy", "tiziano_ccm_a_linear", 20, 36},
    {"copy", "tiziano_ccm_t_linear", 56, 36},
    {"copy", "tiziano_ccm_d_linear", 92, 36},
    {"copy", "tiziano_ccm_d2_linear", 128, 36},
    {"copy", "cm_ev_list", 164, 36},
    {"copy", "cm_sat_list", 200, 36},
    {"copy", "tiziano_ccm_a_wdr", 236, 36},
    {"copy", "tiziano_ccm_t_wdr", 272, 36},
    {"copy", "tiziano_ccm_d_wdr", 308, 36},
    {"copy", "cm_ev_list_wdr", 344, 36},
    {"copy", "cm_sat_list_wdr", 380, 36},
    {"copy", "ccm_ct_list", 416, 16},
};
#define VM_tisp_ccm_param_array_get_FINAL 432
static const struct vm_row vm_tisp_dmsc_param_array_get[] = {
    {"copy", "dmsc_out_opt", 0, 4},
    {"copy", "dmsc_awb_gain_array", 4, 12},
    {"copy", "dmsc_dir_con_par_array", 16, 24},
    {"copy", "dmsc_win5_hv_edge_thres_1_array", 40, 36},
    {"copy", "dmsc_win5_hv_edge_thres_2_array", 76, 36},
    {"copy", "dmsc_hv_edge_thres_1_array", 112, 36},
    {"copy", "dmsc_hv_edge_thres_2_array", 148, 36},
    {"copy", "dmsc_hv_edge_stren_array", 184, 36},
    {"copy", "dmsc_aa_edge_thres_1_array", 220, 36},
    {"copy", "dmsc_aa_edge_thres_2_array", 256, 36},
    {"copy", "dmsc_aa_edge_stren_array", 292, 36},
    {"copy", "dmsc_hvaa_edge_thres_1_array", 328, 36},
    {"copy", "dmsc_hvaa_edge_thres_2_array", 364, 36},
    {"copy", "dmsc_hvaa_edge_stren_array", 400, 36},
    {"copy", "dmsc_uu_con_par_array", 436, 8},
    {"copy", "dmsc_uu_full_en_array", 444, 8},
    {"copy", "dmsc_g_std_stren_array", 452, 36},
    {"copy", "dmsc_uu_thres_array", 488, 36},
    {"copy", "dmsc_uu_stren_array", 524, 36},
    {"copy", "dmsc_alias_con_par_array", 560, 12},
    {"copy", "dmsc_alias_stren_array", 572, 36},
    {"copy", "dmsc_alias_thres_1_array", 608, 36},
    {"copy", "dmsc_alias_thres_2_array", 644, 36},
    {"copy", "dmsc_nor_con_par_array", 680, 8},
    {"copy", "dmsc_nor_alias_blur_thres_array", 688, 36},
    {"copy", "dmsc_nor_alias_blur_stren_array", 724, 36},
    {"copy", "dmsc_nor_uu_wei_stren_array", 760, 36},
    {"copy", "dmsc_alias_dir_diff_thres_rb_array", 796, 36},
    {"copy", "dmsc_alias_dir_diff_thres_g_array", 832, 36},
    {"copy", "dmsc_alias_dir_intp_sp_stren_array", 868, 36},
    {"copy", "dmsc_alias_fusion_thres_1_array", 904, 36},
    {"copy", "dmsc_alias_fusion_thres_2_array", 940, 36},
    {"copy", "dmsc_alias_fusion_alpha_array", 976, 36},
    {"copy", "dmsc_alias_fusion_slope_2", 1012, 4},
    {"copy", "dmsc_sp_nor_alias_thres_array", 1016, 36},
    {"copy", "dmsc_sp_d_con_array", 1052, 8},
    {"copy", "dmsc_sp_d_con_0_array", 1060, 8},
    {"copy", "dmsc_sp_d_limit_array", 1068, 8},
    {"copy", "dmsc_sp_d_flat_thres_array", 1076, 36},
    {"copy", "dmsc_sp_d_flat_stren_array", 1112, 36},
    {"copy", "dmsc_sp_d_flat_slope_array", 1148, 36},
    {"copy", "dmsc_sp_d_v2_win5_thres_array", 1184, 36},
    {"copy", "dmsc_sp_d_v2_sigma_1_array", 1220, 36},
    {"copy", "dmsc_sp_d_dir_sigma_array", 1256, 36},
    {"copy", "dmsc_sp_d_dir_thres_array", 1292, 36},
    {"copy", "dmsc_sp_d_w_sp_stren_array", 1328, 36},
    {"copy", "dmsc_sp_d_b_sp_stren_array", 1364, 36},
    {"copy", "dmsc_sp_d_ll_thres_array", 1400, 36},
    {"copy", "dmsc_sp_d_ll_stren_array", 1436, 36},
    {"copy", "dmsc_sp_d_hl_thres_array", 1472, 36},
    {"copy", "dmsc_sp_d_hl_stren_array", 1508, 36},
    {"copy", "dmsc_sp_d_oe_stren_array", 1544, 36},
    {"copy", "dmsc_sp_ud_con_0_array", 1580, 68},
    {"copy", "dmsc_sp_ud_limit_array", 1648, 8},
    {"copy", "dmsc_sp_ud_flat_thres_array", 1656, 36},
    {"copy", "dmsc_sp_ud_flat_stren_array", 1692, 36},
    {"copy", "dmsc_sp_ud_flat_slope_array", 1728, 36},
    {"copy", "dmsc_sp_ud_v2_sigma_1_array", 1764, 36},
    {"copy", "dmsc_sp_ud_w_sp_stren_array", 1800, 36},
    {"copy", "dmsc_sp_ud_b_sp_stren_array", 1836, 36},
    {"copy", "dmsc_sp_ud_std_thres_array", 1872, 36},
    {"copy", "dmsc_sp_ud_std_stren_array", 1908, 36},
    {"copy", "dmsc_sp_ud_ll_thres_array", 1944, 36},
    {"copy", "dmsc_sp_ud_ll_stren_array", 1980, 36},
    {"copy", "dmsc_sp_ud_hl_thres_array", 2016, 36},
    {"copy", "dmsc_sp_ud_hl_stren_array", 2052, 36},
    {"copy", "dmsc_sp_ud_oe_stren_array", 2088, 36},
    {"copy", "dmsc_sp_ud_g_lap_3_array", 2124, 8},
    {"copy", "dmsc_sp_ud_g_lap_3_std_thres_array", 2132, 36},
    {"copy", "dmsc_sp_ud_g_lap_3_std_stren_array", 2168, 36},
    {"copy", "dmsc_fc_en_array", 2204, 8},
    {"copy", "dmsc_fc_slope_array", 2212, 20},
    {"copy", "dmsc_fc_alias_stren_array", 2232, 36},
    {"copy", "dmsc_fc_alias_thres_array", 2268, 36},
    {"copy", "dmsc_fc_t1_stren_array", 2304, 36},
    {"copy", "dmsc_fc_t1_g_std_low_array", 2340, 36},
    {"copy", "dmsc_fc_t1_g_std_high_array", 2376, 36},
    {"copy", "dmsc_fc_t1_sat_low_array", 2412, 36},
    {"copy", "dmsc_fc_t1_sat_high_array", 2448, 36},
    {"copy", "dmsc_fc_t1_lum_low_array", 2484, 36},
    {"copy", "dmsc_fc_t1_lum_high_array", 2520, 36},
    {"copy", "dmsc_fc_t1_h_value_array", 2556, 36},
    {"copy", "dmsc_fc_t1_h_range_array", 2592, 36},
    {"copy", "dmsc_fc_t2_stren_array", 2628, 36},
    {"copy", "dmsc_fc_t2_g_std_low_array", 2664, 36},
    {"copy", "dmsc_fc_t2_g_std_high_array", 2700, 36},
    {"copy", "dmsc_fc_t2_sat_low_array", 2736, 36},
    {"copy", "dmsc_fc_t2_sat_high_array", 2772, 36},
    {"copy", "dmsc_fc_t2_lum_low_array", 2808, 36},
    {"copy", "dmsc_fc_t2_lum_high_array", 2844, 36},
    {"copy", "dmsc_fc_t2_h_value_array", 2880, 36},
    {"copy", "dmsc_fc_t2_h_range_array", 2916, 36},
    {"copy", "dmsc_fc_oe_value_thres_array", 2952, 36},
    {"copy", "dmsc_fc_oe_num_thres_array", 2988, 36},
    {"copy", "dmsc_fc_oe_stren_array", 3024, 36},
    {"copy", "dmsc_fc_oe_h_low_array", 3060, 36},
    {"copy", "dmsc_fc_oe_h_diff_array", 3096, 36},
    {"copy", "dmsc_fc_oe_sat_low_array", 3132, 36},
    {"copy", "dmsc_fc_oe_sat_high_array", 3168, 36},
    {"copy", "dmsc_fc_lum_thres_array", 3204, 36},
    {"copy", "dmsc_fc_lum_stren_array", 3240, 36},
    {"copy", "dmsc_deir_con_par_array", 3276, 12},
    {"copy", "dmsc_deir_rgb_oe_h_array", 3288, 36},
    {"copy", "dmsc_deir_rgb_oe_l_array", 3324, 36},
    {"copy", "dmsc_deir_ir_oe_h_array", 3360, 36},
    {"copy", "dmsc_deir_ir_oe_l_array", 3396, 36},
    {"copy", "dmsc_deir_fusion_thres_array", 3432, 36},
    {"copy", "dmsc_deir_fusion_stren_array", 3468, 36},
    {"copy", "dmsc_deir_r_array", 3504, 32},
    {"copy", "dmsc_deir_g_array", 3536, 32},
    {"copy", "dmsc_deir_b_array", 3568, 32},
    {"copy", "dmsc_h_gain_con_array", 3600, 28},
    {"copy", "dmsc_h_gain_p1_value_array", 3628, 36},
    {"copy", "dmsc_h_gain_p1_range_array", 3664, 36},
    {"copy", "dmsc_h_gain_p1_stren_array", 3700, 36},
    {"copy", "dmsc_h_gain_p2_value_array", 3736, 36},
    {"copy", "dmsc_h_gain_p2_range_array", 3772, 36},
    {"copy", "dmsc_h_gain_p2_stren_array", 3808, 36},
    {"copy", "dmsc_h_gain_p3_value_array", 3844, 36},
    {"copy", "dmsc_h_gain_p3_range_array", 3880, 36},
    {"copy", "dmsc_h_gain_p3_stren_array", 3916, 36},
    {"copy", "dmsc_uu_np_0_array", 3952, 36},
    {"copy", "dmsc_uu_np_1_array", 3988, 36},
    {"copy", "dmsc_uu_np_2_array", 4024, 36},
    {"copy", "dmsc_uu_np_3_array", 4060, 36},
    {"copy", "dmsc_uu_np_4_array", 4096, 36},
    {"copy", "dmsc_uu_np_5_array", 4132, 36},
    {"copy", "dmsc_uu_np_6_array", 4168, 36},
    {"copy", "dmsc_uu_np_7_array", 4204, 36},
    {"copy", "dmsc_uu_np_8_array", 4240, 36},
    {"copy", "dmsc_uu_np_9_array", 4276, 36},
    {"copy", "dmsc_uu_np_10_array", 4312, 36},
    {"copy", "dmsc_uu_np_11_array", 4348, 36},
    {"copy", "dmsc_uu_np_12_array", 4384, 36},
    {"copy", "dmsc_uu_np_13_array", 4420, 36},
    {"copy", "dmsc_uu_np_14_array", 4456, 36},
    {"copy", "dmsc_uu_np_15_array", 4492, 36},
    {"copy", "dmsc_sp_d_wei_np_0_array", 4528, 36},
    {"copy", "dmsc_sp_d_wei_np_1_array", 4564, 36},
    {"copy", "dmsc_sp_d_wei_np_2_array", 4600, 36},
    {"copy", "dmsc_sp_d_wei_np_3_array", 4636, 36},
    {"copy", "dmsc_sp_d_wei_np_4_array", 4672, 36},
    {"copy", "dmsc_sp_d_wei_np_5_array", 4708, 36},
    {"copy", "dmsc_sp_d_wei_np_6_array", 4744, 36},
    {"copy", "dmsc_sp_d_wei_np_7_array", 4780, 36},
    {"copy", "dmsc_sp_d_wei_np_8_array", 4816, 36},
    {"copy", "dmsc_sp_d_wei_np_9_array", 4852, 36},
    {"copy", "dmsc_sp_d_wei_np_10_array", 4888, 36},
    {"copy", "dmsc_sp_d_wei_np_11_array", 4924, 36},
    {"copy", "dmsc_sp_d_wei_np_12_array", 4960, 36},
    {"copy", "dmsc_sp_d_wei_np_13_array", 4996, 36},
    {"copy", "dmsc_sp_d_wei_np_14_array", 5032, 36},
    {"copy", "dmsc_sp_d_wei_np_15_array", 5068, 36},
    {"copy", "dmsc_sp_d_wei_np_16_array", 5104, 36},
    {"copy", "dmsc_sp_d_wei_np_17_array", 5140, 36},
    {"copy", "dmsc_sp_d_wei_np_18_array", 5176, 36},
    {"copy", "dmsc_sp_d_wei_np_19_array", 5212, 36},
    {"copy", "dmsc_sp_d_wei_np_20_array", 5248, 36},
    {"copy", "dmsc_sp_d_wei_np_21_array", 5284, 36},
    {"copy", "dmsc_sp_d_wei_np_22_array", 5320, 36},
    {"copy", "dmsc_sp_d_wei_np_23_array", 5356, 36},
    {"copy", "dmsc_sp_d_wei_np_24_array", 5392, 36},
    {"copy", "dmsc_sp_d_wei_np_25_array", 5428, 36},
    {"copy", "dmsc_sp_d_wei_np_26_array", 5464, 36},
    {"copy", "dmsc_sp_d_wei_np_27_array", 5500, 36},
    {"copy", "dmsc_sp_d_wei_np_28_array", 5536, 36},
    {"copy", "dmsc_sp_d_wei_np_29_array", 5572, 36},
    {"copy", "dmsc_sp_d_wei_np_30_array", 5608, 36},
    {"copy", "dmsc_sp_d_wei_np_31_array", 5644, 36},
    {"copy", "dmsc_sp_ud_wei_np_0_array", 5680, 36},
    {"copy", "dmsc_sp_ud_wei_np_1_array", 5716, 36},
    {"copy", "dmsc_sp_ud_wei_np_2_array", 5752, 36},
    {"copy", "dmsc_sp_ud_wei_np_3_array", 5788, 36},
    {"copy", "dmsc_sp_ud_wei_np_4_array", 5824, 36},
    {"copy", "dmsc_sp_ud_wei_np_5_array", 5860, 36},
    {"copy", "dmsc_sp_ud_wei_np_6_array", 5896, 36},
    {"copy", "dmsc_sp_ud_wei_np_7_array", 5932, 36},
    {"copy", "dmsc_sp_ud_wei_np_8_array", 5968, 36},
    {"copy", "dmsc_sp_ud_wei_np_9_array", 6004, 36},
    {"copy", "dmsc_sp_ud_wei_np_10_array", 6040, 36},
    {"copy", "dmsc_sp_ud_wei_np_11_array", 6076, 36},
    {"copy", "dmsc_sp_ud_wei_np_12_array", 6112, 36},
    {"copy", "dmsc_sp_ud_wei_np_13_array", 6148, 36},
    {"copy", "dmsc_sp_ud_wei_np_14_array", 6184, 36},
    {"copy", "dmsc_sp_ud_wei_np_15_array", 6220, 36},
    {"copy", "dmsc_sp_ud_wei_np_16_array", 6256, 36},
    {"copy", "dmsc_sp_ud_wei_np_17_array", 6292, 36},
    {"copy", "dmsc_sp_ud_wei_np_18_array", 6328, 36},
    {"copy", "dmsc_sp_ud_wei_np_19_array", 6364, 36},
    {"copy", "dmsc_sp_ud_wei_np_20_array", 6400, 36},
    {"copy", "dmsc_sp_ud_wei_np_21_array", 6436, 36},
    {"copy", "dmsc_sp_ud_wei_np_22_array", 6472, 36},
    {"copy", "dmsc_sp_ud_wei_np_23_array", 6508, 36},
    {"copy", "dmsc_sp_ud_wei_np_24_array", 6544, 36},
    {"copy", "dmsc_sp_ud_wei_np_25_array", 6580, 36},
    {"copy", "dmsc_sp_ud_wei_np_26_array", 6616, 36},
    {"copy", "dmsc_sp_ud_wei_np_27_array", 6652, 36},
    {"copy", "dmsc_sp_ud_wei_np_28_array", 6688, 36},
    {"copy", "dmsc_sp_ud_wei_np_29_array", 6724, 36},
    {"copy", "dmsc_sp_ud_wei_np_30_array", 6760, 36},
    {"copy", "dmsc_sp_ud_wei_np_31_array", 6796, 36},
    {"copy", "dmsc_r_gain_0_array", 6832, 36},
    {"copy", "dmsc_r_gain_1_array", 6868, 36},
    {"copy", "dmsc_r_gain_2_array", 6904, 36},
    {"copy", "dmsc_r_gain_3_array", 6940, 36},
    {"copy", "dmsc_r_gain_4_array", 6976, 36},
    {"copy", "dmsc_r_gain_5_array", 7012, 36},
    {"copy", "dmsc_r_gain_6_array", 7048, 36},
    {"copy", "dmsc_r_gain_7_array", 7084, 36},
    {"copy", "dmsc_r_gain_8_array", 7120, 36},
    {"copy", "dmsc_r_gain_9_array", 7156, 36},
    {"copy", "dmsc_r_gain_10_array", 7192, 36},
    {"copy", "dmsc_r_gain_11_array", 7228, 36},
    {"copy", "dmsc_r_gain_12_array", 7264, 36},
    {"copy", "dmsc_r_gain_13_array", 7300, 36},
    {"copy", "dmsc_g_gain_0_array", 7336, 36},
    {"copy", "dmsc_g_gain_1_array", 7372, 36},
    {"copy", "dmsc_g_gain_2_array", 7408, 36},
    {"copy", "dmsc_g_gain_3_array", 7444, 36},
    {"copy", "dmsc_g_gain_4_array", 7480, 36},
    {"copy", "dmsc_g_gain_5_array", 7516, 36},
    {"copy", "dmsc_g_gain_6_array", 7552, 36},
    {"copy", "dmsc_g_gain_7_array", 7588, 36},
    {"copy", "dmsc_g_gain_8_array", 7624, 36},
    {"copy", "dmsc_g_gain_9_array", 7660, 36},
    {"copy", "dmsc_g_gain_10_array", 7696, 36},
    {"copy", "dmsc_g_gain_11_array", 7732, 36},
    {"copy", "dmsc_g_gain_12_array", 7768, 36},
    {"copy", "dmsc_g_gain_13_array", 7804, 36},
    {"copy", "dmsc_b_gain_0_array", 7840, 36},
    {"copy", "dmsc_b_gain_1_array", 7876, 36},
    {"copy", "dmsc_b_gain_2_array", 7912, 36},
    {"copy", "dmsc_b_gain_3_array", 7948, 36},
    {"copy", "dmsc_b_gain_4_array", 7984, 36},
    {"copy", "dmsc_b_gain_5_array", 8020, 36},
    {"copy", "dmsc_b_gain_6_array", 8056, 36},
    {"copy", "dmsc_b_gain_7_array", 8092, 36},
    {"copy", "dmsc_b_gain_8_array", 8128, 36},
    {"copy", "dmsc_b_gain_9_array", 8164, 36},
    {"copy", "dmsc_b_gain_10_array", 8200, 36},
    {"copy", "dmsc_b_gain_11_array", 8236, 36},
    {"copy", "dmsc_b_gain_12_array", 8272, 36},
    {"copy", "dmsc_b_gain_13_array", 8308, 36},
};
#define VM_tisp_dmsc_param_array_get_FINAL 8344
static const struct vm_row vm_tisp_dmsc_param_array_set[] = {
    {"copy", "dmsc_out_opt", 0, 4},
    {"copy", "dmsc_awb_gain_array", 4, 12},
    {"copy", "dmsc_dir_con_par_array", 16, 24},
    {"copy", "dmsc_win5_hv_edge_thres_1_array", 40, 36},
    {"copy", "dmsc_win5_hv_edge_thres_2_array", 76, 36},
    {"copy", "dmsc_hv_edge_thres_1_array", 112, 36},
    {"copy", "dmsc_hv_edge_thres_2_array", 148, 36},
    {"copy", "dmsc_hv_edge_stren_array", 184, 36},
    {"copy", "dmsc_aa_edge_thres_1_array", 220, 36},
    {"copy", "dmsc_aa_edge_thres_2_array", 256, 36},
    {"copy", "dmsc_aa_edge_stren_array", 292, 36},
    {"copy", "dmsc_hvaa_edge_thres_1_array", 328, 36},
    {"copy", "dmsc_hvaa_edge_thres_2_array", 364, 36},
    {"copy", "dmsc_hvaa_edge_stren_array", 400, 36},
    {"copy", "dmsc_uu_con_par_array", 436, 8},
    {"copy", "dmsc_uu_full_en_array", 444, 8},
    {"copy", "dmsc_g_std_stren_array", 452, 36},
    {"copy", "dmsc_uu_thres_array", 488, 36},
    {"copy", "dmsc_uu_stren_array", 524, 36},
    {"copy", "dmsc_alias_con_par_array", 560, 12},
    {"copy", "dmsc_alias_stren_array", 572, 36},
    {"copy", "dmsc_alias_thres_1_array", 608, 36},
    {"copy", "dmsc_alias_thres_2_array", 644, 36},
    {"copy", "dmsc_nor_con_par_array", 680, 8},
    {"copy", "dmsc_nor_alias_blur_thres_array", 688, 36},
    {"copy", "dmsc_nor_alias_blur_stren_array", 724, 36},
    {"copy", "dmsc_nor_uu_wei_stren_array", 760, 36},
    {"copy", "dmsc_alias_dir_diff_thres_rb_array", 796, 36},
    {"copy", "dmsc_alias_dir_diff_thres_g_array", 832, 36},
    {"copy", "dmsc_alias_dir_intp_sp_stren_array", 868, 36},
    {"copy", "dmsc_alias_fusion_thres_1_array", 904, 36},
    {"copy", "dmsc_alias_fusion_thres_2_array", 940, 36},
    {"copy", "dmsc_alias_fusion_alpha_array", 976, 36},
    {"copy", "dmsc_alias_fusion_slope_2", 1012, 4},
    {"copy", "dmsc_sp_nor_alias_thres_array", 1016, 36},
    {"copy", "dmsc_sp_d_con_array", 1052, 8},
    {"copy", "dmsc_sp_d_con_0_array", 1060, 8},
    {"copy", "dmsc_sp_d_limit_array", 1068, 8},
    {"copy", "dmsc_sp_d_flat_thres_array", 1076, 36},
    {"copy", "dmsc_sp_d_flat_stren_array", 1112, 36},
    {"copy", "dmsc_sp_d_flat_slope_array", 1148, 36},
    {"copy", "dmsc_sp_d_v2_win5_thres_array", 1184, 36},
    {"copy", "dmsc_sp_d_v2_sigma_1_array", 1220, 36},
    {"copy", "dmsc_sp_d_dir_sigma_array", 1256, 36},
    {"copy", "dmsc_sp_d_dir_thres_array", 1292, 36},
    {"copy", "dmsc_sp_d_w_sp_stren_array", 1328, 36},
    {"copy", "dmsc_sp_d_b_sp_stren_array", 1364, 36},
    {"copy", "dmsc_sp_d_ll_thres_array", 1400, 36},
    {"copy", "dmsc_sp_d_ll_stren_array", 1436, 36},
    {"copy", "dmsc_sp_d_hl_thres_array", 1472, 36},
    {"copy", "dmsc_sp_d_hl_stren_array", 1508, 36},
    {"copy", "dmsc_sp_d_oe_stren_array", 1544, 36},
    {"copy", "dmsc_sp_ud_con_0_array", 1580, 68},
    {"copy", "dmsc_sp_ud_limit_array", 1648, 8},
    {"copy", "dmsc_sp_ud_flat_thres_array", 1656, 36},
    {"copy", "dmsc_sp_ud_flat_stren_array", 1692, 36},
    {"copy", "dmsc_sp_ud_flat_slope_array", 1728, 36},
    {"copy", "dmsc_sp_ud_v2_sigma_1_array", 1764, 36},
    {"copy", "dmsc_sp_ud_w_sp_stren_array", 1800, 36},
    {"copy", "dmsc_sp_ud_b_sp_stren_array", 1836, 36},
    {"copy", "dmsc_sp_ud_std_thres_array", 1872, 36},
    {"copy", "dmsc_sp_ud_std_stren_array", 1908, 36},
    {"copy", "dmsc_sp_ud_ll_thres_array", 1944, 36},
    {"copy", "dmsc_sp_ud_ll_stren_array", 1980, 36},
    {"copy", "dmsc_sp_ud_hl_thres_array", 2016, 36},
    {"copy", "dmsc_sp_ud_hl_stren_array", 2052, 36},
    {"copy", "dmsc_sp_ud_oe_stren_array", 2088, 36},
    {"copy", "dmsc_sp_ud_g_lap_3_array", 2124, 8},
    {"copy", "dmsc_sp_ud_g_lap_3_std_thres_array", 2132, 36},
    {"copy", "dmsc_sp_ud_g_lap_3_std_stren_array", 2168, 36},
    {"copy", "dmsc_fc_en_array", 2204, 8},
    {"copy", "dmsc_fc_slope_array", 2212, 20},
    {"copy", "dmsc_fc_alias_stren_array", 2232, 36},
    {"copy", "dmsc_fc_alias_thres_array", 2268, 36},
    {"copy", "dmsc_fc_t1_stren_array", 2304, 36},
    {"copy", "dmsc_fc_t1_g_std_low_array", 2340, 36},
    {"copy", "dmsc_fc_t1_g_std_high_array", 2376, 36},
    {"copy", "dmsc_fc_t1_sat_low_array", 2412, 36},
    {"copy", "dmsc_fc_t1_sat_high_array", 2448, 36},
    {"copy", "dmsc_fc_t1_lum_low_array", 2484, 36},
    {"copy", "dmsc_fc_t1_lum_high_array", 2520, 36},
    {"copy", "dmsc_fc_t1_h_value_array", 2556, 36},
    {"copy", "dmsc_fc_t1_h_range_array", 2592, 36},
    {"copy", "dmsc_fc_t2_stren_array", 2628, 36},
    {"copy", "dmsc_fc_t2_g_std_low_array", 2664, 36},
    {"copy", "dmsc_fc_t2_g_std_high_array", 2700, 36},
    {"copy", "dmsc_fc_t2_sat_low_array", 2736, 36},
    {"copy", "dmsc_fc_t2_sat_high_array", 2772, 36},
    {"copy", "dmsc_fc_t2_lum_low_array", 2808, 36},
    {"copy", "dmsc_fc_t2_lum_high_array", 2844, 36},
    {"copy", "dmsc_fc_t2_h_value_array", 2880, 36},
    {"copy", "dmsc_fc_t2_h_range_array", 2916, 36},
    {"copy", "dmsc_fc_oe_value_thres_array", 2952, 36},
    {"copy", "dmsc_fc_oe_num_thres_array", 2988, 36},
    {"copy", "dmsc_fc_oe_stren_array", 3024, 36},
    {"copy", "dmsc_fc_oe_h_low_array", 3060, 36},
    {"copy", "dmsc_fc_oe_h_diff_array", 3096, 36},
    {"copy", "dmsc_fc_oe_sat_low_array", 3132, 36},
    {"copy", "dmsc_fc_oe_sat_high_array", 3168, 36},
    {"copy", "dmsc_fc_lum_thres_array", 3204, 36},
    {"copy", "dmsc_fc_lum_stren_array", 3240, 36},
    {"copy", "dmsc_deir_con_par_array", 3276, 12},
    {"copy", "dmsc_deir_rgb_oe_h_array", 3288, 36},
    {"copy", "dmsc_deir_rgb_oe_l_array", 3324, 36},
    {"copy", "dmsc_deir_ir_oe_h_array", 3360, 36},
    {"copy", "dmsc_deir_ir_oe_l_array", 3396, 36},
    {"copy", "dmsc_deir_fusion_thres_array", 3432, 36},
    {"copy", "dmsc_deir_fusion_stren_array", 3468, 36},
    {"copy", "dmsc_deir_r_array", 3504, 32},
    {"copy", "dmsc_deir_g_array", 3536, 32},
    {"copy", "dmsc_deir_b_array", 3568, 32},
    {"copy", "dmsc_h_gain_con_array", 3600, 28},
    {"copy", "dmsc_h_gain_p1_value_array", 3628, 36},
    {"copy", "dmsc_h_gain_p1_range_array", 3664, 36},
    {"copy", "dmsc_h_gain_p1_stren_array", 3700, 36},
    {"copy", "dmsc_h_gain_p2_value_array", 3736, 36},
    {"copy", "dmsc_h_gain_p2_range_array", 3772, 36},
    {"copy", "dmsc_h_gain_p2_stren_array", 3808, 36},
    {"copy", "dmsc_h_gain_p3_value_array", 3844, 36},
    {"copy", "dmsc_h_gain_p3_range_array", 3880, 36},
    {"copy", "dmsc_h_gain_p3_stren_array", 3916, 36},
    {"copy", "dmsc_uu_np_0_array", 3952, 36},
    {"copy", "dmsc_uu_np_1_array", 3988, 36},
    {"copy", "dmsc_uu_np_2_array", 4024, 36},
    {"copy", "dmsc_uu_np_3_array", 4060, 36},
    {"copy", "dmsc_uu_np_4_array", 4096, 36},
    {"copy", "dmsc_uu_np_5_array", 4132, 36},
    {"copy", "dmsc_uu_np_6_array", 4168, 36},
    {"copy", "dmsc_uu_np_7_array", 4204, 36},
    {"copy", "dmsc_uu_np_8_array", 4240, 36},
    {"copy", "dmsc_uu_np_9_array", 4276, 36},
    {"copy", "dmsc_uu_np_10_array", 4312, 36},
    {"copy", "dmsc_uu_np_11_array", 4348, 36},
    {"copy", "dmsc_uu_np_12_array", 4384, 36},
    {"copy", "dmsc_uu_np_13_array", 4420, 36},
    {"copy", "dmsc_uu_np_14_array", 4456, 36},
    {"copy", "dmsc_uu_np_15_array", 4492, 36},
    {"copy", "dmsc_sp_d_wei_np_0_array", 4528, 36},
    {"copy", "dmsc_sp_d_wei_np_1_array", 4564, 36},
    {"copy", "dmsc_sp_d_wei_np_2_array", 4600, 36},
    {"copy", "dmsc_sp_d_wei_np_3_array", 4636, 36},
    {"copy", "dmsc_sp_d_wei_np_4_array", 4672, 36},
    {"copy", "dmsc_sp_d_wei_np_5_array", 4708, 36},
    {"copy", "dmsc_sp_d_wei_np_6_array", 4744, 36},
    {"copy", "dmsc_sp_d_wei_np_7_array", 4780, 36},
    {"copy", "dmsc_sp_d_wei_np_8_array", 4816, 36},
    {"copy", "dmsc_sp_d_wei_np_9_array", 4852, 36},
    {"copy", "dmsc_sp_d_wei_np_10_array", 4888, 36},
    {"copy", "dmsc_sp_d_wei_np_11_array", 4924, 36},
    {"copy", "dmsc_sp_d_wei_np_12_array", 4960, 36},
    {"copy", "dmsc_sp_d_wei_np_13_array", 4996, 36},
    {"copy", "dmsc_sp_d_wei_np_14_array", 5032, 36},
    {"copy", "dmsc_sp_d_wei_np_15_array", 5068, 36},
    {"copy", "dmsc_sp_d_wei_np_16_array", 5104, 36},
    {"copy", "dmsc_sp_d_wei_np_17_array", 5140, 36},
    {"copy", "dmsc_sp_d_wei_np_18_array", 5176, 36},
    {"copy", "dmsc_sp_d_wei_np_19_array", 5212, 36},
    {"copy", "dmsc_sp_d_wei_np_20_array", 5248, 36},
    {"copy", "dmsc_sp_d_wei_np_21_array", 5284, 36},
    {"copy", "dmsc_sp_d_wei_np_22_array", 5320, 36},
    {"copy", "dmsc_sp_d_wei_np_23_array", 5356, 36},
    {"copy", "dmsc_sp_d_wei_np_24_array", 5392, 36},
    {"copy", "dmsc_sp_d_wei_np_25_array", 5428, 36},
    {"copy", "dmsc_sp_d_wei_np_26_array", 5464, 36},
    {"copy", "dmsc_sp_d_wei_np_27_array", 5500, 36},
    {"copy", "dmsc_sp_d_wei_np_28_array", 5536, 36},
    {"copy", "dmsc_sp_d_wei_np_29_array", 5572, 36},
    {"copy", "dmsc_sp_d_wei_np_30_array", 5608, 36},
    {"copy", "dmsc_sp_d_wei_np_31_array", 5644, 36},
    {"copy", "dmsc_sp_ud_wei_np_0_array", 5680, 36},
    {"copy", "dmsc_sp_ud_wei_np_1_array", 5716, 36},
    {"copy", "dmsc_sp_ud_wei_np_2_array", 5752, 36},
    {"copy", "dmsc_sp_ud_wei_np_3_array", 5788, 36},
    {"copy", "dmsc_sp_ud_wei_np_4_array", 5824, 36},
    {"copy", "dmsc_sp_ud_wei_np_5_array", 5860, 36},
    {"copy", "dmsc_sp_ud_wei_np_6_array", 5896, 36},
    {"copy", "dmsc_sp_ud_wei_np_7_array", 5932, 36},
    {"copy", "dmsc_sp_ud_wei_np_8_array", 5968, 36},
    {"copy", "dmsc_sp_ud_wei_np_9_array", 6004, 36},
    {"copy", "dmsc_sp_ud_wei_np_10_array", 6040, 36},
    {"copy", "dmsc_sp_ud_wei_np_11_array", 6076, 36},
    {"copy", "dmsc_sp_ud_wei_np_12_array", 6112, 36},
    {"copy", "dmsc_sp_ud_wei_np_13_array", 6148, 36},
    {"copy", "dmsc_sp_ud_wei_np_14_array", 6184, 36},
    {"copy", "dmsc_sp_ud_wei_np_15_array", 6220, 36},
    {"copy", "dmsc_sp_ud_wei_np_16_array", 6256, 36},
    {"copy", "dmsc_sp_ud_wei_np_17_array", 6292, 36},
    {"copy", "dmsc_sp_ud_wei_np_18_array", 6328, 36},
    {"copy", "dmsc_sp_ud_wei_np_19_array", 6364, 36},
    {"copy", "dmsc_sp_ud_wei_np_20_array", 6400, 36},
    {"copy", "dmsc_sp_ud_wei_np_21_array", 6436, 36},
    {"copy", "dmsc_sp_ud_wei_np_22_array", 6472, 36},
    {"copy", "dmsc_sp_ud_wei_np_23_array", 6508, 36},
    {"copy", "dmsc_sp_ud_wei_np_24_array", 6544, 36},
    {"copy", "dmsc_sp_ud_wei_np_25_array", 6580, 36},
    {"copy", "dmsc_sp_ud_wei_np_26_array", 6616, 36},
    {"copy", "dmsc_sp_ud_wei_np_27_array", 6652, 36},
    {"copy", "dmsc_sp_ud_wei_np_28_array", 6688, 36},
    {"copy", "dmsc_sp_ud_wei_np_29_array", 6724, 36},
    {"copy", "dmsc_sp_ud_wei_np_30_array", 6760, 36},
    {"copy", "dmsc_sp_ud_wei_np_31_array", 6796, 36},
    {"copy", "dmsc_r_gain_0_array", 6832, 36},
    {"copy", "dmsc_r_gain_1_array", 6868, 36},
    {"copy", "dmsc_r_gain_2_array", 6904, 36},
    {"copy", "dmsc_r_gain_3_array", 6940, 36},
    {"copy", "dmsc_r_gain_4_array", 6976, 36},
    {"copy", "dmsc_r_gain_5_array", 7012, 36},
    {"copy", "dmsc_r_gain_6_array", 7048, 36},
    {"copy", "dmsc_r_gain_7_array", 7084, 36},
    {"copy", "dmsc_r_gain_8_array", 7120, 36},
    {"copy", "dmsc_r_gain_9_array", 7156, 36},
    {"copy", "dmsc_r_gain_10_array", 7192, 36},
    {"copy", "dmsc_r_gain_11_array", 7228, 36},
    {"copy", "dmsc_r_gain_12_array", 7264, 36},
    {"copy", "dmsc_r_gain_13_array", 7300, 36},
    {"copy", "dmsc_g_gain_0_array", 7336, 36},
    {"copy", "dmsc_g_gain_1_array", 7372, 36},
    {"copy", "dmsc_g_gain_2_array", 7408, 36},
    {"copy", "dmsc_g_gain_3_array", 7444, 36},
    {"copy", "dmsc_g_gain_4_array", 7480, 36},
    {"copy", "dmsc_g_gain_5_array", 7516, 36},
    {"copy", "dmsc_g_gain_6_array", 7552, 36},
    {"copy", "dmsc_g_gain_7_array", 7588, 36},
    {"copy", "dmsc_g_gain_8_array", 7624, 36},
    {"copy", "dmsc_g_gain_9_array", 7660, 36},
    {"copy", "dmsc_g_gain_10_array", 7696, 36},
    {"copy", "dmsc_g_gain_11_array", 7732, 36},
    {"copy", "dmsc_g_gain_12_array", 7768, 36},
    {"copy", "dmsc_g_gain_13_array", 7804, 36},
    {"copy", "dmsc_b_gain_0_array", 7840, 36},
    {"copy", "dmsc_b_gain_1_array", 7876, 36},
    {"copy", "dmsc_b_gain_2_array", 7912, 36},
    {"copy", "dmsc_b_gain_3_array", 7948, 36},
    {"copy", "dmsc_b_gain_4_array", 7984, 36},
    {"copy", "dmsc_b_gain_5_array", 8020, 36},
    {"copy", "dmsc_b_gain_6_array", 8056, 36},
    {"copy", "dmsc_b_gain_7_array", 8092, 36},
    {"copy", "dmsc_b_gain_8_array", 8128, 36},
    {"copy", "dmsc_b_gain_9_array", 8164, 36},
    {"copy", "dmsc_b_gain_10_array", 8200, 36},
    {"copy", "dmsc_b_gain_11_array", 8236, 36},
    {"copy", "dmsc_b_gain_12_array", 8272, 36},
    {"copy", "dmsc_b_gain_13_array", 8308, 36},
    {"other", "tisp_dmsc_all_reg_refresh", 0, 0},
};
#define VM_tisp_dmsc_param_array_set_FINAL 0
static const struct vm_row vm_tisp_dpc_param_array_get[] = {
    {"copy", "ctr_md_np_array", 0, 64},
    {"copy", "ctr_std_np_array", 64, 64},
    {"copy", "dpc_s_con_par_array", 128, 20},
    {"copy", "dpc_d_m1_fthres_array", 148, 36},
    {"copy", "dpc_d_m1_dthres_array", 184, 36},
    {"copy", "dpc_d_m1_con_par_array", 220, 12},
    {"copy", "dpc_d_m2_level_array", 232, 36},
    {"copy", "dpc_d_m2_hthres_array", 268, 36},
    {"copy", "dpc_d_m2_lthres_array", 304, 36},
    {"copy", "dpc_d_m2_p0_d1_thres_array", 340, 36},
    {"copy", "dpc_d_m2_p1_d1_thres_array", 376, 36},
    {"copy", "dpc_d_m2_p2_d1_thres_array", 412, 36},
    {"copy", "dpc_d_m2_p3_d1_thres_array", 448, 36},
    {"copy", "dpc_d_m2_p0_d2_thres_array", 484, 36},
    {"copy", "dpc_d_m2_p1_d2_thres_array", 520, 36},
    {"copy", "dpc_d_m2_p2_d2_thres_array", 556, 36},
    {"copy", "dpc_d_m2_p3_d2_thres_array", 592, 36},
    {"copy", "dpc_d_m2_con_par_array", 628, 20},
    {"copy", "dpc_d_m3_fthres_array", 648, 36},
    {"copy", "dpc_d_m3_dthres_array", 684, 36},
    {"copy", "dpc_d_m3_con_par_array", 720, 16},
    {"copy", "dpc_d_cor_par_array", 736, 44},
    {"copy", "ctr_stren_array", 780, 36},
    {"copy", "ctr_md_thres_array", 816, 36},
    {"copy", "ctr_el_thres_array", 852, 36},
    {"copy", "ctr_eh_thres_array", 888, 36},
    {"copy", "dpc_d_m1_fthres_wdr_array", 924, 36},
    {"copy", "dpc_d_m1_dthres_wdr_array", 960, 36},
    {"copy", "dpc_d_m3_fthres_wdr_array", 996, 36},
    {"copy", "dpc_d_m3_dthres_wdr_array", 1032, 36},
    {"copy", "ctr_con_par_array", 1068, 28},
};
#define VM_tisp_dpc_param_array_get_FINAL 1096
static const struct vm_row vm_tisp_gib_param_array_get[] = {
    {"copy", "tiziano_gib_config_line", 0, 48},
    {"copy", "tiziano_gib_r_g_linear", 48, 8},
    {"copy", "tiziano_gib_b_ir_linear", 56, 8},
    {"copy", "tiziano_gib_deirm_blc_r_linear", 64, 36},
    {"copy", "tiziano_gib_deirm_blc_gr_linear", 100, 36},
    {"copy", "tiziano_gib_deirm_blc_gb_linear", 136, 36},
    {"copy", "tiziano_gib_deirm_blc_b_linear", 172, 36},
    {"copy", "tiziano_gib_deirm_blc_ir_linear", 208, 36},
    {"copy", "gib_ir_point", 244, 16},
    {"copy", "gib_ir_reser", 260, 60},
    {"copy", "tiziano_gib_deir_r_h", 320, 132},
    {"copy", "tiziano_gib_deir_g_h", 452, 132},
    {"copy", "tiziano_gib_deir_b_h", 584, 132},
    {"copy", "tiziano_gib_deir_r_m", 716, 132},
    {"copy", "tiziano_gib_deir_g_m", 848, 132},
    {"copy", "tiziano_gib_deir_b_m", 980, 132},
    {"copy", "tiziano_gib_deir_r_l", 1112, 132},
    {"copy", "tiziano_gib_deir_g_l", 1244, 132},
    {"copy", "tiziano_gib_deir_b_l", 1376, 132},
    {"copy", "tiziano_gib_deir_matrix_h", 1508, 60},
    {"copy", "tiziano_gib_deir_matrix_m", 1568, 60},
    {"copy", "tiziano_gib_deir_matrix_l", 1628, 60},
};
#define VM_tisp_gib_param_array_get_FINAL 1688
static const struct vm_row vm_tisp_mdns_param_array_get[] = {
    {"copy", "mdns_y_filter_en_array", 0, 4},
    {"copy", "mdns_y_sf_cur_en_array", 4, 4},
    {"copy", "mdns_y_sf_ref_en_array", 8, 4},
    {"copy", "mdns_y_debug_array", 12, 4},
    {"copy", "mdns_uv_filter_en_array", 16, 4},
    {"copy", "mdns_uv_sf_cur_en_array", 20, 4},
    {"copy", "mdns_uv_sf_ref_en_array", 24, 4},
    {"copy", "mdns_uv_debug_array", 28, 4},
    {"copy", "mdns_ass_enable_array", 32, 4},
    {"copy", "mdns_sta_inter_en_array", 36, 4},
    {"copy", "mdns_sta_group_num_array", 40, 4},
    {"copy", "mdns_sta_max_num_array", 44, 4},
    {"copy", "mdns_bgm_enable_array", 48, 4},
    {"copy", "mdns_bgm_inter_en_array", 52, 4},
    {"copy", "mdns_psn_enable_array", 56, 4},
    {"copy", "mdns_psn_max_num_array", 60, 4},
    {"copy", "mdns_ref_wei_byps_array", 64, 4},
    {"copy", "mdns_out_adj_mode_y_array", 68, 4},
    {"copy", "mdns_out_adj_mode_c_array", 72, 4},
    {"copy", "mdns_y_sad_win_opt_array", 76, 36},
    {"copy", "mdns_y_sad_ave_thres_array", 112, 36},
    {"copy", "mdns_y_sad_ave_slope_array", 148, 36},
    {"copy", "mdns_y_sad_dtb_thres_array", 184, 36},
    {"copy", "mdns_y_sad_ass_thres_array", 220, 36},
    {"copy", "mdns_y_sta_blk_size_array", 256, 36},
    {"copy", "mdns_y_sta_win_opt_array", 292, 36},
    {"copy", "mdns_y_sta_ave_thres_array", 328, 36},
    {"copy", "mdns_y_sta_dtb_thres_array", 364, 36},
    {"copy", "mdns_y_sta_ass_thres_array", 400, 36},
    {"copy", "mdns_y_sta_motion_thres_array", 436, 36},
    {"copy", "mdns_y_ref_wei_sta_array", 472, 64},
    {"copy", "mdns_y_ref_wei_psn_array", 536, 64},
    {"copy", "mdns_y_ref_wei_mv_array", 600, 36},
    {"copy", "mdns_y_ref_wei_fake_array", 636, 36},
    {"copy", "mdns_y_ref_wei_sta_fs_opt_array", 672, 36},
    {"copy", "mdns_y_ref_wei_psn_fs_opt_array", 708, 36},
    {"copy", "mdns_y_ref_wei_f_max_array", 744, 36},
    {"copy", "mdns_y_ref_wei_f_min_array", 780, 36},
    {"copy", "mdns_y_ref_wei_b_max_array", 816, 36},
    {"copy", "mdns_y_ref_wei_b_min_array", 852, 36},
    {"copy", "mdns_y_ref_wei_r_max_array", 888, 36},
    {"copy", "mdns_y_ref_wei_r_min_array", 924, 36},
    {"copy", "mdns_y_ref_wei_increase_array", 960, 36},
    {"copy", "mdns_y_corner_length_t_array", 996, 36},
    {"copy", "mdns_y_corner_length_b_array", 1032, 36},
    {"copy", "mdns_y_corner_length_l_array", 1068, 36},
    {"copy", "mdns_y_corner_length_r_array", 1104, 36},
    {"copy", "mdns_y_edge_win_opt_array", 1140, 36},
    {"copy", "mdns_y_edge_div_opt_array", 1176, 36},
    {"copy", "mdns_y_edge_type_opt_array", 1212, 36},
    {"copy", "mdns_y_luma_win_opt_array", 1248, 36},
    {"copy", "mdns_y_dtb_div_opt_array", 1284, 36},
    {"copy", "mdns_y_dtb_squ_en_array", 1320, 36},
    {"copy", "mdns_y_dtb_squ_div_opt_array", 1356, 36},
    {"copy", "mdns_y_ass_win_opt_array", 1392, 36},
    {"copy", "mdns_y_ass_div_opt_array", 1428, 36},
    {"copy", "mdns_y_hist_sad_en_array", 1464, 36},
    {"copy", "mdns_y_hist_sta_en_array", 1500, 36},
    {"copy", "mdns_y_hist_num_thres_array", 1536, 36},
    {"copy", "mdns_y_hist_cmp_thres0_array", 1572, 36},
    {"copy", "mdns_y_hist_cmp_thres1_array", 1608, 36},
    {"copy", "mdns_y_hist_cmp_thres2_array", 1644, 36},
    {"copy", "mdns_y_hist_cmp_thres3_array", 1680, 36},
    {"copy", "mdns_y_hist_thres0_array", 1716, 36},
    {"copy", "mdns_y_hist_thres1_array", 1752, 36},
    {"copy", "mdns_y_hist_thres2_array", 1788, 36},
    {"copy", "mdns_y_hist_thres3_array", 1824, 36},
    {"copy", "mdns_y_edge_thr_adj_seg_array", 1860, 36},
    {"copy", "mdns_y_luma_thr_adj_seg_array", 1896, 36},
    {"copy", "mdns_y_dtb_thr_adj_seg_array", 1932, 36},
    {"copy", "mdns_y_ass_thr_adj_seg_array", 1968, 36},
    {"copy", "mdns_y_corner_thr_adj_value_array", 2004, 36},
    {"copy", "mdns_y_edge_thr_adj_value0_array", 2040, 36},
    {"copy", "mdns_y_edge_thr_adj_value1_array", 2076, 36},
    {"copy", "mdns_y_edge_thr_adj_value2_array", 2112, 36},
    {"copy", "mdns_y_edge_thr_adj_value3_array", 2148, 36},
    {"copy", "mdns_y_edge_thr_adj_value4_array", 2184, 36},
    {"copy", "mdns_y_edge_thr_adj_value5_array", 2220, 36},
    {"copy", "mdns_y_luma_thr_adj_value0_array", 2256, 36},
    {"copy", "mdns_y_luma_thr_adj_value1_array", 2292, 36},
    {"copy", "mdns_y_luma_thr_adj_value2_array", 2328, 36},
    {"copy", "mdns_y_luma_thr_adj_value3_array", 2364, 36},
    {"copy", "mdns_y_luma_thr_adj_value4_array", 2400, 36},
    {"copy", "mdns_y_luma_thr_adj_value5_array", 2436, 36},
    {"copy", "mdns_y_dtb_thr_adj_value0_array", 2472, 36},
    {"copy", "mdns_y_dtb_thr_adj_value1_array", 2508, 36},
    {"copy", "mdns_y_dtb_thr_adj_value2_array", 2544, 36},
    {"copy", "mdns_y_dtb_thr_adj_value3_array", 2580, 36},
    {"copy", "mdns_y_dtb_thr_adj_value4_array", 2616, 36},
    {"copy", "mdns_y_dtb_thr_adj_value5_array", 2652, 36},
    {"copy", "mdns_y_ass_thr_adj_value0_array", 2688, 36},
    {"copy", "mdns_y_ass_thr_adj_value1_array", 2724, 36},
    {"copy", "mdns_y_ass_thr_adj_value2_array", 2760, 36},
    {"copy", "mdns_y_ass_thr_adj_value3_array", 2796, 36},
    {"copy", "mdns_y_ass_thr_adj_value4_array", 2832, 36},
    {"copy", "mdns_y_ass_thr_adj_value5_array", 2868, 36},
    {"copy", "mdns_y_edge_wei_adj_seg_array", 2904, 36},
    {"copy", "mdns_y_luma_wei_adj_seg_array", 2940, 36},
    {"copy", "mdns_y_dtb_wei_adj_seg_array", 2976, 36},
    {"copy", "mdns_y_ass_wei_adj_seg_array", 3012, 36},
    {"copy", "mdns_y_sad_wei_adj_seg_array", 3048, 36},
    {"copy", "mdns_y_corner_wei_adj_value_array", 3084, 36},
    {"copy", "mdns_y_edge_wei_adj_value0_array", 3120, 36},
    {"copy", "mdns_y_edge_wei_adj_value1_array", 3156, 36},
    {"copy", "mdns_y_edge_wei_adj_value2_array", 3192, 36},
    {"copy", "mdns_y_edge_wei_adj_value3_array", 3228, 36},
    {"copy", "mdns_y_edge_wei_adj_value4_array", 3264, 36},
    {"copy", "mdns_y_edge_wei_adj_value5_array", 3300, 36},
    {"copy", "mdns_y_luma_wei_adj_value0_array", 3336, 36},
    {"copy", "mdns_y_luma_wei_adj_value1_array", 3372, 36},
    {"copy", "mdns_y_luma_wei_adj_value2_array", 3408, 36},
    {"copy", "mdns_y_luma_wei_adj_value3_array", 3444, 36},
    {"copy", "mdns_y_luma_wei_adj_value4_array", 3480, 36},
    {"copy", "mdns_y_luma_wei_adj_value5_array", 3516, 36},
    {"copy", "mdns_y_dtb_wei_adj_value0_array", 3552, 36},
    {"copy", "mdns_y_dtb_wei_adj_value1_array", 3588, 36},
    {"copy", "mdns_y_dtb_wei_adj_value2_array", 3624, 36},
    {"copy", "mdns_y_dtb_wei_adj_value3_array", 3660, 36},
    {"copy", "mdns_y_dtb_wei_adj_value4_array", 3696, 36},
    {"copy", "mdns_y_dtb_wei_adj_value5_array", 3732, 36},
    {"copy", "mdns_y_ass_wei_adj_value0_array", 3768, 36},
    {"copy", "mdns_y_ass_wei_adj_value1_array", 3804, 36},
    {"copy", "mdns_y_ass_wei_adj_value2_array", 3840, 36},
    {"copy", "mdns_y_ass_wei_adj_value3_array", 3876, 36},
    {"copy", "mdns_y_ass_wei_adj_value4_array", 3912, 36},
    {"copy", "mdns_y_ass_wei_adj_value5_array", 3948, 36},
    {"copy", "mdns_y_sad_wei_adj_value0_array", 3984, 36},
    {"copy", "mdns_y_sad_wei_adj_value1_array", 4020, 36},
    {"copy", "mdns_y_sad_wei_adj_value2_array", 4056, 36},
    {"copy", "mdns_y_sad_wei_adj_value3_array", 4092, 36},
    {"copy", "mdns_y_sad_wei_adj_value4_array", 4128, 36},
    {"copy", "mdns_y_sad_wei_adj_value5_array", 4164, 36},
    {"copy", "mdns_y_sad_ave_thres_wdr_array", 4200, 36},
    {"copy", "mdns_y_sad_ass_thres_wdr_array", 4236, 36},
    {"copy", "mdns_y_sta_ave_thres_wdr_array", 4272, 36},
    {"copy", "mdns_y_sta_ass_thres_wdr_array", 4308, 36},
    {"copy", "mdns_y_sta_motion_thres_wdr_array", 4344, 36},
    {"copy", "mdns_y_ref_wei_b_max_wdr_array", 4380, 36},
    {"copy", "mdns_y_ref_wei_b_min_wdr_array", 4416, 36},
    {"copy", "mdns_y_pspa_cur_median_win_opt_array", 4452, 36},
    {"copy", "mdns_y_pspa_cur_bi_thres_array", 4488, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei_seg_array", 4524, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei0_array", 4560, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei1_array", 4596, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei2_array", 4632, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei3_array", 4668, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei4_array", 4704, 36},
    {"copy", "mdns_y_pspa_cur_lmt_op_en_array", 4740, 36},
    {"copy", "mdns_y_pspa_cur_lmt_wei_array", 4776, 36},
    {"copy", "mdns_y_pspa_ref_median_win_opt_array", 4812, 36},
    {"copy", "mdns_y_pspa_ref_bi_thres_array", 4848, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei_seg_array", 4884, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei0_array", 4920, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei1_array", 4956, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei2_array", 4992, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei3_array", 5028, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei4_array", 5064, 36},
    {"copy", "mdns_y_pspa_ref_lmt_op_en_array", 5100, 36},
    {"copy", "mdns_y_pspa_ref_lmt_wei_array", 5136, 36},
    {"copy", "mdns_y_piir_edge_thres0_array", 5172, 36},
    {"copy", "mdns_y_piir_edge_thres1_array", 5208, 36},
    {"copy", "mdns_y_piir_edge_thres2_array", 5244, 36},
    {"copy", "mdns_y_piir_edge_wei0_array", 5280, 36},
    {"copy", "mdns_y_piir_edge_wei1_array", 5316, 36},
    {"copy", "mdns_y_piir_edge_wei2_array", 5352, 36},
    {"copy", "mdns_y_piir_edge_wei3_array", 5388, 36},
    {"copy", "mdns_y_piir_cur_fs_wei_array", 5424, 36},
    {"copy", "mdns_y_piir_ref_fs_wei_array", 5460, 36},
    {"copy", "mdns_y_pspa_fnl_fus_thres_array", 5496, 36},
    {"copy", "mdns_y_pspa_fnl_fus_swei_array", 5532, 36},
    {"copy", "mdns_y_pspa_fnl_fus_dwei_array", 5568, 36},
    {"copy", "mdns_y_fspa_cur_fus_seg_array", 5604, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_0_array", 5640, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_16_array", 5676, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_32_array", 5712, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_48_array", 5748, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_64_array", 5784, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_80_array", 5820, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_96_array", 5856, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_112_array", 5892, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_128_array", 5928, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_144_array", 5964, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_160_array", 6000, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_176_array", 6036, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_192_array", 6072, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_208_array", 6108, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_224_array", 6144, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_240_array", 6180, 36},
    {"copy", "mdns_y_fspa_ref_fus_seg_array", 6216, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_0_array", 6252, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_16_array", 6288, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_32_array", 6324, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_48_array", 6360, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_64_array", 6396, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_80_array", 6432, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_96_array", 6468, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_112_array", 6504, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_128_array", 6540, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_144_array", 6576, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_160_array", 6612, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_176_array", 6648, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_192_array", 6684, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_208_array", 6720, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_224_array", 6756, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_240_array", 6792, 36},
    {"copy", "mdns_y_fiir_edge_thres0_array", 6828, 36},
    {"copy", "mdns_y_fiir_edge_thres1_array", 6864, 36},
    {"copy", "mdns_y_fiir_edge_thres2_array", 6900, 36},
    {"copy", "mdns_y_fiir_edge_wei0_array", 6936, 36},
    {"copy", "mdns_y_fiir_edge_wei1_array", 6972, 36},
    {"copy", "mdns_y_fiir_edge_wei2_array", 7008, 36},
    {"copy", "mdns_y_fiir_edge_wei3_array", 7044, 36},
    {"copy", "mdns_y_fiir_fus_seg_array", 7080, 36},
    {"copy", "mdns_y_fiir_fus_wei0_array", 7116, 36},
    {"copy", "mdns_y_fiir_fus_wei1_array", 7152, 36},
    {"copy", "mdns_y_fiir_fus_wei2_array", 7188, 36},
    {"copy", "mdns_y_fiir_fus_wei3_array", 7224, 36},
    {"copy", "mdns_y_fiir_fus_wei4_array", 7260, 36},
    {"copy", "mdns_y_fiir_fus_wei5_array", 7296, 36},
    {"copy", "mdns_y_fiir_fus_wei6_array", 7332, 36},
    {"copy", "mdns_y_fiir_fus_wei7_array", 7368, 36},
    {"copy", "mdns_y_fiir_fus_wei8_array", 7404, 36},
    {"copy", "mdns_y_con_thres_array", 7440, 36},
    {"copy", "mdns_y_con_stren_array", 7476, 36},
    {"copy", "mdns_y_pspa_cur_median_win_opt_wdr_array", 7512, 36},
    {"copy", "mdns_y_pspa_cur_bi_thres_wdr_array", 7548, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei0_wdr_array", 7584, 36},
    {"copy", "mdns_y_pspa_ref_median_win_opt_wdr_array", 7620, 36},
    {"copy", "mdns_y_pspa_ref_bi_thres_wdr_array", 7656, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei0_wdr_array", 7692, 36},
    {"copy", "mdns_y_piir_cur_fs_wei_wdr_array", 7728, 36},
    {"copy", "mdns_y_piir_ref_fs_wei_wdr_array", 7764, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_144_wdr_array", 7800, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_160_wdr_array", 7836, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_176_wdr_array", 7872, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_192_wdr_array", 7908, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_208_wdr_array", 7944, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_224_wdr_array", 7980, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_240_wdr_array", 8016, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_144_wdr_array", 8052, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_160_wdr_array", 8088, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_176_wdr_array", 8124, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_192_wdr_array", 8160, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_208_wdr_array", 8196, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_224_wdr_array", 8232, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_240_wdr_array", 8268, 36},
    {"copy", "mdns_y_fiir_fus_wei0_wdr_array", 8304, 36},
    {"copy", "mdns_y_fiir_fus_wei1_wdr_array", 8340, 36},
    {"copy", "mdns_y_fiir_fus_wei2_wdr_array", 8376, 36},
    {"copy", "mdns_y_fiir_fus_wei3_wdr_array", 8412, 36},
    {"copy", "mdns_y_fiir_fus_wei4_wdr_array", 8448, 36},
    {"copy", "mdns_y_fiir_fus_wei5_wdr_array", 8484, 36},
    {"copy", "mdns_y_fiir_fus_wei6_wdr_array", 8520, 36},
    {"copy", "mdns_y_fiir_fus_wei7_wdr_array", 8556, 36},
    {"copy", "mdns_y_fiir_fus_wei8_wdr_array", 8592, 36},
    {"copy", "mdns_c_sad_win_opt_array", 8628, 36},
    {"copy", "mdns_c_sad_ave_thres_array", 8664, 36},
    {"copy", "mdns_c_sad_ave_slope_array", 8700, 36},
    {"copy", "mdns_c_sad_dtb_thres_array", 8736, 36},
    {"copy", "mdns_c_sad_ass_thres_array", 8772, 36},
    {"copy", "mdns_c_ref_wei_mv_array", 8808, 36},
    {"copy", "mdns_c_ref_wei_fake_array", 8844, 36},
    {"copy", "mdns_c_ref_wei_f_max_array", 8880, 36},
    {"copy", "mdns_c_ref_wei_f_min_array", 8916, 36},
    {"copy", "mdns_c_ref_wei_b_max_array", 8952, 36},
    {"copy", "mdns_c_ref_wei_b_min_array", 8988, 36},
    {"copy", "mdns_c_ref_wei_r_max_array", 9024, 36},
    {"copy", "mdns_c_ref_wei_r_min_array", 9060, 36},
    {"copy", "mdns_c_ref_wei_increase_array", 9096, 36},
    {"copy", "mdns_c_edge_thr_adj_seg_array", 9132, 36},
    {"copy", "mdns_c_luma_thr_adj_seg_array", 9168, 36},
    {"copy", "mdns_c_dtb_thr_adj_seg_array", 9204, 36},
    {"copy", "mdns_c_ass_thr_adj_seg_array", 9240, 36},
    {"copy", "mdns_c_corner_thr_adj_value_array", 9276, 36},
    {"copy", "mdns_c_edge_thr_adj_value0_array", 9312, 36},
    {"copy", "mdns_c_edge_thr_adj_value1_array", 9348, 36},
    {"copy", "mdns_c_edge_thr_adj_value2_array", 9384, 36},
    {"copy", "mdns_c_edge_thr_adj_value3_array", 9420, 36},
    {"copy", "mdns_c_edge_thr_adj_value4_array", 9456, 36},
    {"copy", "mdns_c_edge_thr_adj_value5_array", 9492, 36},
    {"copy", "mdns_c_luma_thr_adj_value0_array", 9528, 36},
    {"copy", "mdns_c_luma_thr_adj_value1_array", 9564, 36},
    {"copy", "mdns_c_luma_thr_adj_value2_array", 9600, 36},
    {"copy", "mdns_c_luma_thr_adj_value3_array", 9636, 36},
    {"copy", "mdns_c_luma_thr_adj_value4_array", 9672, 36},
    {"copy", "mdns_c_luma_thr_adj_value5_array", 9708, 36},
    {"copy", "mdns_c_dtb_thr_adj_value0_array", 9744, 36},
    {"copy", "mdns_c_dtb_thr_adj_value1_array", 9780, 36},
    {"copy", "mdns_c_dtb_thr_adj_value2_array", 9816, 36},
    {"copy", "mdns_c_dtb_thr_adj_value3_array", 9852, 36},
    {"copy", "mdns_c_dtb_thr_adj_value4_array", 9888, 36},
    {"copy", "mdns_c_dtb_thr_adj_value5_array", 9924, 36},
    {"copy", "mdns_c_ass_thr_adj_value0_array", 9960, 36},
    {"copy", "mdns_c_ass_thr_adj_value1_array", 9996, 36},
    {"copy", "mdns_c_ass_thr_adj_value2_array", 10032, 36},
    {"copy", "mdns_c_ass_thr_adj_value3_array", 10068, 36},
    {"copy", "mdns_c_ass_thr_adj_value4_array", 10104, 36},
    {"copy", "mdns_c_ass_thr_adj_value5_array", 10140, 36},
    {"copy", "mdns_c_edge_wei_adj_seg_array", 10176, 36},
    {"copy", "mdns_c_luma_wei_adj_seg_array", 10212, 36},
    {"copy", "mdns_c_dtb_wei_adj_seg_array", 10248, 36},
    {"copy", "mdns_c_ass_wei_adj_seg_array", 10284, 36},
    {"copy", "mdns_c_sad_wei_adj_seg_array", 10320, 36},
    {"copy", "mdns_c_corner_wei_adj_value_array", 10356, 36},
    {"copy", "mdns_c_edge_wei_adj_value0_array", 10392, 36},
    {"copy", "mdns_c_edge_wei_adj_value1_array", 10428, 36},
    {"copy", "mdns_c_edge_wei_adj_value2_array", 10464, 36},
    {"copy", "mdns_c_edge_wei_adj_value3_array", 10500, 36},
    {"copy", "mdns_c_edge_wei_adj_value4_array", 10536, 36},
    {"copy", "mdns_c_edge_wei_adj_value5_array", 10572, 36},
    {"copy", "mdns_c_luma_wei_adj_value0_array", 10608, 36},
    {"copy", "mdns_c_luma_wei_adj_value1_array", 10644, 36},
    {"copy", "mdns_c_luma_wei_adj_value2_array", 10680, 36},
    {"copy", "mdns_c_luma_wei_adj_value3_array", 10716, 36},
    {"copy", "mdns_c_luma_wei_adj_value4_array", 10752, 36},
    {"copy", "mdns_c_luma_wei_adj_value5_array", 10788, 36},
    {"copy", "mdns_c_dtb_wei_adj_value0_array", 10824, 36},
    {"copy", "mdns_c_dtb_wei_adj_value1_array", 10860, 36},
    {"copy", "mdns_c_dtb_wei_adj_value2_array", 10896, 36},
    {"copy", "mdns_c_dtb_wei_adj_value3_array", 10932, 36},
    {"copy", "mdns_c_dtb_wei_adj_value4_array", 10968, 36},
    {"copy", "mdns_c_dtb_wei_adj_value5_array", 11004, 36},
    {"copy", "mdns_c_ass_wei_adj_value0_array", 11040, 36},
    {"copy", "mdns_c_ass_wei_adj_value1_array", 11076, 36},
    {"copy", "mdns_c_ass_wei_adj_value2_array", 11112, 36},
    {"copy", "mdns_c_ass_wei_adj_value3_array", 11148, 36},
    {"copy", "mdns_c_ass_wei_adj_value4_array", 11184, 36},
    {"copy", "mdns_c_ass_wei_adj_value5_array", 11220, 36},
    {"copy", "mdns_c_sad_wei_adj_value0_array", 11256, 36},
    {"copy", "mdns_c_sad_wei_adj_value1_array", 11292, 36},
    {"copy", "mdns_c_sad_wei_adj_value2_array", 11328, 36},
    {"copy", "mdns_c_sad_wei_adj_value3_array", 11364, 36},
    {"copy", "mdns_c_sad_wei_adj_value4_array", 11400, 36},
    {"copy", "mdns_c_sad_wei_adj_value5_array", 11436, 36},
    {"copy", "mdns_c_sad_ave_thres_wdr_array", 11472, 36},
    {"copy", "mdns_c_sad_ass_thres_wdr_array", 11508, 36},
    {"copy", "mdns_c_ref_wei_b_max_wdr_array", 11544, 36},
    {"copy", "mdns_c_ref_wei_b_min_wdr_array", 11580, 36},
    {"copy", "mdns_c_median_smj_thres_array", 11616, 36},
    {"copy", "mdns_c_median_edg_thres_array", 11652, 36},
    {"copy", "mdns_c_median_cur_lmt_op_en_array", 11688, 36},
    {"copy", "mdns_c_median_cur_lmt_wei_array", 11724, 36},
    {"copy", "mdns_c_median_cur_ss_wei_array", 11760, 36},
    {"copy", "mdns_c_median_cur_se_wei_array", 11796, 36},
    {"copy", "mdns_c_median_cur_ms_wei_array", 11832, 36},
    {"copy", "mdns_c_median_cur_me_wei_array", 11868, 36},
    {"copy", "mdns_c_median_ref_lmt_op_en_array", 11904, 36},
    {"copy", "mdns_c_median_ref_lmt_wei_array", 11940, 36},
    {"copy", "mdns_c_median_ref_ss_wei_array", 11976, 36},
    {"copy", "mdns_c_median_ref_se_wei_array", 12012, 36},
    {"copy", "mdns_c_median_ref_ms_wei_array", 12048, 36},
    {"copy", "mdns_c_median_ref_me_wei_array", 12084, 36},
    {"copy", "mdns_c_bgm_win_opt_array", 12120, 36},
    {"copy", "mdns_c_bgm_cur_src_array", 12156, 36},
    {"copy", "mdns_c_bgm_ref_src_array", 12192, 36},
    {"copy", "mdns_c_bgm_false_thres_array", 12228, 36},
    {"copy", "mdns_c_bgm_false_step_array", 12264, 36},
    {"copy", "mdns_c_piir_edge_thres0_array", 12300, 36},
    {"copy", "mdns_c_piir_edge_thres1_array", 12336, 36},
    {"copy", "mdns_c_piir_edge_thres2_array", 12372, 36},
    {"copy", "mdns_c_piir_edge_wei0_array", 12408, 36},
    {"copy", "mdns_c_piir_edge_wei1_array", 12444, 36},
    {"copy", "mdns_c_piir_edge_wei2_array", 12480, 36},
    {"copy", "mdns_c_piir_edge_wei3_array", 12516, 36},
    {"copy", "mdns_c_piir_cur_fs_wei_array", 12552, 36},
    {"copy", "mdns_c_piir_ref_fs_wei_array", 12588, 36},
    {"copy", "mdns_c_fspa_cur_fus_seg_array", 12624, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_0_array", 12660, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_16_array", 12696, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_32_array", 12732, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_48_array", 12768, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_64_array", 12804, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_80_array", 12840, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_96_array", 12876, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_112_array", 12912, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_128_array", 12948, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_144_array", 12984, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_160_array", 13020, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_176_array", 13056, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_192_array", 13092, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_208_array", 13128, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_224_array", 13164, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_240_array", 13200, 36},
    {"copy", "mdns_c_fspa_ref_fus_seg_array", 13236, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_0_array", 13272, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_16_array", 13308, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_32_array", 13344, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_48_array", 13380, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_64_array", 13416, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_80_array", 13452, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_96_array", 13488, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_112_array", 13524, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_128_array", 13560, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_144_array", 13596, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_160_array", 13632, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_176_array", 13668, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_192_array", 13704, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_208_array", 13740, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_224_array", 13776, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_240_array", 13812, 36},
    {"copy", "mdns_c_fiir_edge_thres0_array", 13848, 36},
    {"copy", "mdns_c_fiir_edge_thres1_array", 13884, 36},
    {"copy", "mdns_c_fiir_edge_thres2_array", 13920, 36},
    {"copy", "mdns_c_fiir_edge_wei0_array", 13956, 36},
    {"copy", "mdns_c_fiir_edge_wei1_array", 13992, 36},
    {"copy", "mdns_c_fiir_edge_wei2_array", 14028, 36},
    {"copy", "mdns_c_fiir_edge_wei3_array", 14064, 36},
    {"copy", "mdns_c_fiir_fus_seg_array", 14100, 36},
    {"copy", "mdns_c_fiir_fus_wei0_array", 14136, 36},
    {"copy", "mdns_c_fiir_fus_wei1_array", 14172, 36},
    {"copy", "mdns_c_fiir_fus_wei2_array", 14208, 36},
    {"copy", "mdns_c_fiir_fus_wei3_array", 14244, 36},
    {"copy", "mdns_c_fiir_fus_wei4_array", 14280, 36},
    {"copy", "mdns_c_fiir_fus_wei5_array", 14316, 36},
    {"copy", "mdns_c_fiir_fus_wei6_array", 14352, 36},
    {"copy", "mdns_c_fiir_fus_wei7_array", 14388, 36},
    {"copy", "mdns_c_fiir_fus_wei8_array", 14424, 36},
    {"copy", "mdns_c_false_smj_thres_array", 14460, 36},
    {"copy", "mdns_c_false_edg_thres0_array", 14496, 36},
    {"copy", "mdns_c_false_edg_thres1_array", 14532, 36},
    {"copy", "mdns_c_false_edg_thres2_array", 14568, 36},
    {"copy", "mdns_c_false_thres_s0_array", 14604, 36},
    {"copy", "mdns_c_false_thres_s1_array", 14640, 36},
    {"copy", "mdns_c_false_thres_s2_array", 14676, 36},
    {"copy", "mdns_c_false_thres_s3_array", 14712, 36},
    {"copy", "mdns_c_false_step_s0_array", 14748, 36},
    {"copy", "mdns_c_false_step_s1_array", 14784, 36},
    {"copy", "mdns_c_false_step_s2_array", 14820, 36},
    {"copy", "mdns_c_false_step_s3_array", 14856, 36},
    {"copy", "mdns_c_false_thres_m0_array", 14892, 36},
    {"copy", "mdns_c_false_thres_m1_array", 14928, 36},
    {"copy", "mdns_c_false_thres_m2_array", 14964, 36},
    {"copy", "mdns_c_false_thres_m3_array", 15000, 36},
    {"copy", "mdns_c_false_step_m0_array", 15036, 36},
    {"copy", "mdns_c_false_step_m1_array", 15072, 36},
    {"copy", "mdns_c_false_step_m2_array", 15108, 36},
    {"copy", "mdns_c_false_step_m3_array", 15144, 36},
    {"copy", "mdns_c_sat_lmt_thres_array", 15180, 36},
    {"copy", "mdns_c_sat_lmt_stren_array", 15216, 36},
    {"copy", "mdns_c_median_cur_ss_wei_wdr_array", 15252, 36},
    {"copy", "mdns_c_median_cur_se_wei_wdr_array", 15288, 36},
    {"copy", "mdns_c_median_cur_ms_wei_wdr_array", 15324, 36},
    {"copy", "mdns_c_median_cur_me_wei_wdr_array", 15360, 36},
    {"copy", "mdns_c_median_ref_ss_wei_wdr_array", 15396, 36},
    {"copy", "mdns_c_median_ref_se_wei_wdr_array", 15432, 36},
    {"copy", "mdns_c_median_ref_ms_wei_wdr_array", 15468, 36},
    {"copy", "mdns_c_median_ref_me_wei_wdr_array", 15504, 36},
    {"copy", "mdns_c_piir_cur_fs_wei_wdr_array", 15540, 36},
    {"copy", "mdns_c_piir_ref_fs_wei_wdr_array", 15576, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_144_wdr_array", 15612, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_160_wdr_array", 15648, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_176_wdr_array", 15684, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_192_wdr_array", 15720, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_208_wdr_array", 15756, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_224_wdr_array", 15792, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_240_wdr_array", 15828, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_144_wdr_array", 15864, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_160_wdr_array", 15900, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_176_wdr_array", 15936, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_192_wdr_array", 15972, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_208_wdr_array", 16008, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_224_wdr_array", 16044, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_240_wdr_array", 16080, 36},
    {"copy", "mdns_c_fiir_fus_wei0_wdr_array", 16116, 36},
    {"copy", "mdns_c_fiir_fus_wei1_wdr_array", 16152, 36},
    {"copy", "mdns_c_fiir_fus_wei2_wdr_array", 16188, 36},
    {"copy", "mdns_c_fiir_fus_wei3_wdr_array", 16224, 36},
    {"copy", "mdns_c_fiir_fus_wei4_wdr_array", 16260, 36},
    {"copy", "mdns_c_fiir_fus_wei5_wdr_array", 16296, 36},
    {"copy", "mdns_c_fiir_fus_wei6_wdr_array", 16332, 36},
    {"copy", "mdns_c_fiir_fus_wei7_wdr_array", 16368, 36},
    {"copy", "mdns_c_fiir_fus_wei8_wdr_array", 16404, 36},
    {"copy", "mdns_c_sat_nml_stren_array", 16440, 36},
};
#define VM_tisp_mdns_param_array_get_FINAL 16476
static const struct vm_row vm_tisp_mdns_param_array_set[] = {
    {"copy", "mdns_y_filter_en_array", 0, 4},
    {"copy", "mdns_y_sf_cur_en_array", 4, 4},
    {"copy", "mdns_y_sf_ref_en_array", 8, 4},
    {"copy", "mdns_y_debug_array", 12, 4},
    {"copy", "mdns_uv_filter_en_array", 16, 4},
    {"copy", "mdns_uv_sf_cur_en_array", 20, 4},
    {"copy", "mdns_uv_sf_ref_en_array", 24, 4},
    {"copy", "mdns_uv_debug_array", 28, 4},
    {"copy", "mdns_ass_enable_array", 32, 4},
    {"copy", "mdns_sta_inter_en_array", 36, 4},
    {"copy", "mdns_sta_group_num_array", 40, 4},
    {"copy", "mdns_sta_max_num_array", 44, 4},
    {"copy", "mdns_bgm_enable_array", 48, 4},
    {"copy", "mdns_bgm_inter_en_array", 52, 4},
    {"copy", "mdns_psn_enable_array", 56, 4},
    {"copy", "mdns_psn_max_num_array", 60, 4},
    {"copy", "mdns_ref_wei_byps_array", 64, 4},
    {"other", "tisp_mdns_all_reg_refresh", 0, 0},
    {"other", "tisp_mdns_top_func_refresh", 0, 0},
    {"other", "tisp_mdns_reg_trigger", 0, 0},
    {"copy", "mdns_out_adj_mode_y_array", 68, 4},
    {"copy", "mdns_out_adj_mode_c_array", 72, 4},
    {"copy", "mdns_y_sad_win_opt_array", 76, 36},
    {"copy", "mdns_y_sad_ave_thres_array", 112, 36},
    {"copy", "mdns_y_sad_ave_slope_array", 148, 36},
    {"copy", "mdns_y_sad_dtb_thres_array", 184, 36},
    {"copy", "mdns_y_sad_ass_thres_array", 220, 36},
    {"copy", "mdns_y_sta_blk_size_array", 256, 36},
    {"copy", "mdns_y_sta_win_opt_array", 292, 36},
    {"copy", "mdns_y_sta_ave_thres_array", 328, 36},
    {"copy", "mdns_y_sta_dtb_thres_array", 364, 36},
    {"copy", "mdns_y_sta_ass_thres_array", 400, 36},
    {"copy", "mdns_y_sta_motion_thres_array", 436, 36},
    {"copy", "mdns_y_ref_wei_sta_array", 472, 64},
    {"copy", "mdns_y_ref_wei_psn_array", 536, 64},
    {"copy", "mdns_y_ref_wei_mv_array", 600, 36},
    {"copy", "mdns_y_ref_wei_fake_array", 636, 36},
    {"copy", "mdns_y_ref_wei_sta_fs_opt_array", 672, 36},
    {"copy", "mdns_y_ref_wei_psn_fs_opt_array", 708, 36},
    {"copy", "mdns_y_ref_wei_f_max_array", 744, 36},
    {"copy", "mdns_y_ref_wei_f_min_array", 780, 36},
    {"copy", "mdns_y_ref_wei_b_max_array", 816, 36},
    {"copy", "mdns_y_ref_wei_b_min_array", 852, 36},
    {"copy", "mdns_y_ref_wei_r_max_array", 888, 36},
    {"copy", "mdns_y_ref_wei_r_min_array", 924, 36},
    {"copy", "mdns_y_ref_wei_increase_array", 960, 36},
    {"copy", "mdns_y_corner_length_t_array", 996, 36},
    {"copy", "mdns_y_corner_length_b_array", 1032, 36},
    {"copy", "mdns_y_corner_length_l_array", 1068, 36},
    {"copy", "mdns_y_corner_length_r_array", 1104, 36},
    {"copy", "mdns_y_edge_win_opt_array", 1140, 36},
    {"copy", "mdns_y_edge_div_opt_array", 1176, 36},
    {"copy", "mdns_y_edge_type_opt_array", 1212, 36},
    {"copy", "mdns_y_luma_win_opt_array", 1248, 36},
    {"copy", "mdns_y_dtb_div_opt_array", 1284, 36},
    {"copy", "mdns_y_dtb_squ_en_array", 1320, 36},
    {"copy", "mdns_y_dtb_squ_div_opt_array", 1356, 36},
    {"copy", "mdns_y_ass_win_opt_array", 1392, 36},
    {"copy", "mdns_y_ass_div_opt_array", 1428, 36},
    {"copy", "mdns_y_hist_sad_en_array", 1464, 36},
    {"copy", "mdns_y_hist_sta_en_array", 1500, 36},
    {"copy", "mdns_y_hist_num_thres_array", 1536, 36},
    {"copy", "mdns_y_hist_cmp_thres0_array", 1572, 36},
    {"copy", "mdns_y_hist_cmp_thres1_array", 1608, 36},
    {"copy", "mdns_y_hist_cmp_thres2_array", 1644, 36},
    {"copy", "mdns_y_hist_cmp_thres3_array", 1680, 36},
    {"copy", "mdns_y_hist_thres0_array", 1716, 36},
    {"copy", "mdns_y_hist_thres1_array", 1752, 36},
    {"copy", "mdns_y_hist_thres2_array", 1788, 36},
    {"copy", "mdns_y_hist_thres3_array", 1824, 36},
    {"copy", "mdns_y_edge_thr_adj_seg_array", 1860, 36},
    {"copy", "mdns_y_luma_thr_adj_seg_array", 1896, 36},
    {"copy", "mdns_y_dtb_thr_adj_seg_array", 1932, 36},
    {"copy", "mdns_y_ass_thr_adj_seg_array", 1968, 36},
    {"copy", "mdns_y_corner_thr_adj_value_array", 2004, 36},
    {"copy", "mdns_y_edge_thr_adj_value0_array", 2040, 36},
    {"copy", "mdns_y_edge_thr_adj_value1_array", 2076, 36},
    {"copy", "mdns_y_edge_thr_adj_value2_array", 2112, 36},
    {"copy", "mdns_y_edge_thr_adj_value3_array", 2148, 36},
    {"copy", "mdns_y_edge_thr_adj_value4_array", 2184, 36},
    {"copy", "mdns_y_edge_thr_adj_value5_array", 2220, 36},
    {"copy", "mdns_y_luma_thr_adj_value0_array", 2256, 36},
    {"copy", "mdns_y_luma_thr_adj_value1_array", 2292, 36},
    {"copy", "mdns_y_luma_thr_adj_value2_array", 2328, 36},
    {"copy", "mdns_y_luma_thr_adj_value3_array", 2364, 36},
    {"copy", "mdns_y_luma_thr_adj_value4_array", 2400, 36},
    {"copy", "mdns_y_luma_thr_adj_value5_array", 2436, 36},
    {"copy", "mdns_y_dtb_thr_adj_value0_array", 2472, 36},
    {"copy", "mdns_y_dtb_thr_adj_value1_array", 2508, 36},
    {"copy", "mdns_y_dtb_thr_adj_value2_array", 2544, 36},
    {"copy", "mdns_y_dtb_thr_adj_value3_array", 2580, 36},
    {"copy", "mdns_y_dtb_thr_adj_value4_array", 2616, 36},
    {"copy", "mdns_y_dtb_thr_adj_value5_array", 2652, 36},
    {"copy", "mdns_y_ass_thr_adj_value0_array", 2688, 36},
    {"copy", "mdns_y_ass_thr_adj_value1_array", 2724, 36},
    {"copy", "mdns_y_ass_thr_adj_value2_array", 2760, 36},
    {"copy", "mdns_y_ass_thr_adj_value3_array", 2796, 36},
    {"copy", "mdns_y_ass_thr_adj_value4_array", 2832, 36},
    {"copy", "mdns_y_ass_thr_adj_value5_array", 2868, 36},
    {"copy", "mdns_y_edge_wei_adj_seg_array", 2904, 36},
    {"copy", "mdns_y_luma_wei_adj_seg_array", 2940, 36},
    {"copy", "mdns_y_dtb_wei_adj_seg_array", 2976, 36},
    {"copy", "mdns_y_ass_wei_adj_seg_array", 3012, 36},
    {"copy", "mdns_y_sad_wei_adj_seg_array", 3048, 36},
    {"copy", "mdns_y_corner_wei_adj_value_array", 3084, 36},
    {"copy", "mdns_y_edge_wei_adj_value0_array", 3120, 36},
    {"copy", "mdns_y_edge_wei_adj_value1_array", 3156, 36},
    {"copy", "mdns_y_edge_wei_adj_value2_array", 3192, 36},
    {"copy", "mdns_y_edge_wei_adj_value3_array", 3228, 36},
    {"copy", "mdns_y_edge_wei_adj_value4_array", 3264, 36},
    {"copy", "mdns_y_edge_wei_adj_value5_array", 3300, 36},
    {"copy", "mdns_y_luma_wei_adj_value0_array", 3336, 36},
    {"copy", "mdns_y_luma_wei_adj_value1_array", 3372, 36},
    {"copy", "mdns_y_luma_wei_adj_value2_array", 3408, 36},
    {"copy", "mdns_y_luma_wei_adj_value3_array", 3444, 36},
    {"copy", "mdns_y_luma_wei_adj_value4_array", 3480, 36},
    {"copy", "mdns_y_luma_wei_adj_value5_array", 3516, 36},
    {"copy", "mdns_y_dtb_wei_adj_value0_array", 3552, 36},
    {"copy", "mdns_y_dtb_wei_adj_value1_array", 3588, 36},
    {"copy", "mdns_y_dtb_wei_adj_value2_array", 3624, 36},
    {"copy", "mdns_y_dtb_wei_adj_value3_array", 3660, 36},
    {"copy", "mdns_y_dtb_wei_adj_value4_array", 3696, 36},
    {"copy", "mdns_y_dtb_wei_adj_value5_array", 3732, 36},
    {"copy", "mdns_y_ass_wei_adj_value0_array", 3768, 36},
    {"copy", "mdns_y_ass_wei_adj_value1_array", 3804, 36},
    {"copy", "mdns_y_ass_wei_adj_value2_array", 3840, 36},
    {"copy", "mdns_y_ass_wei_adj_value3_array", 3876, 36},
    {"copy", "mdns_y_ass_wei_adj_value4_array", 3912, 36},
    {"copy", "mdns_y_ass_wei_adj_value5_array", 3948, 36},
    {"copy", "mdns_y_sad_wei_adj_value0_array", 3984, 36},
    {"copy", "mdns_y_sad_wei_adj_value1_array", 4020, 36},
    {"copy", "mdns_y_sad_wei_adj_value2_array", 4056, 36},
    {"copy", "mdns_y_sad_wei_adj_value3_array", 4092, 36},
    {"copy", "mdns_y_sad_wei_adj_value4_array", 4128, 36},
    {"copy", "mdns_y_sad_wei_adj_value5_array", 4164, 36},
    {"copy", "mdns_y_sad_ave_thres_wdr_array", 4200, 36},
    {"copy", "mdns_y_sad_ass_thres_wdr_array", 4236, 36},
    {"copy", "mdns_y_sta_ave_thres_wdr_array", 4272, 36},
    {"copy", "mdns_y_sta_ass_thres_wdr_array", 4308, 36},
    {"copy", "mdns_y_sta_motion_thres_wdr_array", 4344, 36},
    {"copy", "mdns_y_ref_wei_b_max_wdr_array", 4380, 36},
    {"copy", "mdns_y_ref_wei_b_min_wdr_array", 4416, 36},
    {"other", "tisp_mdns_all_reg_refresh", 0, 0},
    {"other", "tisp_mdns_reg_trigger", 0, 0},
    {"copy", "mdns_y_pspa_cur_median_win_opt_array", 4452, 36},
    {"copy", "mdns_y_pspa_cur_bi_thres_array", 4488, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei_seg_array", 4524, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei0_array", 4560, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei1_array", 4596, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei2_array", 4632, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei3_array", 4668, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei4_array", 4704, 36},
    {"copy", "mdns_y_pspa_cur_lmt_op_en_array", 4740, 36},
    {"copy", "mdns_y_pspa_cur_lmt_wei_array", 4776, 36},
    {"copy", "mdns_y_pspa_ref_median_win_opt_array", 4812, 36},
    {"copy", "mdns_y_pspa_ref_bi_thres_array", 4848, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei_seg_array", 4884, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei0_array", 4920, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei1_array", 4956, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei2_array", 4992, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei3_array", 5028, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei4_array", 5064, 36},
    {"copy", "mdns_y_pspa_ref_lmt_op_en_array", 5100, 36},
    {"copy", "mdns_y_pspa_ref_lmt_wei_array", 5136, 36},
    {"copy", "mdns_y_piir_edge_thres0_array", 5172, 36},
    {"copy", "mdns_y_piir_edge_thres1_array", 5208, 36},
    {"copy", "mdns_y_piir_edge_thres2_array", 5244, 36},
    {"copy", "mdns_y_piir_edge_wei0_array", 5280, 36},
    {"copy", "mdns_y_piir_edge_wei1_array", 5316, 36},
    {"copy", "mdns_y_piir_edge_wei2_array", 5352, 36},
    {"copy", "mdns_y_piir_edge_wei3_array", 5388, 36},
    {"copy", "mdns_y_piir_cur_fs_wei_array", 5424, 36},
    {"copy", "mdns_y_piir_ref_fs_wei_array", 5460, 36},
    {"copy", "mdns_y_pspa_fnl_fus_thres_array", 5496, 36},
    {"copy", "mdns_y_pspa_fnl_fus_swei_array", 5532, 36},
    {"copy", "mdns_y_pspa_fnl_fus_dwei_array", 5568, 36},
    {"copy", "mdns_y_fspa_cur_fus_seg_array", 5604, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_0_array", 5640, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_16_array", 5676, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_32_array", 5712, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_48_array", 5748, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_64_array", 5784, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_80_array", 5820, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_96_array", 5856, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_112_array", 5892, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_128_array", 5928, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_144_array", 5964, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_160_array", 6000, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_176_array", 6036, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_192_array", 6072, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_208_array", 6108, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_224_array", 6144, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_240_array", 6180, 36},
    {"copy", "mdns_y_fspa_ref_fus_seg_array", 6216, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_0_array", 6252, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_16_array", 6288, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_32_array", 6324, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_48_array", 6360, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_64_array", 6396, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_80_array", 6432, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_96_array", 6468, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_112_array", 6504, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_128_array", 6540, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_144_array", 6576, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_160_array", 6612, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_176_array", 6648, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_192_array", 6684, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_208_array", 6720, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_224_array", 6756, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_240_array", 6792, 36},
    {"copy", "mdns_y_fiir_edge_thres0_array", 6828, 36},
    {"copy", "mdns_y_fiir_edge_thres1_array", 6864, 36},
    {"copy", "mdns_y_fiir_edge_thres2_array", 6900, 36},
    {"copy", "mdns_y_fiir_edge_wei0_array", 6936, 36},
    {"copy", "mdns_y_fiir_edge_wei1_array", 6972, 36},
    {"copy", "mdns_y_fiir_edge_wei2_array", 7008, 36},
    {"copy", "mdns_y_fiir_edge_wei3_array", 7044, 36},
    {"copy", "mdns_y_fiir_fus_seg_array", 7080, 36},
    {"copy", "mdns_y_fiir_fus_wei0_array", 7116, 36},
    {"copy", "mdns_y_fiir_fus_wei1_array", 7152, 36},
    {"copy", "mdns_y_fiir_fus_wei2_array", 7188, 36},
    {"copy", "mdns_y_fiir_fus_wei3_array", 7224, 36},
    {"copy", "mdns_y_fiir_fus_wei4_array", 7260, 36},
    {"copy", "mdns_y_fiir_fus_wei5_array", 7296, 36},
    {"copy", "mdns_y_fiir_fus_wei6_array", 7332, 36},
    {"copy", "mdns_y_fiir_fus_wei7_array", 7368, 36},
    {"copy", "mdns_y_fiir_fus_wei8_array", 7404, 36},
    {"copy", "mdns_y_con_thres_array", 7440, 36},
    {"copy", "mdns_y_con_stren_array", 7476, 36},
    {"copy", "mdns_y_pspa_cur_median_win_opt_wdr_array", 7512, 36},
    {"copy", "mdns_y_pspa_cur_bi_thres_wdr_array", 7548, 36},
    {"copy", "mdns_y_pspa_cur_bi_wei0_wdr_array", 7584, 36},
    {"copy", "mdns_y_pspa_ref_median_win_opt_wdr_array", 7620, 36},
    {"copy", "mdns_y_pspa_ref_bi_thres_wdr_array", 7656, 36},
    {"copy", "mdns_y_pspa_ref_bi_wei0_wdr_array", 7692, 36},
    {"copy", "mdns_y_piir_cur_fs_wei_wdr_array", 7728, 36},
    {"copy", "mdns_y_piir_ref_fs_wei_wdr_array", 7764, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_144_wdr_array", 7800, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_160_wdr_array", 7836, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_176_wdr_array", 7872, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_192_wdr_array", 7908, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_208_wdr_array", 7944, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_224_wdr_array", 7980, 36},
    {"copy", "mdns_y_fspa_cur_fus_wei_240_wdr_array", 8016, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_144_wdr_array", 8052, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_160_wdr_array", 8088, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_176_wdr_array", 8124, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_192_wdr_array", 8160, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_208_wdr_array", 8196, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_224_wdr_array", 8232, 36},
    {"copy", "mdns_y_fspa_ref_fus_wei_240_wdr_array", 8268, 36},
    {"copy", "mdns_y_fiir_fus_wei0_wdr_array", 8304, 36},
    {"copy", "mdns_y_fiir_fus_wei1_wdr_array", 8340, 36},
    {"copy", "mdns_y_fiir_fus_wei2_wdr_array", 8376, 36},
    {"copy", "mdns_y_fiir_fus_wei3_wdr_array", 8412, 36},
    {"copy", "mdns_y_fiir_fus_wei4_wdr_array", 8448, 36},
    {"copy", "mdns_y_fiir_fus_wei5_wdr_array", 8484, 36},
    {"copy", "mdns_y_fiir_fus_wei6_wdr_array", 8520, 36},
    {"copy", "mdns_y_fiir_fus_wei7_wdr_array", 8556, 36},
    {"copy", "mdns_y_fiir_fus_wei8_wdr_array", 8592, 36},
    {"other", "tisp_mdns_all_reg_refresh", 0, 0},
    {"other", "tisp_mdns_reg_trigger", 0, 0},
    {"copy", "mdns_c_sad_win_opt_array", 8628, 36},
    {"copy", "mdns_c_sad_ave_thres_array", 8664, 36},
    {"copy", "mdns_c_sad_ave_slope_array", 8700, 36},
    {"copy", "mdns_c_sad_dtb_thres_array", 8736, 36},
    {"copy", "mdns_c_sad_ass_thres_array", 8772, 36},
    {"copy", "mdns_c_ref_wei_mv_array", 8808, 36},
    {"copy", "mdns_c_ref_wei_fake_array", 8844, 36},
    {"copy", "mdns_c_ref_wei_f_max_array", 8880, 36},
    {"copy", "mdns_c_ref_wei_f_min_array", 8916, 36},
    {"copy", "mdns_c_ref_wei_b_max_array", 8952, 36},
    {"copy", "mdns_c_ref_wei_b_min_array", 8988, 36},
    {"copy", "mdns_c_ref_wei_r_max_array", 9024, 36},
    {"copy", "mdns_c_ref_wei_r_min_array", 9060, 36},
    {"copy", "mdns_c_ref_wei_increase_array", 9096, 36},
    {"copy", "mdns_c_edge_thr_adj_seg_array", 9132, 36},
    {"copy", "mdns_c_luma_thr_adj_seg_array", 9168, 36},
    {"copy", "mdns_c_dtb_thr_adj_seg_array", 9204, 36},
    {"copy", "mdns_c_ass_thr_adj_seg_array", 9240, 36},
    {"copy", "mdns_c_corner_thr_adj_value_array", 9276, 36},
    {"copy", "mdns_c_edge_thr_adj_value0_array", 9312, 36},
    {"copy", "mdns_c_edge_thr_adj_value1_array", 9348, 36},
    {"copy", "mdns_c_edge_thr_adj_value2_array", 9384, 36},
    {"copy", "mdns_c_edge_thr_adj_value3_array", 9420, 36},
    {"copy", "mdns_c_edge_thr_adj_value4_array", 9456, 36},
    {"copy", "mdns_c_edge_thr_adj_value5_array", 9492, 36},
    {"copy", "mdns_c_luma_thr_adj_value0_array", 9528, 36},
    {"copy", "mdns_c_luma_thr_adj_value1_array", 9564, 36},
    {"copy", "mdns_c_luma_thr_adj_value2_array", 9600, 36},
    {"copy", "mdns_c_luma_thr_adj_value3_array", 9636, 36},
    {"copy", "mdns_c_luma_thr_adj_value4_array", 9672, 36},
    {"copy", "mdns_c_luma_thr_adj_value5_array", 9708, 36},
    {"copy", "mdns_c_dtb_thr_adj_value0_array", 9744, 36},
    {"copy", "mdns_c_dtb_thr_adj_value1_array", 9780, 36},
    {"copy", "mdns_c_dtb_thr_adj_value2_array", 9816, 36},
    {"copy", "mdns_c_dtb_thr_adj_value3_array", 9852, 36},
    {"copy", "mdns_c_dtb_thr_adj_value4_array", 9888, 36},
    {"copy", "mdns_c_dtb_thr_adj_value5_array", 9924, 36},
    {"copy", "mdns_c_ass_thr_adj_value0_array", 9960, 36},
    {"copy", "mdns_c_ass_thr_adj_value1_array", 9996, 36},
    {"copy", "mdns_c_ass_thr_adj_value2_array", 10032, 36},
    {"copy", "mdns_c_ass_thr_adj_value3_array", 10068, 36},
    {"copy", "mdns_c_ass_thr_adj_value4_array", 10104, 36},
    {"copy", "mdns_c_ass_thr_adj_value5_array", 10140, 36},
    {"copy", "mdns_c_edge_wei_adj_seg_array", 10176, 36},
    {"copy", "mdns_c_luma_wei_adj_seg_array", 10212, 36},
    {"copy", "mdns_c_dtb_wei_adj_seg_array", 10248, 36},
    {"copy", "mdns_c_ass_wei_adj_seg_array", 10284, 36},
    {"copy", "mdns_c_sad_wei_adj_seg_array", 10320, 36},
    {"copy", "mdns_c_corner_wei_adj_value_array", 10356, 36},
    {"copy", "mdns_c_edge_wei_adj_value0_array", 10392, 36},
    {"copy", "mdns_c_edge_wei_adj_value1_array", 10428, 36},
    {"copy", "mdns_c_edge_wei_adj_value2_array", 10464, 36},
    {"copy", "mdns_c_edge_wei_adj_value3_array", 10500, 36},
    {"copy", "mdns_c_edge_wei_adj_value4_array", 10536, 36},
    {"copy", "mdns_c_edge_wei_adj_value5_array", 10572, 36},
    {"copy", "mdns_c_luma_wei_adj_value0_array", 10608, 36},
    {"copy", "mdns_c_luma_wei_adj_value1_array", 10644, 36},
    {"copy", "mdns_c_luma_wei_adj_value2_array", 10680, 36},
    {"copy", "mdns_c_luma_wei_adj_value3_array", 10716, 36},
    {"copy", "mdns_c_luma_wei_adj_value4_array", 10752, 36},
    {"copy", "mdns_c_luma_wei_adj_value5_array", 10788, 36},
    {"copy", "mdns_c_dtb_wei_adj_value0_array", 10824, 36},
    {"copy", "mdns_c_dtb_wei_adj_value1_array", 10860, 36},
    {"copy", "mdns_c_dtb_wei_adj_value2_array", 10896, 36},
    {"copy", "mdns_c_dtb_wei_adj_value3_array", 10932, 36},
    {"copy", "mdns_c_dtb_wei_adj_value4_array", 10968, 36},
    {"copy", "mdns_c_dtb_wei_adj_value5_array", 11004, 36},
    {"copy", "mdns_c_ass_wei_adj_value0_array", 11040, 36},
    {"copy", "mdns_c_ass_wei_adj_value1_array", 11076, 36},
    {"copy", "mdns_c_ass_wei_adj_value2_array", 11112, 36},
    {"copy", "mdns_c_ass_wei_adj_value3_array", 11148, 36},
    {"copy", "mdns_c_ass_wei_adj_value4_array", 11184, 36},
    {"copy", "mdns_c_ass_wei_adj_value5_array", 11220, 36},
    {"copy", "mdns_c_sad_wei_adj_value0_array", 11256, 36},
    {"copy", "mdns_c_sad_wei_adj_value1_array", 11292, 36},
    {"copy", "mdns_c_sad_wei_adj_value2_array", 11328, 36},
    {"copy", "mdns_c_sad_wei_adj_value3_array", 11364, 36},
    {"copy", "mdns_c_sad_wei_adj_value4_array", 11400, 36},
    {"copy", "mdns_c_sad_wei_adj_value5_array", 11436, 36},
    {"copy", "mdns_c_sad_ave_thres_wdr_array", 11472, 36},
    {"copy", "mdns_c_sad_ass_thres_wdr_array", 11508, 36},
    {"copy", "mdns_c_ref_wei_b_max_wdr_array", 11544, 36},
    {"copy", "mdns_c_ref_wei_b_min_wdr_array", 11580, 36},
    {"other", "tisp_mdns_all_reg_refresh", 0, 0},
    {"other", "tisp_mdns_reg_trigger", 0, 0},
    {"copy", "mdns_c_median_smj_thres_array", 11616, 36},
    {"copy", "mdns_c_median_edg_thres_array", 11652, 36},
    {"copy", "mdns_c_median_cur_lmt_op_en_array", 11688, 36},
    {"copy", "mdns_c_median_cur_lmt_wei_array", 11724, 36},
    {"copy", "mdns_c_median_cur_ss_wei_array", 11760, 36},
    {"copy", "mdns_c_median_cur_se_wei_array", 11796, 36},
    {"copy", "mdns_c_median_cur_ms_wei_array", 11832, 36},
    {"copy", "mdns_c_median_cur_me_wei_array", 11868, 36},
    {"copy", "mdns_c_median_ref_lmt_op_en_array", 11904, 36},
    {"copy", "mdns_c_median_ref_lmt_wei_array", 11940, 36},
    {"copy", "mdns_c_median_ref_ss_wei_array", 11976, 36},
    {"copy", "mdns_c_median_ref_se_wei_array", 12012, 36},
    {"copy", "mdns_c_median_ref_ms_wei_array", 12048, 36},
    {"copy", "mdns_c_median_ref_me_wei_array", 12084, 36},
    {"copy", "mdns_c_bgm_win_opt_array", 12120, 36},
    {"copy", "mdns_c_bgm_cur_src_array", 12156, 36},
    {"copy", "mdns_c_bgm_ref_src_array", 12192, 36},
    {"copy", "mdns_c_bgm_false_thres_array", 12228, 36},
    {"copy", "mdns_c_bgm_false_step_array", 12264, 36},
    {"copy", "mdns_c_piir_edge_thres0_array", 12300, 36},
    {"copy", "mdns_c_piir_edge_thres1_array", 12336, 36},
    {"copy", "mdns_c_piir_edge_thres2_array", 12372, 36},
    {"copy", "mdns_c_piir_edge_wei0_array", 12408, 36},
    {"copy", "mdns_c_piir_edge_wei1_array", 12444, 36},
    {"copy", "mdns_c_piir_edge_wei2_array", 12480, 36},
    {"copy", "mdns_c_piir_edge_wei3_array", 12516, 36},
    {"copy", "mdns_c_piir_cur_fs_wei_array", 12552, 36},
    {"copy", "mdns_c_piir_ref_fs_wei_array", 12588, 36},
    {"copy", "mdns_c_fspa_cur_fus_seg_array", 12624, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_0_array", 12660, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_16_array", 12696, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_32_array", 12732, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_48_array", 12768, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_64_array", 12804, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_80_array", 12840, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_96_array", 12876, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_112_array", 12912, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_128_array", 12948, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_144_array", 12984, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_160_array", 13020, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_176_array", 13056, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_192_array", 13092, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_208_array", 13128, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_224_array", 13164, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_240_array", 13200, 36},
    {"copy", "mdns_c_fspa_ref_fus_seg_array", 13236, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_0_array", 13272, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_16_array", 13308, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_32_array", 13344, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_48_array", 13380, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_64_array", 13416, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_80_array", 13452, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_96_array", 13488, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_112_array", 13524, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_128_array", 13560, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_144_array", 13596, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_160_array", 13632, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_176_array", 13668, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_192_array", 13704, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_208_array", 13740, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_224_array", 13776, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_240_array", 13812, 36},
    {"copy", "mdns_c_fiir_edge_thres0_array", 13848, 36},
    {"copy", "mdns_c_fiir_edge_thres1_array", 13884, 36},
    {"copy", "mdns_c_fiir_edge_thres2_array", 13920, 36},
    {"copy", "mdns_c_fiir_edge_wei0_array", 13956, 36},
    {"copy", "mdns_c_fiir_edge_wei1_array", 13992, 36},
    {"copy", "mdns_c_fiir_edge_wei2_array", 14028, 36},
    {"copy", "mdns_c_fiir_edge_wei3_array", 14064, 36},
    {"copy", "mdns_c_fiir_fus_seg_array", 14100, 36},
    {"copy", "mdns_c_fiir_fus_wei0_array", 14136, 36},
    {"copy", "mdns_c_fiir_fus_wei1_array", 14172, 36},
    {"copy", "mdns_c_fiir_fus_wei2_array", 14208, 36},
    {"copy", "mdns_c_fiir_fus_wei3_array", 14244, 36},
    {"copy", "mdns_c_fiir_fus_wei4_array", 14280, 36},
    {"copy", "mdns_c_fiir_fus_wei5_array", 14316, 36},
    {"copy", "mdns_c_fiir_fus_wei6_array", 14352, 36},
    {"copy", "mdns_c_fiir_fus_wei7_array", 14388, 36},
    {"copy", "mdns_c_fiir_fus_wei8_array", 14424, 36},
    {"copy", "mdns_c_false_smj_thres_array", 14460, 36},
    {"copy", "mdns_c_false_edg_thres0_array", 14496, 36},
    {"copy", "mdns_c_false_edg_thres1_array", 14532, 36},
    {"copy", "mdns_c_false_edg_thres2_array", 14568, 36},
    {"copy", "mdns_c_false_thres_s0_array", 14604, 36},
    {"copy", "mdns_c_false_thres_s1_array", 14640, 36},
    {"copy", "mdns_c_false_thres_s2_array", 14676, 36},
    {"copy", "mdns_c_false_thres_s3_array", 14712, 36},
    {"copy", "mdns_c_false_step_s0_array", 14748, 36},
    {"copy", "mdns_c_false_step_s1_array", 14784, 36},
    {"copy", "mdns_c_false_step_s2_array", 14820, 36},
    {"copy", "mdns_c_false_step_s3_array", 14856, 36},
    {"copy", "mdns_c_false_thres_m0_array", 14892, 36},
    {"copy", "mdns_c_false_thres_m1_array", 14928, 36},
    {"copy", "mdns_c_false_thres_m2_array", 14964, 36},
    {"copy", "mdns_c_false_thres_m3_array", 15000, 36},
    {"copy", "mdns_c_false_step_m0_array", 15036, 36},
    {"copy", "mdns_c_false_step_m1_array", 15072, 36},
    {"copy", "mdns_c_false_step_m2_array", 15108, 36},
    {"copy", "mdns_c_false_step_m3_array", 15144, 36},
    {"copy", "mdns_c_sat_lmt_thres_array", 15180, 36},
    {"copy", "mdns_c_sat_lmt_stren_array", 15216, 36},
    {"copy", "mdns_c_median_cur_ss_wei_wdr_array", 15252, 36},
    {"copy", "mdns_c_median_cur_se_wei_wdr_array", 15288, 36},
    {"copy", "mdns_c_median_cur_ms_wei_wdr_array", 15324, 36},
    {"copy", "mdns_c_median_cur_me_wei_wdr_array", 15360, 36},
    {"copy", "mdns_c_median_ref_ss_wei_wdr_array", 15396, 36},
    {"copy", "mdns_c_median_ref_se_wei_wdr_array", 15432, 36},
    {"copy", "mdns_c_median_ref_ms_wei_wdr_array", 15468, 36},
    {"copy", "mdns_c_median_ref_me_wei_wdr_array", 15504, 36},
    {"copy", "mdns_c_piir_cur_fs_wei_wdr_array", 15540, 36},
    {"copy", "mdns_c_piir_ref_fs_wei_wdr_array", 15576, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_144_wdr_array", 15612, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_160_wdr_array", 15648, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_176_wdr_array", 15684, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_192_wdr_array", 15720, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_208_wdr_array", 15756, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_224_wdr_array", 15792, 36},
    {"copy", "mdns_c_fspa_cur_fus_wei_240_wdr_array", 15828, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_144_wdr_array", 15864, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_160_wdr_array", 15900, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_176_wdr_array", 15936, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_192_wdr_array", 15972, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_208_wdr_array", 16008, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_224_wdr_array", 16044, 36},
    {"copy", "mdns_c_fspa_ref_fus_wei_240_wdr_array", 16080, 36},
    {"copy", "mdns_c_fiir_fus_wei0_wdr_array", 16116, 36},
    {"copy", "mdns_c_fiir_fus_wei1_wdr_array", 16152, 36},
    {"copy", "mdns_c_fiir_fus_wei2_wdr_array", 16188, 36},
    {"copy", "mdns_c_fiir_fus_wei3_wdr_array", 16224, 36},
    {"copy", "mdns_c_fiir_fus_wei4_wdr_array", 16260, 36},
    {"copy", "mdns_c_fiir_fus_wei5_wdr_array", 16296, 36},
    {"copy", "mdns_c_fiir_fus_wei6_wdr_array", 16332, 36},
    {"copy", "mdns_c_fiir_fus_wei7_wdr_array", 16368, 36},
    {"copy", "mdns_c_fiir_fus_wei8_wdr_array", 16404, 36},
    {"copy", "mdns_c_sat_nml_stren_array", 16440, 36},
    {"other", "tisp_mdns_all_reg_refresh", 0, 0},
    {"other", "tisp_mdns_reg_trigger", 0, 0},
};
#define VM_tisp_mdns_param_array_set_FINAL 0
static const struct vm_row vm_tisp_msca_param_array_get[] = {
    {"copy", "msca_ch0_scale_paras", 0, 32},
    {"copy", "msca_ch1_scale_paras", 32, 32},
    {"copy", "msca_ch2_scale_paras", 64, 32},
    {"copy", "msca_ch0_scale_ctl_h", 96, 8},
    {"copy", "msca_ch0_scale_ctl_w", 104, 8},
    {"copy", "msca_ch1_scale_ctl_h", 112, 8},
    {"copy", "msca_ch1_scale_ctl_w", 120, 8},
    {"copy", "msca_ch2_scale_ctl_h", 128, 8},
    {"copy", "msca_ch2_scale_ctl_w", 136, 8},
    {"copy", "msca_ch_work", 144, 3},
    {"copy", "msca_ch_out", 147, 6},
    {"copy", "msca_ch_ctl_mode", 153, 6},
    {"copy", "msca_ch_uv_type", 159, 3},
};
#define VM_tisp_msca_param_array_get_FINAL 162
static const struct vm_row vm_tisp_sdns_param_array_get[] = {
    {"copy", "sdns_aa_mv_det_opt", 0, 28},
    {"copy", "sdns_grad_zx_thres_array", 28, 36},
    {"copy", "sdns_grad_zy_thres_array", 64, 36},
    {"copy", "sdns_std_thr1_array", 100, 36},
    {"copy", "sdns_std_thr2_array", 136, 36},
    {"copy", "sdns_h_mv_wei", 172, 16},
    {"copy", "sdns_mv_num_thr_5x5_array", 188, 36},
    {"copy", "sdns_mv_num_thr_7x7_array", 224, 36},
    {"copy", "sdns_mv_num_thr_9x9_array", 260, 36},
    {"copy", "sdns_mv_num_thr_11x11_array", 296, 36},
    {"copy", "sdns_r_s", 332, 60},
    {"copy", "sdns_r_mv", 392, 60},
    {"copy", "sdns_h_s_1_array", 452, 36},
    {"copy", "sdns_h_s_2_array", 488, 36},
    {"copy", "sdns_h_s_3_array", 524, 36},
    {"copy", "sdns_h_s_4_array", 560, 36},
    {"copy", "sdns_h_s_5_array", 596, 36},
    {"copy", "sdns_h_s_6_array", 632, 36},
    {"copy", "sdns_h_s_7_array", 668, 36},
    {"copy", "sdns_h_s_8_array", 704, 36},
    {"copy", "sdns_h_s_9_array", 740, 36},
    {"copy", "sdns_h_s_10_array", 776, 36},
    {"copy", "sdns_h_s_11_array", 812, 36},
    {"copy", "sdns_h_s_12_array", 848, 36},
    {"copy", "sdns_h_s_13_array", 884, 36},
    {"copy", "sdns_h_s_14_array", 920, 36},
    {"copy", "sdns_h_s_15_array", 956, 36},
    {"copy", "sdns_h_s_16_array", 992, 36},
    {"copy", "sdns_h_mv_1_array", 1028, 36},
    {"copy", "sdns_h_mv_2_array", 1064, 36},
    {"copy", "sdns_h_mv_3_array", 1100, 36},
    {"copy", "sdns_h_mv_4_array", 1136, 36},
    {"copy", "sdns_h_mv_5_array", 1172, 36},
    {"copy", "sdns_h_mv_6_array", 1208, 36},
    {"copy", "sdns_h_mv_7_array", 1244, 36},
    {"copy", "sdns_h_mv_8_array", 1280, 36},
    {"copy", "sdns_h_mv_9_array", 1316, 36},
    {"copy", "sdns_h_mv_10_array", 1352, 36},
    {"copy", "sdns_h_mv_11_array", 1388, 36},
    {"copy", "sdns_h_mv_12_array", 1424, 36},
    {"copy", "sdns_h_mv_13_array", 1460, 36},
    {"copy", "sdns_h_mv_14_array", 1496, 36},
    {"copy", "sdns_h_mv_15_array", 1532, 36},
    {"copy", "sdns_h_mv_16_array", 1568, 36},
    {"copy", "sdns_dark_thres_array", 1604, 36},
    {"copy", "sdns_light_thres_array", 1640, 36},
    {"copy", "sdns_h_val_max", 1676, 4},
    {"copy", "sdns_sharpen_tt_opt_array", 1680, 36},
    {"copy", "sdns_d_s1_thr", 1716, 60},
    {"copy", "sdns_w_thr", 1776, 64},
    {"copy", "sdns_ave_fliter", 1840, 12},
    {"copy", "sdns_y", 1852, 12},
    {"copy", "sdns_x_1xg_1x4", 1864, 256},
    {"copy", "sdns_k_1xg_1x4", 2120, 64},
    {"copy", "sdns_h_val", 2184, 64},
    {"copy", "sdns_sharpen_g_std", 2248, 8},
    {"copy", "sdns_sp_uu_par", 2256, 12},
    {"copy", "sdns_sp_uu_thres_array", 2268, 36},
    {"copy", "sdns_sp_uu_stren_array", 2304, 36},
    {"copy", "sdns_sp_mv_uu_thres_array", 2340, 36},
    {"copy", "sdns_sp_mv_uu_stren_array", 2376, 36},
    {"copy", "sdns_sp_mv_wei_uu_value", 2412, 16},
    {"copy", "sdns_sp_d_v2_sigma_win5_slope", 2428, 8},
    {"copy", "sdns_sp_d_v2_win5_thres_array", 2436, 36},
    {"copy", "sdns_sp_d_wbhl_flat", 2472, 36},
    {"copy", "sdns_sp_d_w_sp_stren_0_array", 2508, 36},
    {"copy", "sdns_sp_d_w_sp_stren_1_array", 2544, 36},
    {"copy", "sdns_sp_d_w_sp_stren_2_array", 2580, 36},
    {"copy", "sdns_sp_d_w_sp_stren_3_array", 2616, 36},
    {"copy", "sdns_sp_d_b_sp_stren_0_array", 2652, 36},
    {"copy", "sdns_sp_d_b_sp_stren_1_array", 2688, 36},
    {"copy", "sdns_sp_d_b_sp_stren_2_array", 2724, 36},
    {"copy", "sdns_sp_d_b_sp_stren_3_array", 2760, 36},
    {"copy", "sdns_sp_d_flat_thres_array", 2796, 36},
    {"copy", "sdns_sp_d_flat_stren_array", 2832, 36},
    {"copy", "sdns_sp_ud_v2_1_coef", 2868, 32},
    {"copy", "sdns_sp_ud_w_sp_stren_0_array", 2900, 36},
    {"copy", "sdns_sp_ud_w_sp_stren_1_array", 2936, 36},
    {"copy", "sdns_sp_ud_w_sp_stren_2_array", 2972, 36},
    {"copy", "sdns_sp_ud_w_sp_stren_3_array", 3008, 36},
    {"copy", "sdns_sp_ud_b_sp_stren_0_array", 3044, 36},
    {"copy", "sdns_sp_ud_b_sp_stren_1_array", 3080, 36},
    {"copy", "sdns_sp_ud_b_sp_stren_2_array", 3116, 36},
    {"copy", "sdns_sp_ud_b_sp_stren_3_array", 3152, 36},
    {"copy", "sdns_sp_ud_std_thres_array", 3188, 36},
    {"copy", "sdns_sp_ud_std_stren_array", 3224, 36},
    {"copy", "sdns_sp_ud_flat_thres_array", 3260, 36},
    {"copy", "sdns_sp_ud_flat_stren_array", 3296, 36},
    {"copy", "sdns_sp_ud_wbhl_flat", 3332, 44},
    {"copy", "sdns_sp_uu_np_array", 3376, 64},
    {"copy", "sdns_sp_d_w_wei_np_array", 3440, 88},
    {"copy", "sdns_sp_d_b_wei_np_array", 3528, 88},
    {"copy", "sdns_sp_ud_w_wei_np_array", 3616, 88},
    {"copy", "sdns_ave_thres_array", 3704, 36},
    {"copy", "sdns_grad_zx_thres_wdr_array", 3740, 36},
    {"copy", "sdns_grad_zy_thres_wdr_array", 3776, 36},
    {"copy", "sdns_std_thr1_wdr_array", 3812, 36},
    {"copy", "sdns_std_thr2_wdr_array", 3848, 36},
    {"copy", "sdns_h_mv_wei_wdr", 3884, 16},
    {"copy", "sdns_h_s_1_wdr_array", 3900, 36},
    {"copy", "sdns_h_s_2_wdr_array", 3936, 36},
    {"copy", "sdns_h_s_3_wdr_array", 3972, 36},
    {"copy", "sdns_h_s_4_wdr_array", 4008, 36},
    {"copy", "sdns_h_s_5_wdr_array", 4044, 36},
    {"copy", "sdns_h_s_6_wdr_array", 4080, 36},
    {"copy", "sdns_h_s_7_wdr_array", 4116, 36},
    {"copy", "sdns_h_s_8_wdr_array", 4152, 36},
    {"copy", "sdns_h_s_9_wdr_array", 4188, 36},
    {"copy", "sdns_h_s_10_wdr_array", 4224, 36},
    {"copy", "sdns_h_s_11_wdr_array", 4260, 36},
    {"copy", "sdns_h_s_12_wdr_array", 4296, 36},
    {"copy", "sdns_h_s_13_wdr_array", 4332, 36},
    {"copy", "sdns_h_s_14_wdr_array", 4368, 36},
    {"copy", "sdns_h_s_15_wdr_array", 4404, 36},
    {"copy", "sdns_h_s_16_wdr_array", 4440, 36},
    {"copy", "sdns_sharpen_tt_opt_wdr_array", 4476, 36},
    {"copy", "sdns_ave_fliter_wdr", 4512, 12},
    {"copy", "sdns_ave_thres_wdr_array", 4524, 36},
    {"copy", "sdns_sp_uu_thres_wdr_array", 4560, 36},
    {"copy", "sdns_sp_uu_stren_wdr_array", 4596, 36},
    {"copy", "sdns_sp_mv_uu_thres_wdr_array", 4632, 36},
    {"copy", "sdns_sp_mv_uu_stren_wdr_array", 4668, 36},
    {"copy", "sdns_sp_ud_b_wei_np_array", 4704, 88},
};
#define VM_tisp_sdns_param_array_get_FINAL 4792
static const struct vm_row vm_tisp_sdns_param_array_set[] = {
    {"copy", "sdns_aa_mv_det_opt", 0, 28},
    {"copy", "sdns_grad_zx_thres_array", 28, 36},
    {"copy", "sdns_grad_zy_thres_array", 64, 36},
    {"copy", "sdns_std_thr1_array", 100, 36},
    {"copy", "sdns_std_thr2_array", 136, 36},
    {"copy", "sdns_h_mv_wei", 172, 16},
    {"copy", "sdns_mv_num_thr_5x5_array", 188, 36},
    {"copy", "sdns_mv_num_thr_7x7_array", 224, 36},
    {"copy", "sdns_mv_num_thr_9x9_array", 260, 36},
    {"copy", "sdns_mv_num_thr_11x11_array", 296, 36},
    {"copy", "sdns_r_s", 332, 60},
    {"copy", "sdns_r_mv", 392, 60},
    {"copy", "sdns_h_s_1_array", 452, 36},
    {"copy", "sdns_h_s_2_array", 488, 36},
    {"copy", "sdns_h_s_3_array", 524, 36},
    {"copy", "sdns_h_s_4_array", 560, 36},
    {"copy", "sdns_h_s_5_array", 596, 36},
    {"copy", "sdns_h_s_6_array", 632, 36},
    {"copy", "sdns_h_s_7_array", 668, 36},
    {"copy", "sdns_h_s_8_array", 704, 36},
    {"copy", "sdns_h_s_9_array", 740, 36},
    {"copy", "sdns_h_s_10_array", 776, 36},
    {"copy", "sdns_h_s_11_array", 812, 36},
    {"copy", "sdns_h_s_12_array", 848, 36},
    {"copy", "sdns_h_s_13_array", 884, 36},
    {"copy", "sdns_h_s_14_array", 920, 36},
    {"copy", "sdns_h_s_15_array", 956, 36},
    {"copy", "sdns_h_s_16_array", 992, 36},
    {"copy", "sdns_h_mv_1_array", 1028, 36},
    {"copy", "sdns_h_mv_2_array", 1064, 36},
    {"copy", "sdns_h_mv_3_array", 1100, 36},
    {"copy", "sdns_h_mv_4_array", 1136, 36},
    {"copy", "sdns_h_mv_5_array", 1172, 36},
    {"copy", "sdns_h_mv_6_array", 1208, 36},
    {"copy", "sdns_h_mv_7_array", 1244, 36},
    {"copy", "sdns_h_mv_8_array", 1280, 36},
    {"copy", "sdns_h_mv_9_array", 1316, 36},
    {"copy", "sdns_h_mv_10_array", 1352, 36},
    {"copy", "sdns_h_mv_11_array", 1388, 36},
    {"copy", "sdns_h_mv_12_array", 1424, 36},
    {"copy", "sdns_h_mv_13_array", 1460, 36},
    {"copy", "sdns_h_mv_14_array", 1496, 36},
    {"copy", "sdns_h_mv_15_array", 1532, 36},
    {"copy", "sdns_h_mv_16_array", 1568, 36},
    {"copy", "sdns_dark_thres_array", 1604, 36},
    {"copy", "sdns_light_thres_array", 1640, 36},
    {"copy", "sdns_h_val_max", 1676, 4},
    {"copy", "sdns_sharpen_tt_opt_array", 1680, 36},
    {"copy", "sdns_d_s1_thr", 1716, 60},
    {"copy", "sdns_w_thr", 1776, 64},
    {"copy", "sdns_ave_fliter", 1840, 12},
    {"copy", "sdns_y", 1852, 12},
    {"copy", "sdns_x_1xg_1x4", 1864, 256},
    {"copy", "sdns_k_1xg_1x4", 2120, 64},
    {"copy", "sdns_h_val", 2184, 64},
    {"copy", "sdns_sharpen_g_std", 2248, 8},
    {"copy", "sdns_sp_uu_par", 2256, 12},
    {"copy", "sdns_sp_uu_thres_array", 2268, 36},
    {"copy", "sdns_sp_uu_stren_array", 2304, 36},
    {"copy", "sdns_sp_mv_uu_thres_array", 2340, 36},
    {"copy", "sdns_sp_mv_uu_stren_array", 2376, 36},
    {"copy", "sdns_sp_mv_wei_uu_value", 2412, 16},
    {"copy", "sdns_sp_d_v2_sigma_win5_slope", 2428, 8},
    {"copy", "sdns_sp_d_v2_win5_thres_array", 2436, 36},
    {"copy", "sdns_sp_d_wbhl_flat", 2472, 36},
    {"copy", "sdns_sp_d_w_sp_stren_0_array", 2508, 36},
    {"copy", "sdns_sp_d_w_sp_stren_1_array", 2544, 36},
    {"copy", "sdns_sp_d_w_sp_stren_2_array", 2580, 36},
    {"copy", "sdns_sp_d_w_sp_stren_3_array", 2616, 36},
    {"copy", "sdns_sp_d_b_sp_stren_0_array", 2652, 36},
    {"copy", "sdns_sp_d_b_sp_stren_1_array", 2688, 36},
    {"copy", "sdns_sp_d_b_sp_stren_2_array", 2724, 36},
    {"copy", "sdns_sp_d_b_sp_stren_3_array", 2760, 36},
    {"copy", "sdns_sp_d_flat_thres_array", 2796, 36},
    {"copy", "sdns_sp_d_flat_stren_array", 2832, 36},
    {"copy", "sdns_sp_ud_v2_1_coef", 2868, 32},
    {"copy", "sdns_sp_ud_w_sp_stren_0_array", 2900, 36},
    {"copy", "sdns_sp_ud_w_sp_stren_1_array", 2936, 36},
    {"copy", "sdns_sp_ud_w_sp_stren_2_array", 2972, 36},
    {"copy", "sdns_sp_ud_w_sp_stren_3_array", 3008, 36},
    {"copy", "sdns_sp_ud_b_sp_stren_0_array", 3044, 36},
    {"copy", "sdns_sp_ud_b_sp_stren_1_array", 3080, 36},
    {"copy", "sdns_sp_ud_b_sp_stren_2_array", 3116, 36},
    {"copy", "sdns_sp_ud_b_sp_stren_3_array", 3152, 36},
    {"copy", "sdns_sp_ud_std_thres_array", 3188, 36},
    {"copy", "sdns_sp_ud_std_stren_array", 3224, 36},
    {"copy", "sdns_sp_ud_flat_thres_array", 3260, 36},
    {"copy", "sdns_sp_ud_flat_stren_array", 3296, 36},
    {"copy", "sdns_sp_ud_wbhl_flat", 3332, 44},
    {"copy", "sdns_sp_uu_np_array", 3376, 64},
    {"copy", "sdns_sp_d_w_wei_np_array", 3440, 88},
    {"copy", "sdns_sp_d_b_wei_np_array", 3528, 88},
    {"copy", "sdns_sp_ud_w_wei_np_array", 3616, 88},
    {"copy", "sdns_ave_thres_array", 3704, 36},
    {"copy", "sdns_grad_zx_thres_wdr_array", 3740, 36},
    {"copy", "sdns_grad_zy_thres_wdr_array", 3776, 36},
    {"copy", "sdns_std_thr1_wdr_array", 3812, 36},
    {"copy", "sdns_std_thr2_wdr_array", 3848, 36},
    {"copy", "sdns_h_mv_wei_wdr", 3884, 16},
    {"copy", "sdns_h_s_1_wdr_array", 3900, 36},
    {"copy", "sdns_h_s_2_wdr_array", 3936, 36},
    {"copy", "sdns_h_s_3_wdr_array", 3972, 36},
    {"copy", "sdns_h_s_4_wdr_array", 4008, 36},
    {"copy", "sdns_h_s_5_wdr_array", 4044, 36},
    {"copy", "sdns_h_s_6_wdr_array", 4080, 36},
    {"copy", "sdns_h_s_7_wdr_array", 4116, 36},
    {"copy", "sdns_h_s_8_wdr_array", 4152, 36},
    {"copy", "sdns_h_s_9_wdr_array", 4188, 36},
    {"copy", "sdns_h_s_10_wdr_array", 4224, 36},
    {"copy", "sdns_h_s_11_wdr_array", 4260, 36},
    {"copy", "sdns_h_s_12_wdr_array", 4296, 36},
    {"copy", "sdns_h_s_13_wdr_array", 4332, 36},
    {"copy", "sdns_h_s_14_wdr_array", 4368, 36},
    {"copy", "sdns_h_s_15_wdr_array", 4404, 36},
    {"copy", "sdns_h_s_16_wdr_array", 4440, 36},
    {"copy", "sdns_sharpen_tt_opt_wdr_array", 4476, 36},
    {"copy", "sdns_ave_fliter_wdr", 4512, 12},
    {"copy", "sdns_ave_thres_wdr_array", 4524, 36},
    {"copy", "sdns_sp_uu_thres_wdr_array", 4560, 36},
    {"copy", "sdns_sp_uu_stren_wdr_array", 4596, 36},
    {"copy", "sdns_sp_mv_uu_thres_wdr_array", 4632, 36},
    {"copy", "sdns_sp_mv_uu_stren_wdr_array", 4668, 36},
    {"copy", "sdns_sp_ud_b_wei_np_array", 4704, 88},
    {"other", "tisp_sdns_all_reg_refresh", 0, 0},
};
#define VM_tisp_sdns_param_array_set_FINAL 0
static const struct vm_row vm_tisp_sharpen_param_array_get[] = {
    {"copy", "y_sp_out_opt_array", 0, 4},
    {"copy", "y_sp_sl_exp_thres_array", 4, 36},
    {"copy", "y_sp_sl_exp_num_array", 40, 36},
    {"copy", "y_sp_std_cfg_array", 76, 8},
    {"copy", "y_sp_uu_min_stren_array", 84, 36},
    {"copy", "y_sp_uu_min_thres_array", 120, 36},
    {"copy", "y_sp_uu_thres_array", 156, 36},
    {"copy", "y_sp_mv_uu_thres_array", 192, 36},
    {"copy", "y_sp_mv_uu_stren_array", 228, 36},
    {"copy", "y_sp_uu_stren_array", 264, 36},
    {"copy", "y_sp_uu_par_cfg_array", 300, 16},
    {"copy", "y_sp_fl_std_thres_array", 316, 36},
    {"copy", "y_sp_mv_fl_std_thres_array", 352, 36},
    {"copy", "y_sp_fl_thres_array", 388, 36},
    {"copy", "y_sp_fl_min_thres_array", 424, 36},
    {"copy", "y_sp_mv_fl_thres_array", 460, 36},
    {"copy", "y_sp_mv_fl_min_thres_array", 496, 36},
    {"copy", "y_sp_fl_par_cfg_array", 532, 8},
    {"copy", "y_sp_v2_win5_thres_array", 540, 36},
    {"copy", "y_sp_v1_v2_coef_par_cfg_array", 576, 48},
    {"copy", "y_sp_w_b_ll_par_cfg_array", 624, 36},
    {"copy", "y_sp_uu_np_array", 660, 64},
    {"copy", "y_sp_w_wei_np_array", 724, 64},
    {"copy", "y_sp_b_wei_np_array", 788, 64},
    {"copy", "y_sp_w_sl_stren_0_array", 852, 36},
    {"copy", "y_sp_w_sl_stren_1_array", 888, 36},
    {"copy", "y_sp_w_sl_stren_2_array", 924, 36},
    {"copy", "y_sp_w_sl_stren_3_array", 960, 36},
    {"copy", "y_sp_b_sl_stren_0_array", 996, 36},
    {"copy", "y_sp_b_sl_stren_1_array", 1032, 36},
    {"copy", "y_sp_b_sl_stren_2_array", 1068, 36},
    {"copy", "y_sp_b_sl_stren_3_array", 1104, 36},
    {"copy", "y_sp_uu_sl_0_array", 1140, 36},
    {"copy", "y_sp_uu_sl_1_array", 1176, 36},
    {"copy", "y_sp_uu_sl_2_array", 1212, 36},
    {"copy", "y_sp_uu_sl_3_array", 1248, 36},
    {"copy", "y_sp_fl_sl_0_array", 1284, 36},
    {"copy", "y_sp_fl_sl_1_array", 1320, 36},
    {"copy", "y_sp_fl_sl_2_array", 1356, 36},
    {"copy", "y_sp_uu_thres_wdr_array", 1392, 36},
    {"copy", "y_sp_w_sl_stren_0_wdr_array", 1428, 36},
    {"copy", "y_sp_w_sl_stren_1_wdr_array", 1464, 36},
    {"copy", "y_sp_w_sl_stren_2_wdr_array", 1500, 36},
    {"copy", "y_sp_w_sl_stren_3_wdr_array", 1536, 36},
    {"copy", "y_sp_b_sl_stren_0_wdr_array", 1572, 36},
    {"copy", "y_sp_b_sl_stren_1_wdr_array", 1608, 36},
    {"copy", "y_sp_b_sl_stren_2_wdr_array", 1644, 36},
    {"copy", "y_sp_b_sl_stren_3_wdr_array", 1680, 36},
    {"copy", "y_sp_fl_sl_3_array", 1716, 36},
};
#define VM_tisp_sharpen_param_array_get_FINAL 1752
static const struct vm_row vm_tisp_ydns_param_array_get[] = {
    {"copy", "ydns_edge_out_array", 0, 4},
    {"copy", "ydns_mv_thres0_array", 4, 36},
    {"copy", "ydns_mv_thres1_array", 40, 36},
    {"copy", "ydns_mv_thres2_array", 76, 36},
    {"copy", "ydns_fus_level_array", 112, 36},
    {"copy", "ydns_fus_min_thres_array", 148, 36},
    {"copy", "ydns_fus_max_thres_array", 184, 36},
    {"copy", "ydns_fus_sswei_array", 220, 36},
    {"copy", "ydns_fus_sewei_array", 256, 36},
    {"copy", "ydns_fus_mswei_array", 292, 36},
    {"copy", "ydns_fus_mewei_array", 328, 36},
    {"copy", "ydns_fus_uvwei_array", 364, 36},
    {"copy", "ydns_edge_wei_array", 400, 36},
    {"copy", "ydns_edge_div_array", 436, 36},
    {"copy", "ydns_edge_thres_array", 472, 36},
};
#define VM_tisp_ydns_param_array_get_FINAL 508

/* table of the modelled functions */
#define VM_TABLE \
    {"tisp_awb_param_array_get", (void *)tisp_awb_param_array_get, vm_tisp_awb_param_array_get, sizeof(vm_tisp_awb_param_array_get)/sizeof(vm_tisp_awb_param_array_get[0]), VM_tisp_awb_param_array_get_FINAL, 1}, \
    {"tisp_bcsh_param_array_get", (void *)tisp_bcsh_param_array_get, vm_tisp_bcsh_param_array_get, sizeof(vm_tisp_bcsh_param_array_get)/sizeof(vm_tisp_bcsh_param_array_get[0]), VM_tisp_bcsh_param_array_get_FINAL, 1}, \
    {"tisp_ccm_param_array_get", (void *)tisp_ccm_param_array_get, vm_tisp_ccm_param_array_get, sizeof(vm_tisp_ccm_param_array_get)/sizeof(vm_tisp_ccm_param_array_get[0]), VM_tisp_ccm_param_array_get_FINAL, 1}, \
    {"tisp_dmsc_param_array_get", (void *)tisp_dmsc_param_array_get, vm_tisp_dmsc_param_array_get, sizeof(vm_tisp_dmsc_param_array_get)/sizeof(vm_tisp_dmsc_param_array_get[0]), VM_tisp_dmsc_param_array_get_FINAL, 1}, \
    {"tisp_dmsc_param_array_set", (void *)tisp_dmsc_param_array_set, vm_tisp_dmsc_param_array_set, sizeof(vm_tisp_dmsc_param_array_set)/sizeof(vm_tisp_dmsc_param_array_set[0]), VM_tisp_dmsc_param_array_set_FINAL, 0}, \
    {"tisp_dpc_param_array_get", (void *)tisp_dpc_param_array_get, vm_tisp_dpc_param_array_get, sizeof(vm_tisp_dpc_param_array_get)/sizeof(vm_tisp_dpc_param_array_get[0]), VM_tisp_dpc_param_array_get_FINAL, 1}, \
    {"tisp_gib_param_array_get", (void *)tisp_gib_param_array_get, vm_tisp_gib_param_array_get, sizeof(vm_tisp_gib_param_array_get)/sizeof(vm_tisp_gib_param_array_get[0]), VM_tisp_gib_param_array_get_FINAL, 1}, \
    {"tisp_mdns_param_array_get", (void *)tisp_mdns_param_array_get, vm_tisp_mdns_param_array_get, sizeof(vm_tisp_mdns_param_array_get)/sizeof(vm_tisp_mdns_param_array_get[0]), VM_tisp_mdns_param_array_get_FINAL, 1}, \
    {"tisp_mdns_param_array_set", (void *)tisp_mdns_param_array_set, vm_tisp_mdns_param_array_set, sizeof(vm_tisp_mdns_param_array_set)/sizeof(vm_tisp_mdns_param_array_set[0]), VM_tisp_mdns_param_array_set_FINAL, 0}, \
    {"tisp_msca_param_array_get", (void *)tisp_msca_param_array_get, vm_tisp_msca_param_array_get, sizeof(vm_tisp_msca_param_array_get)/sizeof(vm_tisp_msca_param_array_get[0]), VM_tisp_msca_param_array_get_FINAL, 1}, \
    {"tisp_sdns_param_array_get", (void *)tisp_sdns_param_array_get, vm_tisp_sdns_param_array_get, sizeof(vm_tisp_sdns_param_array_get)/sizeof(vm_tisp_sdns_param_array_get[0]), VM_tisp_sdns_param_array_get_FINAL, 1}, \
    {"tisp_sdns_param_array_set", (void *)tisp_sdns_param_array_set, vm_tisp_sdns_param_array_set, sizeof(vm_tisp_sdns_param_array_set)/sizeof(vm_tisp_sdns_param_array_set[0]), VM_tisp_sdns_param_array_set_FINAL, 0}, \
    {"tisp_sharpen_param_array_get", (void *)tisp_sharpen_param_array_get, vm_tisp_sharpen_param_array_get, sizeof(vm_tisp_sharpen_param_array_get)/sizeof(vm_tisp_sharpen_param_array_get[0]), VM_tisp_sharpen_param_array_get_FINAL, 1}, \
    {"tisp_ydns_param_array_get", (void *)tisp_ydns_param_array_get, vm_tisp_ydns_param_array_get, sizeof(vm_tisp_ydns_param_array_get)/sizeof(vm_tisp_ydns_param_array_get[0]), VM_tisp_ydns_param_array_get_FINAL, 1}, \

#define VM_SYMS \
    X(MMatrix, 36) \
    X(MinvMatrix, 36) \
    X(_AwbPointPos, 8) \
    X(_awb_cof, 8) \
    X(_awb_ct, 4) \
    X(_awb_ct_last, 4) \
    X(_awb_ct_para_in, 8) \
    X(_awb_ct_para_ot, 8) \
    X(_awb_ct_th_in, 16) \
    X(_awb_ct_th_ot_luxhigh, 16) \
    X(_awb_ct_th_ot_luxlow, 16) \
    X(_awb_dis_tw, 12) \
    X(_awb_lowlight_rg_th, 8) \
    X(_awb_mf_para, 24) \
    X(_awb_mode, 12) \
    X(_awb_parameter, 180) \
    X(_awb_wght, 900) \
    X(_bg_pos, 60) \
    X(_color_temp_mesh, 900) \
    X(_light_src, 80) \
    X(_light_src_num, 4) \
    X(_ls_w_lut, 2056) \
    X(_pixel_cnt_th, 4) \
    X(_rg_pos, 60) \
    X(_rgbg_weight, 900) \
    X(_rgbg_weight_ot, 900) \
    X(_wb_static, 8) \
    X(awb_cluster_api_para, 40) \
    X(awb_cluster_api_status, 8) \
    X(awb_trend_api_para, 28) \
    X(awb_trend_api_status, 8) \
    X(bcsh_ccm_en, 4) \
    X(bcsh_ct_list, 16) \
    X(ccm_ct_list, 16) \
    X(cm_ev_list, 36) \
    X(cm_ev_list_wdr, 36) \
    X(cm_sat_list, 36) \
    X(cm_sat_list_wdr, 36) \
    X(ctr_con_par_array, 28) \
    X(ctr_eh_thres_array, 36) \
    X(ctr_el_thres_array, 36) \
    X(ctr_md_np_array, 64) \
    X(ctr_md_thres_array, 36) \
    X(ctr_std_np_array, 64) \
    X(ctr_stren_array, 36) \
    X(dmsc_aa_edge_stren_array, 36) \
    X(dmsc_aa_edge_thres_1_array, 36) \
    X(dmsc_aa_edge_thres_2_array, 36) \
    X(dmsc_alias_con_par_array, 12) \
    X(dmsc_alias_dir_diff_thres_g_array, 36) \
    X(dmsc_alias_dir_diff_thres_rb_array, 36) \
    X(dmsc_alias_dir_intp_sp_stren_array, 36) \
    X(dmsc_alias_fusion_alpha_array, 36) \
    X(dmsc_alias_fusion_slope_2, 4) \
    X(dmsc_alias_fusion_thres_1_array, 36) \
    X(dmsc_alias_fusion_thres_2_array, 36) \
    X(dmsc_alias_stren_array, 36) \
    X(dmsc_alias_thres_1_array, 36) \
    X(dmsc_alias_thres_2_array, 36) \
    X(dmsc_awb_gain_array, 12) \
    X(dmsc_b_gain_0_array, 36) \
    X(dmsc_b_gain_10_array, 36) \
    X(dmsc_b_gain_11_array, 36) \
    X(dmsc_b_gain_12_array, 36) \
    X(dmsc_b_gain_13_array, 36) \
    X(dmsc_b_gain_1_array, 36) \
    X(dmsc_b_gain_2_array, 36) \
    X(dmsc_b_gain_3_array, 36) \
    X(dmsc_b_gain_4_array, 36) \
    X(dmsc_b_gain_5_array, 36) \
    X(dmsc_b_gain_6_array, 36) \
    X(dmsc_b_gain_7_array, 36) \
    X(dmsc_b_gain_8_array, 36) \
    X(dmsc_b_gain_9_array, 36) \
    X(dmsc_deir_b_array, 32) \
    X(dmsc_deir_con_par_array, 12) \
    X(dmsc_deir_fusion_stren_array, 36) \
    X(dmsc_deir_fusion_thres_array, 36) \
    X(dmsc_deir_g_array, 32) \
    X(dmsc_deir_ir_oe_h_array, 36) \
    X(dmsc_deir_ir_oe_l_array, 36) \
    X(dmsc_deir_r_array, 32) \
    X(dmsc_deir_rgb_oe_h_array, 36) \
    X(dmsc_deir_rgb_oe_l_array, 36) \
    X(dmsc_dir_con_par_array, 24) \
    X(dmsc_fc_alias_stren_array, 36) \
    X(dmsc_fc_alias_thres_array, 36) \
    X(dmsc_fc_en_array, 8) \
    X(dmsc_fc_lum_stren_array, 36) \
    X(dmsc_fc_lum_thres_array, 36) \
    X(dmsc_fc_oe_h_diff_array, 36) \
    X(dmsc_fc_oe_h_low_array, 36) \
    X(dmsc_fc_oe_num_thres_array, 36) \
    X(dmsc_fc_oe_sat_high_array, 36) \
    X(dmsc_fc_oe_sat_low_array, 36) \
    X(dmsc_fc_oe_stren_array, 36) \
    X(dmsc_fc_oe_value_thres_array, 36) \
    X(dmsc_fc_slope_array, 20) \
    X(dmsc_fc_t1_g_std_high_array, 36) \
    X(dmsc_fc_t1_g_std_low_array, 36) \
    X(dmsc_fc_t1_h_range_array, 36) \
    X(dmsc_fc_t1_h_value_array, 36) \
    X(dmsc_fc_t1_lum_high_array, 36) \
    X(dmsc_fc_t1_lum_low_array, 36) \
    X(dmsc_fc_t1_sat_high_array, 36) \
    X(dmsc_fc_t1_sat_low_array, 36) \
    X(dmsc_fc_t1_stren_array, 36) \
    X(dmsc_fc_t2_g_std_high_array, 36) \
    X(dmsc_fc_t2_g_std_low_array, 36) \
    X(dmsc_fc_t2_h_range_array, 36) \
    X(dmsc_fc_t2_h_value_array, 36) \
    X(dmsc_fc_t2_lum_high_array, 36) \
    X(dmsc_fc_t2_lum_low_array, 36) \
    X(dmsc_fc_t2_sat_high_array, 36) \
    X(dmsc_fc_t2_sat_low_array, 36) \
    X(dmsc_fc_t2_stren_array, 36) \
    X(dmsc_g_gain_0_array, 36) \
    X(dmsc_g_gain_10_array, 36) \
    X(dmsc_g_gain_11_array, 36) \
    X(dmsc_g_gain_12_array, 36) \
    X(dmsc_g_gain_13_array, 36) \
    X(dmsc_g_gain_1_array, 36) \
    X(dmsc_g_gain_2_array, 36) \
    X(dmsc_g_gain_3_array, 36) \
    X(dmsc_g_gain_4_array, 36) \
    X(dmsc_g_gain_5_array, 36) \
    X(dmsc_g_gain_6_array, 36) \
    X(dmsc_g_gain_7_array, 36) \
    X(dmsc_g_gain_8_array, 36) \
    X(dmsc_g_gain_9_array, 36) \
    X(dmsc_g_std_stren_array, 36) \
    X(dmsc_h_gain_con_array, 28) \
    X(dmsc_h_gain_p1_range_array, 36) \
    X(dmsc_h_gain_p1_stren_array, 36) \
    X(dmsc_h_gain_p1_value_array, 36) \
    X(dmsc_h_gain_p2_range_array, 36) \
    X(dmsc_h_gain_p2_stren_array, 36) \
    X(dmsc_h_gain_p2_value_array, 36) \
    X(dmsc_h_gain_p3_range_array, 36) \
    X(dmsc_h_gain_p3_stren_array, 36) \
    X(dmsc_h_gain_p3_value_array, 36) \
    X(dmsc_hv_edge_stren_array, 36) \
    X(dmsc_hv_edge_thres_1_array, 36) \
    X(dmsc_hv_edge_thres_2_array, 36) \
    X(dmsc_hvaa_edge_stren_array, 36) \
    X(dmsc_hvaa_edge_thres_1_array, 36) \
    X(dmsc_hvaa_edge_thres_2_array, 36) \
    X(dmsc_nor_alias_blur_stren_array, 36) \
    X(dmsc_nor_alias_blur_thres_array, 36) \
    X(dmsc_nor_con_par_array, 8) \
    X(dmsc_nor_uu_wei_stren_array, 36) \
    X(dmsc_out_opt, 4) \
    X(dmsc_r_gain_0_array, 36) \
    X(dmsc_r_gain_10_array, 36) \
    X(dmsc_r_gain_11_array, 36) \
    X(dmsc_r_gain_12_array, 36) \
    X(dmsc_r_gain_13_array, 36) \
    X(dmsc_r_gain_1_array, 36) \
    X(dmsc_r_gain_2_array, 36) \
    X(dmsc_r_gain_3_array, 36) \
    X(dmsc_r_gain_4_array, 36) \
    X(dmsc_r_gain_5_array, 36) \
    X(dmsc_r_gain_6_array, 36) \
    X(dmsc_r_gain_7_array, 36) \
    X(dmsc_r_gain_8_array, 36) \
    X(dmsc_r_gain_9_array, 36) \
    X(dmsc_sp_d_b_sp_stren_array, 36) \
    X(dmsc_sp_d_con_0_array, 8) \
    X(dmsc_sp_d_con_array, 8) \
    X(dmsc_sp_d_dir_sigma_array, 36) \
    X(dmsc_sp_d_dir_thres_array, 36) \
    X(dmsc_sp_d_flat_slope_array, 36) \
    X(dmsc_sp_d_flat_stren_array, 36) \
    X(dmsc_sp_d_flat_thres_array, 36) \
    X(dmsc_sp_d_hl_stren_array, 36) \
    X(dmsc_sp_d_hl_thres_array, 36) \
    X(dmsc_sp_d_limit_array, 8) \
    X(dmsc_sp_d_ll_stren_array, 36) \
    X(dmsc_sp_d_ll_thres_array, 36) \
    X(dmsc_sp_d_oe_stren_array, 36) \
    X(dmsc_sp_d_v2_sigma_1_array, 36) \
    X(dmsc_sp_d_v2_win5_thres_array, 36) \
    X(dmsc_sp_d_w_sp_stren_array, 36) \
    X(dmsc_sp_d_wei_np_0_array, 36) \
    X(dmsc_sp_d_wei_np_10_array, 36) \
    X(dmsc_sp_d_wei_np_11_array, 36) \
    X(dmsc_sp_d_wei_np_12_array, 36) \
    X(dmsc_sp_d_wei_np_13_array, 36) \
    X(dmsc_sp_d_wei_np_14_array, 36) \
    X(dmsc_sp_d_wei_np_15_array, 36) \
    X(dmsc_sp_d_wei_np_16_array, 36) \
    X(dmsc_sp_d_wei_np_17_array, 36) \
    X(dmsc_sp_d_wei_np_18_array, 36) \
    X(dmsc_sp_d_wei_np_19_array, 36) \
    X(dmsc_sp_d_wei_np_1_array, 36) \
    X(dmsc_sp_d_wei_np_20_array, 36) \
    X(dmsc_sp_d_wei_np_21_array, 36) \
    X(dmsc_sp_d_wei_np_22_array, 36) \
    X(dmsc_sp_d_wei_np_23_array, 36) \
    X(dmsc_sp_d_wei_np_24_array, 36) \
    X(dmsc_sp_d_wei_np_25_array, 36) \
    X(dmsc_sp_d_wei_np_26_array, 36) \
    X(dmsc_sp_d_wei_np_27_array, 36) \
    X(dmsc_sp_d_wei_np_28_array, 36) \
    X(dmsc_sp_d_wei_np_29_array, 36) \
    X(dmsc_sp_d_wei_np_2_array, 36) \
    X(dmsc_sp_d_wei_np_30_array, 36) \
    X(dmsc_sp_d_wei_np_31_array, 36) \
    X(dmsc_sp_d_wei_np_3_array, 36) \
    X(dmsc_sp_d_wei_np_4_array, 36) \
    X(dmsc_sp_d_wei_np_5_array, 36) \
    X(dmsc_sp_d_wei_np_6_array, 36) \
    X(dmsc_sp_d_wei_np_7_array, 36) \
    X(dmsc_sp_d_wei_np_8_array, 36) \
    X(dmsc_sp_d_wei_np_9_array, 36) \
    X(dmsc_sp_nor_alias_thres_array, 36) \
    X(dmsc_sp_ud_b_sp_stren_array, 36) \
    X(dmsc_sp_ud_con_0_array, 68) \
    X(dmsc_sp_ud_flat_slope_array, 36) \
    X(dmsc_sp_ud_flat_stren_array, 36) \
    X(dmsc_sp_ud_flat_thres_array, 36) \
    X(dmsc_sp_ud_g_lap_3_array, 8) \
    X(dmsc_sp_ud_g_lap_3_std_stren_array, 36) \
    X(dmsc_sp_ud_g_lap_3_std_thres_array, 36) \
    X(dmsc_sp_ud_hl_stren_array, 36) \
    X(dmsc_sp_ud_hl_thres_array, 36) \
    X(dmsc_sp_ud_limit_array, 8) \
    X(dmsc_sp_ud_ll_stren_array, 36) \
    X(dmsc_sp_ud_ll_thres_array, 36) \
    X(dmsc_sp_ud_oe_stren_array, 36) \
    X(dmsc_sp_ud_std_stren_array, 36) \
    X(dmsc_sp_ud_std_thres_array, 36) \
    X(dmsc_sp_ud_v2_sigma_1_array, 36) \
    X(dmsc_sp_ud_w_sp_stren_array, 36) \
    X(dmsc_sp_ud_wei_np_0_array, 36) \
    X(dmsc_sp_ud_wei_np_10_array, 36) \
    X(dmsc_sp_ud_wei_np_11_array, 36) \
    X(dmsc_sp_ud_wei_np_12_array, 36) \
    X(dmsc_sp_ud_wei_np_13_array, 36) \
    X(dmsc_sp_ud_wei_np_14_array, 36) \
    X(dmsc_sp_ud_wei_np_15_array, 36) \
    X(dmsc_sp_ud_wei_np_16_array, 36) \
    X(dmsc_sp_ud_wei_np_17_array, 36) \
    X(dmsc_sp_ud_wei_np_18_array, 36) \
    X(dmsc_sp_ud_wei_np_19_array, 36) \
    X(dmsc_sp_ud_wei_np_1_array, 36) \
    X(dmsc_sp_ud_wei_np_20_array, 36) \
    X(dmsc_sp_ud_wei_np_21_array, 36) \
    X(dmsc_sp_ud_wei_np_22_array, 36) \
    X(dmsc_sp_ud_wei_np_23_array, 36) \
    X(dmsc_sp_ud_wei_np_24_array, 36) \
    X(dmsc_sp_ud_wei_np_25_array, 36) \
    X(dmsc_sp_ud_wei_np_26_array, 36) \
    X(dmsc_sp_ud_wei_np_27_array, 36) \
    X(dmsc_sp_ud_wei_np_28_array, 36) \
    X(dmsc_sp_ud_wei_np_29_array, 36) \
    X(dmsc_sp_ud_wei_np_2_array, 36) \
    X(dmsc_sp_ud_wei_np_30_array, 36) \
    X(dmsc_sp_ud_wei_np_31_array, 36) \
    X(dmsc_sp_ud_wei_np_3_array, 36) \
    X(dmsc_sp_ud_wei_np_4_array, 36) \
    X(dmsc_sp_ud_wei_np_5_array, 36) \
    X(dmsc_sp_ud_wei_np_6_array, 36) \
    X(dmsc_sp_ud_wei_np_7_array, 36) \
    X(dmsc_sp_ud_wei_np_8_array, 36) \
    X(dmsc_sp_ud_wei_np_9_array, 36) \
    X(dmsc_uu_con_par_array, 8) \
    X(dmsc_uu_full_en_array, 8) \
    X(dmsc_uu_np_0_array, 36) \
    X(dmsc_uu_np_10_array, 36) \
    X(dmsc_uu_np_11_array, 36) \
    X(dmsc_uu_np_12_array, 36) \
    X(dmsc_uu_np_13_array, 36) \
    X(dmsc_uu_np_14_array, 36) \
    X(dmsc_uu_np_15_array, 36) \
    X(dmsc_uu_np_1_array, 36) \
    X(dmsc_uu_np_2_array, 36) \
    X(dmsc_uu_np_3_array, 36) \
    X(dmsc_uu_np_4_array, 36) \
    X(dmsc_uu_np_5_array, 36) \
    X(dmsc_uu_np_6_array, 36) \
    X(dmsc_uu_np_7_array, 36) \
    X(dmsc_uu_np_8_array, 36) \
    X(dmsc_uu_np_9_array, 36) \
    X(dmsc_uu_stren_array, 36) \
    X(dmsc_uu_thres_array, 36) \
    X(dmsc_win5_hv_edge_thres_1_array, 36) \
    X(dmsc_win5_hv_edge_thres_2_array, 36) \
    X(dpc_d_cor_par_array, 44) \
    X(dpc_d_m1_con_par_array, 12) \
    X(dpc_d_m1_dthres_array, 36) \
    X(dpc_d_m1_dthres_wdr_array, 36) \
    X(dpc_d_m1_fthres_array, 36) \
    X(dpc_d_m1_fthres_wdr_array, 36) \
    X(dpc_d_m2_con_par_array, 20) \
    X(dpc_d_m2_hthres_array, 36) \
    X(dpc_d_m2_level_array, 36) \
    X(dpc_d_m2_lthres_array, 36) \
    X(dpc_d_m2_p0_d1_thres_array, 36) \
    X(dpc_d_m2_p0_d2_thres_array, 36) \
    X(dpc_d_m2_p1_d1_thres_array, 36) \
    X(dpc_d_m2_p1_d2_thres_array, 36) \
    X(dpc_d_m2_p2_d1_thres_array, 36) \
    X(dpc_d_m2_p2_d2_thres_array, 36) \
    X(dpc_d_m2_p3_d1_thres_array, 36) \
    X(dpc_d_m2_p3_d2_thres_array, 36) \
    X(dpc_d_m3_con_par_array, 16) \
    X(dpc_d_m3_dthres_array, 36) \
    X(dpc_d_m3_dthres_wdr_array, 36) \
    X(dpc_d_m3_fthres_array, 36) \
    X(dpc_d_m3_fthres_wdr_array, 36) \
    X(dpc_s_con_par_array, 20) \
    X(gib_ir_point, 16) \
    X(gib_ir_reser, 60) \
    X(mdns_ass_enable_array, 4) \
    X(mdns_bgm_enable_array, 4) \
    X(mdns_bgm_inter_en_array, 4) \
    X(mdns_c_ass_thr_adj_seg_array, 36) \
    X(mdns_c_ass_thr_adj_value0_array, 36) \
    X(mdns_c_ass_thr_adj_value1_array, 36) \
    X(mdns_c_ass_thr_adj_value2_array, 36) \
    X(mdns_c_ass_thr_adj_value3_array, 36) \
    X(mdns_c_ass_thr_adj_value4_array, 36) \
    X(mdns_c_ass_thr_adj_value5_array, 36) \
    X(mdns_c_ass_wei_adj_seg_array, 36) \
    X(mdns_c_ass_wei_adj_value0_array, 36) \
    X(mdns_c_ass_wei_adj_value1_array, 36) \
    X(mdns_c_ass_wei_adj_value2_array, 36) \
    X(mdns_c_ass_wei_adj_value3_array, 36) \
    X(mdns_c_ass_wei_adj_value4_array, 36) \
    X(mdns_c_ass_wei_adj_value5_array, 36) \
    X(mdns_c_bgm_cur_src_array, 36) \
    X(mdns_c_bgm_false_step_array, 36) \
    X(mdns_c_bgm_false_thres_array, 36) \
    X(mdns_c_bgm_ref_src_array, 36) \
    X(mdns_c_bgm_win_opt_array, 36) \
    X(mdns_c_corner_thr_adj_value_array, 36) \
    X(mdns_c_corner_wei_adj_value_array, 36) \
    X(mdns_c_dtb_thr_adj_seg_array, 36) \
    X(mdns_c_dtb_thr_adj_value0_array, 36) \
    X(mdns_c_dtb_thr_adj_value1_array, 36) \
    X(mdns_c_dtb_thr_adj_value2_array, 36) \
    X(mdns_c_dtb_thr_adj_value3_array, 36) \
    X(mdns_c_dtb_thr_adj_value4_array, 36) \
    X(mdns_c_dtb_thr_adj_value5_array, 36) \
    X(mdns_c_dtb_wei_adj_seg_array, 36) \
    X(mdns_c_dtb_wei_adj_value0_array, 36) \
    X(mdns_c_dtb_wei_adj_value1_array, 36) \
    X(mdns_c_dtb_wei_adj_value2_array, 36) \
    X(mdns_c_dtb_wei_adj_value3_array, 36) \
    X(mdns_c_dtb_wei_adj_value4_array, 36) \
    X(mdns_c_dtb_wei_adj_value5_array, 36) \
    X(mdns_c_edge_thr_adj_seg_array, 36) \
    X(mdns_c_edge_thr_adj_value0_array, 36) \
    X(mdns_c_edge_thr_adj_value1_array, 36) \
    X(mdns_c_edge_thr_adj_value2_array, 36) \
    X(mdns_c_edge_thr_adj_value3_array, 36) \
    X(mdns_c_edge_thr_adj_value4_array, 36) \
    X(mdns_c_edge_thr_adj_value5_array, 36) \
    X(mdns_c_edge_wei_adj_seg_array, 36) \
    X(mdns_c_edge_wei_adj_value0_array, 36) \
    X(mdns_c_edge_wei_adj_value1_array, 36) \
    X(mdns_c_edge_wei_adj_value2_array, 36) \
    X(mdns_c_edge_wei_adj_value3_array, 36) \
    X(mdns_c_edge_wei_adj_value4_array, 36) \
    X(mdns_c_edge_wei_adj_value5_array, 36) \
    X(mdns_c_false_edg_thres0_array, 36) \
    X(mdns_c_false_edg_thres1_array, 36) \
    X(mdns_c_false_edg_thres2_array, 36) \
    X(mdns_c_false_smj_thres_array, 36) \
    X(mdns_c_false_step_m0_array, 36) \
    X(mdns_c_false_step_m1_array, 36) \
    X(mdns_c_false_step_m2_array, 36) \
    X(mdns_c_false_step_m3_array, 36) \
    X(mdns_c_false_step_s0_array, 36) \
    X(mdns_c_false_step_s1_array, 36) \
    X(mdns_c_false_step_s2_array, 36) \
    X(mdns_c_false_step_s3_array, 36) \
    X(mdns_c_false_thres_m0_array, 36) \
    X(mdns_c_false_thres_m1_array, 36) \
    X(mdns_c_false_thres_m2_array, 36) \
    X(mdns_c_false_thres_m3_array, 36) \
    X(mdns_c_false_thres_s0_array, 36) \
    X(mdns_c_false_thres_s1_array, 36) \
    X(mdns_c_false_thres_s2_array, 36) \
    X(mdns_c_false_thres_s3_array, 36) \
    X(mdns_c_fiir_edge_thres0_array, 36) \
    X(mdns_c_fiir_edge_thres1_array, 36) \
    X(mdns_c_fiir_edge_thres2_array, 36) \
    X(mdns_c_fiir_edge_wei0_array, 36) \
    X(mdns_c_fiir_edge_wei1_array, 36) \
    X(mdns_c_fiir_edge_wei2_array, 36) \
    X(mdns_c_fiir_edge_wei3_array, 36) \
    X(mdns_c_fiir_fus_seg_array, 36) \
    X(mdns_c_fiir_fus_wei0_array, 36) \
    X(mdns_c_fiir_fus_wei0_wdr_array, 36) \
    X(mdns_c_fiir_fus_wei1_array, 36) \
    X(mdns_c_fiir_fus_wei1_wdr_array, 36) \
    X(mdns_c_fiir_fus_wei2_array, 36) \
    X(mdns_c_fiir_fus_wei2_wdr_array, 36) \
    X(mdns_c_fiir_fus_wei3_array, 36) \
    X(mdns_c_fiir_fus_wei3_wdr_array, 36) \
    X(mdns_c_fiir_fus_wei4_array, 36) \
    X(mdns_c_fiir_fus_wei4_wdr_array, 36) \
    X(mdns_c_fiir_fus_wei5_array, 36) \
    X(mdns_c_fiir_fus_wei5_wdr_array, 36) \
    X(mdns_c_fiir_fus_wei6_array, 36) \
    X(mdns_c_fiir_fus_wei6_wdr_array, 36) \
    X(mdns_c_fiir_fus_wei7_array, 36) \
    X(mdns_c_fiir_fus_wei7_wdr_array, 36) \
    X(mdns_c_fiir_fus_wei8_array, 36) \
    X(mdns_c_fiir_fus_wei8_wdr_array, 36) \
    X(mdns_c_fspa_cur_fus_seg_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_0_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_112_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_128_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_144_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_144_wdr_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_160_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_160_wdr_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_16_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_176_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_176_wdr_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_192_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_192_wdr_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_208_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_208_wdr_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_224_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_224_wdr_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_240_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_240_wdr_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_32_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_48_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_64_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_80_array, 36) \
    X(mdns_c_fspa_cur_fus_wei_96_array, 36) \
    X(mdns_c_fspa_ref_fus_seg_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_0_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_112_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_128_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_144_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_144_wdr_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_160_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_160_wdr_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_16_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_176_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_176_wdr_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_192_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_192_wdr_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_208_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_208_wdr_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_224_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_224_wdr_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_240_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_240_wdr_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_32_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_48_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_64_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_80_array, 36) \
    X(mdns_c_fspa_ref_fus_wei_96_array, 36) \
    X(mdns_c_luma_thr_adj_seg_array, 36) \
    X(mdns_c_luma_thr_adj_value0_array, 36) \
    X(mdns_c_luma_thr_adj_value1_array, 36) \
    X(mdns_c_luma_thr_adj_value2_array, 36) \
    X(mdns_c_luma_thr_adj_value3_array, 36) \
    X(mdns_c_luma_thr_adj_value4_array, 36) \
    X(mdns_c_luma_thr_adj_value5_array, 36) \
    X(mdns_c_luma_wei_adj_seg_array, 36) \
    X(mdns_c_luma_wei_adj_value0_array, 36) \
    X(mdns_c_luma_wei_adj_value1_array, 36) \
    X(mdns_c_luma_wei_adj_value2_array, 36) \
    X(mdns_c_luma_wei_adj_value3_array, 36) \
    X(mdns_c_luma_wei_adj_value4_array, 36) \
    X(mdns_c_luma_wei_adj_value5_array, 36) \
    X(mdns_c_median_cur_lmt_op_en_array, 36) \
    X(mdns_c_median_cur_lmt_wei_array, 36) \
    X(mdns_c_median_cur_me_wei_array, 36) \
    X(mdns_c_median_cur_me_wei_wdr_array, 36) \
    X(mdns_c_median_cur_ms_wei_array, 36) \
    X(mdns_c_median_cur_ms_wei_wdr_array, 36) \
    X(mdns_c_median_cur_se_wei_array, 36) \
    X(mdns_c_median_cur_se_wei_wdr_array, 36) \
    X(mdns_c_median_cur_ss_wei_array, 36) \
    X(mdns_c_median_cur_ss_wei_wdr_array, 36) \
    X(mdns_c_median_edg_thres_array, 36) \
    X(mdns_c_median_ref_lmt_op_en_array, 36) \
    X(mdns_c_median_ref_lmt_wei_array, 36) \
    X(mdns_c_median_ref_me_wei_array, 36) \
    X(mdns_c_median_ref_me_wei_wdr_array, 36) \
    X(mdns_c_median_ref_ms_wei_array, 36) \
    X(mdns_c_median_ref_ms_wei_wdr_array, 36) \
    X(mdns_c_median_ref_se_wei_array, 36) \
    X(mdns_c_median_ref_se_wei_wdr_array, 36) \
    X(mdns_c_median_ref_ss_wei_array, 36) \
    X(mdns_c_median_ref_ss_wei_wdr_array, 36) \
    X(mdns_c_median_smj_thres_array, 36) \
    X(mdns_c_piir_cur_fs_wei_array, 36) \
    X(mdns_c_piir_cur_fs_wei_wdr_array, 36) \
    X(mdns_c_piir_edge_thres0_array, 36) \
    X(mdns_c_piir_edge_thres1_array, 36) \
    X(mdns_c_piir_edge_thres2_array, 36) \
    X(mdns_c_piir_edge_wei0_array, 36) \
    X(mdns_c_piir_edge_wei1_array, 36) \
    X(mdns_c_piir_edge_wei2_array, 36) \
    X(mdns_c_piir_edge_wei3_array, 36) \
    X(mdns_c_piir_ref_fs_wei_array, 36) \
    X(mdns_c_piir_ref_fs_wei_wdr_array, 36) \
    X(mdns_c_ref_wei_b_max_array, 36) \
    X(mdns_c_ref_wei_b_max_wdr_array, 36) \
    X(mdns_c_ref_wei_b_min_array, 36) \
    X(mdns_c_ref_wei_b_min_wdr_array, 36) \
    X(mdns_c_ref_wei_f_max_array, 36) \
    X(mdns_c_ref_wei_f_min_array, 36) \
    X(mdns_c_ref_wei_fake_array, 36) \
    X(mdns_c_ref_wei_increase_array, 36) \
    X(mdns_c_ref_wei_mv_array, 36) \
    X(mdns_c_ref_wei_r_max_array, 36) \
    X(mdns_c_ref_wei_r_min_array, 36) \
    X(mdns_c_sad_ass_thres_array, 36) \
    X(mdns_c_sad_ass_thres_wdr_array, 36) \
    X(mdns_c_sad_ave_slope_array, 36) \
    X(mdns_c_sad_ave_thres_array, 36) \
    X(mdns_c_sad_ave_thres_wdr_array, 36) \
    X(mdns_c_sad_dtb_thres_array, 36) \
    X(mdns_c_sad_wei_adj_seg_array, 36) \
    X(mdns_c_sad_wei_adj_value0_array, 36) \
    X(mdns_c_sad_wei_adj_value1_array, 36) \
    X(mdns_c_sad_wei_adj_value2_array, 36) \
    X(mdns_c_sad_wei_adj_value3_array, 36) \
    X(mdns_c_sad_wei_adj_value4_array, 36) \
    X(mdns_c_sad_wei_adj_value5_array, 36) \
    X(mdns_c_sad_win_opt_array, 36) \
    X(mdns_c_sat_lmt_stren_array, 36) \
    X(mdns_c_sat_lmt_thres_array, 36) \
    X(mdns_c_sat_nml_stren_array, 36) \
    X(mdns_out_adj_mode_c_array, 4) \
    X(mdns_out_adj_mode_y_array, 4) \
    X(mdns_psn_enable_array, 4) \
    X(mdns_psn_max_num_array, 4) \
    X(mdns_ref_wei_byps_array, 4) \
    X(mdns_sta_group_num_array, 4) \
    X(mdns_sta_inter_en_array, 4) \
    X(mdns_sta_max_num_array, 4) \
    X(mdns_uv_debug_array, 4) \
    X(mdns_uv_filter_en_array, 4) \
    X(mdns_uv_sf_cur_en_array, 4) \
    X(mdns_uv_sf_ref_en_array, 4) \
    X(mdns_y_ass_div_opt_array, 36) \
    X(mdns_y_ass_thr_adj_seg_array, 36) \
    X(mdns_y_ass_thr_adj_value0_array, 36) \
    X(mdns_y_ass_thr_adj_value1_array, 36) \
    X(mdns_y_ass_thr_adj_value2_array, 36) \
    X(mdns_y_ass_thr_adj_value3_array, 36) \
    X(mdns_y_ass_thr_adj_value4_array, 36) \
    X(mdns_y_ass_thr_adj_value5_array, 36) \
    X(mdns_y_ass_wei_adj_seg_array, 36) \
    X(mdns_y_ass_wei_adj_value0_array, 36) \
    X(mdns_y_ass_wei_adj_value1_array, 36) \
    X(mdns_y_ass_wei_adj_value2_array, 36) \
    X(mdns_y_ass_wei_adj_value3_array, 36) \
    X(mdns_y_ass_wei_adj_value4_array, 36) \
    X(mdns_y_ass_wei_adj_value5_array, 36) \
    X(mdns_y_ass_win_opt_array, 36) \
    X(mdns_y_con_stren_array, 36) \
    X(mdns_y_con_thres_array, 36) \
    X(mdns_y_corner_length_b_array, 36) \
    X(mdns_y_corner_length_l_array, 36) \
    X(mdns_y_corner_length_r_array, 36) \
    X(mdns_y_corner_length_t_array, 36) \
    X(mdns_y_corner_thr_adj_value_array, 36) \
    X(mdns_y_corner_wei_adj_value_array, 36) \
    X(mdns_y_debug_array, 4) \
    X(mdns_y_dtb_div_opt_array, 36) \
    X(mdns_y_dtb_squ_div_opt_array, 36) \
    X(mdns_y_dtb_squ_en_array, 36) \
    X(mdns_y_dtb_thr_adj_seg_array, 36) \
    X(mdns_y_dtb_thr_adj_value0_array, 36) \
    X(mdns_y_dtb_thr_adj_value1_array, 36) \
    X(mdns_y_dtb_thr_adj_value2_array, 36) \
    X(mdns_y_dtb_thr_adj_value3_array, 36) \
    X(mdns_y_dtb_thr_adj_value4_array, 36) \
    X(mdns_y_dtb_thr_adj_value5_array, 36) \
    X(mdns_y_dtb_wei_adj_seg_array, 36) \
    X(mdns_y_dtb_wei_adj_value0_array, 36) \
    X(mdns_y_dtb_wei_adj_value1_array, 36) \
    X(mdns_y_dtb_wei_adj_value2_array, 36) \
    X(mdns_y_dtb_wei_adj_value3_array, 36) \
    X(mdns_y_dtb_wei_adj_value4_array, 36) \
    X(mdns_y_dtb_wei_adj_value5_array, 36) \
    X(mdns_y_edge_div_opt_array, 36) \
    X(mdns_y_edge_thr_adj_seg_array, 36) \
    X(mdns_y_edge_thr_adj_value0_array, 36) \
    X(mdns_y_edge_thr_adj_value1_array, 36) \
    X(mdns_y_edge_thr_adj_value2_array, 36) \
    X(mdns_y_edge_thr_adj_value3_array, 36) \
    X(mdns_y_edge_thr_adj_value4_array, 36) \
    X(mdns_y_edge_thr_adj_value5_array, 36) \
    X(mdns_y_edge_type_opt_array, 36) \
    X(mdns_y_edge_wei_adj_seg_array, 36) \
    X(mdns_y_edge_wei_adj_value0_array, 36) \
    X(mdns_y_edge_wei_adj_value1_array, 36) \
    X(mdns_y_edge_wei_adj_value2_array, 36) \
    X(mdns_y_edge_wei_adj_value3_array, 36) \
    X(mdns_y_edge_wei_adj_value4_array, 36) \
    X(mdns_y_edge_wei_adj_value5_array, 36) \
    X(mdns_y_edge_win_opt_array, 36) \
    X(mdns_y_fiir_edge_thres0_array, 36) \
    X(mdns_y_fiir_edge_thres1_array, 36) \
    X(mdns_y_fiir_edge_thres2_array, 36) \
    X(mdns_y_fiir_edge_wei0_array, 36) \
    X(mdns_y_fiir_edge_wei1_array, 36) \
    X(mdns_y_fiir_edge_wei2_array, 36) \
    X(mdns_y_fiir_edge_wei3_array, 36) \
    X(mdns_y_fiir_fus_seg_array, 36) \
    X(mdns_y_fiir_fus_wei0_array, 36) \
    X(mdns_y_fiir_fus_wei0_wdr_array, 36) \
    X(mdns_y_fiir_fus_wei1_array, 36) \
    X(mdns_y_fiir_fus_wei1_wdr_array, 36) \
    X(mdns_y_fiir_fus_wei2_array, 36) \
    X(mdns_y_fiir_fus_wei2_wdr_array, 36) \
    X(mdns_y_fiir_fus_wei3_array, 36) \
    X(mdns_y_fiir_fus_wei3_wdr_array, 36) \
    X(mdns_y_fiir_fus_wei4_array, 36) \
    X(mdns_y_fiir_fus_wei4_wdr_array, 36) \
    X(mdns_y_fiir_fus_wei5_array, 36) \
    X(mdns_y_fiir_fus_wei5_wdr_array, 36) \
    X(mdns_y_fiir_fus_wei6_array, 36) \
    X(mdns_y_fiir_fus_wei6_wdr_array, 36) \
    X(mdns_y_fiir_fus_wei7_array, 36) \
    X(mdns_y_fiir_fus_wei7_wdr_array, 36) \
    X(mdns_y_fiir_fus_wei8_array, 36) \
    X(mdns_y_fiir_fus_wei8_wdr_array, 36) \
    X(mdns_y_filter_en_array, 4) \
    X(mdns_y_fspa_cur_fus_seg_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_0_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_112_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_128_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_144_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_144_wdr_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_160_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_160_wdr_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_16_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_176_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_176_wdr_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_192_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_192_wdr_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_208_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_208_wdr_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_224_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_224_wdr_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_240_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_240_wdr_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_32_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_48_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_64_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_80_array, 36) \
    X(mdns_y_fspa_cur_fus_wei_96_array, 36) \
    X(mdns_y_fspa_ref_fus_seg_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_0_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_112_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_128_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_144_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_144_wdr_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_160_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_160_wdr_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_16_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_176_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_176_wdr_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_192_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_192_wdr_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_208_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_208_wdr_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_224_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_224_wdr_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_240_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_240_wdr_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_32_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_48_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_64_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_80_array, 36) \
    X(mdns_y_fspa_ref_fus_wei_96_array, 36) \
    X(mdns_y_hist_cmp_thres0_array, 36) \
    X(mdns_y_hist_cmp_thres1_array, 36) \
    X(mdns_y_hist_cmp_thres2_array, 36) \
    X(mdns_y_hist_cmp_thres3_array, 36) \
    X(mdns_y_hist_num_thres_array, 36) \
    X(mdns_y_hist_sad_en_array, 36) \
    X(mdns_y_hist_sta_en_array, 36) \
    X(mdns_y_hist_thres0_array, 36) \
    X(mdns_y_hist_thres1_array, 36) \
    X(mdns_y_hist_thres2_array, 36) \
    X(mdns_y_hist_thres3_array, 36) \
    X(mdns_y_luma_thr_adj_seg_array, 36) \
    X(mdns_y_luma_thr_adj_value0_array, 36) \
    X(mdns_y_luma_thr_adj_value1_array, 36) \
    X(mdns_y_luma_thr_adj_value2_array, 36) \
    X(mdns_y_luma_thr_adj_value3_array, 36) \
    X(mdns_y_luma_thr_adj_value4_array, 36) \
    X(mdns_y_luma_thr_adj_value5_array, 36) \
    X(mdns_y_luma_wei_adj_seg_array, 36) \
    X(mdns_y_luma_wei_adj_value0_array, 36) \
    X(mdns_y_luma_wei_adj_value1_array, 36) \
    X(mdns_y_luma_wei_adj_value2_array, 36) \
    X(mdns_y_luma_wei_adj_value3_array, 36) \
    X(mdns_y_luma_wei_adj_value4_array, 36) \
    X(mdns_y_luma_wei_adj_value5_array, 36) \
    X(mdns_y_luma_win_opt_array, 36) \
    X(mdns_y_piir_cur_fs_wei_array, 36) \
    X(mdns_y_piir_cur_fs_wei_wdr_array, 36) \
    X(mdns_y_piir_edge_thres0_array, 36) \
    X(mdns_y_piir_edge_thres1_array, 36) \
    X(mdns_y_piir_edge_thres2_array, 36) \
    X(mdns_y_piir_edge_wei0_array, 36) \
    X(mdns_y_piir_edge_wei1_array, 36) \
    X(mdns_y_piir_edge_wei2_array, 36) \
    X(mdns_y_piir_edge_wei3_array, 36) \
    X(mdns_y_piir_ref_fs_wei_array, 36) \
    X(mdns_y_piir_ref_fs_wei_wdr_array, 36) \
    X(mdns_y_pspa_cur_bi_thres_array, 36) \
    X(mdns_y_pspa_cur_bi_thres_wdr_array, 36) \
    X(mdns_y_pspa_cur_bi_wei0_array, 36) \
    X(mdns_y_pspa_cur_bi_wei0_wdr_array, 36) \
    X(mdns_y_pspa_cur_bi_wei1_array, 36) \
    X(mdns_y_pspa_cur_bi_wei2_array, 36) \
    X(mdns_y_pspa_cur_bi_wei3_array, 36) \
    X(mdns_y_pspa_cur_bi_wei4_array, 36) \
    X(mdns_y_pspa_cur_bi_wei_seg_array, 36) \
    X(mdns_y_pspa_cur_lmt_op_en_array, 36) \
    X(mdns_y_pspa_cur_lmt_wei_array, 36) \
    X(mdns_y_pspa_cur_median_win_opt_array, 36) \
    X(mdns_y_pspa_cur_median_win_opt_wdr_array, 36) \
    X(mdns_y_pspa_fnl_fus_dwei_array, 36) \
    X(mdns_y_pspa_fnl_fus_swei_array, 36) \
    X(mdns_y_pspa_fnl_fus_thres_array, 36) \
    X(mdns_y_pspa_ref_bi_thres_array, 36) \
    X(mdns_y_pspa_ref_bi_thres_wdr_array, 36) \
    X(mdns_y_pspa_ref_bi_wei0_array, 36) \
    X(mdns_y_pspa_ref_bi_wei0_wdr_array, 36) \
    X(mdns_y_pspa_ref_bi_wei1_array, 36) \
    X(mdns_y_pspa_ref_bi_wei2_array, 36) \
    X(mdns_y_pspa_ref_bi_wei3_array, 36) \
    X(mdns_y_pspa_ref_bi_wei4_array, 36) \
    X(mdns_y_pspa_ref_bi_wei_seg_array, 36) \
    X(mdns_y_pspa_ref_lmt_op_en_array, 36) \
    X(mdns_y_pspa_ref_lmt_wei_array, 36) \
    X(mdns_y_pspa_ref_median_win_opt_array, 36) \
    X(mdns_y_pspa_ref_median_win_opt_wdr_array, 36) \
    X(mdns_y_ref_wei_b_max_array, 36) \
    X(mdns_y_ref_wei_b_max_wdr_array, 36) \
    X(mdns_y_ref_wei_b_min_array, 36) \
    X(mdns_y_ref_wei_b_min_wdr_array, 36) \
    X(mdns_y_ref_wei_f_max_array, 36) \
    X(mdns_y_ref_wei_f_min_array, 36) \
    X(mdns_y_ref_wei_fake_array, 36) \
    X(mdns_y_ref_wei_increase_array, 36) \
    X(mdns_y_ref_wei_mv_array, 36) \
    X(mdns_y_ref_wei_psn_array, 64) \
    X(mdns_y_ref_wei_psn_fs_opt_array, 36) \
    X(mdns_y_ref_wei_r_max_array, 36) \
    X(mdns_y_ref_wei_r_min_array, 36) \
    X(mdns_y_ref_wei_sta_array, 64) \
    X(mdns_y_ref_wei_sta_fs_opt_array, 36) \
    X(mdns_y_sad_ass_thres_array, 36) \
    X(mdns_y_sad_ass_thres_wdr_array, 36) \
    X(mdns_y_sad_ave_slope_array, 36) \
    X(mdns_y_sad_ave_thres_array, 36) \
    X(mdns_y_sad_ave_thres_wdr_array, 36) \
    X(mdns_y_sad_dtb_thres_array, 36) \
    X(mdns_y_sad_wei_adj_seg_array, 36) \
    X(mdns_y_sad_wei_adj_value0_array, 36) \
    X(mdns_y_sad_wei_adj_value1_array, 36) \
    X(mdns_y_sad_wei_adj_value2_array, 36) \
    X(mdns_y_sad_wei_adj_value3_array, 36) \
    X(mdns_y_sad_wei_adj_value4_array, 36) \
    X(mdns_y_sad_wei_adj_value5_array, 36) \
    X(mdns_y_sad_win_opt_array, 36) \
    X(mdns_y_sf_cur_en_array, 4) \
    X(mdns_y_sf_ref_en_array, 4) \
    X(mdns_y_sta_ass_thres_array, 36) \
    X(mdns_y_sta_ass_thres_wdr_array, 36) \
    X(mdns_y_sta_ave_thres_array, 36) \
    X(mdns_y_sta_ave_thres_wdr_array, 36) \
    X(mdns_y_sta_blk_size_array, 36) \
    X(mdns_y_sta_dtb_thres_array, 36) \
    X(mdns_y_sta_motion_thres_array, 36) \
    X(mdns_y_sta_motion_thres_wdr_array, 36) \
    X(mdns_y_sta_win_opt_array, 36) \
    X(msca_ch0_scale_ctl_h, 8) \
    X(msca_ch0_scale_ctl_w, 8) \
    X(msca_ch0_scale_paras, 32) \
    X(msca_ch1_scale_ctl_h, 8) \
    X(msca_ch1_scale_ctl_w, 8) \
    X(msca_ch1_scale_paras, 32) \
    X(msca_ch2_scale_ctl_h, 8) \
    X(msca_ch2_scale_ctl_w, 8) \
    X(msca_ch2_scale_paras, 32) \
    X(msca_ch_ctl_mode, 6) \
    X(msca_ch_out, 6) \
    X(msca_ch_uv_type, 3) \
    X(msca_ch_work, 3) \
    X(sdns_aa_mv_det_opt, 28) \
    X(sdns_ave_fliter, 12) \
    X(sdns_ave_fliter_wdr, 12) \
    X(sdns_ave_thres_array, 36) \
    X(sdns_ave_thres_wdr_array, 36) \
    X(sdns_d_s1_thr, 60) \
    X(sdns_dark_thres_array, 36) \
    X(sdns_grad_zx_thres_array, 36) \
    X(sdns_grad_zx_thres_wdr_array, 36) \
    X(sdns_grad_zy_thres_array, 36) \
    X(sdns_grad_zy_thres_wdr_array, 36) \
    X(sdns_h_mv_10_array, 36) \
    X(sdns_h_mv_11_array, 36) \
    X(sdns_h_mv_12_array, 36) \
    X(sdns_h_mv_13_array, 36) \
    X(sdns_h_mv_14_array, 36) \
    X(sdns_h_mv_15_array, 36) \
    X(sdns_h_mv_16_array, 36) \
    X(sdns_h_mv_1_array, 36) \
    X(sdns_h_mv_2_array, 36) \
    X(sdns_h_mv_3_array, 36) \
    X(sdns_h_mv_4_array, 36) \
    X(sdns_h_mv_5_array, 36) \
    X(sdns_h_mv_6_array, 36) \
    X(sdns_h_mv_7_array, 36) \
    X(sdns_h_mv_8_array, 36) \
    X(sdns_h_mv_9_array, 36) \
    X(sdns_h_mv_wei, 16) \
    X(sdns_h_mv_wei_wdr, 16) \
    X(sdns_h_s_10_array, 36) \
    X(sdns_h_s_10_wdr_array, 36) \
    X(sdns_h_s_11_array, 36) \
    X(sdns_h_s_11_wdr_array, 36) \
    X(sdns_h_s_12_array, 36) \
    X(sdns_h_s_12_wdr_array, 36) \
    X(sdns_h_s_13_array, 36) \
    X(sdns_h_s_13_wdr_array, 36) \
    X(sdns_h_s_14_array, 36) \
    X(sdns_h_s_14_wdr_array, 36) \
    X(sdns_h_s_15_array, 36) \
    X(sdns_h_s_15_wdr_array, 36) \
    X(sdns_h_s_16_array, 36) \
    X(sdns_h_s_16_wdr_array, 36) \
    X(sdns_h_s_1_array, 36) \
    X(sdns_h_s_1_wdr_array, 36) \
    X(sdns_h_s_2_array, 36) \
    X(sdns_h_s_2_wdr_array, 36) \
    X(sdns_h_s_3_array, 36) \
    X(sdns_h_s_3_wdr_array, 36) \
    X(sdns_h_s_4_array, 36) \
    X(sdns_h_s_4_wdr_array, 36) \
    X(sdns_h_s_5_array, 36) \
    X(sdns_h_s_5_wdr_array, 36) \
    X(sdns_h_s_6_array, 36) \
    X(sdns_h_s_6_wdr_array, 36) \
    X(sdns_h_s_7_array, 36) \
    X(sdns_h_s_7_wdr_array, 36) \
    X(sdns_h_s_8_array, 36) \
    X(sdns_h_s_8_wdr_array, 36) \
    X(sdns_h_s_9_array, 36) \
    X(sdns_h_s_9_wdr_array, 36) \
    X(sdns_h_val, 64) \
    X(sdns_h_val_max, 4) \
    X(sdns_k_1xg_1x4, 64) \
    X(sdns_light_thres_array, 36) \
    X(sdns_mv_num_thr_11x11_array, 36) \
    X(sdns_mv_num_thr_5x5_array, 36) \
    X(sdns_mv_num_thr_7x7_array, 36) \
    X(sdns_mv_num_thr_9x9_array, 36) \
    X(sdns_r_mv, 60) \
    X(sdns_r_s, 60) \
    X(sdns_sharpen_g_std, 8) \
    X(sdns_sharpen_tt_opt_array, 36) \
    X(sdns_sharpen_tt_opt_wdr_array, 36) \
    X(sdns_sp_d_b_sp_stren_0_array, 36) \
    X(sdns_sp_d_b_sp_stren_1_array, 36) \
    X(sdns_sp_d_b_sp_stren_2_array, 36) \
    X(sdns_sp_d_b_sp_stren_3_array, 36) \
    X(sdns_sp_d_b_wei_np_array, 88) \
    X(sdns_sp_d_flat_stren_array, 36) \
    X(sdns_sp_d_flat_thres_array, 36) \
    X(sdns_sp_d_v2_sigma_win5_slope, 8) \
    X(sdns_sp_d_v2_win5_thres_array, 36) \
    X(sdns_sp_d_w_sp_stren_0_array, 36) \
    X(sdns_sp_d_w_sp_stren_1_array, 36) \
    X(sdns_sp_d_w_sp_stren_2_array, 36) \
    X(sdns_sp_d_w_sp_stren_3_array, 36) \
    X(sdns_sp_d_w_wei_np_array, 88) \
    X(sdns_sp_d_wbhl_flat, 36) \
    X(sdns_sp_mv_uu_stren_array, 36) \
    X(sdns_sp_mv_uu_stren_wdr_array, 36) \
    X(sdns_sp_mv_uu_thres_array, 36) \
    X(sdns_sp_mv_uu_thres_wdr_array, 36) \
    X(sdns_sp_mv_wei_uu_value, 16) \
    X(sdns_sp_ud_b_sp_stren_0_array, 36) \
    X(sdns_sp_ud_b_sp_stren_1_array, 36) \
    X(sdns_sp_ud_b_sp_stren_2_array, 36) \
    X(sdns_sp_ud_b_sp_stren_3_array, 36) \
    X(sdns_sp_ud_b_wei_np_array, 88) \
    X(sdns_sp_ud_flat_stren_array, 36) \
    X(sdns_sp_ud_flat_thres_array, 36) \
    X(sdns_sp_ud_std_stren_array, 36) \
    X(sdns_sp_ud_std_thres_array, 36) \
    X(sdns_sp_ud_v2_1_coef, 32) \
    X(sdns_sp_ud_w_sp_stren_0_array, 36) \
    X(sdns_sp_ud_w_sp_stren_1_array, 36) \
    X(sdns_sp_ud_w_sp_stren_2_array, 36) \
    X(sdns_sp_ud_w_sp_stren_3_array, 36) \
    X(sdns_sp_ud_w_wei_np_array, 88) \
    X(sdns_sp_ud_wbhl_flat, 44) \
    X(sdns_sp_uu_np_array, 64) \
    X(sdns_sp_uu_par, 12) \
    X(sdns_sp_uu_stren_array, 36) \
    X(sdns_sp_uu_stren_wdr_array, 36) \
    X(sdns_sp_uu_thres_array, 36) \
    X(sdns_sp_uu_thres_wdr_array, 36) \
    X(sdns_std_thr1_array, 36) \
    X(sdns_std_thr1_wdr_array, 36) \
    X(sdns_std_thr2_array, 36) \
    X(sdns_std_thr2_wdr_array, 36) \
    X(sdns_w_thr, 64) \
    X(sdns_x_1xg_1x4, 256) \
    X(sdns_y, 12) \
    X(tisp_BCSH_au32C, 20) \
    X(tisp_BCSH_au32CCMMatrix_a, 36) \
    X(tisp_BCSH_au32CCMMatrix_a_wdr, 36) \
    X(tisp_BCSH_au32CCMMatrix_d, 36) \
    X(tisp_BCSH_au32CCMMatrix_d2, 36) \
    X(tisp_BCSH_au32CCMMatrix_d_wdr, 36) \
    X(tisp_BCSH_au32CCMMatrix_t, 36) \
    X(tisp_BCSH_au32CCMMatrix_t_wdr, 36) \
    X(tisp_BCSH_au32Cxh, 36) \
    X(tisp_BCSH_au32Cxl, 36) \
    X(tisp_BCSH_au32Cyh, 36) \
    X(tisp_BCSH_au32Cyl, 36) \
    X(tisp_BCSH_au32EvList, 36) \
    X(tisp_BCSH_au32EvList_wdr, 36) \
    X(tisp_BCSH_au32HBP, 12) \
    X(tisp_BCSH_au32HBP_wdr, 12) \
    X(tisp_BCSH_au32HDP, 12) \
    X(tisp_BCSH_au32HDP_wdr, 12) \
    X(tisp_BCSH_au32HLSP, 12) \
    X(tisp_BCSH_au32HLSP_wdr, 12) \
    X(tisp_BCSH_au32OffsetRGB, 12) \
    X(tisp_BCSH_au32OffsetRGB_wdr, 12) \
    X(tisp_BCSH_au32OffsetYUVy, 8) \
    X(tisp_BCSH_au32SmaxListM, 36) \
    X(tisp_BCSH_au32SmaxListM_wdr, 36) \
    X(tisp_BCSH_au32SmaxListS, 36) \
    X(tisp_BCSH_au32SmaxListS_wdr, 36) \
    X(tisp_BCSH_au32SminListM, 36) \
    X(tisp_BCSH_au32SminListM_wdr, 36) \
    X(tisp_BCSH_au32SminListS, 36) \
    X(tisp_BCSH_au32SminListS_wdr, 36) \
    X(tisp_BCSH_au32Sthres, 12) \
    X(tisp_BCSH_au32Sthres_wdr, 12) \
    X(tisp_BCSH_au32clip0, 16) \
    X(tisp_BCSH_au32clip1, 16) \
    X(tisp_BCSH_au32clip2, 16) \
    X(tisp_BCSH_u32B, 4) \
    X(tiziano_ccm_a_linear, 36) \
    X(tiziano_ccm_a_wdr, 36) \
    X(tiziano_ccm_d2_linear, 36) \
    X(tiziano_ccm_d_linear, 36) \
    X(tiziano_ccm_d_wdr, 36) \
    X(tiziano_ccm_dp_cfg, 20) \
    X(tiziano_ccm_t_linear, 36) \
    X(tiziano_ccm_t_wdr, 36) \
    X(tiziano_gib_b_ir_linear, 8) \
    X(tiziano_gib_config_line, 48) \
    X(tiziano_gib_deir_b_h, 132) \
    X(tiziano_gib_deir_b_l, 132) \
    X(tiziano_gib_deir_b_m, 132) \
    X(tiziano_gib_deir_g_h, 132) \
    X(tiziano_gib_deir_g_l, 132) \
    X(tiziano_gib_deir_g_m, 132) \
    X(tiziano_gib_deir_matrix_h, 60) \
    X(tiziano_gib_deir_matrix_l, 60) \
    X(tiziano_gib_deir_matrix_m, 60) \
    X(tiziano_gib_deir_r_h, 132) \
    X(tiziano_gib_deir_r_l, 132) \
    X(tiziano_gib_deir_r_m, 132) \
    X(tiziano_gib_deirm_blc_b_linear, 36) \
    X(tiziano_gib_deirm_blc_gb_linear, 36) \
    X(tiziano_gib_deirm_blc_gr_linear, 36) \
    X(tiziano_gib_deirm_blc_ir_linear, 36) \
    X(tiziano_gib_deirm_blc_r_linear, 36) \
    X(tiziano_gib_r_g_linear, 8) \
    X(y_sp_b_sl_stren_0_array, 36) \
    X(y_sp_b_sl_stren_0_wdr_array, 36) \
    X(y_sp_b_sl_stren_1_array, 36) \
    X(y_sp_b_sl_stren_1_wdr_array, 36) \
    X(y_sp_b_sl_stren_2_array, 36) \
    X(y_sp_b_sl_stren_2_wdr_array, 36) \
    X(y_sp_b_sl_stren_3_array, 36) \
    X(y_sp_b_sl_stren_3_wdr_array, 36) \
    X(y_sp_b_wei_np_array, 64) \
    X(y_sp_fl_min_thres_array, 36) \
    X(y_sp_fl_par_cfg_array, 8) \
    X(y_sp_fl_sl_0_array, 36) \
    X(y_sp_fl_sl_1_array, 36) \
    X(y_sp_fl_sl_2_array, 36) \
    X(y_sp_fl_sl_3_array, 36) \
    X(y_sp_fl_std_thres_array, 36) \
    X(y_sp_fl_thres_array, 36) \
    X(y_sp_mv_fl_min_thres_array, 36) \
    X(y_sp_mv_fl_std_thres_array, 36) \
    X(y_sp_mv_fl_thres_array, 36) \
    X(y_sp_mv_uu_stren_array, 36) \
    X(y_sp_mv_uu_thres_array, 36) \
    X(y_sp_out_opt_array, 4) \
    X(y_sp_sl_exp_num_array, 36) \
    X(y_sp_sl_exp_thres_array, 36) \
    X(y_sp_std_cfg_array, 8) \
    X(y_sp_uu_min_stren_array, 36) \
    X(y_sp_uu_min_thres_array, 36) \
    X(y_sp_uu_np_array, 64) \
    X(y_sp_uu_par_cfg_array, 16) \
    X(y_sp_uu_sl_0_array, 36) \
    X(y_sp_uu_sl_1_array, 36) \
    X(y_sp_uu_sl_2_array, 36) \
    X(y_sp_uu_sl_3_array, 36) \
    X(y_sp_uu_stren_array, 36) \
    X(y_sp_uu_thres_array, 36) \
    X(y_sp_uu_thres_wdr_array, 36) \
    X(y_sp_v1_v2_coef_par_cfg_array, 48) \
    X(y_sp_v2_win5_thres_array, 36) \
    X(y_sp_w_b_ll_par_cfg_array, 36) \
    X(y_sp_w_sl_stren_0_array, 36) \
    X(y_sp_w_sl_stren_0_wdr_array, 36) \
    X(y_sp_w_sl_stren_1_array, 36) \
    X(y_sp_w_sl_stren_1_wdr_array, 36) \
    X(y_sp_w_sl_stren_2_array, 36) \
    X(y_sp_w_sl_stren_2_wdr_array, 36) \
    X(y_sp_w_sl_stren_3_array, 36) \
    X(y_sp_w_sl_stren_3_wdr_array, 36) \
    X(y_sp_w_wei_np_array, 64) \
    X(ydns_edge_div_array, 36) \
    X(ydns_edge_out_array, 4) \
    X(ydns_edge_thres_array, 36) \
    X(ydns_edge_wei_array, 36) \
    X(ydns_fus_level_array, 36) \
    X(ydns_fus_max_thres_array, 36) \
    X(ydns_fus_mewei_array, 36) \
    X(ydns_fus_min_thres_array, 36) \
    X(ydns_fus_mswei_array, 36) \
    X(ydns_fus_sewei_array, 36) \
    X(ydns_fus_sswei_array, 36) \
    X(ydns_fus_uvwei_array, 36) \
    X(ydns_mv_thres0_array, 36) \
    X(ydns_mv_thres1_array, 36) \
    X(ydns_mv_thres2_array, 36)
