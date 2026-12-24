# tisp_awb_param_array_get (t21, openimp #1943): table ids 0x16..0x2e (the window the function checks) instead of a random u32 id, which only
# ever took the "not support" branch; the tables of the switch are seeded and compared (GLOBAL).
tisp_awb_param_array_get tisp_awb_param_array_get v0 r:0x14:0x30 pbuf:512 pbuf:512
tisp_awb_param_array_get tisp_awb_param_array_get v0 u32 pbuf:512 pbuf:512
NOP isp_printf
CALLS isp_printf:0
KEEPV1
GLOBAL _awb_parameter _awb_parameter 180
GLOBAL _AwbPointPos _AwbPointPos 8
GLOBAL _awb_cof _awb_cof 8
GLOBAL _awb_ct _awb_ct 4
GLOBAL _awb_ct_last _awb_ct_last 4
GLOBAL _awb_ct_para_in _awb_ct_para_in 8
GLOBAL _awb_ct_para_ot _awb_ct_para_ot 8
GLOBAL _awb_ct_th_in _awb_ct_th_in 16
GLOBAL _awb_ct_th_ot_luxhigh _awb_ct_th_ot_luxhigh 16
GLOBAL _awb_ct_th_ot_luxlow _awb_ct_th_ot_luxlow 16
GLOBAL _awb_dis_tw _awb_dis_tw 12
GLOBAL _awb_lowlight_rg_th _awb_lowlight_rg_th 8
GLOBAL _awb_mf_para _awb_mf_para 24
GLOBAL _awb_mode _awb_mode 12
GLOBAL _awb_wght _awb_wght 900
GLOBAL _bg_pos _bg_pos 60
GLOBAL _color_temp_mesh _color_temp_mesh 900
GLOBAL _light_src _light_src 80
GLOBAL _light_src_num _light_src_num 4
GLOBAL _ls_w_lut _ls_w_lut 2056
GLOBAL _pixel_cnt_th _pixel_cnt_th 4
GLOBAL _rg_pos _rg_pos 60
GLOBAL _rgbg_weight _rgbg_weight 900
GLOBAL _rgbg_weight_ot _rgbg_weight_ot 900
GLOBAL _wb_static _wb_static 8
