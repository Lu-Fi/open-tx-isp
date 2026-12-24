# tisp_ccm_param_array_get (t21, openimp #1943): table ids 0x7c..0x82 (the window the function checks) instead of a random u32 id, which only
# ever took the "not support" branch; the tables of the switch are seeded and compared (GLOBAL).
tisp_ccm_param_array_get tisp_ccm_param_array_get v0 r:0x7a:0x84 pbuf:512 pbuf:512
tisp_ccm_param_array_get tisp_ccm_param_array_get v0 u32 pbuf:512 pbuf:512
NOP isp_printf
CALLS isp_printf:0
KEEPV1
GLOBAL tiziano_ccm_dp_cfg tiziano_ccm_dp_cfg 4
GLOBAL cm_awb_list cm_awb_list 8
GLOBAL cm_ev_list cm_ev_list 36
GLOBAL cm_sat_list cm_sat_list 36
GLOBAL tiziano_ccm_a_linear tiziano_ccm_a_linear 36
GLOBAL tiziano_ccm_d_linear tiziano_ccm_d_linear 36
GLOBAL tiziano_ccm_t_linear tiziano_ccm_t_linear 36
