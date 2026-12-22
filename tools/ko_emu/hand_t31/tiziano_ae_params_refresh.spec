# hand spec (openimp #1788): the auto spec of the oracle-tools GBANK; the stock zone loops (0x52e6c / 0x52ea8) run _ae_parameter[3]
# / [1] times unchecked (ours clamps to 15): bank +0x84 / +0x8c (= _ae_parameter[1] / [3]) hold real zone counts
tiziano_ae_params_refresh tiziano_ae_params_refresh v0 
SETO tuning_bin_loaded 1
GBANK tparams+0x111c0 tparams_active 79856 0x84=0,1,15,8 0x8c=0,1,15,8
GLOBAL ae1_ev_list ae1_ev_list 40
GLOBAL ae1_comp_ev_list ae1_comp_ev_list 40
GLOBAL tparams_day tparams_day 4 p:0:79856
GLOBAL _ae_parameter _ae_parameter 168
GLOBAL ae_exp_th ae_exp_th 80
GLOBAL _AePointPos _AePointPos 8
GLOBAL _exp_parameter _exp_parameter 44
GLOBAL ae_ev_step ae_ev_step 20
GLOBAL ae_stable_tol ae_stable_tol 16
GLOBAL ae0_ev_list ae0_ev_list 40
GLOBAL _lum_list _lum_list 40
GLOBAL _deflicker_para _deflicker_para 12
GLOBAL _flicker_t _flicker_t 24
GLOBAL _scene_para _scene_para 44
GLOBAL ae_scene_mode_th ae_scene_mode_th 16
GLOBAL _log2_lut _log2_lut 80
GLOBAL _weight_lut _weight_lut 80
GLOBAL _ae_zone_weight _ae_zone_weight 900
GLOBAL _scene_roui_weight _scene_roui_weight 900
GLOBAL _scene_roi_weight _scene_roi_weight 900
GLOBAL ae_comp_param ae_comp_param 24
GLOBAL ae_comp_ev_list ae_comp_ev_list 40
GLOBAL ae_extra_at_list ae_extra_at_list 40
GLOBAL _ae_result _ae_result 24
GLOBAL _ae_stat _ae_stat 20
GLOBAL _ae_wm_q _ae_wm_q 60
GLOBAL sensor_info sensor_info 96
GLOBAL ae0_ev_list_wdr ae0_ev_list_wdr 40
GLOBAL _lum_list_wdr _lum_list_wdr 40
GLOBAL _scene_para_wdr _scene_para_wdr 44
GLOBAL ae_scene_mode_th_wdr ae_scene_mode_th_wdr 16
GLOBAL ae_comp_param_wdr ae_comp_param_wdr 24
GLOBAL ae_extra_at_list_wdr ae_extra_at_list_wdr 40
