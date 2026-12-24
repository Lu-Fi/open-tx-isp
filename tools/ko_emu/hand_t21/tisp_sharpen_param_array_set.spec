# tisp_sharpen_param_array_set (t21, openimp #1943): table ids 0x83..0x8f (the window the function checks) instead of a random u32 id, which only
# ever took the "not support" branch; the tables of the switch are seeded and compared (GLOBAL).
tisp_sharpen_param_array_set tisp_sharpen_param_array_set v0 r:0x81:0x91 buf:2048
tisp_sharpen_param_array_set tisp_sharpen_param_array_set v0 u32 buf:2048
NOP isp_printf
CALLS isp_printf:0 tisp_sharpen_all_reg_refresh:1
KEEPV1
GLOBAL sharpen_uu_np_array sharpen_uu_np_array 64
GLOBAL sharpen_w_wei_np_array sharpen_w_wei_np_array 64
GLOBAL sharpen_b_wei_np_array sharpen_b_wei_np_array 64
GLOBAL sharpen_uu_thres_array sharpen_uu_thres_array 36
GLOBAL sharpen_uu_stren_array sharpen_uu_stren_array 36
GLOBAL sharpen_uu_par_array sharpen_uu_par_array 12
GLOBAL sharpen_pixel_thres_array sharpen_pixel_thres_array 36
GLOBAL sharpen_w_stren_array sharpen_w_stren_array 36
GLOBAL sharpen_b_stren_array sharpen_b_stren_array 36
GLOBAL sharpen_brig_thres_array sharpen_brig_thres_array 36
GLOBAL sharpen_dark_thres_array sharpen_dark_thres_array 36
GLOBAL sdns_c_flu_npv_array sdns_c_flu_npv_array 64
GLOBAL sharpen_con_par_array sharpen_con_par_array 32
GLOBAL sharpen_v1_sigma_np_array sharpen_v1_sigma_np_array 64
