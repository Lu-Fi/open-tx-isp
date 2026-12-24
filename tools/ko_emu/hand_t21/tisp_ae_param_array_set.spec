# tisp_ae_param_array_set (t21, openimp #1943): table ids 0x1..0x15 (the window the function checks) instead of a random u32 id, which only
# ever took the "not support" branch; the tables of the switch are seeded and compared (GLOBAL).
tisp_ae_param_array_set tisp_ae_param_array_set v0 r:0x0:0x17 buf:2048 pbuf:512
tisp_ae_param_array_set tisp_ae_param_array_set v0 u32 buf:2048 pbuf:512
NOP isp_printf
CALLS isp_printf:0 tiziano_ae_set_hardware_param:0 tiziano_deflicker_expt:4
KEEPV1
GLOBAL trig trig 4
GLOBAL force_trig force_trig 4
GLOBAL _ae_parameter _ae_parameter 152
GLOBAL ae_switch_night_mode ae_switch_night_mode 16
GLOBAL _AePointPos _AePointPos 8
GLOBAL _exp_parameter _exp_parameter 44
GLOBAL ae_ev_step ae_ev_step 20
GLOBAL ae_stable_tol ae_stable_tol 16
GLOBAL _ev_list _ev_list 40
GLOBAL _lum_list _lum_list 24
GLOBAL _at_list _at_list 40
GLOBAL _deflicker_para _deflicker_para 12
GLOBAL _flicker_t _flicker_t 24
GLOBAL _nodes_num _nodes_num 4
GLOBAL _deflick_lut _deflick_lut 480
GLOBAL _scene_para _scene_para 44
GLOBAL ae_scene_mode_th ae_scene_mode_th 16
GLOBAL _log2_lut _log2_lut 80
GLOBAL _weight_lut _weight_lut 80
GLOBAL _ae_zone_weight _ae_zone_weight 900
GLOBAL _scene_roui_weight _scene_roui_weight 900
GLOBAL _scene_roi_weight _scene_roi_weight 900
